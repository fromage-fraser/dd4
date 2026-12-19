/* Keep the old save usable until the complete replacement is on disk. */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "save_files.h"

typedef char Path[PATH_MAX];

static bool suffix(Path name, const char *path, const char *ending)
{
        int n = snprintf(name, PATH_MAX, "%s%s", path, ending);
        return n > 0 && n < PATH_MAX;
}

bool sync_parent(const char *path)
{
        Path name;
        if (!suffix(name, path, ""))
                return FALSE;
        char *slash = strrchr(name, '/');
        if (!slash)
                return FALSE;
        *slash = '\0';
        int dir = open(name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        if (dir < 0)
                return FALSE;
        int result = fsync(dir);
        return close(dir) == 0 && result == 0;
}

/* A directory, symlink or other unexpected file is never a valid save. */
static int present(const char *path)
{
        struct stat st;
        if (lstat(path, &st) == 0)
                return S_ISREG(st.st_mode) ? 1 : -1;
        return errno == ENOENT ? 0 : -1;
}

static bool discard_stage(const char *path)
{
        int state = present(path);
        return state == 0 || (state == 1 && unlink(path) == 0);
}

static bool backup(const char *path)
{
        Path tmp, bak;
        int state = present(path);
        if (state != 1)
                return state == 0;
        /* A hard link keeps the previous contents even after rename. */
        if (!suffix(tmp, path, ".bak.next") || !suffix(bak, path, ".bak")
            || present(bak) < 0 || !discard_stage(tmp) || link(path, tmp) != 0)
                return FALSE;
        if (rename(tmp, bak) != 0)
        {
                unlink(tmp);
                return FALSE;
        }
        /* Retrying a failed save can give both names the same inode. */
        return discard_stage(tmp);
}

static FILE *stage(const char *path)
{
        if (!discard_stage(path))
                return NULL;
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0)
                return NULL;
        FILE *fp = fdopen(fd, "wb");
        if (!fp)
        {
                close(fd);
                unlink(path);
        }
        return fp;
}

static bool finish(FILE *fp)
{
        bool good = !ferror(fp) && fflush(fp) == 0 && fsync(fileno(fp)) == 0;
        return fclose(fp) == 0 && good;
}

static bool publish(const char *path)
{
        Path next;
        if (!suffix(next, path, ".next"))
                return FALSE;
        int state = present(next);
        /* After a restart either half may already have been published. */
        if (!state)
                return present(path) == 1;
        return state == 1 && rename(next, path) == 0;
}

bool finish_player_save(const char *path)
{
        Path marker, vault;
        if (!suffix(marker, path, ".pending") || !suffix(vault, path, ".vault"))
                return FALSE;
        int state = present(marker);
        if (!state)
                return TRUE;
        return state == 1 && publish(vault) && publish(path) && sync_parent(path)
            && unlink(marker) == 0 && sync_parent(path);
}

bool store_player(const char *path, CHAR_DATA *ch, player_writer write_file)
{
        Path vault, first, second, marker;
        if (!finish_player_save(path) || !suffix(vault, path, ".vault")
            || !suffix(first, path, ".next") || !suffix(second, vault, ".next")
            || !suffix(marker, path, ".pending"))
                return FALSE;
        FILE *fp = stage(first);
        if (!fp)
                return FALSE;
        write_file(fp, ch, FALSE);
        if (!finish(fp))
                goto fail;
        fp = stage(second);
        if (!fp)
                goto fail;
        write_file(fp, ch, TRUE);
        if (!finish(fp) || !backup(path) || !backup(vault) || !sync_parent(path))
                goto fail;

        /* Only this marker authorises publishing either staged file. Once
         * it exists, leave both files in place for recovery on any error. */
        int fd = open(marker, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0)
                goto fail;
        int result = fsync(fd);
        return close(fd) == 0 && result == 0 && sync_parent(path) && finish_player_save(path);
fail:
        discard_stage(first);
        discard_stage(second);
        return FALSE;
}

/* Check the staged snapshot against the exact bytes we encoded before
 * rotating the last known good copy. */
static bool matches(const char *path, const unsigned char *bytes, size_t len)
{
        unsigned char buf[8192];
        FILE *fp = fopen(path, "rb");
        if (!fp)
                return FALSE;
        while (len)
        {
                size_t chunk = len < sizeof buf ? len : sizeof buf;
                if (fread(buf, 1, chunk, fp) != chunk || memcmp(buf, bytes, chunk))
                        break;
                len -= chunk;
                bytes += chunk;
        }
        bool ok = !len && fgetc(fp) == EOF && !ferror(fp);
        return fclose(fp) == 0 && ok;
}

bool store_map(const char *path, const unsigned char *bytes, size_t len, bool keep_backup)
{
        Path next;
        if (!suffix(next, path, ".next") || present(path) < 0)
                return FALSE;
        FILE *fp = stage(next);
        if (!fp)
                return FALSE;
        bool wrote = fwrite(bytes, 1, len, fp) == len;
        if (!finish(fp) || !wrote || !matches(next, bytes, len) || (!keep_backup && !backup(path))
            || !sync_parent(path) || rename(next, path) != 0)
        {
                unlink(next);
                return FALSE;
        }
        return sync_parent(path);
}

/* Deletion and character restoration are offline with respect to saving.
 * Never let a failed unlink of an old vault affect a newly created player. */
bool retire_player_file(const char *path)
{
        Path vault, bak, vault_bak;
        if (!finish_player_save(path) || !suffix(vault, path, ".vault")
            || !suffix(bak, path, ".bak") || !suffix(vault_bak, vault, ".bak"))
                return FALSE;
        return discard_stage(bak) && discard_stage(vault_bak)
            && discard_stage(vault) && discard_stage(path) && sync_parent(path);
}
