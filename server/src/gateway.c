/* Player-created travel. Builder portals keep their own destination rules. */
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"
#include "exploration.h"
#include "sound.h"

/* One record owns either a bound object or both ends of a nexus. The
 * enchantment never becomes part of a saved object or a permanent map. */
typedef struct gateway GATEWAY;
struct gateway
{
        GATEWAY *next;
        OBJ_DATA *first, *second;
        ROOM_INDEX_DATA *anchor;
        CHAR_DATA *mage;           /* Only for a nexus. Cleared before recycling. */
        char maker[33];            /* A key can travel without its maker. */
        int ticks, countdown;
};

static GATEWAY *links;

static GATEWAY *link_for(const OBJ_DATA *obj)
{
        if (obj)
                for (GATEWAY *g = links; g; g = g->next)
                        if (g->first == obj || g->second == obj)
                                return g;
        return NULL;
}

bool is_portkey(const OBJ_DATA *obj)
{
        GATEWAY *g = link_for(obj);
        return g && !g->second;
}

static GATEWAY *own_nexus(CHAR_DATA *ch)
{
        for (GATEWAY *g = links; g; g = g->next)
                if (g->mage == ch && g->second)
                        return g;
        return NULL;
}

bool gateway_active(CHAR_DATA *ch)
{
        return own_nexus(ch) != NULL;
}

static bool refuse(CHAR_DATA *ch, const char *why)
{
        send_to_char(why, ch);
        return FALSE;
}

static void announce(ROOM_INDEX_DATA *room, const char *text)
{
        if (room)
                for (CHAR_DATA *p = room->people; p; p = p->next_in_room)
                        if (!p->deleted && p->desc && IS_AWAKE(p))
                                send_to_char(text, p);
}

static bool online(CHAR_DATA *ch)
{
        return ch && !ch->deleted && !IS_NPC(ch) && ch->pcdata && ch->in_room
            && ch->desc && !ch->desc->original && ch->desc->connected == CON_PLAYING;
}

bool gateway_room_allowed(const ROOM_INDEX_DATA *room)
{
        if (!room || !room->area)
                return FALSE;

        AREA_DATA *area = room->area;
        ROOM_INDEX_DATA *arena = get_room_index(ROOM_VNUM_ARENA);
        /* Pet shops keep the stock for sale in the room immediately after
         * the shop. Travellers should never arrive among the stock. */
        ROOM_INDEX_DATA *shop = room->vnum > 1 ? get_room_index(room->vnum - 1) : NULL;
        if (shop && IS_SET(shop->room_flags, ROOM_PET_SHOP))
                return FALSE;
        return !IS_SET(room->room_flags, ROOM_NO_GATEWAY | ROOM_NO_RECALL
                    | ROOM_PRIVATE | ROOM_SOLITARY | ROOM_PLAYER_KILLER | ROOM_CONE_OF_SILENCE)
            && !IS_SET(area->area_flags, AREA_FLAG_NO_TELEPORT | AREA_FLAG_NO_MAGIC)
            && area->low_level != ROOM_LABEL_CLAN
            && area->low_level != ROOM_LABEL_NONE
            && area->low_enforced <= LEVEL_HERO
            && (!arena || area != arena->area)
            && room->vnum != ROOM_VNUM_LIMBO && room->vnum != ROOM_VNUM_SETS_VOID;
}

static bool restrained(CHAR_DATA *ch)
{
        if (ch->fighting || ch->position < POS_STANDING || ch->body_wrap_source
        || is_affected(ch, gsn_mist_walk) || (!IS_NPC(ch) && IS_SET(ch->act, PLR_FREEZE))
        || ch->body_wrap_target || IS_AFFECTED(ch, AFF_CURSE | AFF_NO_RECALL | AFF_HOLD
                                             | AFF_SWALLOWED | AFF_NON_CORPOREAL | AFF_DAZED | AFF_PRONE))
                return TRUE;
        for (OBJ_DATA *o = ch->carrying; o; o = o->next_content)
                if (!o->deleted && obj_contains_cursed_item(o))
                        return TRUE;
        return FALSE;
}

static bool ready(CHAR_DATA *ch, ROOM_INDEX_DATA *to)
{
        if (!online(ch) || ch->hit <= 0)
                return FALSE;
        if (!gateway_room_allowed(ch->in_room) || !gateway_room_allowed(to))
                return refuse(ch, "A ward prevents a gateway between those places.\n\r");
        if (ch->fighting || ch->position == POS_FIGHTING)
                return refuse(ch, "You cannot use a gateway while fighting.\n\r");
        if (restrained(ch) || IS_AFFECTED(ch, AFF_CHARM) || is_entered_in_tournament(ch))
                return refuse(ch, "You cannot travel by magic just now.\n\r");
        if (ch->level <= LEVEL_HERO
        && (ch->level < to->area->low_enforced || ch->level > to->area->high_enforced))
                return refuse(ch, "The Gods prevent you from travelling there.\n\r");
        if (!mounted_travel_ready(ch))
                return FALSE;
        if (ch->mount && (IS_SET(to->room_flags, ROOM_NO_MOUNT) || restrained(ch->mount)))
                return refuse(ch, "Your mount cannot make that journey.\n\r");
        if (!undead_can_travel_to_room(ch, to))
                return refuse(ch, "That room will not let you through.\n\r");
        return TRUE;
}

static void cross(CHAR_DATA *ch, ROOM_INDEX_DATA *to, bool key)
{
        ROOM_INDEX_DATA *from = ch->in_room;
        CHAR_DATA *mount = ch->mount;
        CHAR_DATA *pet = NULL;
        for (CHAR_DATA *p = from->people; p; p = p->next_in_room)
                if (p != mount && pet_owner(p) == ch)
                {
                        if (!restrained(p) && !p->rider && !p->mount
                        && pet_can_travel(p, to))
                                pet = p;
                        else
                                send_to_char("Your companion has to stay behind.\n\r", ch);
                        break;
                }
        send_to_char(key ? "{MA sharp tug behind your navel whisks you away!{x\n\r"
                         : "{CYou step into the swirling vortex. For a moment you are everywhere at once.{x\n\r", ch);
        act("$n vanishes in a flash of light.", ch, NULL, NULL, TO_ROOM);
        sound_portal_enter_sfx(ch);
        GMCPSetArrival(ch->desc, from->vnum, to->vnum, -1, "portal");
        exploration_move(ch, to, TRIP_PORTAL, -1);
        if (ch->deleted || ch->in_room != to)
                return;
        if (mount && !mount->deleted && mount->in_room == from && mount->rider == ch)
                exploration_move(mount, to, TRIP_PORTAL, -1);
        if (pet && !pet->deleted && pet->in_room == from && pet_owner(pet) == ch)
                exploration_move(pet, to, TRIP_PORTAL, -1);
        sound_portal_exit_sfx(ch);
        act("$n takes shape in a swirl of light.", ch, NULL, NULL, TO_ROOM);
        do_look(ch, "auto");
}

static OBJ_DATA *new_object(int vnum)
{
        OBJ_INDEX_DATA *index = get_obj_index(vnum);
        return index ? create_object(index, 1, "common", CREATED_NO_RANDOMISER) : NULL;
}

void buy_warp_stone(CHAR_DATA *ch)
{
        if (ch->pcdata->questpoints < WARP_STONE_QP)
        {
                send_to_char("You don't have enough quest points for a warp stone.\n\r", ch);
                return;
        }
        OBJ_DATA *stone = new_object(OBJ_VNUM_WARP_STONE);
        if (!stone)
                return;
        if (ch->carry_number + get_obj_number(stone) > can_carry_n(ch)
        || ch->carry_weight + ch->coin_weight + get_obj_weight(stone) > can_carry_w(ch))
        {
                send_to_char("You cannot carry a warp stone.\n\r", ch);
                extract_obj(stone);
                return;
        }
        ch->pcdata->questpoints -= WARP_STONE_QP;
        obj_to_char(stone, ch);
        char buf[128];
        snprintf(buf, sizeof buf, "You exchange %d quest points for a warp stone.\n\r", WARP_STONE_QP);
        send_to_char(buf, ch);
        save_char_obj(ch);
}

void warp_stone_loot(CHAR_DATA *victim)
{
        if (!IS_NPC(victim) || !victim->pIndexData || victim->master
        || IS_AFFECTED(victim, AFF_CHARM))
                return;
        /* The Astral Guardian, the Gith warlock and the lich queen. */
        int vnum = victim->pIndexData->vnum;
        if ((vnum == 1900 || vnum == 1912 || vnum == 1913) && number_percent() <= 5)
        {
                OBJ_DATA *stone = new_object(OBJ_VNUM_WARP_STONE);
                if (stone)
                        obj_to_char(stone, victim);
        }
}

static void clear_consent(PC_DATA *pc)
{
        pc->nexus_consent = 0;
        pc->nexus_mage[0] = '\0';
}

static void let_go(PC_DATA *pc)
{
        pc->touching_key = 0;
        pc->touch_ticks = 0;
}

static bool touching_portkey(const CHAR_DATA *ch, const OBJ_DATA *key)
{
        return key->target_id != 0 && !ch->deleted && !IS_NPC(ch)
            && ch->pcdata && ch->pcdata->touch_ticks > 0
            && ch->pcdata->touching_key == key->target_id;
}

static void release_hands(GATEWAY *g)
{
        g->countdown = 0;
        if (!g->first->target_id)
                return;
        for (CHAR_DATA *p = char_list; p; p = p->next)
                if (!p->deleted && !IS_NPC(p) && p->pcdata
                && p->pcdata->touching_key == g->first->target_id)
                        let_go(p->pcdata);
}

void gateway_released(OBJ_DATA *obj)
{
        GATEWAY *g = link_for(obj);
        if (g && !g->second)
                release_hands(g);
}

void gateway_leave(CHAR_DATA *ch)
{
        if (!ch || IS_NPC(ch) || !ch->pcdata)
                return;
        clear_consent(ch->pcdata);
        let_go(ch->pcdata);
        for (GATEWAY *g = links; g; g = g->next)
                if (!g->second && g->first->carried_by == ch)
                        release_hands(g);
}

/* Unlink before extracting either end. Extraction calls back here. */
static void close_link(GATEWAY *g, OBJ_DATA *removing)
{
        GATEWAY **slot = &links;
        while (*slot != g)
                slot = &(*slot)->next;
        *slot = g->next;
        if (g->second)
        {
                const char *msg = "{CThe nexus folds inwards and disappears with a deafening crack!{x\n\r";
                g->mage->pcdata->nexus_rest = 5;
                announce(g->first->in_room, msg);
                announce(g->second->in_room, msg);
                if (g->first != removing)
                        extract_obj(g->first);
                if (g->second != removing)
                        extract_obj(g->second);
        }
        else
                release_hands(g);
        free(g);
}

void gateway_removed(OBJ_DATA *obj)
{
        GATEWAY *g = link_for(obj);
        if (g)
                close_link(g, obj);
}

void gateway_free(CHAR_DATA *ch)
{
        GATEWAY *g = own_nexus(ch);
        if (g)
                close_link(g, NULL);
}

void gateway_inspect(CHAR_DATA *ch, OBJ_DATA *obj)
{
        GATEWAY *g = link_for(obj);
        if (!g)
                return;
        ROOM_INDEX_DATA *to = g->second
            ? (obj == g->first ? g->second : g->first)->in_room : g->anchor;
        char buf[MAX_STRING_LENGTH];
        snprintf(buf, sizeof(buf), "%s%s in %s.{x\n\r%d tick%s remaining.\n\r",
                 g->second ? "{CThe nexus leads to " : "{MViolet runes bind this portkey to ",
                 to->name, to->area->name, g->ticks, g->ticks == 1 ? "" : "s");
        send_to_char(buf, ch);
        if (g->second)
                act("Created by $N.", ch, NULL, g->mage, TO_CHAR);
}

static bool occupied(ROOM_INDEX_DATA *room)
{
        for (GATEWAY *g = links; g; g = g->next)
                if (g->second && (g->first->in_room == room || g->second->in_room == room))
                        return TRUE;
        return FALSE;
}

void enter_nexus(CHAR_DATA *ch, OBJ_DATA *obj)
{
        GATEWAY *g = link_for(obj);
        if (!g || !g->second || obj->in_room != ch->in_room)
        {
                send_to_char("That nexus has collapsed.\n\r", ch);
                return;
        }
        ROOM_INDEX_DATA *to = (obj == g->first ? g->second : g->first)->in_room;
        if (ready(ch, to))
                cross(ch, to, FALSE);
}

static bool identified(CHAR_DATA *ch)
{
        exploration_prepare_id(ch->pcdata);
        return strlen(ch->pcdata->char_id) == 32;
}

static CHAR_DATA *named_player(CHAR_DATA *ch, char *name)
{
        if (*name)
                for (CHAR_DATA *p = char_list; p; p = p->next)
                        if (p != ch && online(p) && !str_cmp(name, p->name)
                        && !IS_SET(p->act, PLR_AFK) && can_see(ch, p))
                                return p;
        return NULL;
}

static bool true_mage(CHAR_DATA *ch)
{
        return CAN_DO(ch, gsn_nexus) && has_pre_req(ch, gsn_nexus);
}

void do_nexus(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH], name[MAX_INPUT_LENGTH];
        if (!online(ch))
                return;
        argument = one_argument(argument, arg);
        argument = one_argument(argument, name);
        PC_DATA *pc = ch->pcdata;
        if (!str_cmp(arg, "allow") && *name && !*argument)
        {
                CHAR_DATA *mage = named_player(ch, name);
                if (!mage || !true_mage(mage) || !identified(mage))
                {
                        send_to_char("You cannot find that nexus mage.\n\r", ch);
                        return;
                }
                if (!ready(ch, ch->in_room))
                        return;
                strcpy(pc->nexus_mage, mage->pcdata->char_id);
                pc->nexus_consent = 2;
                send_to_char("You give that mage two ticks to open a public nexus here.\n\r", ch);
                return;
        }
        if (!str_cmp(arg, "revoke"))
        {
                clear_consent(pc);
                send_to_char("You withdraw permission to open a nexus here.\n\r", ch);
                return;
        }
        GATEWAY *g = own_nexus(ch);
        if (!str_cmp(arg, "close"))
        {
                if (g)
                        close_link(g, NULL);
                else
                        send_to_char("You have no nexus to close.\n\r", ch);
                return;
        }
        char buf[128];
        snprintf(buf, sizeof buf, "Nexus ticks remaining: %d. Recovery: %d. Permission: %d.\n\r",
                 g ? g->ticks : 0, pc->nexus_rest, pc->nexus_consent);
        send_to_char(buf, ch);
        send_to_char("Use NEXUS ALLOW <mage>, NEXUS REVOKE or NEXUS CLOSE.\n\r", ch);
}

static bool ordinary(OBJ_DATA *obj)
{
        if (!obj || obj->deleted || obj->wear_loc != WEAR_NONE || obj->contains
        || quest_token_vnum(obj->pIndexData->vnum) || obj->pIndexData->vnum == OBJ_VNUM_WARP_STONE
        || obj->timer > 0 || obj->max_instances > 0 || *obj->owner
        || !IS_SET(obj->wear_flags, ITEM_TAKE) || object_is_magical(obj)
        || IS_OBJ_STAT(obj, ITEM_BLESS | ITEM_EGO | ITEM_CURSED | ITEM_TRAP
                     | ITEM_NODROP | ITEM_NOREMOVE | ITEM_BODY_PART | ITEM_RUNE
                     | ITEM_HOLY_FOCUS | ITEM_INVENTORY | ITEM_DONATED))
                return FALSE;
        switch (obj->item_type)
        {
        case ITEM_ARMOR: case ITEM_WEAPON: case ITEM_CONTAINER:
        case ITEM_TRASH: case ITEM_TREASURE: case ITEM_DIGGER:
        case ITEM_INSTRUMENT: case ITEM_PIPE: case ITEM_CLIMBING_EQ:
        case ITEM_ARMOURERS_HAMMER: case ITEM_LOCK_PICK:
                return TRUE;
        default:
                return FALSE;
        }
}

static OBJ_DATA *warp_stone(CHAR_DATA *ch)
{
        for (OBJ_DATA *o = ch->carrying; o; o = o->next_content)
                if (!o->deleted && o->pIndexData->vnum == OBJ_VNUM_WARP_STONE
                && o->wear_loc == WEAR_NONE && !o->contains && !*o->owner && can_drop_obj(ch, o))
                        return o;
        return NULL;
}

bool gateway_spell(int sn)
{
        return sn > 0 && (sn == gsn_create_portkey || sn == gsn_nexus);
}

/* Only do_cast supplies a checked argument and pays for a gateway. */
void spell_gateway(int sn, int level, CHAR_DATA *ch, void *vo)
{
        send_to_char("You must cast that spell yourself with a warp stone.\n\r", ch);
}

bool gateway_cast(CHAR_DATA *ch, int sn, char *argument, bool commit)
{
        char arg[MAX_INPUT_LENGTH];
        if (!online(ch) || !gateway_spell(sn))
                return FALSE;
        char *extra = one_argument(argument, arg);
        bool key = sn == gsn_create_portkey;
        bool pattern = !key && !str_cmp(arg, "pattern");
        PC_DATA *pc = ch->pcdata;
        CHAR_DATA *target = NULL;
        ROOM_INDEX_DATA *from = ch->in_room, *to = NULL;
        OBJ_DATA *item = NULL;

        /* has_pre_req also enforces the class, subclass and minimum level. */
        if (!CAN_DO(ch, sn) || !has_pre_req(ch, sn))
                return refuse(ch, "You lack the training for that spell.\n\r");
        if (!*arg || *extra)
                return refuse(ch, key ? "Which item in your inventory do you want to bind?\n\r"
                                      : "Use CAST NEXUS <player> or CAST NEXUS PATTERN.\n\r");
        if (!identified(ch))
                return refuse(ch, "You cannot bind a gateway just now.\n\r");
        if (!ready(ch, from))
                return FALSE;
        if (key)
        {
                for (GATEWAY *p = links; p; p = p->next)
                        if (!p->second && !strcmp(p->maker, pc->char_id))
                                return refuse(ch, "Your last portkey is still bound.\n\r");
                item = get_obj_carry(ch, arg);
                if (!ordinary(item) || is_portkey(item))
                        return refuse(ch, "Choose an ordinary, empty, non-magical item in your inventory.\n\r");
        }
        else
        {
                if (pc->nexus_rest > 0 || own_nexus(ch))
                        return refuse(ch, "You need more time before you can open another nexus.\n\r");
                if (pattern)
                {
                        if (ch->level < 95 || pc->learned[sn] < 100)
                                return refuse(ch, "You need level 95 and mastery of Nexus to use a Pattern.\n\r");
                        if (!pc->pattern || !(to = get_room_index(pc->pattern)))
                                return refuse(ch, "Set a Pattern first.\n\r");
                }
                else
                {
                        target = named_player(ch, arg);
                        if (!target || target->pcdata->nexus_consent <= 0
                        || strcmp(target->pcdata->nexus_mage, pc->char_id))
                                return refuse(ch, "You need that player's permission. Ask them to use NEXUS ALLOW.\n\r");
                        to = target->in_room;
                        if (!ready(target, from))
                                return refuse(ch, "That player cannot anchor a nexus right now.\n\r");
                }
                if (from == to || occupied(from) || occupied(to))
                        return refuse(ch, "You need two different rooms, each free of a nexus.\n\r");
                if (!ready(ch, to))
                        return FALSE;
        }

        OBJ_DATA *stone = warp_stone(ch);
        if (!stone)
                return refuse(ch, "You need a warp stone in your inventory.\n\r");
        if (!commit)
                return TRUE;

        GATEWAY *g = calloc(1, sizeof *g);
        if (!g)
                return FALSE;
        strcpy(g->maker, pc->char_id);
        if (key)
        {
                g->first = item;
                g->anchor = from;
                g->ticks = 10 + UMIN(100, ch->level) / 5;
        }
        else
        {
                g->first = new_object(OBJ_VNUM_NEXUS);
                g->second = new_object(OBJ_VNUM_NEXUS);
                if (!g->first || !g->second)
                {
                        if (g->first)
                                extract_obj(g->first);
                        if (g->second)
                                extract_obj(g->second);
                        free(g);
                        return refuse(ch, "The nexus fails to take shape.\n\r");
                }
                g->mage = ch;
                g->ticks = URANGE(2, 2 + (ch->level - 75) / 10, 4);
                obj_to_room(g->first, from);
                obj_to_room(g->second, to);
                if (pattern)
                        pc->pattern = 0;
                else
                        clear_consent(target->pcdata);
        }
        g->next = links;
        links = g;
        extract_obj(stone);
        if (key)
        {
                act("{MViolet runes shimmer across $p, binding it to this place.{x", ch, item, NULL, TO_CHAR);
                act("{MViolet runes shimmer across $n's hands.{x", ch, NULL, NULL, TO_ROOM);
        }
        else
        {
                const char *msg = "{CA point of blue light tears open into a swirling nexus!{x\n\r";
                announce(from, msg);
                announce(to, msg);
        }
        save_char_obj(ch);
        return TRUE;
}

static bool usable_key(CHAR_DATA *ch, GATEWAY *g)
{
        if (!g->first->target_id || !ordinary(g->first))
                return refuse(ch, "The portkey must be unworn, ordinary and empty.\n\r");
        if (ch->in_room == g->anchor)
                return refuse(ch, "The portkey already leads here.\n\r");
        return ready(ch, g->anchor);
}

void do_touch(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        if (!online(ch))
                return;
        one_argument(argument, arg);
        if (!str_cmp(arg, "release"))
        {
                let_go(ch->pcdata);
                send_to_char("You let go.\n\r", ch);
                return;
        }

        GATEWAY *match = NULL;
        for (GATEWAY *g = links; g; g = g->next)
        {
                CHAR_DATA *holder = g->first->carried_by;
                if (g->second || holder == ch || !online(holder)
                || holder->in_room != ch->in_room || !can_see(ch, holder)
                || !can_see_obj(ch, g->first) || !*arg || !is_name(arg, g->first->name))
                        continue;
                if (match)
                {
                        send_to_char("More than one portkey answers to that name.\n\r", ch);
                        return;
                }
                match = g;
        }
        if (!match)
        {
                send_to_char("There is no visible portkey by that name to touch here.\n\r", ch);
                return;
        }
        if (!usable_key(ch, match))
                return;
        gateway_inspect(ch, match->first);
        ch->pcdata->touching_key = match->first->target_id;
        ch->pcdata->touch_ticks = 2;
        act("$n takes hold of $p.", ch, match->first, match->first->carried_by, TO_VICT);
        send_to_char("You take hold. Use TOUCH RELEASE to let go.\n\r", ch);
}

void do_portkey(CHAR_DATA *ch, char *argument)
{
        char arg[MAX_INPUT_LENGTH];
        if (!online(ch))
                return;
        one_argument(argument, arg);
        if (!str_cmp(arg, "cancel"))
        {
                for (GATEWAY *g = links; g; g = g->next)
                        if (!g->second && g->first->carried_by == ch)
                                release_hands(g);
                send_to_char("You stop the countdown.\n\r", ch);
                return;
        }
        GATEWAY *g = *arg ? link_for(get_obj_carry(ch, arg)) : NULL;
        if (!g || g->second)
        {
                send_to_char("Use PORTKEY <item> with a bound item in your inventory.\n\r", ch);
                return;
        }
        if (!usable_key(ch, g))
                return;
        for (GATEWAY *p = links; p; p = p->next)
                if (!p->second && p->countdown && p->first->carried_by == ch)
                {
                        send_to_char("You already have a portkey counting down.\n\r", ch);
                        return;
                }
        let_go(ch->pcdata);
        g->countdown = 3 * PULSE_PER_SECOND;
        /* A world tick can fall in the middle of the countdown. */
        for (CHAR_DATA *p = ch->in_room->people; p; p = p->next_in_room)
                if (online(p) && touching_portkey(p, g->first))
                        p->pcdata->touch_ticks = 2;
        send_to_char("Your portkey leaves in three seconds. Use PORTKEY CANCEL to stop it.\n\r", ch);
        act("{M$n holds up $p. Violet runes flare into life!{x", ch, g->first, NULL, TO_ROOM);
        for (CHAR_DATA *p = ch->in_room->people; p; p = p->next_in_room)
                if (p != ch && online(p) && IS_AWAKE(p) && can_see(p, ch) && can_see_obj(p, g->first))
                {
                        gateway_inspect(p, g->first);
                        send_to_char("TOUCH the item within three seconds to go along.\n\r", p);
                }
}

static void depart(GATEWAY *g)
{
        OBJ_DATA *item = g->first;
        CHAR_DATA *holder = item->carried_by;
        ROOM_INDEX_DATA *to = g->anchor;
        if (!online(holder) || !usable_key(holder, g))
        {
                release_hands(g);
                return;
        }

        /* Check everyone before moving anyone. Movement clears touches, so
         * take a snapshot before consuming the item and moving the bearer. */
        ROOM_INDEX_DATA *from = holder->in_room;
        size_t count = 1;
        for (CHAR_DATA *p = from->people; p; p = p->next_in_room)
        {
                if (p == holder || !touching_portkey(p, item))
                        continue;
                if (!ready(p, to))
                {
                        announce(from, "The portkey sputters. Someone cannot make the journey.\n\r");
                        release_hands(g);
                        return;
                }
                count++;
        }
        CHAR_DATA **party = calloc(count, sizeof *party);
        if (!party)
        {
                release_hands(g);
                return;
        }
        count = 0;
        party[count++] = holder;
        for (CHAR_DATA *p = from->people; p; p = p->next_in_room)
                if (p != holder && touching_portkey(p, item))
                        party[count++] = p;

        extract_obj(item);
        if (!item->deleted)
        {
                release_hands(g);
                free(party);
                return;
        }
        for (size_t i = 0; i < count; i++)
                if (online(party[i]) && party[i]->in_room == from)
                        cross(party[i], to, TRUE);
        free(party);
        if (online(holder))
                save_char_obj(holder);
}

void gateway_pulse(void)
{
        /* A departure can remove the key and trigger other object changes. */
        for (GATEWAY *g = links; g; g = g->next)
                if (g->countdown > 0 && --g->countdown == 0)
                        g->countdown = -1;
        for (GATEWAY *g = links; g; )
        {
                if (g->countdown == -1)
                {
                        depart(g);
                        g = links;
                }
                else
                        g = g->next;
        }
}

void gateway_tick(void)
{
        for (CHAR_DATA *p = char_list; p; p = p->next)
        {
                if (p->deleted || IS_NPC(p) || !p->pcdata)
                        continue;
                PC_DATA *pc = p->pcdata;
                if (pc->nexus_rest > 0)
                        pc->nexus_rest--;
                if (pc->touch_ticks > 0 && --pc->touch_ticks == 0)
                {
                        let_go(pc);
                        send_to_char("You let go of the portkey.\n\r", p);
                }
                if (pc->nexus_consent > 0 && --pc->nexus_consent == 0)
                        clear_consent(pc);
        }

        for (GATEWAY *g = links, *next; g; g = next)
        {
                next = g->next;
                if (--g->ticks == 0)
                {
                        if (!g->second && g->first->carried_by)
                                act("The runes fade from $p.", g->first->carried_by, g->first, NULL, TO_CHAR);
                        close_link(g, NULL);
                }
                else if (g->second && g->ticks == 1)
                {
                        const char *msg = "{CThe edges of the nexus begin to fray. One tick remains.{x\n\r";
                        announce(g->first->in_room, msg);
                        announce(g->second->in_room, msg);
                }
        }
}
