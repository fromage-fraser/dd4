/* A shop purchase, a follower and a permanent companion are different things.
 * Only the owner holds the record. A stabled pet has no live mob or objects. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "merc.h"

#define PET_DATA_LIMIT (8 * 1024 * 1024)

typedef struct companion_data
{
        CHAR_DATA *mob;
        int vnum, level, roll, span;
        char name[17];
        char state; /* A = accompanying, S = stabled, D = dead */
        char *contents;
        size_t length;
} COMPANION;

static COMPANION *companion(CHAR_DATA *ch)
{
        return ch && !IS_NPC(ch) && ch->pcdata ? ch->pcdata->companion : NULL;
}

/* Other followers can have the same master, shop and even name. */
CHAR_DATA *pet_owner(CHAR_DATA *pet)
{
        if (!pet || !IS_NPC(pet) || pet->deleted || !pet->master
        ||  pet->master->deleted)
                return NULL;

        COMPANION *p = companion(pet->master);
        return p && p->mob == pet ? pet->master : NULL;
}

/* Check the actual purchase as well as the stock number. Other shops sell
 * mercenaries, aquatic mounts and captives through the same BUY command. */
static int home_shop(int vnum)
{
        if (vnum >= 29440 && vnum <= 29444) return 29448;
        if (vnum >= 3090 && vnum <= 3094) return 3031;
        if (vnum >= 10250 && vnum <= 10253) return 10252;
        if ((vnum >= 31019 && vnum <= 31023) || vnum == 31065) return 31055;
        if (vnum >= 30062 && vnum <= 30064) return 30111;
        return 0;
}

static bool at_shop(CHAR_DATA *ch)
{
        int room = ch->in_room->vnum;
        return IS_SET(ch->in_room->room_flags, ROOM_PET_SHOP)
            && (room == 29448 || room == 3031 || room == 10252 || room == 31055 || room == 30111);
}

bool pet_name_valid(const char *s)
{
        if (!*s || strlen(s) > 16 || !str_cmp(s, "all") || !str_cmp(s, "self"))
                return FALSE;
        for (; *s; s++)
                if (!isalpha((unsigned char)*s))
                        return FALSE;
        return TRUE;
}

bool pet_can_wear(const CHAR_DATA *pet, int bit)
{
        if (!pet->pet_shop || !home_shop(pet->pIndexData->vnum))
                return TRUE;
        switch (bit)
        {
        case BIT_WEAR_FINGER: return !!IS_SET(pet->body_form, PART_FINGERS);
        case BIT_WEAR_ARMS:
        case BIT_WEAR_WRIST: return HAS_ARMS(pet);
        case BIT_LIGHT:
        case BIT_WEAR_HANDS:
        case BIT_HOLD:
        case BIT_WEAR_SHIELD:
        case BIT_WIELD:
        case BIT_RANGED_WEAPON: return !!IS_SET(pet->body_form, PART_HANDS);
        case BIT_WEAR_NECK:
        case BIT_WEAR_HEAD: return HAS_HEAD(pet);
        case BIT_WEAR_LEGS: return HAS_LEGS(pet);
        case BIT_WEAR_FEET: return !!IS_SET(pet->body_form, PART_FEET | PART_PAWS);
        default: return TRUE;
        }
}

static const char *pet_label(COMPANION *p)
{
        MOB_INDEX_DATA *index = get_mob_index(p->vnum);
        return *p->name ? p->name : index ? index->short_descr : "your companion";
}

static void identify(CHAR_DATA *pet, CHAR_DATA *owner, const char *name)
{
        MOB_INDEX_DATA *index = pet->pIndexData;
        char buf[MAX_STRING_LENGTH];
        snprintf(pet->pet_name, sizeof pet->pet_name, "%s", name);
        snprintf(buf, sizeof buf, "%s%s%s", index->player_name, *name ? " " : "", name);
        free_string(pet->name);
        pet->name = str_dup(buf);
        snprintf(buf, sizeof buf, "%sA neck tag says 'I belong to %s'.\n\r",
                 index->description, owner->name);
        free_string(pet->description);
        pet->description = str_dup(buf);
        if (*name && pet->pet_shop == home_shop(index->vnum))
        {
                free_string(pet->short_descr);
                pet->short_descr = str_dup(name);
                snprintf(buf, sizeof buf, "%s, %s, is here.\n\r", name, index->short_descr);
                free_string(pet->long_descr);
                pet->long_descr = str_dup(buf);
        }
}

static void destroy_record(COMPANION *p)
{
        if (!p) return;
        free(p->contents);
        free(p);
}

void pet_free(PC_DATA *pc)
{
        destroy_record(pc->companion);
        pc->companion = NULL;
}

static bool checkpoint(CHAR_DATA *ch)
{
        if (ch->level < 2)
                return pet_snapshot(ch);
        if (save_char_obj(ch))
                return TRUE;
        send_to_char("Your companion couldn't be saved. Please try SAVE again.\n\r", ch);
        return FALSE;
}

static bool keep(CHAR_DATA *ch, CHAR_DATA *pet)
{
        COMPANION *old = companion(ch);
        COMPANION *p = calloc(1, sizeof *p);
        if (!p)
                return FALSE;
        p->mob = pet;
        p->state = 'A';
        p->vnum = pet->pIndexData->vnum;
        p->level = pet->level;
        p->roll = pet->hp_roll;
        p->span = pet->hp_span;
        strcpy(p->name, pet->pet_name);
        ch->pcdata->companion = p;
        if (!checkpoint(ch))
        {
                ch->pcdata->companion = old;
                destroy_record(p);
                return FALSE;
        }
        destroy_record(old);
        act("$N is now your permanent companion.", ch, NULL, pet, TO_CHAR);
        if (ch->level < 2)
                send_to_char("Reach level 2 before quitting to save your companion.\n\r", ch);
        return TRUE;
}

void pet_bought(CHAR_DATA *ch, CHAR_DATA *pet, const char *name)
{
        pet->pet_shop = ch->in_room->vnum;
        pet->pIndexData->purchased_count++;
        char chosen[17];
        snprintf(chosen, sizeof chosen, "%s", name);
        if (*chosen) chosen[0] = UPPER(chosen[0]);
        identify(pet, ch, chosen);
        if (home_shop(pet->pIndexData->vnum) != pet->pet_shop)
                return;
        if (companion(ch))
                send_to_char("Your permanent companion hasn't changed. See HELP PET.\n\r", ch);
        else if (!keep(ch, pet))
                send_to_char("Your pet is still following you. Use PET KEEP to try again.\n\r", ch);
}

/* Keep the original roll, even across a long stay at the stable. */
static int scaled_hit(CHAR_DATA *pet, int hit, int maximum)
{
        int limit = UMAX(1, effective_max_hit(pet));
        if (hit <= 0)
                return hit;
        return (int)URANGE(1, ((int64_t)hit * limit + maximum / 2) / maximum, limit);
}

void pet_advance(CHAR_DATA *ch)
{
        COMPANION *p = companion(ch);
        char buf[MAX_INPUT_LENGTH];
        if (!p || p->level >= LEVEL_HERO)
                return;
        ++p->level;
        if (p->mob)
        {
                CHAR_DATA *pet = p->mob;
                int old = UMAX(1, effective_max_hit(pet));
                mobile_level_stats(pet, pet->pIndexData, p->level);
                pet->hit = scaled_hit(pet, pet->hit, old);
        }
        snprintf(buf, sizeof buf, "%s has reached level %d!\n\r",
                 capitalize_initial(pet_label(p)), p->level);
        send_to_char(buf, ch);
}

/* The length lets us leave the inventory entirely inert during password
 * checks, reconnects and stabling. Reuse the ordinary item reader at login. */
bool pet_snapshot(CHAR_DATA *ch)
{
        COMPANION *p = companion(ch);
        if (!p || !p->mob)
                return TRUE;
        CHAR_DATA *pet = p->mob;
        char *data = NULL;
        size_t length = 0;
        FILE *fp = open_memstream(&data, &length);
        if (!fp)
                return FALSE;
        fprintf(fp, "%d %d %d %d %d %d %d %d\n", pet->hit,
                UMAX(1, effective_max_hit(pet)), pet->mana, pet->move,
                pet->plat, pet->gold, pet->silver, pet->copper);
        for (AFFECT_DATA *af = pet->affected; af; af = af->next)
        {
                /* Worn effects come back with the item. Never save a link
                 * to a rider, another mob or a short-lived combat hold. */
                if (af->deleted || af == pet->body_wrap_affect
                || af->source_type == AFFECT_SOURCE_OBJECT
                || af->source_type == AFFECT_SOURCE_OBJSET
                || af->type == gsn_mount || af->type == gsn_swallow
                || IS_SET(af->bitvector, AFF_CHARM | AFF_SWALLOWED))
                        continue;
                fprintf(fp, "A %d %d %d %d %lu\n", af->type, af->duration,
                        af->modifier, af->location, af->bitvector);
        }
        pet_save_gear(fp, pet);
        bool ok = !ferror(fp);
        if (fclose(fp) || !ok || length > PET_DATA_LIMIT)
        {
                free(data);
                return FALSE;
        }
        free(p->contents);
        p->contents = data;
        p->length = length;
        return TRUE;
}

void pet_write(FILE *fp, CHAR_DATA *ch)
{
        COMPANION *p = companion(ch);
        if (!p) return;
        char state = p->state;
        if (p->mob && (p->mob->in_room != ch->in_room || p->mob->fighting))
                state = 'S';
        fprintf(fp, "#COMPANION 1 %c %d %d %d %d %s %zu\n", state, p->vnum,
                p->level, p->roll, p->span, *p->name ? p->name : "-", p->length);
        if (p->length)
                fwrite(p->contents, 1, p->length, fp);
}

bool pet_read(FILE *fp, CHAR_DATA *ch)
{
        char header[160], extra;
        COMPANION *p;
        if (companion(ch) || !fgets(header, sizeof header, fp))
                return FALSE;
        p = calloc(1, sizeof *p);
        if (!p) return FALSE;
        if (sscanf(header, " 1 %c %8d %4d %8d %8d %16s %10zu %c", &p->state,
                   &p->vnum, &p->level, &p->roll, &p->span, p->name, &p->length, &extra) != 7
        || !strchr("ASD", p->state) || !home_shop(p->vnum)
        || p->level < 1 || p->level > MAX_LEVEL || p->roll < 0
        || p->span <= 0 || p->span > MAX_LEVEL * MAX_LEVEL || p->roll > p->span
        || (strcmp(p->name, "-") && !pet_name_valid(p->name))
        || p->length > PET_DATA_LIMIT || (p->state == 'D') != (p->length == 0))
                goto bad;
        if (!strcmp(p->name, "-")) p->name[0] = '\0';
        if (p->length)
        {
                p->contents = malloc(p->length);
                if (!p->contents || fread(p->contents, 1, p->length, fp) != p->length
                || p->length < 8 || memcmp(p->contents + p->length - 8, "#ENDPET\n", 8))
                        goto bad;
        }
        ch->pcdata->companion = p;
        return TRUE;
bad:
        destroy_record(p);
        return FALSE;
}

static bool unpack(COMPANION *p, CHAR_DATA *pet)
{
        if (!p->length) return TRUE;
        FILE *fp = fmemopen(p->contents, p->length, "r");
        if (!fp) return FALSE;
        int hit, max, mana, move;
        bool ok = FALSE;
        if (fscanf(fp, "%d %d %d %d %d %d %d %d ", &hit, &max, &mana, &move,
                   &pet->plat, &pet->gold, &pet->silver, &pet->copper) != 8
        || max <= 0 || hit <= 0)
                goto done;
        calc_coin_weight(pet);
        int c;
        while ((c = getc(fp)) == 'A')
        {
                AFFECT_DATA af = {0};
                if (fscanf(fp, "%d %d %d %d %lu ", &af.type, &af.duration,
                           &af.modifier, &af.location, &af.bitvector) != 5)
                        goto done;
                affect_to_char(pet, &af);
        }
        if (c != '#') goto done;
        ungetc(c, fp);
        if (!pet_load_gear(fp, pet)) goto done;
        /* Restoring the sleep affect alone does not change the mob's position. */
        if (IS_AFFECTED(pet, AFF_SLEEP))
                pet->position = POS_SLEEPING;
        pet->hit = scaled_hit(pet, hit, max);
        pet->move = UMIN(move, pet->max_move);
        pet->mana = UMIN(mana, effective_max_mana(pet));
        ok = TRUE;
done:
        fclose(fp);
        return ok;
}

/* NO_MOB keeps wanderers out. A companion can still follow its owner
 * to the healer at Midgaard's temple altar. */
/* A swimming spell does not turn a land animal into a fish. The trained
 * sea lion can come ashore. The seahorses and hippocampi need open water. */
static bool marine_stock(int vnum)
{
        return vnum >= 29440 && vnum <= 29444;
}

static bool water_sector(const ROOM_INDEX_DATA *room)
{
        return room->sector_type == SECT_UNDERWATER
            || room->sector_type == SECT_UNDERWATER_GROUND
            || room->sector_type == SECT_WATER_NOSWIM
            || room->sector_type == SECT_WATER_SWIM;
}

bool pet_habitat_allows(const CHAR_DATA *pet, const ROOM_INDEX_DATA *room)
{
        if (!pet || !IS_NPC(pet) || !pet->pIndexData || !room)
                return TRUE;
        int vnum = pet->pIndexData->vnum;
        return !marine_stock(vnum) || vnum == 29444 || water_sector(room);
}

static bool pet_terrain(ROOM_INDEX_DATA *room, unsigned long int affects, int vnum)
{
        if (marine_stock(vnum))
        {
                if (water_sector(room))
                        return TRUE;
                if (vnum != 29444)
                        return FALSE;
        }
        switch (room->sector_type)
        {
        case SECT_UNDERWATER:
        case SECT_UNDERWATER_GROUND:
                return FALSE;
        case SECT_WATER_NOSWIM:
        case SECT_AIR:
                return !!IS_SET(affects, AFF_FLYING);
        case SECT_WATER_SWIM:
                return !!IS_SET(affects, AFF_FLYING | AFF_SWIM);
        default:
                return TRUE;
        }
}

static bool admits(CHAR_DATA *ch, COMPANION *p)
{
        ROOM_INDEX_DATA *room = ch->in_room;
        MOB_INDEX_DATA *index = get_mob_index(p->vnum);
        return room && index && room->vnum != ROOM_VNUM_LIMBO
            && undead_can_spawn_in_room(index, room) && pet_terrain(room, index->affected_by, p->vnum);
}

bool pet_can_travel(CHAR_DATA *pet, ROOM_INDEX_DATA *room)
{
        return pet_owner(pet) && room && room->vnum != ROOM_VNUM_LIMBO
            && undead_can_travel_to_room(pet, room) && pet_terrain(room, pet->affected_by, pet->pIndexData->vnum);
}

static void remove_pet(COMPANION *p)
{
        CHAR_DATA *pet = p->mob;
        p->mob = NULL;
        if (pet) extract_char(pet, TRUE);
}

static bool bring_back(CHAR_DATA *ch, COMPANION *p)
{
        if (p->mob || p->state == 'D' || !admits(ch, p))
                return FALSE;
        CHAR_DATA *pet = restore_pet_mobile(get_mob_index(p->vnum), p->level,
                                            p->roll, p->span);
        if (!pet) return FALSE;
        pet->pet_shop = home_shop(p->vnum);
        pet->pIndexData->purchased_count++;
        SET_BIT(pet->act, ACT_PET);
        SET_BIT(pet->affected_by, AFF_CHARM);
        identify(pet, ch, p->name);
        char_to_room(pet, ch->in_room);
        if (!unpack(p, pet))
        {
                log_stringf("Could not unpack companion %d for %s.", p->vnum, ch->name);
                extract_char(pet, TRUE);
                return FALSE;
        }
        add_follower(pet, ch);
        p->mob = pet;
        p->state = 'A';
        return TRUE;
}

void pet_login(CHAR_DATA *ch)
{
        COMPANION *p = companion(ch);
        if (!p || p->mob) return;
        if (p->state == 'D')
        {
                send_to_char("Your companion has fallen. Ask a healer about HEAL RESURRECT.\n\r", ch);
                return;
        }
        if (p->state == 'S' || !bring_back(ch, p))
        {
                p->state = 'S';
                send_to_char("Your companion is waiting at the stables. See HELP PET.\n\r", ch);
        }
}

bool pet_can_quit(CHAR_DATA *ch)
{
        COMPANION *p = companion(ch);
        if (p && p->mob && (p->mob->fighting || p->mob->inside
        || IS_AFFECTED(p->mob, AFF_SWALLOWED)))
        {
                send_to_char("Your companion is still in danger. You can't quit yet.\n\r", ch);
                return FALSE;
        }
        return TRUE;
}

void pet_depart(CHAR_DATA *ch)
{
        COMPANION *p = companion(ch);
        if (p && p->mob)
        {
                donate_quit_items(p->mob);
                remove_pet(p);
        }
}

/* Called before follower cleanup. Stabling and logout already cleared mob. */
void pet_detach(CHAR_DATA *pet)
{
        if (pet->pet_shop > 0)
                pet->pet_shop = -1; /* Still excluded from the shop census. */
        COMPANION *p = companion(pet->master);
        if (!p || p->mob != pet) return;
        CHAR_DATA *owner = pet->master;
        pet_free(owner->pcdata);
        send_to_char("Your companion no longer follows you.\n\r", owner);
        checkpoint(owner);
}

void pet_died(CHAR_DATA *pet)
{
        COMPANION *p = companion(pet->master);
        if (!p || p->mob != pet) return;
        CHAR_DATA *owner = pet->master;
        p->mob = NULL;
        p->state = 'D';
        free(p->contents);
        p->contents = NULL;
        p->length = 0;
        char buf[MAX_INPUT_LENGTH];
        snprintf(buf, sizeof buf, "%s has fallen. A healer can bring your companion back for %d gold.\n\r",
                 capitalize_initial(pet_label(p)), pet_price(owner));
        send_to_char(buf, owner);
        checkpoint(owner);
}

int pet_price(CHAR_DATA *ch)
{
        COMPANION *p = companion(ch);
        return p && p->state == 'D' ? p->level + p->level * p->level / 20 : 0;
}

void pet_resurrect(CHAR_DATA *ch, CHAR_DATA *healer)
{
        COMPANION *p = companion(ch);
        int price = pet_price(ch);
        if (!price)
        {
                send_to_char("You have no fallen companion.\n\r", ch);
                return;
        }
        if (!admits(ch, p))
        {
                send_to_char("Your companion couldn't return here. Try another healer.\n\r", ch);
                return;
        }
        COIN_DATA before = { .plat = ch->plat, .gold = ch->gold,
                             .silver = ch->silver, .copper = ch->copper };
        if ((int64_t)price * COIN_GOLD > total_coins_char(ch)
        || !coins_from_char((int64_t)price * COIN_GOLD, ch))
        {
                act("$N says 'You do not have enough money for my services.'",
                    ch, NULL, healer, TO_CHAR);
                return;
        }
        p->state = 'A';
        if (!bring_back(ch, p) || !checkpoint(ch))
        {
                remove_pet(p);
                p->state = 'D';
                free(p->contents);
                p->contents = NULL;
                p->length = 0;
                ch->plat = before.plat;
                ch->gold = before.gold;
                ch->silver = before.silver;
                ch->copper = before.copper;
                calc_coin_weight(ch);
                send_to_char("Your companion could not return. You keep your coins.\n\r", ch);
                return;
        }
        WAIT_STATE(ch, PULSE_VIOLENCE);
        char buf[MAX_INPUT_LENGTH];
        snprintf(buf, sizeof buf, "You pay %d gold. $N opens its eyes and nuzzles you.", price);
        act(buf, ch, NULL, p->mob, TO_CHAR);
        act("$N stirs and comes back to life beside $n.", ch, NULL, p->mob, TO_ROOM);
}

static void pet_status(CHAR_DATA *ch, COMPANION *p)
{
        char buf[MAX_INPUT_LENGTH];
        if (!p)
        {
                send_to_char("You have no permanent companion. See HELP PET.\n\r", ch);
                return;
        }
        MOB_INDEX_DATA *index = get_mob_index(p->vnum);
        snprintf(buf, sizeof buf, "Companion: %s  (%s)   Level: %d\n\r",
                 *p->name ? p->name : "Unnamed", index ? index->short_descr : "unknown", p->level);
        send_to_char(buf, ch);
        if (p->mob)
        {
                CHAR_DATA *pet = p->mob;
                snprintf(buf, sizeof buf, "%s   HP: %d/%d   Mana: %d/%d   Moves: %d/%d\n\r",
                         pet->in_room == ch->in_room ? "With you" : "Separated",
                         pet->hit, effective_max_hit(pet), pet->mana, effective_max_mana(pet),
                         pet->move, pet->max_move);
        }
        else if (p->state == 'D')
                snprintf(buf, sizeof buf, "Fallen. HEAL RESURRECT costs %d gold.\n\r", pet_price(ch));
        else
                strcpy(buf, "Stabled. Use PET COLLECT at a participating pet shop.\n\r");
        send_to_char(buf, ch);
}


/* At the shop the owner can take these items back. During a retreat,
 * leave them where the pet was, including anything tucked inside a bag. */
static bool check_stable_items(CHAR_DATA *pet, OBJ_DATA *list, bool retreat)
{
        bool all_allowed = TRUE;
        for (OBJ_DATA *obj = list, *next; obj; obj = next)
        {
                next = obj->next_content;
                if (obj->deleted) continue;
                if (obj->item_type == ITEM_KEY || obj->item_type == ITEM_CLAN_OBJECT
                || obj->level > pet->level)
                {
                        if (!retreat) return FALSE;
                        if (obj->in_obj)
                                obj_from_obj(obj);
                        else
                                obj_from_char(obj);
                        obj_to_room(obj, pet->in_room);
                        all_allowed = FALSE;
                }
                else if (obj->contains && !check_stable_items(pet, obj->contains, retreat))
                        all_allowed = FALSE;
        }
        return all_allowed;
}

void pet_retreat(CHAR_DATA *owner)
{
        COMPANION *p = companion(owner);
        if (!p || !p->mob) return;
        CHAR_DATA *pet = p->mob;

        /* A pet killed in the same fight still needs its own death and corpse. */
        if (pet->deleted || !pet->in_room || pet->position == POS_DEAD || pet->hit <= 0)
                return;

        stop_fighting(pet, TRUE);
        if (!pet_snapshot(owner))
        {
                log_stringf("Could not stable companion %d for %s after death.", p->vnum, owner->name);
                send_to_char("Your companion couldn't reach the stables. Check PET.\n\r", owner);
                return;
        }

        if (!check_stable_items(pet, pet->carrying, TRUE))
                send_to_char("Your companion left some gear behind that the stables can't keep.\n\r", owner);
        act("$n retreats to the stables.", pet, NULL, NULL, TO_ROOM);
        p->state = 'S';
        remove_pet(p);
        send_to_char("Your companion has retreated to the stables. Use PET COLLECT at a pet shop.\n\r", owner);
}

static bool available(CHAR_DATA *ch, CHAR_DATA *pet)
{
        if (ch->fighting || pet->fighting || pet->rider || pet->inside
        || IS_AFFECTED(pet, AFF_SWALLOWED) || ch->in_room != pet->in_room)
        {
                send_to_char("Bring your companion here, safe and unmounted, first.\n\r", ch);
                return FALSE;
        }
        return TRUE;
}

void do_pet(CHAR_DATA *ch, char *argument)
{
        char cmd[MAX_INPUT_LENGTH], arg[MAX_INPUT_LENGTH];
        if (IS_NPC(ch) || !ch->pcdata) return;
        COMPANION *p = companion(ch);
        argument = one_argument(argument, cmd);
        argument = one_argument(argument, arg);
        if (!*cmd || !str_cmp(cmd, "status"))
        {
                pet_status(ch, p);
                return;
        }
        if (!str_cmp(cmd, "keep"))
        {
                CHAR_DATA *pet = *arg ? get_char_room(ch, arg) : NULL;
                if (!pet || !IS_NPC(pet) || pet->master != ch
                || !IS_AFFECTED(pet, AFF_CHARM) || pet->pet_shop <= 0
                || pet->pet_shop != home_shop(pet->pIndexData->vnum))
                {
                        send_to_char("Choose an animal you bought at a participating pet shop.\n\r", ch);
                        return;
                }
                if (p && p->mob == pet)
                {
                        pet_status(ch, p);
                        return;
                }
                if (p && p->state == 'S')
                {
                        send_to_char("Please collect your stabled companion first.\n\r", ch);
                        return;
                }
                if (!available(ch, pet) || (p && p->mob && !available(ch, p->mob)))
                        return;
                if (p && str_cmp(argument, "confirm"))
                {
                        send_to_char(p->mob
                            ? "Your current companion will become a temporary follower.\n\r"
                            : "You'll lose the chance to resurrect your fallen companion.\n\r", ch);
                        send_to_char("Type PET KEEP <animal> CONFIRM to go ahead.\n\r", ch);
                        return;
                }
                keep(ch, pet);
                return;
        }
        if (!p)
        {
                pet_status(ch, p);
                return;
        }
        if (!str_cmp(cmd, "rename"))
        {
                if (!pet_name_valid(arg) || *argument)
                {
                        send_to_char("Choose a name of 1 to 16 letters.\n\r", ch);
                        return;
                }
                char old[sizeof p->name];
                strcpy(old, p->name);
                arg[0] = UPPER(arg[0]);
                strcpy(p->name, arg);
                if (!checkpoint(ch))
                {
                        strcpy(p->name, old);
                        return;
                }
                if (p->mob) identify(p->mob, ch, p->name);
                pet_status(ch, p);
                return;
        }
        if (!str_cmp(cmd, "release"))
        {
                if (p->state == 'S')
                {
                        send_to_char("Please collect your stabled companion first.\n\r", ch);
                        return;
                }
                if (p->mob && !available(ch, p->mob))
                        return;
                if (str_cmp(arg, "confirm"))
                {
                        send_to_char("Type PET RELEASE CONFIRM to part for good. This can't be undone.\n\r", ch);
                        return;
                }
                ch->pcdata->companion = NULL;
                if (!checkpoint(ch))
                {
                        ch->pcdata->companion = p;
                        return;
                }
                if (p->mob) stop_follower(p->mob);
                destroy_record(p);
                send_to_char("You say goodbye to your companion.\n\r", ch);
                return;
        }
        if (str_cmp(cmd, "stable") && str_cmp(cmd, "collect"))
        {
                send_to_char("Try PET, PET KEEP, RENAME, STABLE, COLLECT or RELEASE. See HELP PET.\n\r", ch);
                return;
        }
        if (p->state == 'D')
        {
                pet_status(ch, p);
                return;
        }
        if (!at_shop(ch) || ch->fighting)
        {
                send_to_char("Visit a participating pet shop out of combat first.\n\r", ch);
                return;
        }
        if (!str_cmp(cmd, "stable"))
        {
                if (!p->mob)
                {
                        pet_status(ch, p);
                        return;
                }
                if (!available(ch, p->mob)) return;
                if (!check_stable_items(p->mob, p->mob->carrying, FALSE))
                {
                        send_to_char("Take back any keys, clan items and gear above your pet's level first.\n\r", ch);
                        return;
                }
                p->state = 'S';
                if (!checkpoint(ch))
                {
                        p->state = 'A';
                        return;
                }
                remove_pet(p);
                send_to_char("You leave your companion in the care of the stable.\n\r", ch);
                return;
        }
        if (p->mob)
        {
                pet_status(ch, p);
                return;
        }
        if (!bring_back(ch, p))
        {
                send_to_char("Your companion couldn't be brought out. It remains stabled.\n\r", ch);
                return;
        }
        if (!checkpoint(ch))
        {
                remove_pet(p);
                p->state = 'S';
                return;
        }
        act("$N joins you again.", ch, NULL, p->mob, TO_CHAR);
}
