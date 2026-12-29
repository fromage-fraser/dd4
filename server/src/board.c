
/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku Mud improvments copyright (C) 1992, 1993 by Michael          *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  In order to use any part of this Merc Diku Mud, you must comply with   *
 *  both the original Diku license in 'license.doc' as well the Merc       *
 *  license in 'license.txt'.  In particular, you may not remove either of *
 *  these copyright notices.                                               *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefitting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

#if defined(macintosh)
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"


/*

 Note Board system, (c) 1995-96 Erwin S. Andreasen, erwin@pip.dknet.dk
 =====================================================================

 Basically, the notes are split up into several boards. The boards do not
 exist physically, they can be read anywhere and in any position.

 Each of the note boards has its own file. Each of the boards can have its own
 "rights": who can read/write.

 Each character has an extra field added, namely the timestamp of the last note
 read by him/her on a certain board.

 The note entering system is changed too, making it more interactive. When
 entering a note, a character is put AFK and into a special CON_ state.
 Everything typed goes into the note.

 For the immortals it is possible to purge notes based on age. An Archive
 options is available which moves the notes older than X days into a special
 board. The file of this board should then be moved into some other directory
 during e.g. the startup script and perhaps renamed depending on date.

 Note that write_level MUST be >= read_level or else there will be strange
 output in certain functions.

 Board DEFAULT_BOARD must be at least readable by *everyone*.

*/


#define L_SUP (MAX_LEVEL - 1)


BOARD_DATA boards [MAX_BOARD] =
{
        { "General", "General discussion",
                0, 2, "all", DEF_INCLUDE, 21, NULL, FALSE, TRUE },
        { "Ideas", "Suggestions for improvement",
                0, 2, "all", DEF_NORMAL, 60, NULL, FALSE, TRUE },
        { "Announce", "Announcements from Immortals",
                0, LEVEL_IMMORTAL, "all", DEF_NORMAL, 60, NULL, FALSE, TRUE },
        { "Bugs", "Typos, bugs, errors",
                0, 1, "imm", DEF_NORMAL, 60, NULL, FALSE, FALSE },
        { "Personal", "Personal messages",
                0, 1, "all", DEF_EXCLUDE,28, NULL, FALSE, FALSE }
};

/* The prompt that the character is given after finishing a note with ~ or END */
const char * szFinishPrompt = "(C)ontinue, (V)iew, (P)ost or (F)orget it?";

long last_note_stamp = 0; /* To generate unique timestamps on notes */

#define BOARD_NOACCESS -1
#define BOARD_NOTFOUND -1

static bool next_board (CHAR_DATA *ch);


/* recycle a note */
void free_note (NOTE_DATA *note)
{
        if (note->sender)
                free_string (note->sender);

        if (note->to_list)
                free_string (note->to_list);

        if (note->subject)
                free_string (note->subject);

        if (note->date)
                free_string (note->date);

        if (note->text)
                free_string (note->text);

        note->next = note_free;
        note_free = note;
}


/* allocate memory for a new note or recycle */
NOTE_DATA *new_note ()
{
        NOTE_DATA *note;

        if (note_free)
        {
                note = note_free;
                note_free = note_free->next;
        }
        else
                note = alloc_mem (sizeof(NOTE_DATA));

        /* Zero all the fields - Envy does not guarantee zeroed memory */
        note->next = NULL;
        note->draft_board = NULL;
        note->sender = NULL;
        note->expire = 0;
        note->to_list = NULL;
        note->subject = NULL;
        note->date = NULL;
        note->date_stamp = 0;
        note->text = NULL;

        return note;
}


/* append this note to the given file */
static void append_note (FILE *fp, NOTE_DATA *note)
{
        fprintf (fp, "Sender  %s~\n", note->sender);
        fprintf (fp, "Date    %s~\n", note->date);
        fprintf (fp, "Stamp   %ld\n", note->date_stamp);
        fprintf (fp, "Expire  %ld\n", note->expire);
        fprintf (fp, "To      %s~\n", note->to_list);
        fprintf (fp, "Subject %s~\n", note->subject);
        fprintf (fp, "Text\n%s~\n\n", note->text ? note->text : "");
}


/* Save a note in a given board */
void finish_note (BOARD_DATA *board, NOTE_DATA *note)
{
        FILE *fp;
        NOTE_DATA *p;
        char filename[200];

        /* The following is done in order to generate unique date_stamps */

        if (last_note_stamp >= current_time)
                note->date_stamp = ++last_note_stamp;
        else
        {
            note->date_stamp = current_time;
            last_note_stamp = current_time;
        }

        if (board->note_first) /* are there any notes in there now? */
        {
                for (p = board->note_first; p->next; p = p->next )
                        ; /* empty */

                p->next = note;
        }
        else /* nope. empty list. */
                board->note_first = note;

        /* append note to note file */

        sprintf (filename, "%s%s", NOTE_DIR, board->short_name);

        fp = fopen (filename, "a");

        if (!fp)
        {
                bug ("Could not open one of the note files in append mode",0);
                board->changed = TRUE; /* set it to TRUE hope it will be OK later? */
                return;
        }

        append_note (fp, note);
        fclose (fp);
}


/* Find the number of a board */
int board_number (const BOARD_DATA *board)
{
        int i;

        for (i = 0; i < MAX_BOARD; i++)
                if (board == &boards[i])
                        return i;

        return -1;
}


/* Find a board number based on  a string */
int board_lookup (const char *name)
{
        int i;

        for (i = 0; i < MAX_BOARD; i++)
                if (!str_cmp (boards[i].short_name, name))
                        return i;

        return -1;
}


/* Remove list from the list. Do not free note */
static void unlink_note (BOARD_DATA *board, NOTE_DATA *note)
{
        NOTE_DATA *p;

        if (board->note_first == note)
                board->note_first = note->next;
        else
        {
                for (p = board->note_first; p && p->next != note; p = p->next);
                if (!p)
                        bug ("unlink_note: could not find note.",0);
                else
                        p->next = note->next;
        }
}


/* Find the nth note on a board. Return NULL if ch has no access to that note */
static NOTE_DATA* find_note (CHAR_DATA *ch, BOARD_DATA *board, int num)
{
        int count = 0;
        NOTE_DATA *p;

        if (num < 1)
                return NULL;

        for (p = board->note_first; p ; p = p->next)
                        if (++count == num)
                                break;

        if (p && (count == num) && is_note_to (ch, p))
                return p;
        else
                return NULL;

}

/* save a single board */
static void save_board (BOARD_DATA *board)
{
        FILE *fp;
        char filename[200];
        char buf[sizeof(filename) + sizeof("Error writing to: ")];
        NOTE_DATA *note;

        int length = snprintf(filename, sizeof(filename), "%s%s", NOTE_DIR, board->short_name);
        if (length < 0 || (size_t)length >= sizeof(filename))
        {
                bug("Save_board: invalid board file path.", 0);
                return;
        }

        fp = fopen (filename, "w");
        if (!fp)
        {
                sprintf (buf, "Error writing to: %s", filename);
                bug (buf, 0);
        }
        else
        {
                for (note = board->note_first; note ; note = note->next)
                        append_note (fp, note);

                fclose (fp);
        }
}

/* Show one not to a character */
static bool show_note_to_char (CHAR_DATA *ch, NOTE_DATA *note, int num)
{
        const char *format =
                "{c[{C%3d{x{c]  {W%s{x\n\r{cBy:    {C%s{x\n\r"
                "{cDate:  {C%s{x\n\r{cTo:    {C%s{x\n\r"
                "{c---------------------------------------------------------------------------{x\n\r"
                "%s\n\r";
        char *buf, *subject;
        int length, i;
        size_t total = 512;
        const char *fields[5];
        bool displayed;

        fields[0] = note->subject;
        fields[1] = note->sender;
        fields[2] = note->date;
        fields[3] = note->to_list;
        fields[4] = note->text ? note->text : "";
        for (i = 0; i < 5; i++)
        {
                if (strlen(fields[i]) > MAX_NOTE_DISPLAY_LENGTH - total)
                {
                        write_to_buffer(ch->desc, "Unable to display this note right now.\n\r", 0);
                        return FALSE;
                }
                total += strlen(fields[i]);
        }
        subject = malloc(strlen(note->subject) + 1);
        if (subject == NULL)
        {
                write_to_buffer(ch->desc, "Unable to display this note right now.\n\r", 0);
                return FALSE;
        }
        strcpy(subject, note->subject);
        subject[0] = UPPER(subject[0]);
        length = snprintf(NULL, 0, format, num, subject, note->sender,
                          note->date, note->to_list, fields[4]);
        if (length < 0 || (buf = malloc((size_t)length + 1)) == NULL)
        {
                free(subject);
                write_to_buffer(ch->desc, "Unable to display this note right now.\n\r", 0);
                return FALSE;
        }
        snprintf(buf, (size_t)length + 1, format, num, subject, note->sender,
                 note->date, note->to_list, fields[4]);
        free(subject);
        displayed = send_to_char_paged(buf, ch);
        free(buf);
        return displayed;
}

/* Save changed boards */
void save_notes ()
{
        int i;

        for (i = 0; i < MAX_BOARD; i++)
                if (boards[i].changed) /* only save changed boards */
                        save_board (&boards[i]);
}

/* Load a single board */
static void load_board (BOARD_DATA *board)
{
        FILE *fp, *fp_archive;
        NOTE_DATA *last_note;
        char filename[200];
        int stat;

        sprintf (filename, "%s%s", NOTE_DIR, board->short_name);

        fp = fopen (filename, "r");

        /* Silently return */
        if (!fp)
                return;

        /* Start note fetching. copy of db.c:load_notes() */

    last_note = NULL;

    for ( ; ; )
    {
        NOTE_DATA *pnote;
        char letter;

        do
        {
            letter = getc( fp );
            if ( feof(fp) )
            {
                fclose( fp );
                return;
            }
        }
        while ( isspace(letter) );
        ungetc( letter, fp );

        pnote             = alloc_perm( sizeof(*pnote) );

        if ( str_cmp( fread_word( fp ), "sender" ) )
            break;
        pnote->sender     = fread_string( fp );

        if ( str_cmp( fread_word( fp ), "date" ) )
            break;
        pnote->date       = fread_string( fp );

        if ( str_cmp( fread_word( fp ), "stamp" ) )
            break;
        pnote->date_stamp = fread_number( fp, &stat);

        if ( str_cmp( fread_word( fp ), "expire" ) )
            break;
        pnote->expire = fread_number( fp, &stat);

        if ( str_cmp( fread_word( fp ), "to" ) )
            break;
        pnote->to_list    = fread_string( fp );

        if ( str_cmp( fread_word( fp ), "subject" ) )
            break;
        pnote->subject    = fread_string( fp );

        if ( str_cmp( fread_word( fp ), "text" ) )
            break;
        pnote->text       = fread_string( fp );

        pnote->next = NULL; /* jic */

        /* Should this note be archived right now ? */

        if (pnote->expire < current_time)
        {
                        char archive_name[200];

                        sprintf (archive_name, "%s%s.old", NOTE_DIR, board->short_name);
                        fp_archive = fopen (archive_name, "a");
                        if (!fp_archive)
                                bug ("Could not open archive boards for writing",0);
                        else
                        {
                                bool archived;

                                append_note (fp_archive, pnote);
                                archived = !ferror(fp_archive);
                                if (fclose(fp_archive) != 0)
                                        archived = FALSE;
                                if (archived)
                                {
                                        free_note (pnote);
                                        board->changed = TRUE;
                                        continue;
                                }
                                bug ("Could not write archive boards", 0);
                        }

                        /* Retain the note in the active board until archiving succeeds. */

        }


        if ( board->note_first == NULL )
            board->note_first = pnote;
        else
            last_note->next     = pnote;

        last_note         = pnote;
    }

    bug( "Load_notes: bad key word.", 0 );
    return; /* just return */
}

/* Initialize structures. Load all boards. */
void load_boards ()
{
        int i;

        for (i = 0; i < MAX_BOARD; i++)
                load_board (&boards[i]);
}

/* Returns TRUE if the specified note is address to ch */
bool is_note_to (CHAR_DATA *ch, NOTE_DATA *note)
{
        if (!str_cmp (ch->name, note->sender))
                return TRUE;

        if (is_full_name ("all", note->to_list))
                return TRUE;

        if ( ch->clan == 1  && is_full_name( "trv", note->to_list ))
                return TRUE;
        if ( ch->clan == 2 && is_full_name( "aes", note->to_list ) )
                return TRUE;
        if ( ch->clan == 3  && is_full_name( "loe", note->to_list ))
                return TRUE;
        if ( ch->clan == 4  && is_full_name( "moc", note->to_list ))
                return TRUE;
        if ( ch->clan == 5  && is_full_name( "som", note->to_list ))
                return TRUE;
        if ( ch->clan == 6  && is_full_name( "cob", note->to_list ))
                return TRUE;

        if (IS_IMMORTAL(ch) && (
                is_full_name ("imm", note->to_list) ||
                is_full_name ("imms", note->to_list) ||
                is_full_name ("immortal", note->to_list) ||
                is_full_name ("god", note->to_list) ||
                is_full_name ("gods", note->to_list) ||
                is_full_name ("immortals", note->to_list)))
        {
                return TRUE;
        }

        if ((get_trust(ch) == MAX_LEVEL) && (
                is_full_name ("imp", note->to_list) ||
                is_full_name ("imps", note->to_list) ||
                is_full_name ("implementor", note->to_list) ||
                is_full_name ("implementors", note->to_list)))
                return TRUE;

        if (is_full_name (ch->name, note->to_list))
                return TRUE;

        /* Allow a note to e.g. 40 to send to characters level 40 and above */
        if (is_number(note->to_list) && get_trust(ch) >= atoi(note->to_list))
                return TRUE;

        return FALSE;
}

/* Return the number of unread notes 'ch' has in 'board' */
/* Returns BOARD_NOACCESS if ch has no access to board */
int unread_notes (CHAR_DATA *ch, BOARD_DATA *board)
{
        NOTE_DATA *note;
        time_t last_read;
        int count = 0;

        if (board->read_level > get_trust(ch))
                return BOARD_NOACCESS;

        last_read = ch->pcdata->last_note[board_number(board)];

        for (note = board->note_first; note; note = note->next)
                if (is_note_to(ch, note) && ((long)last_read < (long)note->date_stamp))
                        count++;

        return count;
}

/*
 * COMMANDS
 */

/* Start writing a note */
static void do_nwrite (CHAR_DATA *ch, char *argument)
{
        BOARD_DATA *board;
        char *strtime;
        char buf[200];

        if (IS_NPC(ch)) /* NPC cannot post notes */
                return;

        /* continue previous note, if any text was written*/
        if (ch->pcdata->in_progress && (!ch->pcdata->in_progress->text))
        {
                send_to_char ("Note in progress cancelled because you did not manage to write any text \n\r"
                              "before losing link.\n\r\n\r",ch);
                free_note (ch->pcdata->in_progress);
                ch->pcdata->in_progress = NULL;
        }


        board = ch->pcdata->in_progress ? ch->pcdata->in_progress->draft_board
                                       : ch->pcdata->board;
        if (!board || get_trust(ch) < board->write_level)
        {
                send_to_char("You cannot post notes on that board.\n\r", ch);
                return;
        }

        if (!ch->pcdata->in_progress)
        {
                ch->pcdata->in_progress = new_note();
                ch->pcdata->in_progress->draft_board = board;
                ch->pcdata->in_progress->sender = str_dup (ch->name);

                /* convert to ascii. ctime returns a string which last character is \n, so remove that */
                strtime = ctime (&current_time);
                strtime[strlen(strtime)-1] = '\0';

                ch->pcdata->in_progress->date = str_dup (strtime);
        }

        act ("{G$c starts writing a note.{x", ch, NULL, NULL, TO_ROOM);

        if (ch->pcdata->in_progress->text)
        {
                const char *format =
                        "You are now continuing your note on the {W%s{x board.\n\r"
                        "If you are using tintin, type #verbose to turn off alias expansion!\n\r\n\r"
                        "{YFrom{x:    %s\n\r\n\r{YTo{x:      %s\n\r"
                        "{YExpires{x: %s\n\r{YSubject{x: %s\n\r"
                        "{gYour note so far:\n\r{x%s";
                NOTE_DATA *note = ch->pcdata->in_progress;
                char *preview;
                int length;

                ch->desc->connected = CON_NOTE_TEXT;
                length = snprintf(NULL, 0, format, board->short_name,
                                  ch->name, note->to_list, ctime(&note->expire),
                                  note->subject, note->text);
                if (length < 0 || (preview = malloc((size_t)length + 1)) == NULL)
                {
                        write_to_buffer(ch->desc, "Unable to display this note right now.\n\r", 0);
                        note_preview_prompt(ch->desc);
                        return;
                }
                snprintf(preview, (size_t)length + 1, format,
                         board->short_name, ch->name, note->to_list,
                         ctime(&note->expire), note->subject, note->text);
                if (!send_to_char_paged(preview, ch))
                        note_preview_prompt(ch->desc);
                free(preview);
                return;
        }

        /* Begin writing the note ! */
        sprintf (buf, "You are now %s a new note on the {W%s{x board.\n\r"
                      "If you are using tintin, type #verbose to turn off alias expansion!\n\r\n\r",
                       ch->pcdata->in_progress->text ? "continuing" : "posting",
                       board->short_name);
        send_to_char (buf,ch);

        sprintf (buf, "{YFrom{x:    %s\n\r\n\r", ch->name);
        send_to_char (buf,ch);

        if (!ch->pcdata->in_progress->text) /* Are we continuing an old note or not? */
        {
                switch (board->force_type)
                {
                case DEF_NORMAL:
                        sprintf (buf, "If you press Return, default recipient '{W%s{x' will be chosen.\n\r",
                                 board->names);
                        break;
                case DEF_INCLUDE:
                        sprintf (buf, "The recipient list MUST include '{W%s{x'. If not, it will be added automatically.\n\r",
                                 board->names);
                        break;

                case DEF_EXCLUDE:
                        sprintf (buf, "The recipient of this note must NOT include: '{W%s{x'.",
                                 board->names);
                        break;
                }

                send_to_char (buf,ch);
                send_to_char ("\n\r{YTo{x:      ",ch);

                ch->desc->connected = CON_NOTE_TO;
                /* nanny takes over from here */

        }

}


/* Read next note in current group. If no more notes, go to next board */
static void do_nread (CHAR_DATA *ch, char *argument)
{
        NOTE_DATA *p;
        int count = 0, number;
        time_t *last_note = &ch->pcdata->last_note[board_number(ch->pcdata->board)];

        if (!str_cmp(argument, "again"))
        { /* read last note again */

        }
        else if (is_number (argument))
        {
                number = atoi(argument);

                for (p = ch->pcdata->board->note_first; p; p = p->next)
                        if (++count == number)
                                break;

                if (!p || !is_note_to(ch, p))
                        send_to_char ("No such note.\n\r",ch);
                else
                {
                        if (show_note_to_char (ch,p,count))
                                *last_note = UMAX (*last_note, p->date_stamp);
                }
        }
        else /* just next one */
        {
                char buf[200];

                count = 1;
                for (p = ch->pcdata->board->note_first; p ; p = p->next, count++)
                        if ((p->date_stamp > *last_note) && is_note_to(ch,p))
                        {
                                /* Mark it read only after successful display setup. */
                                if (show_note_to_char (ch,p,count))
                                        *last_note = UMAX (*last_note, p->date_stamp);
                                return;
                        }

                send_to_char ("No new notes in this board.\n\r",ch);

                if (next_board (ch))
                        sprintf (buf, "Changed to next board, %s.\n\r", ch->pcdata->board->short_name);
                else
                        sprintf (buf, "There are no more boards.\n\r");

                send_to_char (buf,ch);
        }
}

/* Remove a note */
static void do_nremove (CHAR_DATA *ch, char *argument)
{
        NOTE_DATA *p;

        if (!is_number(argument))
        {
                send_to_char ("Remove which note?\n\r",ch);
                return;
        }

        p = find_note (ch, ch->pcdata->board, atoi(argument));
        if (!p)
        {
                send_to_char ("No such note.\n\r",ch);
                return;
        }

        if (str_cmp(ch->name,p->sender) && ch->level < L_SEN/* (get_trust(ch) < MAX_LEVEL)*/)
        {
                send_to_char ("You are not authorized to remove this note.\n\r",ch);
                return;
        }

        unlink_note (ch->pcdata->board,p);
        free_note (p);
        send_to_char ("Note removed!\n\r",ch);

        save_board(ch->pcdata->board); /* save the board */
}


/* List all notes or if argument given, list N of the last notes */
/* Shows REAL note numbers! */
static void do_nlist (CHAR_DATA *ch, char *argument)
{
        int count= 0, show = 0, num = 0, has_shown = 0;
        time_t last_note;
        NOTE_DATA *p;
        char buf[MAX_STRING_LENGTH];


        if (is_number(argument))         /* first, count the number of notes */
        {
                show = atoi(argument);

                for (p = ch->pcdata->board->note_first; p; p = p->next)
                        if (is_note_to(ch,p))
                                count++;
        }

        last_note = ch->pcdata->last_note[board_number(ch->pcdata->board)];

        for (p = ch->pcdata->board->note_first; p; p = p->next)
        {
                num++;

                if (is_note_to(ch,p))
                {
                        if (!(has_shown++))
                                send_to_char("\n\r{W}bNum   Author        Subject                                        {x\n\r",ch);

                        if (!show || ((count-show) < has_shown))
                        {
                                sprintf (buf, "{W%3d{x {Y%c {C%-13s{x {c%s{x\n\r",
                                               num,
                                               last_note < p->date_stamp ? '*' : ' ',
                                               p->sender, p->subject);
                                send_to_char (buf,ch);
                        }
                }
        }

        if (!has_shown)
                send_to_char("There are no notes on this board.\n\r", ch);
}


/* catch up with some notes */
static void do_ncatchup (CHAR_DATA *ch, char *argument)
{
        NOTE_DATA *p;

        /* Find last note */
        for (p = ch->pcdata->board->note_first; p && p->next; p = p->next);

        if (!p)
                send_to_char ("Alas, there are no notes in that board.\n\r",ch);
        else
        {
                ch->pcdata->last_note[board_number(ch->pcdata->board)] = p->date_stamp;
                send_to_char ("All messages skipped.\n\r",ch);
        }
}

void do_nskipall (CHAR_DATA *ch, char *argument)
{
        NOTE_DATA *p;
        int i;

        for (i=0; i < MAX_BOARD; i++)
        {
                for (p = boards[i].note_first; p && p->next; p = p->next);

                if (p)
                        ch->pcdata->last_note[i] = p->date_stamp;
        }

        send_to_char("All messages skipped.\n\r", ch);

}

/* Dispatch function for backwards compatibility */
void do_note (CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];

        if (IS_NPC(ch))
                return;

        argument = one_argument (argument, arg);

        if ((!arg[0]) || (!str_cmp(arg, "read"))) /* 'note' or 'note read X' */
                do_nread (ch, argument);

        else if (!str_cmp (arg, "list"))
                do_nlist (ch, argument);

        else if (!str_cmp (arg, "write"))
                do_nwrite (ch, argument);

        else if (!str_cmp (arg, "remove"))
                do_nremove (ch, argument);

        else if (!str_cmp (arg, "purge"))
                send_to_char ("Obsolete.\n\r",ch);

        else if (!str_cmp (arg, "archive"))
                send_to_char ("Obsolete.\n\r",ch);

        else if (!str_cmp (arg, "catchup"))
                do_ncatchup (ch, argument);
        else if (!str_cmp (arg, "skipall"))
                do_nskipall (ch, argument);
        else
                send_to_char("Unknown note command.\n\r"
                             "See 'HELP NOTE' for information on how to use the DD note system.\n\r", ch);
}


void do_board (CHAR_DATA *ch, char *argument)
{
        int i, count, number;
        char buf[200];

        if (IS_NPC(ch))
                return;

        if (!argument[0]) /* show boards */
        {
                int unread;

                count = 1;

                send_to_char ("\n\r{W}bNum  Board        Unread   Description                 {x\n\r", ch);

                for (i=0; i<MAX_BOARD; i++)
                {
                        unread = unread_notes (ch, &boards[i]);

                        if (unread != BOARD_NOACCESS)
                        {
                                sprintf (buf, "{W%2d{x   {C%-12s{x {w%4d{x     {c%s{x\n\r",
                                         count,
                                         boards[i].short_name,
                                         unread,
                                         boards[i].long_name);
                                send_to_char (buf, ch);
                                count++;
                        }
                }

                sprintf (buf, "\n\rYour current board is {W%s{x.\n\r", ch->pcdata->board->short_name);
                send_to_char (buf,ch);

                /* Inform of rights */
                if (ch->pcdata->board->read_level > get_trust(ch))
                        send_to_char ("You cannot read nor write notes on this board.{x\n\r",ch);
                else if (ch->pcdata->board->write_level > get_trust(ch))
                        send_to_char ("You can only read notes from this board.{x\n\r",ch);
                else
                        send_to_char ("You can both read and write on this board.{x\n\r",ch);

                return;
        } /* if empty argument */

        /* Change board based on its number */
        if (is_number(argument))
        {
                long selected;

                errno = 0;
                selected = strtol(argument, NULL, 10);
                if (errno == ERANGE || selected < 1 || selected > MAX_BOARD)
                {
                        send_to_char("No such board.\n\r", ch);
                        return;
                }

                count = 0;
                number = (int)selected;
                for (i = 0; i < MAX_BOARD; i++)
                        if (unread_notes(ch,&boards[i]) != BOARD_NOACCESS)
                                if (++count == number)
                                        break;

                if (i < MAX_BOARD) /* found the board; change to it */
                {
                        ch->pcdata->board = &boards[i];
                        sprintf (buf, "Current board changed to '%s'. %s.\n\r",
                                 boards[i].short_name,
                                 (get_trust(ch) < boards[i].write_level)
                                 ? "You can only read here"
                                 : "You can both read and write here");
                        send_to_char (buf,ch);
                }
                else /* so such board */
                        send_to_char ("No such board.\n\r",ch);

                return;
        }

        /* Non-number given, find board with that name */

        for (i = 0; i < MAX_BOARD; i++)
                if (!str_cmp(boards[i].short_name, argument))
                        break;

        if (i == MAX_BOARD)
        {
                send_to_char ("No such board.\n\r",ch);
                return;
        }

        /* Does ch have access to this board? */
        if (unread_notes(ch,&boards[i]) == BOARD_NOACCESS)
        {
                send_to_char ("No such board.\n\r",ch);
                return;
        }

        ch->pcdata->board = &boards[i];
        sprintf (buf, "Current board changed to '%s'. %s.\n\r",
                 boards[i].short_name,
                 (get_trust(ch) < boards[i].write_level)
                 ? "You can only read here"
                 : "You can both read and write here");
        send_to_char (buf,ch);
}

/* Send a note to someone on the personal board */
void personal_message (const char *sender, const char *to, const char *subject, const int expire_days, const char *text)
{
        make_note ("Personal", sender, to, subject, expire_days, text);
}

void make_note (const char* board_name, const char *sender, const char *to, const char *subject, const int expire_days, const char *text)
{
        int board_index = board_lookup (board_name);
        BOARD_DATA *board;
        NOTE_DATA *note;
        char *strtime;

        if (board_index == BOARD_NOTFOUND)
        {
                bug ("make_note: board not found",0);
                return;
        }

        if (strlen(text) > MAX_NOTE_TEXT)
        {
                bug ("make_note: text too long (%d bytes)", strlen(text));
                return;
        }


        board = &boards [board_index];

        note = new_note(); /* allocate new note */

        note->sender = str_dup (sender);
        note->to_list = str_dup(to);
        note->subject = str_dup (subject);
        note->expire = current_time + expire_days * 60 * 60 * 24;
        note->text = str_dup (text);

        /* convert to ascii. ctime returns a string which last character is \n, so remove that */
        strtime = ctime (&current_time);
        strtime[strlen(strtime)-1] = '\0';

        note->date = str_dup (strtime);

        finish_note (board, note);

}

/* tries to change to the next accessible board */
static bool next_board (CHAR_DATA *ch)
{
        int i = board_number (ch->pcdata->board) + 1;

        while ((i < MAX_BOARD) && (unread_notes(ch,&boards[i]) == BOARD_NOACCESS))
                i++;

        if (i == MAX_BOARD)
                return FALSE;
        else
        {
                ch->pcdata->board = &boards[i];
                return TRUE;
        }
}

void handle_con_note_to (DESCRIPTOR_DATA *d, char * argument)
{
        char buf [MAX_INPUT_LENGTH];
        CHAR_DATA *ch = d->character;
        NOTE_DATA *note = ch->pcdata->in_progress;
        BOARD_DATA *board;

        if (!note || !(board = note->draft_board))
        {
                d->connected = CON_PLAYING;
                bug ("nanny: In CON_NOTE_TO, but no note in progress",0);
                return;
        }

        if (strlen(argument) >= sizeof(buf))
        {
                send_to_char("Recipient list too long. Try again.\n\r{YTo{x:      ", ch);
                return;
        }

        strcpy (buf, argument);
        smash_tilde (buf); /* change ~ to - as we save this field as a string later */

        switch (board->force_type)
        {
                case DEF_NORMAL: /* default field */
                        if (!buf[0]) /* empty string? */
                        {
                                note->to_list = str_dup (board->names);
                                sprintf (buf, "Assumed default recipient: %s\n\r", board->names);
                                send_to_char(buf, ch);
                        }
                        else
                                note->to_list = str_dup (buf);

                        break;

                case DEF_INCLUDE: /* forced default */
                        if (!is_full_name (board->names, buf))
                        {
                                if (strlen(buf) + strlen(board->names) + 2 > sizeof(buf))
                                {
                                        send_to_char("Recipient list too long to add the required recipient. Try again.\n\r"
                                                     "{YTo{x:      ", ch);
                                        return;
                                }

                                strcat (buf, " ");
                                strcat (buf, board->names);
                                note->to_list = str_dup(buf);

                                send_to_char("\n\rYou did not specify ", ch);
                                send_to_char(board->names, ch);
                                send_to_char(" as recipient, so it was automatically added.\n\r"
                                             "{YNew To{x:  ", ch);
                                send_to_char(note->to_list, ch);
                                send_to_char("\n\r", ch);
                        }
                        else
                                note->to_list = str_dup (buf);
                        break;

                case DEF_EXCLUDE: /* forced exclude */
                        if (is_full_name (board->names, buf))
                        {
                                sprintf (buf, "You are not allowed to send notes to %s on this board. Try again.\n\r"
                                         "{YTo{x:      ", board->names);
                                send_to_char(buf, ch);
                                return; /* return from nanny, not changing to the next state! */
                        }
                        else
                                note->to_list = str_dup (buf);
                        break;

        }

        send_to_char("\n\r{YSubject{x: ", ch);
        d->connected = CON_NOTE_SUBJECT;
}

void handle_con_note_subject (DESCRIPTOR_DATA *d, char * argument)
{
        char buf [MAX_INPUT_LENGTH];
        CHAR_DATA *ch = d->character;
        NOTE_DATA *note = ch->pcdata->in_progress;
        BOARD_DATA *board;

        if (!note || !(board = note->draft_board))
        {
                d->connected = CON_PLAYING;
                bug ("nanny: In CON_NOTE_SUBJECT, but no note in progress",0);
                return;
        }

        strcpy (buf, argument);
        smash_tilde (buf); /* change ~ to - as we save this field as a string later */

        /* Do not allow empty subjects */

        if (!buf[0])
        {
                send_to_char("Please find a meaningful subject!\n\r{YSubject{x: ", ch);
        }
        else if (strlen(buf) > 50)
        {
                send_to_char("No, no. This is just the Subject. You're not writing the note yet.\n\r", ch);
        }
        else
        /* advance to next stage */
        {
                note->subject = str_dup(buf);

                if (IS_IMMORTAL(ch)) /* immortals get to choose number of expire days */
                {
                        sprintf (buf,"\n\rHow many days do you want this note to expire in?\n\r"
                                     "Press Enter for default value for this board: %d days.\n\r"
                                     "{YExpire{x:  ",
                                 board->purge_days);
                        send_to_char(buf, ch);
                        d->connected = CON_NOTE_EXPIRE;
                }
                else
                {
                        note->expire =
                                current_time + board->purge_days * 24L * 3600L;
                        sprintf (buf, "This note will expire %s\r",
                                 ctime(&note->expire));
                        send_to_char(buf, ch);
                        send_to_char("\n\rEnter text. Type '{W~{x' or '{WEND{x' on an empty line to end note.\n\r"
                                            "---------------------------------------------------------------------------\n\r", ch);
                        d->connected = CON_NOTE_TEXT;
                }
        }
}

void handle_con_note_expire(DESCRIPTOR_DATA *d, char * argument)
{
        CHAR_DATA *ch = d->character;
        NOTE_DATA *note = ch->pcdata->in_progress;
        BOARD_DATA *board;
        char buf[MAX_STRING_LENGTH];
        time_t expire;
        int days;

        if (!note || !(board = note->draft_board))
        {
                d->connected = CON_PLAYING;
                bug ("nanny: In CON_NOTE_EXPIRE, but no note in progress",0);
                return;
        }

        /* Numeric argument. no tilde smashing */
        strcpy (buf, argument);
        if (!buf[0]) /* assume default expire */
                days =  board->purge_days;
        else /* use this expire */
                if (!is_number(buf))
                {
                        send_to_char("Write the number of days!\n\r{YExpire{x:  ", ch);
                        return;
                }
                else
                {
                        days = atoi (buf);

                        if (days <= 0)
                        {
                                send_to_char("This is a positive MUD. Use positive numbers only! :)\n\r"
                                             "{YExpire{x:  ", ch);
                                return;
                        }
                }

        expire = current_time + (days*24L*3600L); /* 24 hours, 3600 seconds */

        note->expire = expire;

        /* note that ctime returns XXX\n so we only need to add an \r */

        send_to_char("\n\rEnter text. Type '{W~{x' or '{WEND{x' on an empty line to end note.\n\r"
                     "---------------------------------------------------------------------------\n\r", ch);

        d->connected = CON_NOTE_TEXT;
}



/* Return from a draft preview to the same editor state, even after Quit. */
void note_preview_prompt(DESCRIPTOR_DATA *d)
{
        if (d->connected == CON_NOTE_TEXT)
        {
                char buf[MAX_STRING_LENGTH];

                colourconv_8bit(buf, "\n\rEnter text. Type '{W~{x' or '{WEND{x' on an empty line to end note.\n\r"
                                    "---------------------------------------------------------------------------\n\r", d->character);
                write_to_buffer(d, buf, 0);
        }
        else if (d->connected == CON_NOTE_FINISH)
        {
                write_to_buffer (d, szFinishPrompt, 0);
                write_to_buffer (d, "\n\r", 0);
        }
}

void handle_con_note_text (DESCRIPTOR_DATA *d, char * argument)
{
        CHAR_DATA *ch = d->character;
        char buf[MAX_STRING_LENGTH];
        char letter[4 * MAX_STRING_LENGTH];
        NOTE_DATA *note;
        size_t old_len, line_len;

        if (!ch->pcdata->in_progress)
        {
                d->connected = CON_PLAYING;
                bug ("nanny: In CON_NOTE_TEXT, but no note in progress",0);
                return;
        }

        /* Preview controls must never become note text or editor commands. */
        if (d->showstr_point && d->showstr_raw)
        {
                show_string(d, argument);
                return;
        }

        /* First, check for EndOfNote marker */

        strcpy (buf, argument);
        if ((!str_cmp(buf, "~")) || (!str_cmp(buf, "END")))
        {
                write_to_buffer (d, "\n\r\n\r",0);
                write_to_buffer (d, szFinishPrompt, 0);
                write_to_buffer (d, "\n\r", 0);
                d->connected = CON_NOTE_FINISH;
                return;
        }

        smash_tilde (buf); /* smash it now */

        /* Check for lines that are too long. Do not allow lines longer than 80 chars */

        line_len = strlen(buf);
        if (line_len > MAX_LINE_LENGTH)
        {
                write_to_buffer (d, "Long line rejected. Do NOT go over 80 characters!\n\r",0);
                return;
        }

        note = ch->pcdata->in_progress;
        old_len = note->text ? strlen(note->text) : 0;

        /* Count the stored CRLF before changing the existing draft. */
        if (old_len + line_len + 2 > MAX_NOTE_TEXT)
        {
                write_to_buffer(d, "Note limit reached. Line not added; "
                                "end the note to keep what you wrote.\n\r", 0);
                return;
        }

        if (old_len)
                memcpy(letter, note->text, old_len);
        memcpy(letter + old_len, buf, line_len);
        memcpy(letter + old_len + line_len, "\r\n", 3);

        if (note->text)
                free_string(note->text);
        note->text = str_dup(letter);
}

void handle_con_note_finish (DESCRIPTOR_DATA *d, char * argument)
{
        char buf [MAX_STRING_LENGTH];

        CHAR_DATA *ch = d->character;
        NOTE_DATA *note = ch->pcdata->in_progress;
        BOARD_DATA *board = note ? note->draft_board : NULL;

                if (!note)
                {
                        d->connected = CON_PLAYING;
                        bug ("nanny: In CON_NOTE_FINISH, but no note in progress",0);
                        return;
                }

                if (d->showstr_point && d->showstr_raw)
                {
                        show_string(d, argument);
                        return;
                }

                switch (tolower(argument[0]))
                {
                        case 'c': /* keep writing */
                                write_to_buffer (d,"Continuing note...\n\r",0);
                                d->connected = CON_NOTE_TEXT;
                                break;

                        case 'v': /* view note so far */
                                if (ch->pcdata->in_progress->text)
                                {
                                        colourconv_8bit(buf, "{gText of your note so far:{x\n\r", ch);
                                        write_to_buffer(d, buf, 0);
                                        if (!send_to_char_paged_bw(ch->pcdata->in_progress->text, ch))
                                                note_preview_prompt(d);
                                }
                                else
                                {
                                        write_to_buffer (d,"You haven't written a thing!\n\r\n\r",0);
                                        note_preview_prompt(d);
                                }
                                break;

                        case 'p': /* post note */
                                if (!board || get_trust(ch) < board->write_level)
                                {
                                        write_to_buffer(d,
                                            "You cannot post notes on that board.\n\r", 0);
                                        note_preview_prompt(d);
                                        break;
                                }

                                if (!note->text
                                || note->text[strspn(note->text, " \t\r\n\v\f")] == '\0')
                                {
                                        write_to_buffer(
                                            d, "Write something before posting.\n\r", 0);
                                        d->connected = CON_NOTE_TEXT;
                                        break;
                                }

                                note->draft_board = NULL;
                                finish_note (board, note);
                                write_to_buffer (d, "Note posted.\n\r",0);
                                d->connected = CON_PLAYING;
                                /* remove AFK status */
                                ch->pcdata->in_progress = NULL;
                                act ("{G$c finishes $s note.{x", ch, NULL, NULL, TO_ROOM);

                                if (board->announce_post)
                                {
                                        sprintf(buf, "%s has posted a new note on Board %s.",
                                                ch->name, board->short_name);
                                        do_info(ch, buf);
                                }
                                break;

                        case 'f':
                                write_to_buffer (d, "Note cancelled!\n\r",0);
                                free_note (ch->pcdata->in_progress);
                                ch->pcdata->in_progress = NULL;
                                d->connected = CON_PLAYING;
                                /* remove afk status */
                                break;

                        default: /* invalid response */
                                write_to_buffer (d, "Huh? Valid answers are:\n\r\n\r",0);
                                write_to_buffer (d, szFinishPrompt, 0);
                                write_to_buffer (d, "\n\r",0);

                }
}

