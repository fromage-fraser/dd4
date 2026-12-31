#if defined( macintosh )
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include "merc.h"
#include "sound.h"
#include "protocol.h"

/* from sound_const.c */
typedef struct combat_hit_tier_map
{
        int         max_damage;
        const char *key_organic;
        const char *key_inorganic;
} COMBAT_HIT_TIER_MAP;

extern const COMBAT_HIT_TIER_MAP combat_hit_tiers[];
bool process_output args( ( DESCRIPTOR_DATA *d, bool fPrompt ) );
bool write_to_descriptor args((int desc, char *txt, int length));

/* existing from your sound system */
extern const sound_event_def *sound_event_lookup( const char *key );
extern int media_apply_volume( int base, CHAR_DATA *ch, const char *cat, const char *slider );

/*
 * Temporary server-side workaround for clients that fail to honour an
 * indefinite Client.Media loop after the first play.
 *
 * A normal track change gets a grace period so the heartbeat cannot
 * interrupt its fade-in or initial download. Once the grace period has
 * elapsed, the server reasserts persistent media at the configured interval.
 */
#define MEDIA_HEARTBEAT_INTERVAL_SECONDS 2
#define MEDIA_HEARTBEAT_GRACE_SECONDS    30

/* Mix at playback time so queued hits follow the listener's hearing too.
 * Keep the saved sliders and cached track levels at their original values. */
int media_hearing_volume(const CHAR_DATA *ch, int volume)
{
        if (!ch || can_hear(ch) || volume <= 0)
                return volume;

        return UMAX(1, (volume * 8 + 50) / 100);
}

/* Give new tracks time to download and fade in. */
static void media_heartbeat_arm(protocol_t *proto)
{
        if (!proto)
                return;

        proto->MediaHeartbeatAfter =
                (long)current_time + MEDIA_HEARTBEAT_GRACE_SECONDS;
}

/* Your queue function signature (per your latest version) */
static void sfx_enqueue_mixed(DESCRIPTOR_DATA *d, const char *file, int vol,
                              const char *tag, int delay_ticks, bool foley);

static bool receives_channel_info( CHAR_DATA *to )
{
    if (!to || IS_NPC(to)) return FALSE;
    if (to->silent_mode)   return FALSE;
    if (IS_SET(to->deaf, CHANNEL_INFO)) return FALSE;
    return TRUE;
}

/* Queue a keyed mob death cry sound to everyone in a room. */
void sound_mobdeath_room_key( ROOM_INDEX_DATA *room, const char *key, int base_vol )
{
        const sound_event_def *ev;
        const char            *file;
        CHAR_DATA             *vch;

        if ( !room )
                return;

        if ( !key || !*key )
                key = "sfx.combat.mobdeath.1";

        ev = sound_event_lookup( key );
        if ( !ev )
                return;

        file = ( ev->files[0] && *ev->files[0] ) ? ev->files[0] : NULL;
        if ( !file )
                return;

        for ( vch = room->people; vch; vch = vch->next_in_room )
        {
                protocol_t *p;
                int         vol_use;
                int         vol_adj;

                if ( !vch->desc || !vch->desc->pProtocol )
                        continue;

                if ( IS_NPC( vch ) )
                        continue;

                if ( !vch->pcdata || !vch->pcdata->snd_enabled )
                        continue;

                p = vch->desc->pProtocol;

                if ( !p->bGMCP || !p->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] )
                        continue;

                /* Use event default volume if present, else caller's base_vol. */
                vol_use = ( ev->default_volume > 0 ) ? ev->default_volume : base_vol;
                vol_adj = media_apply_volume( vol_use, vch, "sfx", "sfx" );
                if ( vol_adj <= 0 )
                        continue;

                /* Hard priority: flush anything already queued for this client. */
                /* sfx_queue_clear( vch->desc ); */

                /* Combat: no extra delay. */
                sfx_enqueue( vch->desc,
                             file,
                             vol_adj,
                             ( ev->tag && *ev->tag ) ? ev->tag : "sfx",
                             1 );
        }
}

/* Queue a generic mob death cry sound to everyone in a room. */
void sound_mobdeath_room( ROOM_INDEX_DATA *room, int base_vol )
{
        sound_mobdeath_room_key( room, "sfx.combat.mobdeath.1", base_vol );
}

void sfx_queue_clear( DESCRIPTOR_DATA *d )
{
        if ( !d )
                return;

        d->sfx_head     = 0;
        d->sfx_tail     = 0;
        d->sfx_cooldown = 0;

        /* Optional, but keeps logs/debugging clean. */
        memset( d->sfx_q, 0, sizeof( d->sfx_q ) );

        if (SND_LOG_ENABLED ) { log_stringf( "SFXQ: CLEAR d=%p", d ); }
}

/* Discard just the muted mixer bucket, preserving order in the ring. */
static void sfx_queue_mute(DESCRIPTOR_DATA *d, bool foley)
{
        int read, write;

        if (!d)
                return;

        write = d->sfx_head;
        for (read = d->sfx_head; read != d->sfx_tail;
             read = (read + 1) % MAX_SFX_QUEUE)
        {
                if (d->sfx_q[read].foley == foley)
                        continue;
                if (write != read)
                        d->sfx_q[write] = d->sfx_q[read];
                write = (write + 1) % MAX_SFX_QUEUE;
        }
        d->sfx_tail = write;
}

static const char *sound_event_pick_file( const sound_event_def *ev )
{
        int i, n = 0, total = 0, roll;

        if ( !ev )
                return NULL;

        for ( i = 0; i < 32; i++ )
        {
                if ( ev->files[i] && *ev->files[i] )
                        n++;
        }

        if ( n == 0 )
                return NULL;

        /* If all weights are 0, choose uniformly. */
        for ( i = 0; i < 32; i++ )
        {
                if ( ev->files[i] && *ev->files[i] )
                        total += ( ev->weights[i] > 0 ) ? ev->weights[i] : 0;
        }

        if ( total <= 0 )
        {
                int pick = number_range( 0, n - 1 );
                for ( i = 0; i < 32; i++ )
                {
                        if ( ev->files[i] && *ev->files[i] )
                        {
                                if ( pick-- == 0 )
                                        return ev->files[i];
                        }
                }
                return ev->files[0];
        }

        roll = number_range( 1, total );
        for ( i = 0; i < 32; i++ )
        {
                if ( ev->files[i] && *ev->files[i] )
                {
                        int w = ( ev->weights[i] > 0 ) ? ev->weights[i] : 0;
                        if ( w > 0 )
                        {
                                roll -= w;
                                if ( roll <= 0 )
                                        return ev->files[i];
                        }
                }
        }

        return ev->files[0];
}

static bool is_target_inorganic( CHAR_DATA *victim )
{
        if ( !victim )
                return FALSE;

        if ( !IS_NPC(victim) )
                return FALSE; /* players organic */

        if ( IS_SET(victim->act, ACT_OBJECT) )
                return TRUE;

        if ( IS_INORGANIC(victim) )
                return TRUE;

        return FALSE;
}

void sound_combat_hit_sfx( CHAR_DATA *ch, CHAR_DATA *victim, int dam, int dt )
{
        const sound_event_def *ev;
        const char *key;
        const char *file;
        int vol;
        CHAR_DATA *vch;

        if ( !ch || !victim )
                return;

        if ( dam <= 0 )
                return;

        if ( dt == TYPE_UNDEFINED )
                return;

        if ( dt == TYPE_BOW_HIT )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.bow.inorganic"
                    : "sfx.combat.bow.organic";
        }
        else if ( dt == TYPE_HIT + 1 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.slice.inorganic"
                    : "sfx.combat.slice.organic";
        }
        else if ( dt == TYPE_HIT + 2 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.stab.inorganic"
                    : "sfx.combat.stab.organic";
        }
        else if ( dt == TYPE_HIT + 3 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.slash.inorganic"
                    : "sfx.combat.slash.organic";
        }
        else if ( dt == TYPE_HIT + 4 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.whip.inorganic"
                    : "sfx.combat.whip.organic";
        }
        else if ( dt == TYPE_HIT + 5 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.claw.inorganic"
                    : "sfx.combat.claw.organic";
        }
        else if ( dt == TYPE_HIT + 6 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.blast.inorganic"
                    : "sfx.combat.blast.organic";
        }
        else if ( dt == TYPE_HIT + 7 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.pound.inorganic"
                    : "sfx.combat.pound.organic";
        }
        else if ( dt == TYPE_HIT + 8 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.crush.inorganic"
                    : "sfx.combat.crush.organic";
        }
        else if ( dt == TYPE_HIT + 9 )
        {
                key = "sfx.combat.grep";
        }
        else if ( dt == TYPE_HIT + 10 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.bite.inorganic"
                    : "sfx.combat.bite.organic";
        }
        else if ( dt == TYPE_HIT + 11 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.pierce.inorganic"
                    : "sfx.combat.pierce.organic";
        }
        else if ( dt == TYPE_HIT + 12 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.suction.inorganic"
                    : "sfx.combat.suction.organic";
        }
        else if ( dt == TYPE_HIT + 13 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.chop.inorganic"
                    : "sfx.combat.chop.organic";
        }
        else if ( dt == TYPE_HIT + 14 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.rake.inorganic"
                    : "sfx.combat.rake.organic";
        }
        else if ( dt == TYPE_HIT + 15 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.swipe.inorganic"
                    : "sfx.combat.swipe.organic";
        }
        else if ( dt == TYPE_HIT + 16 )
        {
                key = "sfx.combat.sting";
        }
        else if ( dt == TYPE_HIT + 17 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.scoop.inorganic"
                    : "sfx.combat.scoop.organic";
        }
        else if ( dt == TYPE_HIT + 18 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.mash.inorganic"
                    : "sfx.combat.mash.organic";
        }
        else if ( dt == TYPE_HIT + 19 )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.hack.inorganic"
                    : "sfx.combat.hack.organic";
        }
        else if ( dt == TYPE_HIT )
        {
                key = is_target_inorganic(victim)
                    ? "sfx.combat.hit.inorganic"
                    : "sfx.combat.hit.organic";
        }
        else
        {
                return;
        }

        ev = sound_event_lookup( key );
        if ( !ev )
                return;

        file = sound_event_pick_file( ev );

        if ( !file )
                return;

        vol = ev->default_volume;

        for ( vch = ch->in_room ? ch->in_room->people : NULL; vch; vch = vch->next_in_room )
        {
                int vol_adj;

                if ( !vch->desc || !vch->desc->pProtocol )
                        continue;
                if ( IS_NPC(vch) )
                        continue;
                if ( !vch->pcdata || !vch->pcdata->snd_enabled )
                        continue;

                vol_adj = media_apply_volume( vol, vch, "sfx", "sfx" );
                if ( vol_adj <= 0 )
                        continue;

                /* Your new preference: non-door sounds delay 1.
                sfx_enqueue( vch->desc,
                             file,
                             number_fuzzy(vol_adj),
                             ( ev->tag && *ev->tag ) ? ev->tag : "sfx",
                             1 ); */

                sfx_enqueue( vch->desc,
                             file,
                             number_fuzzy(vol_adj),
                             "combat",
                             3 );
        }
}

static const char *sound_terrain_key( int sector )
{
        switch ( sector )
        {
                case SECT_INSIDE: return "inside";
                case SECT_CITY: return "city";
                case SECT_FIELD: return "field";
                case SECT_FOREST: return "forest";
                case SECT_HILLS: return "hills";
                case SECT_MOUNTAIN: return "mountain";
                case SECT_DESERT: return "desert";
                case SECT_SWAMP: return "swamp";
                case SECT_WATER_SWIM: return "water";
                case SECT_WATER_NOSWIM: return "water";
                case SECT_UNDERWATER: return "underwater";
                case SECT_UNDERWATER_GROUND: return "underwater_ground";
                case SECT_AIR: return "air";
        }
        return "generic";
}

/* The same recordings serve a changed player and a creature born that way.
 * A gait has no effect on flight, anatomy or any of the form's abilities. */
static const struct
{
        int form;
        const char *ground;
        const char *air;
} footstep_sets[GAIT_COUNT] =
{
        [GAIT_GENERIC]   = { FORM_NORMAL,    "generic",   NULL },
        [GAIT_CLOP]      = { FORM_NORMAL,    "clop",      NULL },
        [GAIT_MIST]      = { FORM_NORMAL,    "mist",      "mist" },
        [GAIT_HAWK]      = { FORM_HAWK,      "hawk",      "hawk_flying" },
        [GAIT_DRAGON]    = { FORM_DRAGON,    "dragon",    "dragon_flying" },
        [GAIT_PHOENIX]   = { FORM_PHOENIX,   "phoenix",   "phoenix_flying" },
        [GAIT_FLY]       = { FORM_FLY,       "fly",       "fly_flying" },
        [GAIT_BAT]       = { FORM_BAT,       "bat",       "bat_flying" },
        [GAIT_DEMON]     = { FORM_DEMON,     "demon",     "demon_flying" },
        [GAIT_GRIFFIN]   = { FORM_GRIFFIN,   "griffin",   "griffin_flying" },
        [GAIT_CHAMELEON] = { FORM_CHAMELEON, "chameleon", NULL },
        [GAIT_CAT]       = { FORM_CAT,       "cat",       NULL },
        [GAIT_SNAKE]     = { FORM_SNAKE,     "snake",     NULL },
        [GAIT_SCORPION]  = { FORM_SCORPION,  "scorpion",  NULL },
        [GAIT_SPIDER]    = { FORM_SPIDER,    "spider",    NULL },
        [GAIT_BEAR]      = { FORM_BEAR,      "bear",      NULL },
        [GAIT_TIGER]     = { FORM_TIGER,     "tiger",     NULL },
        [GAIT_HYDRA]     = { FORM_HYDRA,     "hydra",     NULL },
        [GAIT_DIREWOLF]  = { FORM_DIREWOLF,  "direwolf",  NULL },
        [GAIT_WOLF]      = { FORM_WOLF,      "wolf",      NULL }
};

const char *sound_gait_name( FOOTSTEP_GAIT gait )
{
        if ( gait <= GAIT_INHERIT || gait >= GAIT_COUNT || !footstep_sets[gait].ground )
                return "generic";
        return footstep_sets[gait].ground;
}

static const char *sound_footstep_gait( CHAR_DATA *actor )
{
        bool flying = IS_AFFECTED(actor, AFF_FLYING) != 0;

        if ( is_affected(actor, gsn_mist_walk) )
                return "mist";

        /* Keep the form's own sound when it has no separate flight recording. */
        if ( actor->form != FORM_NORMAL )
        {
                for ( int i = GAIT_GENERIC; i < GAIT_COUNT; ++i )
                        if ( footstep_sets[i].form == actor->form )
                                return flying && footstep_sets[i].air
                                    ? footstep_sets[i].air : footstep_sets[i].ground;
                if ( actor->form == FORM_GHOST )
                        return "generic"; /* No ghost recordings in the sound pack. */
        }

        if ( IS_NPC(actor) && actor->pIndexData )
        {
                FOOTSTEP_GAIT gait = actor->footstep_gait;
                if ( !flying )
                        return sound_gait_name(gait);
                if ( gait > GAIT_INHERIT && gait < GAIT_COUNT && footstep_sets[gait].air )
                        return footstep_sets[gait].air;
        }

        if ( flying )
                return "flying";
        if ( !IS_NPC(actor) && actor->race == RACE_CENTAUR )
                return "clop";
        if ( !IS_NPC(actor) && actor->race == RACE_YUAN_TI )
                return "snake";
        return "generic";
}

const sound_event_def *sound_footstep_event( CHAR_DATA *actor, int sector )
{
        char key[MAX_INPUT_LENGTH];
        const sound_event_def *ev;

        if ( !actor )
                return NULL;

        /* A builder can give just one terrain its own recording. */
        if ( IS_NPC(actor) && actor->pIndexData && sector >= 0 && sector < SECT_MAX )
        {
                const char *custom = actor->pIndexData->footstep_key[sector];
                if ( custom && *custom && (ev = sound_event_lookup(custom)) != NULL )
                        return ev;
        }

        const char *terrain = sound_terrain_key(sector);
        const char *gait = sound_footstep_gait(actor);
        snprintf(key, sizeof(key), "sfx.foley.step.%s.%s", gait, terrain);
        ev = sound_event_lookup(key);

        if ( !ev )
        {
                snprintf(key, sizeof(key), "sfx.foley.step.%s.generic", gait);
                ev = sound_event_lookup(key);
        }
        if ( !ev )
        {
                snprintf(key, sizeof(key), "sfx.foley.step.generic.%s", terrain);
                ev = sound_event_lookup(key);
        }
        return ev ? ev : sound_event_lookup("sfx.foley.step.generic");
}

void sound_footstep_sfx( CHAR_DATA *actor, ROOM_INDEX_DATA *from_room, ROOM_INDEX_DATA *to_room, ROOM_INDEX_DATA *hear_room, CHAR_DATA *except )
{
        const sound_event_def *ev;
        const char            *file;
        CHAR_DATA             *vch;

        if ( !actor || !from_room || !to_room || !hear_room )
                return;

        /* The rider's move plays the mount's sound. Its own follow-up move is silent. */
        if ( actor->rider || IS_AFFECTED(actor, AFF_SNEAK) )
                return;
        if ( actor->mount && IS_NPC(actor->mount) )
        {
                actor = actor->mount;
                if ( IS_AFFECTED(actor, AFF_SNEAK) )
                        return;
        }

        ev = sound_footstep_event(actor, hear_room->sector_type);
        if ( !ev )
                return;

        file = sound_event_pick_file( ev );

        if ( !file )
                return;

        for ( vch = hear_room->people; vch; vch = vch->next_in_room )
        {
                int vol;

                if ( vch == except )
                    continue;

                if ( !vch->desc || !vch->desc->pProtocol )
                        continue;

                if ( IS_NPC(vch) )
                        continue;

                if ( !vch->pcdata || !vch->pcdata->snd_enabled )
                        continue;

                vol = media_apply_volume( ev->default_volume, vch, "foley", "sound" );

                if ( vol <= 0 )
                        continue;

                if ( SND_LOG_ENABLED) { log_stringf("SFX: playing footstep sound %s", file); }

                sfx_enqueue_mixed(vch->desc, file, vol, "foley", 0, TRUE);
        }
}

void sound_combat_crush_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.crush" );
}

void sound_combat_venom_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.venom" );
}

void sound_combat_backstab_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.backstab" );
}

void sound_combat_assassinate_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.assassinate" );
}

void sound_combat_web_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.web" );
}

void sound_combat_maul_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.maul" );
}

void sound_combat_shield_block_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.shield_block" );
}

void sound_combat_blink_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.blink" );
}

void sound_combat_acrobatics_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.acrobatics" );
}

void sound_combat_transfix_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        sound_combat_skill_sfx( ch, victim, "sfx.combat.transfix" );
}

void sound_combat_parry_sfx( CHAR_DATA *ch, CHAR_DATA *victim )
{
        const sound_event_def *ev;
        const char            *file;
        const char            *key;
        CHAR_DATA             *vch;
        OBJ_DATA              *wield;
        int                    i;
        int                    count;

        if ( !ch || !victim || !ch->in_room )
                return;

        wield = get_eq_char( victim, WEAR_WIELD );

        if ( wield )
                key = "sfx.combat.parry.weapon";
        else
                key = "sfx.combat.parry.noweapon";

        ev = sound_event_lookup( key );
        if ( !ev )
                return;

        count = 0;
        for ( i = 0; i < SOUND_MAX_FILES; i++ )
        {
                if ( !ev->files[i] || !*ev->files[i] )
                        break;

                count++;
        }

        if ( count <= 0 )
                return;

        file = ev->files[number_range( 0, count - 1 )];

        for ( vch = ch->in_room->people; vch; vch = vch->next_in_room )
        {
                int vol;

                if ( !vch->desc || !vch->desc->pProtocol )
                        continue;

                if ( IS_NPC( vch ) )
                        continue;

                if ( !vch->pcdata || !vch->pcdata->snd_enabled )
                        continue;

                vol = media_apply_volume( ev->default_volume, vch, "sfx", "sfx" );
                if ( vol <= 0 )
                        continue;

                sfx_enqueue( vch->desc,
                             file,
                             vol,
                             ( ev->tag && *ev->tag ) ? ev->tag : "sfx",
                             1 );
        }
}

void sound_combat_resist_toxin_sfx( CHAR_DATA *victim )
{
        const sound_event_def *ev;
        const char            *file;
        int                    vol;
        int                    i;
        int                    count;

        if ( !victim || IS_NPC(victim) || !victim->desc || !victim->desc->pProtocol )
                return;

        if ( !victim->pcdata || !victim->pcdata->snd_enabled )
                return;

        ev = sound_event_lookup( "sfx.combat.resist_toxin" );
        if ( !ev )
                return;

        count = 0;
        for ( i = 0; i < SOUND_MAX_FILES; i++ )
        {
                if ( !ev->files[i] || !*ev->files[i] )
                        break;
                count++;
        }

        if ( count <= 0 )
                return;

        file = ev->files[number_range( 0, count - 1 )];

        vol = media_apply_volume( ev->default_volume, victim, "sfx", "sfx" );
        if ( vol <= 0 )
                return;

        sfx_enqueue( victim->desc,
                     file,
                     vol,
                     ( ev->tag && *ev->tag ) ? ev->tag : "sfx",
                     0 );
}

static void sound_make_spell_key( char *buf, int size, const char *phase, int sn )
{
        char name[256];
        int  i;
        int  j;

        /* All three spells use the same cast and wear-off recordings. */
        if (sn == gsn_seraphic_mantle || sn == gsn_malefic_immolation)
                sn = gsn_fireshield;

        if ( sn < 0 || sn >= MAX_SKILL || !skill_table[sn].name )
        {
                snprintf( buf, size, "sfx.spell.%s.generic", phase );
                return;
        }

        for ( i = 0, j = 0; skill_table[sn].name[i] && j < (int)sizeof(name) - 1; i++ )
        {
                if ( skill_table[sn].name[i] == ' ' )
                        name[j++] = '_';
                else
                        name[j++] = LOWER( skill_table[sn].name[i] );
        }

        name[j] = '\0';

        snprintf( buf, size, "sfx.spell.%s.%s", phase, name );
}

void sound_spell_sfx( CHAR_DATA *ch, int sn, const char *phase )
{
        sound_spell_sfx_delay( ch, sn, phase, 0 );
}

void sound_spell_sfx_delay( CHAR_DATA *ch, int sn, const char *phase, int delay_ticks )
{
        const sound_event_def *ev;
        const char            *file;
        char                   key[MAX_INPUT_LENGTH];
        CHAR_DATA             *vch;
        int                    i;
        int                    count;

        if ( !ch || !ch->in_room || !phase || !*phase )
                return;

        sound_make_spell_key( key, sizeof(key), phase, sn );

        if ( SND_LOG_ENABLED )
        {
                log_stringf( "SpellSFX: trying key=%s sn=%d phase=%s",
                             key, sn, phase );
        }

        ev = sound_event_lookup( key );

        if ( !ev )
        {
                snprintf( key, sizeof(key), "sfx.spell.%s.generic", phase );
                ev = sound_event_lookup( key );
        }

        if ( !ev )
                return;

        count = 0;

        for ( i = 0; i < SOUND_MAX_FILES; i++ )
        {
                if ( !ev->files[i] || !*ev->files[i] )
                        break;

                count++;
        }

        if ( count <= 0 )
                return;

        file = ev->files[number_range( 0, count - 1 )];

        for ( vch = ch->in_room->people; vch; vch = vch->next_in_room )
        {
                int vol;

                if ( !vch->desc || !vch->desc->pProtocol )
                        continue;

                if ( IS_NPC( vch ) )
                        continue;

                if ( !vch->pcdata || !vch->pcdata->snd_enabled )
                        continue;

                vol = media_apply_volume( ev->default_volume, vch, "sfx", "sfx" );

                if ( vol <= 0 )
                        continue;

                sfx_enqueue( vch->desc,
                             file,
                             vol,
                             ( ev->tag && *ev->tag ) ? ev->tag : "sfx",
                             delay_ticks );
        }
}

/* Update weather ambience for a single character */
void update_weather_for_char( CHAR_DATA *ch )
{
    if (!ch || !ch->in_room || !ch->desc || !ch->desc->pProtocol)
        return;
    if (IS_NPC(ch))
        return;

    protocol_t *p = ch->desc->pProtocol;

    /* Must have GMCP Client.Media and not be suppressed */
    if (!p->bGMCP || !p->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA])
        return;
    if (p->MediaSuppress)
        return;

    /* Always assert base for relative paths */
    GMCP_Media_Default(ch->desc, "https://www.dragons-domain.org/main/gui/custom/audio/");

    /* Stable key for weather lane */
    #define KEY_WEATHER "dd.ambient.weather"

    /* If indoors or underwater, suppress weather sounds entirely */
    if ( (!IS_OUTSIDE(ch))
      || ( ch->in_room->sector_type == SECT_UNDERWATER )
      || ( ch->in_room->sector_type == SECT_UNDERWATER_GROUND )
      || IS_SET(ch->in_room->room_flags, ROOM_NO_WEATHER) )
    {
        if (p->MediaWeatherActive)
        {
            GMCP_Media_Stop(ch->desc,
                "\"key\":\"" KEY_WEATHER "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":1200");

            if (p->MediaWeatherName)
                free_string(p->MediaWeatherName);
            p->MediaWeatherName   = NULL;
            p->MediaWeatherVol    = 0;
            p->MediaWeatherActive = FALSE;

             if ( SND_LOG_ENABLED) { log_stringf("WeatherSFX: stop (indoors) for %s", ch->name); }
        }
        return;
    }

    /* Determine desired weather event and volume */
    const sound_event_def *ev = NULL;
    int vol = 0;

    if (weather_info.sky == SKY_RAINING)
    {
        ev  = sound_event_lookup("ambient.weather.rain");
        vol = ev ? ev->default_volume : 15;
    }
    else if (weather_info.sky == SKY_LIGHTNING)
    {
        ev  = sound_event_lookup("ambient.weather.lightning");
        vol = ev ? ev->default_volume : 15;
    }

    /* No relevant weather => stop current lane */
    if (!ev || !ev->files[0] || !*ev->files[0])
    {
        if (p->MediaWeatherActive)
        {
            GMCP_Media_Stop(ch->desc,
                "\"key\":\"" KEY_WEATHER "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":1200");
            if (p->MediaWeatherName)
                free_string(p->MediaWeatherName);
            p->MediaWeatherName   = NULL;
            p->MediaWeatherVol    = 0;
            p->MediaWeatherActive = FALSE;

            if ( SND_LOG_ENABLED) { log_stringf("WeatherSFX: stop (clear sky) for %s", ch->name); }
        }
        return;
    }

    /* Apply player's ambient slider */
    vol = media_apply_volume(vol, ch, "environment", "ambient");
    if (vol <= 0)
    {
        if (p->MediaWeatherActive || p->MediaWeatherName)
        {
            GMCP_Media_Stop(ch->desc,
                "\"key\":\"" KEY_WEATHER "\","
                "\"type\":\"music\",\"fadeaway\":true,\"fadeout\":700");
        }

        if (p->MediaWeatherName)
            free_string(p->MediaWeatherName);

        p->MediaWeatherName   = NULL;
        p->MediaWeatherVol    = 0;
        p->MediaWeatherActive = FALSE;
        return;
    }

    /* If changed or inactive, (re)play */
    if (!p->MediaWeatherActive
        || !p->MediaWeatherName
        || str_cmp(p->MediaWeatherName, ev->files[0])
        || p->MediaWeatherVol != vol)
    {
        /* If something might still be playing under this lane key, fade it */
        if (p->MediaWeatherActive)
        {
            GMCP_Media_Stop(ch->desc,
                "\"key\":\"" KEY_WEATHER "\","
                "\"type\":\"music\",\"fadeaway\":true,\"fadeout\":600");
            if ( SND_LOG_ENABLED) { log_stringf("WeatherSFX: stop previous (switch) for %s", ch->name); }
        }

        /* Update our cache BEFORE play so do_rstat can show it immediately */
        if (p->MediaWeatherName) free_string(p->MediaWeatherName);
        p->MediaWeatherName   = str_dup(ev->files[0]);
        p->MediaWeatherVol    = vol;

        /* Play loop on the weather lane */
        {
            char opts[256];
            snprintf(opts, sizeof(opts),
                "\"type\":\"music\",\"tag\":\"environment\",\"key\":\"" KEY_WEATHER "\","
                "\"volume\":%d,\"loops\":-1,\"continue\":true,\"fadein\":1200", media_hearing_volume(ch, vol));
            GMCP_Media_Play(ch->desc, ev->files[0], opts);
            media_heartbeat_arm(p);
        }

        p->MediaWeatherActive = TRUE;

        if ( SND_LOG_ENABLED) { log_stringf("WeatherSFX: start %s vol=%d for %s",
                    ev->key, vol, ch->name); }
    }

    #undef KEY_WEATHER
}


/* Scale a base 1..100 volume by the player's master volume (also 1..100).
   If you don't yet have per-player volume fields, just return base. */
int media_apply_volume(int base_vol, CHAR_DATA *ch, const char *tag, const char *type)
{
    int v = URANGE(1, base_vol, 100);
    if (!ch || IS_NPC(ch) || !ch->pcdata) return v;

    /* global mute */
    if (!ch->pcdata->snd_enabled) return 0;

    /* master */
    int master = URANGE(0, ch->pcdata->snd_master, 100);
    v = (v * master + 50) / 100;

    /* pick category slider */
    int cat = 100;

    /* music lane (area/room/sector ambience uses type:"music") */
    if (type && !str_cmp(type, "music"))
        cat = ch->pcdata->snd_music;
    else if (tag && !str_cmp(tag, "environment"))
        cat = ch->pcdata->snd_env;
    else if (tag && !str_cmp(tag, "foley"))
        cat = ch->pcdata->snd_foley;
    else if (tag && !str_cmp(tag, "ui"))
        cat = ch->pcdata->snd_ui;
    else if (tag && !str_cmp(tag, "notify"))
        cat = ch->pcdata->snd_notify;
    else
        cat = ch->pcdata->snd_sfx; /* default bucket for generic SFX */

    cat = URANGE(0, cat, 100);
    v = (v * cat + 50) / 100;

    /* 0 => muted (don’t send Play), otherwise clamp to 1..100 for GMCP */
    return v <= 0 ? 0 : URANGE(1, v, 100);
}

int media_apply_master_volume( int base_vol, CHAR_DATA *ch )
{
    /* Defensive defaults */
    if (base_vol <= 0) return 0;
    if (!ch || IS_NPC(ch) || !ch->pcdata) return base_vol;

    /* If the player has sound disabled, force silence */
    if (!ch->pcdata->snd_enabled)
        return 0;

    /* Clamp master and apply scaling (rounded), then clamp final 0..100 */
    int master = ch->pcdata->snd_master;
    master = URANGE(0, master, 100);

    /* Scale and round to nearest int */
    int scaled = (base_vol * master + 50) / 100;

    return URANGE(0, scaled, 100);
}

void media_notify_channel( CHAR_DATA *to, int channel )
{
    if (!to || IS_NPC(to) || !to->desc || !to->desc->pProtocol) return;

    /* Fast opt-out: if the player has notifications/UI volume off, skip. */
    if (!to->pcdata || !to->pcdata->snd_enabled || to->pcdata->snd_notify <= 0) return;

    /* Respect channel mutes here as a safety net (talk_channel also filters). */
    if (IS_SET(to->deaf, channel) || to->silent_mode) return;

    const char *key = NULL;
    switch (channel)
    {
        case CHANNEL_DIRTALK:   key = "notify.channel.dirtalk";  break;
        case CHANNEL_IMMTALK:   key = "notify.channel.immtalk";  break;
        case CHANNEL_CHAT:      key = "notify.channel.chat";     break;
        case CHANNEL_AUCTION:   key = "notify.channel.auction";  break;
        case CHANNEL_INFO:      key = "notify.channel.info";     break;
        case CHANNEL_CLAN:      key = "notify.channel.clan";     break;
        case CHANNEL_SHOUT:     key = "notify.channel.shout";    break;
        case CHANNEL_MUSIC:     key = "notify.channel.music";    break;
        case CHANNEL_QUESTION:  key = "notify.channel.question"; break;
        case CHANNEL_YELL:      key = "notify.channel.yell";     break;
        case CHANNEL_SERVER:    key = "notify.channel.server";   break;
        case CHANNEL_ARENA:     key = "notify.channel.arena";    break;
        case CHANNEL_NEWBIE:    key = "notify.channel.newbie";   break;
        default: return; /* unknown channel code */
    }

    /* One-shot to this player; registry supplies default volume + your scaling. */
    sound_emit_char(to, key, -1);

}

static int sfx_queue_count_tag( DESCRIPTOR_DATA *d, const char *tag )
{
        int i;
        int count;

        if ( !d || !tag || !*tag )
                return 0;

        count = 0;

        for ( i = d->sfx_head; i != d->sfx_tail; i = ( i + 1 ) % MAX_SFX_QUEUE )
        {
                if ( !str_cmp( d->sfx_q[i].tag, tag ) )
                        count++;
        }

        return count;
}

/* sound_play_room_file: enqueue instead of play */
static void sfx_enqueue_mixed(DESCRIPTOR_DATA *d, const char *file, int vol,
                              const char *tag, int delay_ticks, bool foley)
{
        static unsigned long seq = 0;
        int next;
        SFX_EVENT *e;

        if ( !d || !file || !*file )
                return;

        if ( tag && !str_cmp( tag, "combat" )
        &&   sfx_queue_count_tag( d, "combat" ) >= 3 )
        {
                return;
        }

        next = ( d->sfx_tail + 1 ) % MAX_SFX_QUEUE;
        if ( next == d->sfx_head )
        {
                if (SND_LOG_ENABLED ) { log_stringf( "SFXQ: DROP d=%p head=%d tail=%d cd=%d tag=%s vol=%d file=%s",
                             d,
                             d->sfx_head,
                             d->sfx_tail,
                             d->sfx_cooldown,
                             ( tag && *tag ) ? tag : "sfx",
                             vol,
                             file ); }
                return;
        }

        e = &d->sfx_q[d->sfx_tail];

        memset( e, 0, sizeof(*e) );

        strncpy( e->file, file, sizeof(e->file) - 1 );
        e->file[ sizeof(e->file) - 1 ] = '\0';

        strncpy( e->tag, ( tag && *tag ) ? tag : "sfx", sizeof(e->tag) - 1 );
        e->tag[ sizeof(e->tag) - 1 ] = '\0';

        snprintf( e->id, sizeof(e->id),
                  "sfx.%lu.%ld.%d",
                  ++seq, current_time, number_range( 0, 9999 ) );

        e->volume = URANGE( 1, vol, 100 );

        e->delay_ticks = delay_ticks;
        e->foley = foley;

        if ( SND_LOG_ENABLED ) { log_stringf( "SFXQ: ENQ d=%p head=%d tail=%d next=%d cd=%d delay=%d tag=%s vol=%d id=%s file=%s",
                     d,
                     d->sfx_head,
                     d->sfx_tail,
                     next,
                     d->sfx_cooldown,
                     e->delay_ticks,
                     e->tag,
                     e->volume,
                     e->id,
                     e->file ); }

        d->sfx_tail = next;
}

void sfx_enqueue(DESCRIPTOR_DATA *d, const char *file, int vol,
                 const char *tag, int delay_ticks)
{
        sfx_enqueue_mixed(d, file, vol, tag, delay_ticks, FALSE);
}

/* Plays a one-shot file to everyone in a room (SFX category), scaled per player. */
void sound_play_room_file( ROOM_INDEX_DATA *room,
                           const char *file,
                           int base_vol,
                           const char *tag,
                           CHAR_DATA *except,
                           const char *id )
{
    CHAR_DATA *vch;

    if (!room || !file || !*file) return;

    for (vch = room->people; vch; vch = vch->next_in_room)
    {
        if (!vch->desc || !vch->desc->pProtocol) continue;
        if (vch == except) continue;
        if (IS_NPC(vch)) continue;

        protocol_t *p = vch->desc->pProtocol;
        if (!p->bGMCP || !p->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA]) continue;
        if (!vch->pcdata || !vch->pcdata->snd_enabled) continue;

        /* Category = SFX: apply master and sfx sliders (0 => effectively off) */
        int master = URANGE(0, vch->pcdata->snd_master, 100);
        int sfx    = URANGE(0, vch->pcdata->snd_sfx,    100);
        if (master == 0 || sfx == 0) continue;

        /* Scale and clamp, but keep at least 1 so it’s audible if requested. */
        long scaled = (long)base_vol * master / 100;
        scaled = (long)scaled * sfx / 100;
        int vol = URANGE(1, (int)scaled, 100);

        /* Ensure relative paths resolve */
        GMCP_Media_Default(vch->desc, "https://www.dragons-domain.org/main/gui/custom/audio/");

        char unique_id[64];
        snprintf(unique_id, sizeof(unique_id),
                "sfx.%ld.%d",
                current_time,
                number_range(0,9999));

        char opts[256];
        snprintf(opts, sizeof(opts),
                "\"id\":\"%s\",\"type\":\"sound\",\"tag\":\"%s\","
                "\"volume\":%d,\"loops\":1,\"priority\":50,\"replace\":true",
                unique_id,
                (tag && *tag) ? tag : "sfx",
                media_hearing_volume(vch, vol));

        GMCP_Media_Play(vch->desc, file, opts);


    }
}

/* Helper: enqueue a one-shot door sound so SFX play consecutively per player */
static void door_play_event_room( ROOM_INDEX_DATA *room,
                                  const char *file,
                                  int volume,
                                  const char *base_tag,
                                  const char *dname,
                                  const char *act_str,
                                  int vnum )
{
        CHAR_DATA *vch;

        if ( !room || !file || !*file )
                return;

        for ( vch = room->people; vch; vch = vch->next_in_room )
        {
                protocol_t *p;
                int vol_adj;
                int delay_ticks;

                if ( !vch->desc || !vch->desc->pProtocol )
                        continue;

                if ( IS_NPC( vch ) )
                        continue;

                p = vch->desc->pProtocol;

                if ( !p->bGMCP || !p->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] )
                        continue;

                if ( !vch->pcdata || !vch->pcdata->snd_enabled )
                        continue;

                vol_adj = media_apply_volume( volume, vch, "sfx", "sfx" );
                if ( vol_adj <= 0 )
                        continue;

                delay_ticks = 1;

                sfx_enqueue( vch->desc,
                             file,
                             vol_adj,
                             ( base_tag && *base_tag ) ? base_tag : "sfx",
                             delay_ticks );
        }
}

/*
 * Publish one heartbeat without changing the server's cached media state.
 *
 * The caller must supply the key that is currently active. No Stop message is
 * sent, and no A/B flip flag is changed.
 */
static bool media_heartbeat_play(CHAR_DATA *ch,
                                 const char *name,
                                 const char *tag,
                                 const char *key,
                                 int volume)
{
        char opts[256];

        if (!ch
        ||  !ch->desc
        ||  !name
        ||  name[0] == '\0'
        ||  !tag
        ||  tag[0] == '\0'
        ||  !key
        ||  key[0] == '\0'
        ||  volume <= 0)
                return FALSE;

        snprintf(opts, sizeof(opts),
                 "\"type\":\"music\",\"tag\":\"%s\",\"key\":\"%s\","
                 "\"volume\":%d,\"loops\":-1,\"continue\":true",
                 tag,
                 key,
                 media_hearing_volume(ch, URANGE(1, volume, 100)));

        GMCP_Media_Play(ch->desc, name, opts);

        return TRUE;
}


/*
 * Reassert the effective environmental ambience for one player.
 *
 * Selection precedence remains:
 *
 *     room ambience
 *     area ambience
 *     sector ambience
 *
 * MediaRoomFlip, MediaAreaFlip, and MediaSectorFlip indicate which key was
 * most recently published because the normal refresh function toggles each
 * flag after publishing the incoming track.
 */
static bool media_heartbeat_ambient(CHAR_DATA *ch)
{
        protocol_t              *proto;
        ROOM_INDEX_DATA         *room;
        const sector_ambience_t *sector;
        const char              *name;
        const char              *cached_name;
        const char              *key;
        int                      base_volume;
        int                      volume;
        int                      cached_volume;
        bool                     active;

        proto = ch->desc->pProtocol;
        room = ch->in_room;

        sector = NULL;
        name = NULL;
        cached_name = NULL;
        key = NULL;
        base_volume = 0;
        cached_volume = 0;
        active = FALSE;

        /*
         * Room ambience has highest precedence.
         */
        if (room->ambient_sound
        &&  room->ambient_sound[0] != '\0'
        &&  room->ambient_volume > 0)
        {
                name = room->ambient_sound;
                base_volume = URANGE(1, room->ambient_volume, 100);

                cached_name = proto->MediaRoomName;
                cached_volume = proto->MediaRoomVol;
                active = proto->MediaRoomActive;

                /*
                 * The normal refresh toggles the flag after publishing:
                 *
                 *     flip TRUE  => A is currently active
                 *     flip FALSE => B is currently active
                 */
                key = proto->MediaRoomFlip
                    ? "dd.ambient.room.A"
                    : "dd.ambient.room.B";
        }
        /*
         * Area ambience is used when there is no enabled room override.
         */
        else if (room->area
        &&       room->area->ambient_sound
        &&       room->area->ambient_sound[0] != '\0'
        &&       room->area->ambient_volume > 0)
        {
                name = room->area->ambient_sound;
                base_volume =
                        URANGE(1, room->area->ambient_volume, 100);

                cached_name = proto->MediaAreaName;
                cached_volume = proto->MediaAreaVol;
                active = proto->MediaAreaActive;

                key = proto->MediaAreaFlip
                    ? "dd.ambient.area.A"
                    : "dd.ambient.area.B";
        }
        /*
         * Sector ambience is the final fallback.
         */
        else
        {
                sector = sector_ambience_for(room->sector_type);

                if (sector
                &&  sector->name
                &&  sector->name[0] != '\0'
                &&  sector->volume > 0)
                {
                        name = sector->name;
                        base_volume = URANGE(1, sector->volume, 100);

                        cached_name = proto->MediaSectorName;
                        cached_volume = proto->MediaSectorVol;
                        active = proto->MediaSectorActive;

                        key = proto->MediaSectorFlip
                            ? "dd.ambient.sector.A"
                            : "dd.ambient.sector.B";
                }
        }

        if (!name)
        {
                /*
                 * Repair stale server-side state through the normal refresh
                 * path rather than trying to construct a Stop here.
                 */
                if (proto->MediaRoomActive
                ||  proto->MediaAreaActive
                ||  proto->MediaSectorActive)
                {
                        media_env_refresh(ch, room, FALSE);
                }

                return FALSE;
        }

        volume = media_apply_volume(base_volume,
                                    ch,
                                    "environment",
                                    "ambient");

        if (volume <= 0)
                return FALSE;

        /*
         * If the cached state does not describe the location's effective
         * ambience, use the ordinary refresh machinery. That path performs
         * any required A/B transition and arms a new grace period.
         */
        if (!active
        ||  !cached_name
        ||  cached_name[0] == '\0'
        ||  str_cmp(name, cached_name)
        ||  cached_volume != volume)
        {
                media_env_refresh(ch, room, FALSE);
                return FALSE;
        }

        return media_heartbeat_play(ch,
                                    name,
                                    "environment",
                                    key,
                                    volume);
}


/*
 * Reassert the effective dedicated music layer for one player.
 *
 * Selection precedence remains:
 *
 *     room music
 *     area music
 */
static bool media_heartbeat_music(CHAR_DATA *ch)
{
        protocol_t      *proto;
        ROOM_INDEX_DATA *room;
        const char      *name;
        const char      *key;
        int              base_volume;
        int              volume;

        proto = ch->desc->pProtocol;
        room = ch->in_room;

        name = NULL;
        base_volume = 0;

        if (room->music_sound
        &&  room->music_sound[0] != '\0'
        &&  room->music_volume > 0)
        {
                name = room->music_sound;
                base_volume = URANGE(1, room->music_volume, 100);
        }
        else if (room->area
        &&       room->area->music_sound
        &&       room->area->music_sound[0] != '\0'
        &&       room->area->music_volume > 0)
        {
                name = room->area->music_sound;
                base_volume =
                        URANGE(1, room->area->music_volume, 100);
        }

        if (!name)
        {
                if (proto->MediaMusicActive || proto->MediaMusicName)
                        media_music_refresh(ch, room, FALSE);

                return FALSE;
        }

        volume = media_apply_volume(base_volume,
                                    ch,
                                    "music",
                                    "music");

        if (volume <= 0)
                return FALSE;

        if (!proto->MediaMusicActive
        ||  !proto->MediaMusicName
        ||  proto->MediaMusicName[0] == '\0'
        ||  str_cmp(name, proto->MediaMusicName)
        ||  proto->MediaMusicVol != volume)
        {
                media_music_refresh(ch, room, FALSE);
                return FALSE;
        }

        /*
         * As with the ambient lanes, the normal music refresh toggles the
         * flag after sending:
         *
         *     flip TRUE  => A is currently active
         *     flip FALSE => B is currently active
         */
        key = proto->MediaMusicFlip
            ? "dd.music.A"
            : "dd.music.B";

        return media_heartbeat_play(ch,
                                    name,
                                    "music",
                                    key,
                                    volume);
}


/*
 * Weather is also a persistent music-type environmental loop, so it is
 * subject to the same client-side failure.
 */
static bool media_heartbeat_weather(CHAR_DATA *ch)
{
        protocol_t            *proto;
        const sound_event_def *event;
        int                    volume;

        proto = ch->desc->pProtocol;
        event = NULL;

        /*
         * Keep the cached weather lane consistent with current room
         * conditions.
         */
        if (!IS_OUTSIDE(ch)
        ||  ch->in_room->sector_type == SECT_UNDERWATER
        ||  ch->in_room->sector_type == SECT_UNDERWATER_GROUND
        ||  IS_SET(ch->in_room->room_flags, ROOM_NO_WEATHER))
        {
                if (proto->MediaWeatherActive)
                        update_weather_for_char(ch);

                return FALSE;
        }

        if (weather_info.sky == SKY_RAINING)
                event = sound_event_lookup("ambient.weather.rain");
        else if (weather_info.sky == SKY_LIGHTNING)
                event = sound_event_lookup("ambient.weather.lightning");
        else
        {
                if (proto->MediaWeatherActive)
                        update_weather_for_char(ch);

                return FALSE;
        }

        if (!event
        ||  !event->files[0]
        ||  event->files[0][0] == '\0')
                return FALSE;

        volume = media_apply_volume(event->default_volume,
                                    ch,
                                    "environment",
                                    "ambient");

        if (volume <= 0)
        {
                if (proto->MediaWeatherActive
                ||  proto->MediaWeatherName
                ||  proto->MediaWeatherVol != 0)
                        update_weather_for_char(ch);

                return FALSE;
        }

        if (!proto->MediaWeatherActive
        ||  !proto->MediaWeatherName
        ||  proto->MediaWeatherName[0] == '\0'
        ||  str_cmp(event->files[0], proto->MediaWeatherName)
        ||  proto->MediaWeatherVol != volume)
        {
                update_weather_for_char(ch);
                return FALSE;
        }

        return media_heartbeat_play(ch,
                                    event->files[0],
                                    "environment",
                                    "dd.ambient.weather",
                                    volume);
}


#define TINNITUS_KEY  "dd.condition.tinnitus"
#define TINNITUS_FILE "sfx/condition/tinnitus/deafness.2.mp3"
#define TINNITUS_SECONDS 210L

void media_tinnitus_stop(DESCRIPTOR_DATA *d)
{
        if (!d || !d->pProtocol || !d->pProtocol->MediaTinnitusVol)
                return;

        GMCP_Media_Stop(d, "\"type\":\"music\",\"key\":\"" TINNITUS_KEY "\","
                           "\"fadeaway\":true,\"fadeout\":180");
        d->pProtocol->MediaTinnitusVol = 0;
        d->pProtocol->MediaTinnitusStart = 0;
        d->pProtocol->MediaTinnitusAfter = 0;
}

void media_hearing_refresh(DESCRIPTOR_DATA *d)
{
        CHAR_DATA *ch;
        protocol_t *p;
        int volume = 0;
        long now = (long)current_time, finish_ms;
        char opts[192];
        bool deaf;

        if (!d || !(p = d->pProtocol))
                return;

        ch = d->character;
        if (!ch || IS_NPC(ch) || !ch->pcdata || ch->deleted
            || !p->bGMCP || !p->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA])
        {
                media_tinnitus_stop(d);
                p->MediaDeaf = FALSE;
                return;
        }

        if (!ch->in_room || p->MediaSuppress)
                return;

        deaf = !can_hear(ch);
        if (p->MediaDeaf != deaf)
        {
                p->MediaDeaf = deaf;
                /* Keep each track at its current position and change its volume. */
                if (ch->pcdata->snd_enabled && ch->pcdata->snd_master > 0)
                {
                        media_heartbeat_ambient(ch);
                        media_heartbeat_music(ch);
                        media_heartbeat_weather(ch);
                }
        }

        if (deaf && ch->pcdata->snd_tinnitus > 0)
                volume = media_apply_volume(ch->pcdata->snd_tinnitus, ch, "sfx", "sound");
        if (!volume)
        {
                media_tinnitus_stop(d);
                return;
        }

        if (p->MediaTinnitusVol == volume && now >= p->MediaTinnitusStart
            && now < p->MediaTinnitusAfter)
                return;

        /* One recording covers the whole spell. Mudlet measures finish from
         * the start of the track. Keep it ten seconds ahead so the ringing
         * stops on its own if the connection drops. */
        if (!p->MediaTinnitusVol || now < p->MediaTinnitusStart
            || now - p->MediaTinnitusStart >= TINNITUS_SECONDS)
                p->MediaTinnitusStart = now;
        finish_ms = UMIN(now - p->MediaTinnitusStart + 10, TINNITUS_SECONDS) * 1000;

        GMCP_Media_Default_Ensure(d, "https://www.dragons-domain.org/main/gui/custom/audio/");
        snprintf(opts, sizeof(opts),
                 "\"type\":\"music\",\"tag\":\"tinnitus\",\"key\":\"" TINNITUS_KEY "\","
                 "\"volume\":%d,\"loops\":1,\"continue\":true,\"finish\":%ld", volume, finish_ms);
        GMCP_Media_Play(d, TINNITUS_FILE, opts);
        p->MediaTinnitusVol = volume;
        p->MediaTinnitusAfter = now + 3;
}

/*
 * Reassert all persistent media for connected playing characters.
 */
static void media_loop_heartbeat_update(void)
{
        DESCRIPTOR_DATA *d;
        CHAR_DATA       *ch;
        protocol_t      *proto;

        for (d = descriptor_list; d; d = d->next)
        {
                if (d->connected != CON_PLAYING
                ||  !d->character
                ||  !d->pProtocol)
                        continue;

                ch = d->character;
                proto = d->pProtocol;

                /*
                 * Switched immortals are omitted because the controlled NPC
                 * does not own the original player's sound preferences.
                 */
                if (IS_NPC(ch)
                ||  !ch->pcdata
                ||  !ch->in_room
                ||  !ch->desc
                ||  ch->desc != d)
                        continue;

                if (!ch->pcdata->snd_enabled
                ||  !proto->bGMCP
                ||  !proto->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA]
                ||  proto->MediaSuppress)
                        continue;

                if (proto->MediaHeartbeatAfter > (long)current_time)
                        continue;

                media_heartbeat_ambient(ch);
                media_heartbeat_music(ch);
                media_heartbeat_weather(ch);

                /*
                 * A normal refresh called above may have armed the longer
                 * grace period. Preserve it if so. Otherwise schedule the
                 * next ordinary heartbeat.
                 */
                if (proto->MediaHeartbeatAfter <= (long)current_time)
                {
                        proto->MediaHeartbeatAfter =
                                (long)current_time
                                + MEDIA_HEARTBEAT_INTERVAL_SECONDS;
                }
        }
}

void sound_sfx_update( void )
{
        static int media_heartbeat_pulse = PULSE_PER_SECOND;
        DESCRIPTOR_DATA *d;

        /*
         * Run the descriptor scan once per second. Each descriptor then uses
         * MediaHeartbeatAfter to determine whether its persistent media is
         * actually due for reassertion.
         */
        if (--media_heartbeat_pulse <= 0)
        {
                media_heartbeat_pulse = PULSE_PER_SECOND;
                media_loop_heartbeat_update();
        }

        for ( d = descriptor_list; d; d = d->next )
        {
                CHAR_DATA *owner = d->original ? d->original : d->character;
                SFX_EVENT *e;
                char opts[256];

                if ( !d->pProtocol )
                        continue;

                if (d->connected == CON_PLAYING
                    && (d->pProtocol->MediaDeaf || (d->character && !can_hear(d->character))))
                        media_hearing_refresh(d);

                if ( !owner || !owner->pcdata || !owner->pcdata->snd_enabled
                ||   owner->pcdata->snd_master <= 0 )
                {
                        if ( d->sfx_head != d->sfx_tail || d->sfx_cooldown > 0 )
                                sfx_queue_clear(d);
                        continue;
                }

                /* Always tick cooldown, even if queue is empty. */
                if ( d->sfx_cooldown > 0 )
                {
                        d->sfx_cooldown--;
                        continue;
                }

                if ( d->sfx_head == d->sfx_tail )
                        continue;

                e = &d->sfx_q[d->sfx_head];

                snprintf(opts, sizeof(opts), "\"channel\":\"%s\",\"volume\":%d",
                         !str_cmp(e->tag, "combat") ? "dd.sfx.combat" : e->id,
                         media_hearing_volume(d->character, e->volume));

                GMCP_Media_Default( d, "https://www.dragons-domain.org/main/gui/custom/audio/" );

                if (SND_LOG_ENABLED ) { log_stringf( "SFXQ: DEQ d=%p head=%d tail=%d cd=%d tag=%s vol=%d id=%s file=%s",
                    d,
                    d->sfx_head,
                    d->sfx_tail,
                    d->sfx_cooldown,
                    e->tag,
                    e->volume,
                    e->id,
                    e->file ); }

                GMCP_Media_Play( d, e->file, opts );

                d->sfx_head = ( d->sfx_head + 1 ) % MAX_SFX_QUEUE;

                if ( SND_LOG_ENABLED ) { log_stringf("SFXQ: TICK d=%p cd=%d head=%d tail=%d", d, d->sfx_cooldown, d->sfx_head, d->sfx_tail); }

                d->sfx_cooldown = (e->delay_ticks > 0) ? e->delay_ticks : 0;

                if ( SND_LOG_ENABLED ) { log_stringf( "SFXQ: POST d=%p new_head=%d tail=%d set_cd=%d",
                    d,
                    d->sfx_head,
                    d->sfx_tail,
                    d->sfx_cooldown ); }
        }
}


void media_play_door_sfx_room( ROOM_INDEX_DATA *room, int door, door_action_t act )
{
        EXIT_DATA *pexit;
        const char *act_str;
        const char *rk;

        const int DEF_OPEN_VOL   = 59;
        const int DEF_CLOSE_VOL  = 55;
        const int DEF_LOCK_VOL   = 55;
        const int DEF_UNLOCK_VOL = 55;

        if ( !room || door < 0 || door > 5 )
                return;

        pexit = room->exit[door];

        act_str = ( act == DOOR_ACT_OPEN )   ? "OPEN"   :
                  ( act == DOOR_ACT_CLOSE ) ? "CLOSE"  :
                  ( act == DOOR_ACT_LOCK )  ? "LOCK"   :
                  ( act == DOOR_ACT_UNLOCK)? "UNLOCK" : "???";

        rk = ( act == DOOR_ACT_OPEN )   ? "sfx.door.open.generic"   :
             ( act == DOOR_ACT_CLOSE ) ? "sfx.door.close.generic"  :
             ( act == DOOR_ACT_LOCK )  ? "sfx.door.lock.generic"   :
             ( act == DOOR_ACT_UNLOCK)? "sfx.door.unlock.generic" : NULL;

        /* ----- THIS SIDE ----- */
        {
                const char *dname = directions[door].name ? directions[door].name : "dir";

                if (SND_LOG_ENABLED ) {
                    log_stringf( "DoorSFX: room=%d dir=%s action=%s",
                             room->vnum, dname, act_str );
                }

                /* 1) Per-exit override */
                if ( pexit != NULL )
                {
                        const char *file = NULL;
                        int vol = 0;

                        switch ( act )
                        {
                        case DOOR_ACT_OPEN:
                                file = pexit->sfx_open;
                                vol  = ( pexit->sfx_open_vol > 0 ) ? pexit->sfx_open_vol : DEF_OPEN_VOL;
                                break;
                        case DOOR_ACT_CLOSE:
                                file = pexit->sfx_close;
                                vol  = ( pexit->sfx_close_vol > 0 ) ? pexit->sfx_close_vol : DEF_CLOSE_VOL;
                                break;
                        case DOOR_ACT_LOCK:
                                file = pexit->sfx_lock;
                                vol  = ( pexit->sfx_lock_vol > 0 ) ? pexit->sfx_lock_vol : DEF_LOCK_VOL;
                                break;
                        case DOOR_ACT_UNLOCK:
                                file = pexit->sfx_unlock;
                                vol  = ( pexit->sfx_unlock_vol > 0 ) ? pexit->sfx_unlock_vol : DEF_UNLOCK_VOL;
                                break;
                        default:
                                break;
                        }

                        if ( file && *file )
                        {
                                if (SND_LOG_ENABLED ) {
                                    log_stringf( "DoorSFX: OVERRIDE %s file=%s vol=%d room=%d",
                                             act_str, file, vol, room->vnum );
                                }
                                door_play_event_room( room, file, vol, "sfx", dname, act_str, room->vnum );
                                goto mirror_side;
                        }
                }

                /* 2) Registry fallback */
                if ( rk != NULL )
                {
                        const sound_event_def *ev = sound_event_lookup( rk );
                        int defv = ( act == DOOR_ACT_OPEN )   ? DEF_OPEN_VOL   :
                                   ( act == DOOR_ACT_CLOSE ) ? DEF_CLOSE_VOL  :
                                   ( act == DOOR_ACT_LOCK )  ? DEF_LOCK_VOL   :
                                   ( act == DOOR_ACT_UNLOCK)? DEF_UNLOCK_VOL : 50;
                        int vol = ( ev && ev->default_volume > 0 ) ? ev->default_volume : defv;
                        const char *file = ( ev && ev->files[0] && *ev->files[0] ) ? ev->files[0] : NULL;
                        const char *tag  = ( ev && ev->tag && *ev->tag ) ? ev->tag : "sfx";

                        if ( file != NULL )
                        {
                                if (SND_LOG_ENABLED ) {
                                    log_stringf( "DoorSFX: FALLBACK key=%s file=%s vol=%d room=%d",
                                             rk, file, vol, room->vnum );
                                }
                                door_play_event_room( room, file, vol, tag, dname, act_str, room->vnum );
                                goto mirror_side;
                        }

                        if (SND_LOG_ENABLED ) {
                            log_stringf( "DoorSFX: FALLBACK MISSING key=%s vol=%d room=%d",
                                     rk, vol, room->vnum );
                        }
                }
        }

mirror_side:
        /* ----- FAR SIDE (mirror) ----- */
        if ( pexit && pexit->to_room )
        {
                ROOM_INDEX_DATA *other = pexit->to_room;
                const int rev = directions[door].reverse;

                if ( rev >= 0 && rev <= 5 )
                {
                        EXIT_DATA *prev = other->exit[rev];
                        const char *dname_rev = directions[rev].name ? directions[rev].name : "dir";

                        if (SND_LOG_ENABLED ) {
                            log_stringf( "DoorSFX: mirror room=%d dir=%s action=%s",
                                     other->vnum, dname_rev, act_str );
                        }

                        /* 1) Far-side override */
                        if ( prev )
                        {
                                const char *file = NULL;
                                int vol = 0;

                                switch ( act )
                                {
                                case DOOR_ACT_OPEN:
                                        file = prev->sfx_open;
                                        vol  = ( prev->sfx_open_vol > 0 ) ? prev->sfx_open_vol : DEF_OPEN_VOL;
                                        break;
                                case DOOR_ACT_CLOSE:
                                        file = prev->sfx_close;
                                        vol  = ( prev->sfx_close_vol > 0 ) ? prev->sfx_close_vol : DEF_CLOSE_VOL;
                                        break;
                                case DOOR_ACT_LOCK:
                                        file = prev->sfx_lock;
                                        vol  = ( prev->sfx_lock_vol > 0 ) ? prev->sfx_lock_vol : DEF_LOCK_VOL;
                                        break;
                                case DOOR_ACT_UNLOCK:
                                        file = prev->sfx_unlock;
                                        vol  = ( prev->sfx_unlock_vol > 0 ) ? prev->sfx_unlock_vol : DEF_UNLOCK_VOL;
                                        break;
                                default:
                                        break;
                                }

                                if ( file && *file )
                                {
                                        if (SND_LOG_ENABLED ) {
                                            log_stringf( "DoorSFX: mirror OVERRIDE %s file=%s vol=%d room=%d",
                                                     act_str, file, vol, other->vnum );
                                        }
                                        door_play_event_room( other, file, vol, "sfx", dname_rev, act_str, other->vnum );
                                        return;
                                }
                        }

                        /* 2) Far-side fallback */
                        if ( rk != NULL )
                        {
                                const sound_event_def *ev = sound_event_lookup( rk );
                                int defv = ( act == DOOR_ACT_OPEN )   ? DEF_OPEN_VOL   :
                                           ( act == DOOR_ACT_CLOSE ) ? DEF_CLOSE_VOL  :
                                           ( act == DOOR_ACT_LOCK )  ? DEF_LOCK_VOL   :
                                           ( act == DOOR_ACT_UNLOCK)? DEF_UNLOCK_VOL : 50;
                                int vol = ( ev && ev->default_volume > 0 ) ? ev->default_volume : defv;
                                const char *file = ( ev && ev->files[0] && *ev->files[0] ) ? ev->files[0] : NULL;
                                const char *tag  = ( ev && ev->tag && *ev->tag ) ? ev->tag : "sfx";

                                if ( file != NULL )
                                {
                                        if (SND_LOG_ENABLED ) {
                                            log_stringf( "DoorSFX: mirror FALLBACK key=%s file=%s vol=%d room=%d",
                                                     rk, file, vol, other->vnum );
                                        }
                                        door_play_event_room( other, file, vol, tag, dname_rev, act_str, other->vnum );
                                        return;
                                }

                                if (SND_LOG_ENABLED ) {
                                    log_stringf( "DoorSFX: mirror FALLBACK MISSING key=%s vol=%d room=%d",
                                             rk, vol, other->vnum );
                                }
                        }
                }
        }
}


/* Play a consumption-related SFX (eat, drink, pill, quaff, smoke, smear). */
void media_play_consume_sfx_room( ROOM_INDEX_DATA *room, consume_action_t act, CHAR_DATA *actor )
{
        const sound_event_def *ev;
        const char            *rk;
        const char            *act_str;
        const char            *file;
        int                    vol;

        if ( !room )
                return;

        rk = NULL;
        act_str = NULL;

        switch ( act )
        {
            case CONSUME_ACT_EAT:    rk = "sfx.consume.eat";    act_str = "EAT";    break;
            case CONSUME_ACT_DRINK:  rk = "sfx.consume.drink";  act_str = "DRINK";  break;
            case CONSUME_ACT_PILL:   rk = "sfx.consume.pill";   act_str = "PILL";   break;
            case CONSUME_ACT_QUAFF:  rk = "sfx.consume.quaff";  act_str = "QUAFF";  break;
            case CONSUME_ACT_SMOKE:  rk = "sfx.consume.smoke";  act_str = "SMOKE";  break;
            case CONSUME_ACT_SMEAR:  rk = "sfx.consume.smear";  act_str = "SMEAR";  break;
            default: return;
        }

        ev = sound_event_lookup( rk );

        if ( !ev )
        {
                if ( SND_LOG_ENABLED )
                {
                        log_stringf( "ConsumeSFX: missing registry key=%s", rk );
                }

                return;
        }

        file = sound_event_pick_file( ev );

        if ( !file )
        {
                if ( SND_LOG_ENABLED )
                {
                        log_stringf( "ConsumeSFX: no file for registry key=%s", rk );
                }

                return;
        }

        vol = ( ev->default_volume > 0 ) ? ev->default_volume : 60;

        if ( SND_LOG_ENABLED )
        {
                log_stringf( "ConsumeSFX: action=%s file=%s vol=%d room=%d",
                             act_str, file, vol, room->vnum );
        }

        sound_play_room_file( room,
                              file,
                              vol,
                              ( ev->tag && *ev->tag ) ? ev->tag : "sfx",
                              NULL,
                              rk );
}


/* Internal: pick a file variant by weights (0 => equal weight). */
static const char *sound_pick_file(const sound_event_def *def)
{
    if (!def || !def->files[0]) return NULL;

    /* Count options */
    int n = 0; for (; n < 6 && def->files[n]; ++n) ;

    /* Sum weights (if all zero, treat as 1 each) */
    int total = 0; bool any = FALSE;
    for (int i = 0; i < n; ++i) { total += def->weights[i]; if (def->weights[i] > 0) any = TRUE; }
    if (!any) total = n; /* equal weights */

    int roll = number_range(1, UMAX(1, total));
    int acc = 0;

    for (int i = 0; i < n; ++i) {
        int w = any ? def->weights[i] : 1;
        acc += w;
        if (roll <= acc) return def->files[i];
    }
    return def->files[n-1];
}

/* Ensure default base URL is set for the profile (harmless if repeated). */
static void media_default_ensure(DESCRIPTOR_DATA *d)
{
    if (!d) return;
    GMCP_Media_Default(d, "https://www.dragons-domain.org/main/gui/custom/audio/");
}

/* Play a one-shot sound to a single descriptor, honoring master volume. */
static void sound_play_to_desc(DESCRIPTOR_DATA *d, const sound_event_def *def, int vol_override)
{
    if (!d || !d->pProtocol || !d->pProtocol->bGMCP
        || !d->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA]) return;

    const char *name = sound_pick_file(def);
    if (!name) return;

    media_default_ensure(d);

    int vol = (vol_override > 0) ? vol_override : def->default_volume;
    /* We can’t scale without a CHAR_DATA; leave raw for pure descriptors. */
    vol = URANGE(1, vol, 100);

    char opts[256];
    /* One-shots: type:"sound", tag from registry, loops from registry (usually 1).
       We do NOT set a key by default so overlapping repeats are allowed;
       for mutually-exclusive effects you can add a key later per event. */
    snprintf(opts, sizeof(opts),
             "\"type\":\"sound\",\"tag\":\"%s\",\"volume\":%d,\"loops\":%d",
             def->tag ? def->tag : "fx", media_hearing_volume(d->character, vol),
             (def->loops > 0 ? def->loops : 1));

    GMCP_Media_Play(d, name, opts);
}

/* Public: play to one player */
void sound_emit_char(CHAR_DATA *ch, const char *event_key, int vol_override)
{
    if (!ch || !ch->desc) return;

    const sound_event_def *def = sound_event_lookup(event_key);
    if (!def) return;

    int vol = (vol_override > 0) ? vol_override : def->default_volume;
    vol = media_apply_volume(vol, ch, def->tag, "sound");
    if (vol <= 0) return;

    /* Clone def for this call so we can pass the scaled volume cleanly */
    sound_event_def tmp = *def;
    tmp.default_volume = vol;

    sound_play_to_desc(ch->desc, &tmp, -1);
}

/*
 * Play the area-reset notification to one player.
 *
 * The area may override the registry file with reset_sound. The sound is
 * always routed through the notify category, so the player's master and
 * notification-volume settings are respected.
 */
void media_notify_area_reset(CHAR_DATA *ch, AREA_DATA *area)
{
        const sound_event_def *ev;
        const char *file;
        int volume;
        char opts[256];

        if (!ch || IS_NPC(ch) || !area || !ch->desc || !ch->desc->pProtocol)
                return;

        if (!ch->pcdata || !ch->pcdata->snd_enabled)
                return;

        if (!ch->desc->pProtocol->bGMCP
        ||  !ch->desc->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA]
        ||  ch->desc->pProtocol->MediaSuppress)
                return;

        /*
         * An explicit zero disables reset notifications for this area.
         */
        if (area->reset_sound_volume == 0)
                return;

        ev = sound_event_lookup("notify.area.reset");

        /*
         * Prefer the area's filename. Otherwise use the registry default.
         */
        if (area->reset_sound && area->reset_sound[0] != '\0')
                file = area->reset_sound;
        else
                file = sound_event_pick_file(ev);

        if (!file || file[0] == '\0')
                return;

        /*
         * Prefer the area's volume. Otherwise use the registry default.
         */
        if (area->reset_sound_volume > 0)
                volume = area->reset_sound_volume;
        else if (ev && ev->default_volume > 0)
                volume = ev->default_volume;
        else
                volume = 60;

        /*
         * Apply the player's master and notification sliders.
         */
        volume = media_apply_volume(volume, ch, "notify", "sound");

        if (volume <= 0)
                return;

        /*
         * Ensure relative filenames resolve beneath the configured media URL.
         */
        media_default_ensure(ch->desc);

        snprintf(opts, sizeof(opts),
                 "\"type\":\"sound\",\"tag\":\"notify\","
                 "\"volume\":%d,\"loops\":1",
                 media_hearing_volume(ch, volume));

        GMCP_Media_Play(ch->desc, file, opts);
}

/* Public: play to everyone in a room (except optional 'except') */
void sound_emit_room(ROOM_INDEX_DATA *room, const char *event_key, int vol_override, CHAR_DATA *except)
{
    if (!room) return;

    const sound_event_def *def = sound_event_lookup(event_key);
    if (!def) return;

    for (CHAR_DATA *to = room->people; to; to = to->next_in_room) {
        if (!to->desc || to == except) continue;

        int vol = (vol_override > 0) ? vol_override : def->default_volume;
        vol = media_apply_volume(vol, to, def->tag, "sound");
        if (vol <= 0) continue;

        sound_event_def tmp = *def;
        tmp.default_volume = vol;

        sound_play_to_desc(to->desc, &tmp, -1);
    }
}

void media_env_refresh( CHAR_DATA *ch, ROOM_INDEX_DATA *room, bool force )
{
        protocol_t              *proto;
        const char              *area_name = NULL;
        const char              *room_name = NULL;
        const char              *sect_name = NULL;
        int                      area_vol = 0;
        int                      room_vol = 0;
        int                      sect_vol = 0;

#define KEY_AREA_A      "dd.ambient.area.A"
#define KEY_AREA_B      "dd.ambient.area.B"
#define KEY_ROOM_A      "dd.ambient.room.A"
#define KEY_ROOM_B      "dd.ambient.room.B"
#define KEY_SECT_A      "dd.ambient.sector.A"
#define KEY_SECT_B      "dd.ambient.sector.B"
#define AMBIENT_FADE    2000

        if ( !ch || !room || !ch->desc || !ch->desc->pProtocol )
                return;

        proto = ch->desc->pProtocol;

        if ( !proto->bGMCP || !proto->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA] )
                return;

        if ( proto->MediaSuppress )
                return;

        GMCP_Media_Default( ch->desc, "https://www.dragons-domain.org/main/gui/custom/audio/" );

        if ( room->area && room->area->ambient_sound && *room->area->ambient_sound
        &&   room->area->ambient_volume > 0 )
        {
                area_name = room->area->ambient_sound;
                area_vol = URANGE( 1, room->area->ambient_volume, 100 );
                area_vol = media_apply_volume( area_vol, ch, "environment", "ambient" );

                if ( area_vol <= 0 )
                        area_name = NULL;
        }

        if ( room->ambient_sound && *room->ambient_sound && room->ambient_volume > 0 )
        {
                room_name = room->ambient_sound;
                room_vol = URANGE( 1, room->ambient_volume, 100 );
                room_vol = media_apply_volume( room_vol, ch, "environment", "ambient" );

                if ( room_vol <= 0 )
                        room_name = NULL;
        }

        if ( !room_name && !area_name )
        {
                const sector_ambience_t *sa;

                sa = sector_ambience_for( room->sector_type );

                if ( sa && sa->name && *sa->name && sa->volume > 0 )
                {
                        sect_name = sa->name;
                        sect_vol = URANGE( 1, sa->volume, 100 );
                        sect_vol = media_apply_volume( sect_vol, ch, "environment", "ambient" );

                        if ( sect_vol <= 0 )
                                sect_name = NULL;
                }
        }

        if ( room_name )
        {
                bool changed;
                const char *new_key;
                const char *old_key;

                new_key = proto->MediaRoomFlip ? KEY_ROOM_B : KEY_ROOM_A;
                old_key = proto->MediaRoomFlip ? KEY_ROOM_A : KEY_ROOM_B;

                changed = force
                       || !proto->MediaRoomActive
                       || !proto->MediaRoomName
                       || str_cmp( room_name, proto->MediaRoomName )
                       || proto->MediaRoomVol != room_vol;

                if ( changed )
                {
                        char opts[256];
                        char stop[192];

                        snprintf( opts, sizeof(opts),
                                  "\"type\":\"music\",\"tag\":\"environment\",\"key\":\"%s\","
                                  "\"volume\":%d,\"loops\":-1,\"continue\":true,\"fadein\":%d",
                                  new_key, media_hearing_volume(ch, room_vol), AMBIENT_FADE );
                        GMCP_Media_Play( ch->desc, room_name, opts );
                        media_heartbeat_arm(proto);

                        if ( proto->MediaRoomActive )
                        {
                                snprintf( stop, sizeof(stop),
                                          "\"key\":\"%s\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":%d",
                                          old_key, AMBIENT_FADE );
                                GMCP_Media_Stop( ch->desc, stop );
                        }

                        if ( proto->MediaRoomName )
                                free_string( proto->MediaRoomName );

                        proto->MediaRoomName = str_dup( room_name );
                        proto->MediaRoomVol = room_vol;
                        proto->MediaRoomActive = TRUE;
                        proto->MediaRoomFlip = !proto->MediaRoomFlip;
                }

                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_AREA_A "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );
                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_AREA_B "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );
                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_SECT_A "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );
                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_SECT_B "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );
        }
        else
        {
                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_ROOM_A "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );
                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_ROOM_B "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );

                if ( proto->MediaRoomName )
                {
                        free_string( proto->MediaRoomName );
                        proto->MediaRoomName = NULL;
                }

                proto->MediaRoomVol = 0;
                proto->MediaRoomActive = FALSE;
        }

        if ( !room_name && area_name )
        {
                bool changed;
                const char *new_key;
                const char *old_key;

                new_key = proto->MediaAreaFlip ? KEY_AREA_B : KEY_AREA_A;
                old_key = proto->MediaAreaFlip ? KEY_AREA_A : KEY_AREA_B;

                changed = force
                       || !proto->MediaAreaActive
                       || !proto->MediaAreaName
                       || str_cmp( area_name, proto->MediaAreaName )
                       || proto->MediaAreaVol != area_vol;

                if ( changed )
                {
                        char opts[256];
                        char stop[192];

                        snprintf( opts, sizeof(opts),
                                  "\"type\":\"music\",\"tag\":\"environment\",\"key\":\"%s\","
                                  "\"volume\":%d,\"loops\":-1,\"continue\":true,\"fadein\":%d",
                                  new_key, media_hearing_volume(ch, area_vol), AMBIENT_FADE );
                        GMCP_Media_Play( ch->desc, area_name, opts );
                        media_heartbeat_arm(proto);

                        if ( proto->MediaAreaActive )
                        {
                                snprintf( stop, sizeof(stop),
                                          "\"key\":\"%s\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":%d",
                                          old_key, AMBIENT_FADE );
                                GMCP_Media_Stop( ch->desc, stop );
                        }

                        if ( proto->MediaAreaName )
                                free_string( proto->MediaAreaName );

                        proto->MediaAreaName = str_dup( area_name );
                        proto->MediaAreaVol = area_vol;
                        proto->MediaAreaActive = TRUE;
                        proto->MediaAreaFlip = !proto->MediaAreaFlip;
                }

                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_SECT_A "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );
                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_SECT_B "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );
        }
        else if ( !room_name )
        {
                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_AREA_A "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );
                GMCP_Media_Stop( ch->desc, "\"key\":\"" KEY_AREA_B "\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":2000" );

                if ( proto->MediaAreaName )
                {
                        free_string( proto->MediaAreaName );
                        proto->MediaAreaName = NULL;
                }

                proto->MediaAreaVol = 0;
                proto->MediaAreaActive = FALSE;
        }

        if ( !room_name && !area_name && sect_name )
        {
                const char *new_key;
                const char *old_key;
                bool changed;

                new_key = proto->MediaSectorFlip ? KEY_SECT_B : KEY_SECT_A;
                old_key = proto->MediaSectorFlip ? KEY_SECT_A : KEY_SECT_B;

                changed = force
                       || !proto->MediaSectorActive
                       || !proto->MediaSectorName
                       || str_cmp( sect_name, proto->MediaSectorName )
                       || proto->MediaSectorVol != sect_vol;

                if ( changed )
                {
                        char opts[256];
                        char stop[192];

                        snprintf( opts, sizeof(opts),
                                  "\"type\":\"music\",\"tag\":\"environment\",\"key\":\"%s\","
                                  "\"volume\":%d,\"loops\":-1,\"continue\":true,\"fadein\":%d",
                                  new_key, media_hearing_volume(ch, sect_vol), AMBIENT_FADE );
                        GMCP_Media_Play( ch->desc, sect_name, opts );
                        media_heartbeat_arm(proto);

                        if ( proto->MediaSectorActive )
                        {
                                snprintf( stop, sizeof(stop),
                                          "\"key\":\"%s\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":%d",
                                          old_key, AMBIENT_FADE );
                                GMCP_Media_Stop( ch->desc, stop );
                        }

                        if ( proto->MediaSectorName )
                                free_string( proto->MediaSectorName );

                        proto->MediaSectorName = str_dup( sect_name );
                        proto->MediaSectorVol = sect_vol;
                        proto->MediaSectorActive = TRUE;
                        proto->MediaSectorFlip = !proto->MediaSectorFlip;
                }
        }

        if ( ch->pcdata && ch->pcdata->snd_enabled && ch->pcdata->snd_env > 0 )
                update_weather_for_char( ch );

#undef KEY_AREA_A
#undef KEY_AREA_B
#undef KEY_ROOM_A
#undef KEY_ROOM_B
#undef KEY_SECT_A
#undef KEY_SECT_B
#undef AMBIENT_FADE
}

/*
 * Dedicated looping music layer.
 *
 * This layer is independent from environmental ambience. Ambient and music
 * may therefore play simultaneously.
 *
 * Music selection precedence:
 *
 *     1. Room music, when defined with a positive volume.
 *     2. Area music, when defined with a positive volume.
 *     3. Silence.
 *
 * A/B keys allow smooth crossfading without replacing the incoming track
 * before it has had time to fade in.
 */
#define MEDIA_MUSIC_KEY_A "dd.music.A"
#define MEDIA_MUSIC_KEY_B "dd.music.B"
#define MEDIA_MUSIC_FADE  2000

/*
 * Clear only the server-side cached music state.
 *
 * This does not itself send a Client.Media.Stop message.
 */
static void media_music_state_clear(protocol_t *proto)
{
        if (!proto)
                return;

        if (proto->MediaMusicName)
        {
                free_string(proto->MediaMusicName);
                proto->MediaMusicName = NULL;
        }

        proto->MediaMusicVol = 0;
        proto->MediaMusicActive = FALSE;
}

/*
 * Stop both possible music crossfade keys and clear the cache.
 *
 * Stopping both keys is intentional. It leaves no stale A or B track behind
 * after toggling music off, changing master sound state, or moving to a
 * location with no defined music.
 */
static void media_music_stop(CHAR_DATA *ch, int fadeout)
{
        protocol_t *proto;
        char        opts[192];

        if (!ch || !ch->desc || !ch->desc->pProtocol)
                return;

        proto = ch->desc->pProtocol;

        fadeout = URANGE(0, fadeout, 10000);

        if (proto->bGMCP
        &&  proto->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA])
        {
                snprintf(opts, sizeof(opts),
                         "\"key\":\"%s\",\"type\":\"music\","
                         "\"fadeaway\":true,\"fadeout\":%d",
                         MEDIA_MUSIC_KEY_A,
                         fadeout);
                GMCP_Media_Stop(ch->desc, opts);

                snprintf(opts, sizeof(opts),
                         "\"key\":\"%s\",\"type\":\"music\","
                         "\"fadeaway\":true,\"fadeout\":%d",
                         MEDIA_MUSIC_KEY_B,
                         fadeout);
                GMCP_Media_Stop(ch->desc, opts);
        }

        media_music_state_clear(proto);
}

/*
 * Resolve and publish the desired music loop for one player.
 */
void media_music_refresh(CHAR_DATA *ch, ROOM_INDEX_DATA *room, bool force)
{
        protocol_t *proto;
        const char *music_name;
        const char *new_key;
        const char *old_key;
        int         music_vol;
        bool        changed;
        char        opts[256];
        char        stop[192];

        if (!ch || !room || !ch->desc || !ch->desc->pProtocol)
                return;

        if (IS_NPC(ch))
                return;

        proto = ch->desc->pProtocol;

        if (!proto->bGMCP
        ||  !proto->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA])
                return;

        if (proto->MediaSuppress)
                return;

        /*
         * The master setting and music setting are both applied by
         * media_apply_volume(). No Play message will be sent when either
         * setting is zero.
         */
        music_name = NULL;
        music_vol = 0;

        /*
         * Room music has precedence over area music.
         */
        if (room->music_sound
        &&  *room->music_sound
        &&  room->music_volume > 0)
        {
                music_name = room->music_sound;
                music_vol = URANGE(1, room->music_volume, 100);
        }
        else if (room->area
        &&       room->area->music_sound
        &&       *room->area->music_sound
        &&       room->area->music_volume > 0)
        {
                music_name = room->area->music_sound;
                music_vol = URANGE(1, room->area->music_volume, 100);
        }

        if (music_name)
        {
                /*
                 * type="music" selects the player's snd_music slider in
                 * media_apply_volume().
                 */
                music_vol = media_apply_volume(music_vol,
                                               ch,
                                               "music",
                                               "music");

                if (music_vol <= 0)
                        music_name = NULL;
        }

        /*
         * Nothing is wanted here, or the player has muted music.
         */
        if (!music_name)
        {
                if (proto->MediaMusicActive || proto->MediaMusicName)
                        media_music_stop(ch, MEDIA_MUSIC_FADE);

                return;
        }

        GMCP_Media_Default(
                ch->desc,
                "https://www.dragons-domain.org/main/gui/custom/audio/");

        changed = force
               || !proto->MediaMusicActive
               || !proto->MediaMusicName
               || str_cmp(music_name, proto->MediaMusicName)
               || proto->MediaMusicVol != music_vol;

        if (!changed)
                return;

        /*
         * Select the unused A/B key for the incoming track.
         */
        new_key = proto->MediaMusicFlip
                ? MEDIA_MUSIC_KEY_B
                : MEDIA_MUSIC_KEY_A;

        old_key = proto->MediaMusicFlip
                ? MEDIA_MUSIC_KEY_A
                : MEDIA_MUSIC_KEY_B;

        /*
         * Begin the incoming track first so the old and new music overlap
         * during the fade.
         */
        snprintf(opts, sizeof(opts),
                 "\"type\":\"music\",\"tag\":\"music\",\"key\":\"%s\","
                 "\"volume\":%d,\"loops\":-1,\"continue\":true,"
                 "\"fadein\":%d",
                 new_key,
                 media_hearing_volume(ch, music_vol),
                 MEDIA_MUSIC_FADE);

        if (SND_LOG_ENABLED ) {
            log_stringf("Music GMCP Play: name=%s opts=%s",
            music_name,
            opts);
        }

        GMCP_Media_Play(ch->desc, music_name, opts);
        media_heartbeat_arm(proto);

        /*
         * Fade the outgoing key only when a previous music track was active.
         */
        if (proto->MediaMusicActive)
        {
                snprintf(stop, sizeof(stop),
                         "\"key\":\"%s\",\"type\":\"music\","
                         "\"fadeaway\":true,\"fadeout\":%d",
                         old_key,
                         MEDIA_MUSIC_FADE);

                GMCP_Media_Stop(ch->desc, stop);
        }

        /*
         * Update the descriptor cache after publishing the new state.
         */
        if (proto->MediaMusicName)
                free_string(proto->MediaMusicName);

        proto->MediaMusicName = str_dup(music_name);
        proto->MediaMusicVol = music_vol;
        proto->MediaMusicActive = TRUE;
        proto->MediaMusicFlip = !proto->MediaMusicFlip;

        if (SND_LOG_ENABLED)
        {
                log_stringf("Music: player=%s file=%s volume=%d key=%s",
                            ch->name,
                            music_name,
                            music_vol,
                            new_key);
        }
}

/* ---- Level-up sound broadcast via registry -------------------------------- */

static const char *snd_pick_from_event(const sound_event_def *ev)
{
    int i, n = 0, total = 0;
    if (!ev) return NULL;

    /* Count valid files and sum positive weights */
    for (i = 0; i < 6 && ev->files[i]; ++i) {
        ++n;
        if (ev->weights[i] > 0) total += ev->weights[i];
    }
    if (n == 0) return NULL;

    if (total <= 0) {
        /* No weights -> uniform choice */
        int idx = number_range(0, n - 1);
        return ev->files[idx];
    } else {
        /* Weighted choice */
        int roll = number_range(1, total), acc = 0;
        for (i = 0; i < n; ++i) {
            int w = (ev->weights[i] > 0 ? ev->weights[i] : 0);
            acc += w;
            if (roll <= acc) return ev->files[i];
        }
        return ev->files[0]; /* fallback */
    }
}


void media_notify_levelup( CHAR_DATA *who )
{
    const sound_event_def *ev = sound_event_lookup("notify.levelup");
    const char *name = ev ? snd_pick_from_event(ev) : NULL;
    if (!name) return;

    /* 1) Optional: play to the levelling player as well */
    if (who && who->desc && who->desc->pProtocol
        && who->desc->pProtocol->bGMCP
        && who->desc->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA]
        && !who->desc->pProtocol->MediaSuppress
        && who->pcdata && who->pcdata->snd_enabled)
    {
        int vol = media_hearing_volume(who, media_apply_master_volume(ev->default_volume, who));
        if (vol > 0) {
            GMCP_Media_Default(who->desc, "https://www.dragons-domain.org/main/gui/custom/audio/");
            /* one-shot sound; tag is ev->tag (e.g., "notify") */
            char opts[192];
            snprintf(opts, sizeof(opts),
                     "\"type\":\"sound\",\"tag\":\"%s\",\"key\":\"dd.notify.levelup\","
                     "\"volume\":%d,\"priority\":80",
                     (ev->tag ? ev->tag : "notify"), vol);
            GMCP_Media_Play(who->desc, name, opts);
        }
    }

    /* 2) Broadcast to everyone who would receive INFO per talk_channel rules */
    {
        DESCRIPTOR_DATA *d;
        for (d = descriptor_list; d; d = d->next)
        {
            if (d->connected != CON_PLAYING) continue;
            if (!d->character)               continue;
            if (d->character == who)         continue; /* mirror talk_channel: skip sender */

            CHAR_DATA *vch = d->character;
            CHAR_DATA *och = d->original ? d->original : d->character;

            if (!receives_channel_info(och))                       continue;
            if (!d->pProtocol || !d->pProtocol->bGMCP)             continue;
            if (!d->pProtocol->bGMCPSupport[GMCP_SUPPORT_CLIENT_MEDIA]) continue;
            if (d->pProtocol->MediaSuppress)                        continue;
            if (!vch->pcdata || !vch->pcdata->snd_enabled)         continue;

            {
                int vol = media_hearing_volume(vch, media_apply_master_volume(ev->default_volume, vch));
                if (vol <= 0) continue;

                GMCP_Media_Default(d, "https://www.dragons-domain.org/main/gui/custom/audio/");
                char opts[192];
                snprintf(opts, sizeof(opts),
                         "\"type\":\"sound\",\"tag\":\"%s\",\"key\":\"dd.notify.levelup\","
                         "\"volume\":%d,\"priority\":80",
                         (ev->tag ? ev->tag : "notify"), vol);
                GMCP_Media_Play(d, name, opts);
            }
        }
    }
}


/* Player sound configuration (sconfig) */
static void set_sound_options(CHAR_DATA *ch, char *argument)
{
    char arg1[MAX_INPUT_LENGTH], arg2[MAX_INPUT_LENGTH];

    if (IS_NPC(ch))
        return;

        /* All-zero volumes are valid; load_char_obj already sets defaults. */

    argument = one_argument(argument, arg1);
    argument = one_argument(argument, arg2);

    /* No args or 'status' -> show current settings */
    if (arg1[0] == '\0' || !str_cmp(arg1, "status"))
    {
        send_to_char("<14>[<0> <15>Keyword<0>  <14>]<0> <15>Option<0>\n\r-------------------\n\r", ch);

        send_to_char( ch->pcdata->snd_enabled
            ? "<6>[<40>+<0><556>SOUND<0>    <6>]<0> Sound is on.\n\r"
            : "<6>[<196>-<0><246>sound<0>    <6>]<0> Sound is off.\n\r", ch );

        const int master = URANGE(0, ch->pcdata->snd_master, 100);
        const bool snd_on = (ch->pcdata->snd_enabled && master > 0);

        const int v_env    = URANGE(0, ch->pcdata->snd_env,    100);
        const int v_music  = URANGE(0, ch->pcdata->snd_music,  100);
        const int v_foley  = URANGE(0, ch->pcdata->snd_foley,  100);
        const int v_sfx    = URANGE(0, ch->pcdata->snd_sfx,    100);
        const int v_ui     = URANGE(0, ch->pcdata->snd_ui,     100);
        const int v_notify = URANGE(0, ch->pcdata->snd_notify, 100);

        const bool on_env    = snd_on && v_env    > 0;
        const bool on_music  = snd_on && v_music  > 0;
        const bool on_foley  = snd_on && v_foley  > 0;
        const bool on_sfx    = snd_on && v_sfx    > 0;
        const bool on_ui     = snd_on && v_ui     > 0;
        const bool on_notify = snd_on && v_notify > 0;

        char line[MAX_STRING_LENGTH];

        sprintf(line, "<6>[<40>+<0><556>MASTER<0>   <6>]<0> Master volume:      {W%3d{x\n\r", master);
        send_to_char(line, ch);

        if (on_env)
            sprintf(line, "<6>[<40>+<0><556>AMBIENT<0>  <6>]<0> Environment volume: {W%3d{x\n\r", v_env);
        else
            sprintf(line, "<6>[<196>-<0><246>ambient<0>  <6>]<0> Ambient sound is off.\n\r");
        send_to_char(line, ch);

        if (on_music)
            sprintf(line, "<6>[<40>+<0><556>MUSIC<0>    <6>]<0> Music volume:       {W%3d{x\n\r", v_music);
        else
            sprintf(line, "<6>[<196>-<0><246>music<0>    <6>]<0> Music is off.\n\r");
        send_to_char(line, ch);

        if (on_foley)
            sprintf(line, "<6>[<40>+<0><556>FOLEY<0>    <6>]<0> Foley volume:       {W%3d{x\n\r", v_foley);
        else
            sprintf(line, "<6>[<196>-<0><246>foley<0>    <6>]<0> Foley is off.\n\r");
        send_to_char(line, ch);

        if (on_sfx)
            sprintf(line, "<6>[<40>+<0><556>SFX<0>      <6>]<0> SFX volume:         {W%3d{x\n\r", v_sfx);
        else
            sprintf(line, "<6>[<196>-<0><246>sfx<0>      <6>]<0> SFX is off.\n\r");
        send_to_char(line, ch);

        if (on_sfx && ch->pcdata->snd_tinnitus > 0)
            sprintf(line, "<6>[<40>+<0><556>TINNITUS<0> <6>]<0> Ringing volume:     {W%3d{x\n\r", ch->pcdata->snd_tinnitus);
        else
            sprintf(line, "<6>[<196>-<0><246>tinnitus<0> <6>]<0> Ringing is off.\n\r");
        send_to_char(line, ch);

        if (on_ui)
            sprintf(line, "<6>[<40>+<0><556>UI<0>       <6>]<0> UI volume:          {W%3d{x\n\r", v_ui);
        else
            sprintf(line, "<6>[<196>-<0><246>ui<0>       <6>]<0> UI sounds are off.\n\r");
        send_to_char(line, ch);

        if (on_notify)
            sprintf(line, "<6>[<40>+<0><556>NOTIFY<0>   <6>]<0> Notifications:      {W%3d{x\n\r", v_notify);
        else
            sprintf(line, "<6>[<196>-<0><246>notify<0>   <6>]<0> Notification sounds are off.\n\r");
        send_to_char(line, ch);

        send_to_char("\n\rShortcuts: +sound/-sound, +ambient/-ambient, +music/-music, +sfx/-sfx, +tinnitus/-tinnitus, +foley/-foley, +notify/-notify\n\r", ch);
        send_to_char("Setters:   master/ambient/music/foley/sfx/tinnitus/ui/notify <<0..100>\n\r", ch);
        return;
    }

    /* +sound / -sound toggles */
    if (arg1[0] == '+' || arg1[0] == '-')
    {
        bool set = (arg1[0] == '+');

        if (!str_cmp(arg1+1, "sound"))
        {
            ch->pcdata->snd_enabled = set ? TRUE : FALSE;

            if (!set)
                    sfx_queue_clear(ch->desc);

            if (!set && ch->desc && ch->desc->pProtocol && ch->desc->pProtocol->bGMCP)
            {
                /* Fade everything out politely if turning sound off */
                GMCP_Media_Stop(ch->desc, "\"fadeaway\":true,\"fadeout\":800");

                /* ALSO clear all cached media state so +sound will fully republish */
                {
                    protocol_t *p = ch->desc->pProtocol;

                    /* Weather */
                    if (p->MediaWeatherName) { free_string(p->MediaWeatherName); }
                    p->MediaWeatherName   = NULL;
                    p->MediaWeatherVol    = 0;
                    p->MediaWeatherActive = FALSE;

                    /* Sector (A/B lane) */
                    if (p->MediaSectorName) { free_string((char*)p->MediaSectorName); }
                    p->MediaSectorName   = NULL;
                    p->MediaSectorVol    = 0;
                    p->MediaSectorActive = FALSE;
                    /* keep flip state or reset as you prefer; resetting is fine: */
                    p->MediaSectorFlip   = FALSE;

                    /* Room */
                    if (p->MediaRoomName) { free_string((char*)p->MediaRoomName); }
                    p->MediaRoomName   = NULL;
                    p->MediaRoomVol    = 0;
                    p->MediaRoomActive = FALSE;

                    /* Area */
                    if (p->MediaAreaName) { free_string((char*)p->MediaAreaName); }
                    p->MediaAreaName   = NULL;
                    p->MediaAreaVol    = 0;
                    p->MediaAreaActive = FALSE;

                    /*
                     * Dedicated music lane.
                     */
                    if (p->MediaMusicName)
                    {
                        free_string(p->MediaMusicName);
                        p->MediaMusicName = NULL;
                    }

                    p->MediaMusicVol = 0;
                    p->MediaMusicActive = FALSE;
                    p->MediaMusicFlip = FALSE;
                }
            }

            if (set && ch->desc && ch->desc->pProtocol && ch->desc->pProtocol->bGMCP)
            {
                /* Force a full re-assert when turning sound back on */
                ch->desc->pProtocol->MediaSuppress = FALSE;

                media_env_refresh(ch, ch->in_room, TRUE);
                media_music_refresh(ch, ch->in_room, TRUE);
                update_weather_for_char(ch);
            }

            send_to_char(set ? "Sound is now {GON{x.\n\r" : "Sound is now {ROFF{x.\n\r", ch);
            return;
        }
        else if (!str_cmp(arg1+1, "ambient"))
        {
            if (set)
            {
                if (!ch->pcdata->snd_enabled)
                {
                    send_to_char("Not while sound is {ROFF{x.\n\r", ch);
                    return;
                }

                if (ch->pcdata->snd_env == 0)
                    ch->pcdata->snd_env = SND_DEF_ENV;

                if (ch->pcdata->snd_enabled && ch->desc && ch->desc->pProtocol && ch->desc->pProtocol->bGMCP)
                {
                    media_env_refresh(ch, ch->in_room, TRUE);
                    update_weather_for_char(ch);
                }

                send_to_char("Ambient/environment sound is now {GON{x.\n\r", ch);
                if ( SND_LOG_ENABLED) { log_stringf("WeatherSFX: reassert after sconfig for %s", ch->name); }
            }
            else
            {
                ch->pcdata->snd_env = 0;

                if (ch->desc && ch->desc->pProtocol && ch->desc->pProtocol->bGMCP)
                {
                    /* Stop ambient lanes (room/area/sector/weather) */
                    GMCP_Media_Stop(ch->desc, "\"key\":\"dd.ambient.room\",\"type\":\"ambient\",\"fadeaway\":true,\"fadeout\":700");
                    GMCP_Media_Stop(ch->desc, "\"key\":\"dd.ambient.area\",\"type\":\"ambient\",\"fadeaway\":true,\"fadeout\":700");
                    GMCP_Media_Stop(ch->desc, "\"key\":\"dd.ambient.sector.A\",\"type\":\"ambient\",\"fadeaway\":true,\"fadeout\":700");
                    GMCP_Media_Stop(ch->desc, "\"key\":\"dd.ambient.sector.B\",\"type\":\"ambient\",\"fadeaway\":true,\"fadeout\":700");
                    GMCP_Media_Stop(ch->desc, "\"key\":\"dd.ambient.weather\",\"type\":\"music\",\"fadeaway\":true,\"fadeout\":700");
                    media_env_refresh(ch, ch->in_room, TRUE);

                    /* ALSO clear our weather cache so a later toggle ON will republish */
                    {
                        protocol_t *p = ch->desc->pProtocol;
                        if (p)
                        {
                            if (p->MediaWeatherName) { free_string(p->MediaWeatherName); }
                            p->MediaWeatherName   = NULL;
                            p->MediaWeatherVol    = 0;
                            p->MediaWeatherActive = FALSE;
                        }
                    }
                }
                send_to_char("Ambient/environment sound is now {ROFF{x.\n\r", ch);
            }
            return;
        }
        else if (!str_cmp(arg1 + 1, "music"))
        {
            if (set)
            {
                if (!ch->pcdata->snd_enabled)
                {
                    send_to_char("Not while sound is {ROFF{x.\n\r", ch);
                    return;
                }

                if (ch->pcdata->snd_music == 0)
                    ch->pcdata->snd_music = SND_DEF_MUSIC;

                if (ch->desc
                &&  ch->desc->pProtocol
                &&  ch->desc->pProtocol->bGMCP)
                {
                    media_music_refresh(ch, ch->in_room, TRUE);
                }

                send_to_char("Music is now {GON{x.\n\r", ch);
            }
            else
            {
                ch->pcdata->snd_music = 0;

                if (ch->desc
                &&  ch->desc->pProtocol
                &&  ch->desc->pProtocol->bGMCP)
                {
                    media_music_stop(ch, 700);
                }

                send_to_char("Music is now {ROFF{x.\n\r", ch);
            }

            return;
        }
        else if (!str_cmp(arg1+1, "notify"))
        {
            if (set)
            {
                if (!ch->pcdata->snd_enabled)
                {
                    send_to_char("Not while sound is {ROFF{x.\n\r", ch);
                    return;
                }

                if (ch->pcdata->snd_notify == 0)
                    ch->pcdata->snd_notify = SND_DEF_NOTIFY;
                send_to_char("Notifications are now {GON{x.\n\r", ch);
            }
            else
            {
                ch->pcdata->snd_notify = 0;
                send_to_char("Notifications are now {ROFF{x.\n\r", ch);
            }
            return;
        }
        else if (!str_cmp(arg1+1, "sfx"))
        {
            if (set)
            {
                if (!ch->pcdata->snd_enabled)
                {
                    send_to_char("Not while sound is {ROFF{x.\n\r", ch);
                    return;
                }

                if (ch->pcdata->snd_sfx == 0)
                    ch->pcdata->snd_sfx = SND_DEF_SFX;
                send_to_char("Sfx are now {GON{x.\n\r", ch);
            }
            else
            {
                ch->pcdata->snd_sfx = 0;
                sfx_queue_mute(ch->desc, FALSE);
                send_to_char("Sfx are now {ROFF{x.\n\r", ch);
            }
            return;
        }
        else if (!str_cmp(arg1+1, "tinnitus"))
        {
            if (!set)
                ch->pcdata->snd_tinnitus = 0;
            else if (!ch->pcdata->snd_tinnitus)
                ch->pcdata->snd_tinnitus = SND_DEF_TINNITUS;
            send_to_char(set ? "Ringing is enabled when sound and SFX are on.\n\r"
                             : "Ringing is off. Other sounds still fade when you go deaf.\n\r", ch);
            return;
        }
        else if (!str_cmp(arg1+1, "foley"))
        {
            if (set)
            {
                if (!ch->pcdata->snd_enabled)
                {
                    send_to_char("Not while sound is {ROFF{x.\n\r", ch);
                    return;
                }

                if (ch->pcdata->snd_foley == 0)
                    ch->pcdata->snd_foley = SND_DEF_FOLEY;

                send_to_char("Foley is now {GON{x.\n\r", ch);
            }
            else
            {
                ch->pcdata->snd_foley = 0;
                sfx_queue_mute(ch->desc, TRUE);
                send_to_char("Foley is now {ROFF{x.\n\r", ch);
            }
            return;
        }

        send_to_char("Use +sound/-sound, +ambient/-ambient, +music/-music, +sfx/-sfx, +tinnitus/-tinnitus, +foley/-foley or +notify/-notify.\n\r", ch);
        return;
    }

    /* value setters */
    {
        int *slot = NULL;
        const char *which = arg1;

        if      (!str_cmp(arg1, "master"))   slot = &ch->pcdata->snd_master;
        else if (!str_cmp(arg1, "ambient") || !str_cmp(arg1, "env") || !str_cmp(arg1, "ambience")) slot = &ch->pcdata->snd_env;
        else if (!str_cmp(arg1, "music"))    slot = &ch->pcdata->snd_music;
        else if (!str_cmp(arg1, "foley"))    slot = &ch->pcdata->snd_foley;
        else if (!str_cmp(arg1, "sfx"))      slot = &ch->pcdata->snd_sfx;
        else if (!str_cmp(arg1, "tinnitus")) slot = &ch->pcdata->snd_tinnitus;
        else if (!str_cmp(arg1, "ui"))       slot = &ch->pcdata->snd_ui;
        else if (!str_cmp(arg1, "notify"))   slot = &ch->pcdata->snd_notify;

        if (!slot)
        {
            send_to_char("Syntax:\n\r", ch);
            send_to_char("  sconfig status\n\r", ch);
            send_to_char("  +sound    | -sound\n\r", ch);
            send_to_char("  +ambient  | -ambient\n\r", ch);
            send_to_char("  +music    | -music\n\r", ch);
            send_to_char("  +notify   | -notify\n\r", ch);
            send_to_char("  +foley    | -foley\n\r", ch);
            send_to_char("  +tinnitus | -tinnitus\n\r", ch);
            send_to_char("  +sfx      | -sfx\n\r", ch);
            send_to_char("  master/ambient/music/foley/sfx/tinnitus/ui/notify <<0..100>\n\r", ch);
            return;
        }

        if (arg2[0] == '\0')
        {
            char buf[MAX_STRING_LENGTH];
            sprintf(buf, "%s is currently {W%3d{x.\n\r", which, URANGE(0, *slot, 100));
            send_to_char(buf, ch);
            return;
        }

        *slot = URANGE(0, atoi(arg2), 100);
        if (*slot == 0)
        {
                if (slot == &ch->pcdata->snd_sfx)
                        sfx_queue_mute(ch->desc, FALSE);
                else if (slot == &ch->pcdata->snd_foley)
                        sfx_queue_mute(ch->desc, TRUE);
        }

        {
            char buf[MAX_STRING_LENGTH];
            sprintf(buf, "%s set to {W%3d{x.\n\r", which, *slot);
            send_to_char(buf, ch);
        }

        if (!ch->pcdata->snd_enabled || ch->pcdata->snd_master == 0)
        {
                sfx_queue_clear(ch->desc);
                if (ch->desc && ch->desc->pProtocol && ch->desc->pProtocol->bGMCP)
                        GMCP_Media_Stop(ch->desc, "\"fadeaway\":true,\"fadeout\":800");
                return;
        }

        if ((slot == &ch->pcdata->snd_env)
        &&  ch->desc
        &&  ch->desc->pProtocol
        &&  ch->desc->pProtocol->bGMCP)
        {
            if (*slot == 0)
            {
                /* Turning ambient down to 0 -> stop ambient AND weather */
                GMCP_Media_Stop(
                        ch->desc,
                        "\"key\":\"dd.ambient.room.A\",\"type\":\"music\","
                        "\"fadeaway\":true,\"fadeout\":700");

                GMCP_Media_Stop(
                        ch->desc,
                        "\"key\":\"dd.ambient.room.B\",\"type\":\"music\","
                        "\"fadeaway\":true,\"fadeout\":700");

                GMCP_Media_Stop(
                        ch->desc,
                        "\"key\":\"dd.ambient.area.A\",\"type\":\"music\","
                        "\"fadeaway\":true,\"fadeout\":700");

                GMCP_Media_Stop(
                        ch->desc,
                        "\"key\":\"dd.ambient.area.B\",\"type\":\"music\","
                        "\"fadeaway\":true,\"fadeout\":700");

                GMCP_Media_Stop(
                        ch->desc,
                        "\"key\":\"dd.ambient.sector.A\",\"type\":\"music\","
                        "\"fadeaway\":true,\"fadeout\":700");

                GMCP_Media_Stop(
                        ch->desc,
                        "\"key\":\"dd.ambient.sector.B\",\"type\":\"music\","
                        "\"fadeaway\":true,\"fadeout\":700");

                GMCP_Media_Stop(
                        ch->desc,
                        "\"key\":\"dd.ambient.weather\",\"type\":\"music\","
                        "\"fadeaway\":true,\"fadeout\":700");

                /* Clear weather cache so future ON will republish */
                {
                    protocol_t *p = ch->desc->pProtocol;

                    if (p)
                    {
                        if (p->MediaWeatherName)
                                free_string(p->MediaWeatherName);

                        p->MediaWeatherName   = NULL;
                        p->MediaWeatherVol    = 0;
                        p->MediaWeatherActive = FALSE;
                    }
                }
            }
            else
            {
                media_env_refresh(ch, ch->in_room, TRUE);
                update_weather_for_char(ch);
            }
        }

        /*
         * Apply music-volume changes immediately.
         */
        if ((slot == &ch->pcdata->snd_music)
        &&  ch->desc
        &&  ch->desc->pProtocol
        &&  ch->desc->pProtocol->bGMCP)
        {
            if (*slot == 0)
            {
                media_music_stop(ch, 700);
            }
            else
            {
                media_music_refresh(ch, ch->in_room, TRUE);
            }
        }

        /*
         * A non-zero master-volume change affects all persistent layers.
         * Recalculate and republish them immediately.
         */
        if ((slot == &ch->pcdata->snd_master)
        &&  *slot > 0
        &&  ch->desc
        &&  ch->desc->pProtocol
        &&  ch->desc->pProtocol->bGMCP)
        {
            media_env_refresh(ch, ch->in_room, TRUE);
            media_music_refresh(ch, ch->in_room, TRUE);
            update_weather_for_char(ch);
        }
    }
}

void do_sconfig(CHAR_DATA *ch, char *argument)
{
        set_sound_options(ch, argument);
        if (!IS_NPC(ch))
                media_hearing_refresh(ch->desc);
}

enum combat_sfx_audience
{
        SFX_ATTACKER = 1,
        SFX_VICTIM   = 2,
        SFX_ROOM     = 4,
        SFX_ALL      = SFX_ATTACKER | SFX_VICTIM | SFX_ROOM
};

static void sound_combat_event_sfx(CHAR_DATA *ch, CHAR_DATA *victim,
                                   const char *key, unsigned int audience,
                                   bool match_combat_text)
{
        const sound_event_def *ev;
        const char            *file;
        CHAR_DATA             *vch;

        if ( !ch || !victim || !ch->in_room || !key || !*key )
                return;

        ev = sound_event_lookup( key );

        if ( !ev )
                return;

        file = sound_event_pick_file( ev );

        if ( !file )
                return;

        for ( vch = ch->in_room->people; vch; vch = vch->next_in_room )
        {
                int vol;

                if ( !vch->desc || !vch->desc->pProtocol )
                        continue;

                if ( IS_NPC(vch) )
                        continue;

                if ( !vch->pcdata || !vch->pcdata->snd_enabled )
                        continue;

                if (match_combat_text && (vch->deleted || !IS_AWAKE(vch)))
                        continue;

                if (!(audience & (vch == ch ? SFX_ATTACKER :
                                  vch == victim ? SFX_VICTIM : SFX_ROOM)))
                        continue;

                bool foley = !str_prefix("sfx.foley.", key);
                if (foley)
                        vol = media_apply_volume( ev->default_volume, vch, "foley", "sound" );
                else
                        vol = media_apply_volume( ev->default_volume, vch, "sfx", "sfx" );

                if ( vol <= 0 )
                        continue;

                sfx_enqueue_mixed(vch->desc, file, vol, ev->tag, 1, foley);
        }
}

void sound_combat_skill_sfx(CHAR_DATA *ch, CHAR_DATA *victim, const char *key)
{
        sound_combat_event_sfx(ch, victim, key, SFX_ALL, FALSE);
}

void sound_combat_miss_sfx(CHAR_DATA *ch, CHAR_DATA *victim, bool attacker_message)
{
        unsigned int audience = SFX_VICTIM | SFX_ROOM;

        if (attacker_message)
                audience |= SFX_ATTACKER;

        sound_combat_event_sfx(ch, victim, "sfx.combat.miss", audience, TRUE);
}

void sound_combat_dodge_sfx(CHAR_DATA *ch, CHAR_DATA *victim,
                            bool attacker_message, bool victim_message)
{
        unsigned int audience = (attacker_message ? SFX_ATTACKER : 0)
                              | (victim_message ? SFX_VICTIM : 0);

        sound_combat_event_sfx(ch, victim, "sfx.combat.dodge", audience, TRUE);
}

void sound_morph_sfx( CHAR_DATA *ch )
{
        sound_combat_skill_sfx( ch, ch, "sfx.skill.morph" );
}

void sound_condition_sfx( CHAR_DATA *ch, const char *key )
{
        if ( !ch || IS_NPC(ch) || !key || !*key )
                return;

        sound_combat_skill_sfx( ch, ch, key );
}

void sound_foley_sfx( CHAR_DATA *ch, const char *key )
{
        if ( !ch || !ch->in_room || !key || !*key )
                return;

        sound_combat_skill_sfx( ch, ch, key );
}

void sound_portal_enter_sfx( CHAR_DATA *ch )
{
        sound_combat_skill_sfx( ch, ch, "sfx.portal.enter" );
}

void sound_portal_exit_sfx( CHAR_DATA *ch )
{
        sound_combat_skill_sfx( ch, ch, "sfx.portal.exit" );
}
