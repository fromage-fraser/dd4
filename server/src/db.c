/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku Mud improvments copyright (C) 1992, 1993 by Michael          *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  Envy Diku Mud improvements copyright (C) 1994 by Michael Quan, David   *
 *  Love, Guilherme 'Willie' Arnold, and Mitchell Tse.                     *
 *                                                                         *
 *  In order to use any part of this Envy Diku Mud, you must comply with   *
 *  the original Diku license in 'license.doc', the Merc license in        *
 *  'license.txt', as well as the Envy license in 'license.nvy'.           *
 *  In particular, you may not remove either of these copyright notices.   *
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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>
#include "merc.h"
#include "exploration.h"
#include "sound.h"
#include "layout.h"
#include "map_sync.h"

#if !defined(macintosh)
extern int _filbuf args((FILE *));
#endif

#if !defined(ultrix)
#include <memory.h>
#endif

/*
 * Globals.
 */
HELP_DATA *help_first;
HELP_DATA *help_last;
SHOP_DATA *shop_first;
SHOP_DATA *shop_last;
GAME_DATA *game_free;
GAME_DATA *game_first;
GAME_DATA *game_last;
CHAR_DATA *char_free;
EXTRA_DESCR_DATA *extra_descr_free;
NOTE_DATA *note_free;
OBJ_DATA *obj_free;
PC_DATA *pcdata_free;
char bug_buf[MAX_INPUT_LENGTH * 2];
CHAR_DATA *char_list;
char *help_greeting;
char log_buf[MAX_INPUT_LENGTH * 2];
KILL_DATA kill_table[MAX_LEVEL];
OBJ_DATA *object_list;
OBJSET_INDEX_DATA *objset_list;
TIME_INFO_DATA time_info;
WEATHER_DATA weather_info;
char *down_time;
char *warning1;
char *warning2;
AUCTION_DATA *auction;

/*
 * Process-wide target ID namespace.
 *
 * Mobiles and objects share the same sequence so that a number can never
 * refer to both an object and a mobile during one server process.
 *
 * Zero means "no ID assigned".
 */
static uint64_t next_target_id = 1;

uint64_t allocate_target_id(void)
{
        if (next_target_id == 0)
        {
                bug("Allocate_target_id: target ID space exhausted.", 0);
                exit(1);
        }

        return next_target_id++;
}

/*
 * Tables - Geogg, Tavolir, Gezhp
 */
FAME_TABLE fame_table[FAME_TABLE_LENGTH];
CLAN_PKILL_TABLE clan_pkill_table[MAX_CLAN][CLAN_PKILL_TABLE_LENGTH];
CLAN_VANQ_TABLE clan_vanq_table[MAX_CLAN][CLAN_VANQ_TABLE_LENGTH];
CLAN_MEMBER_TABLE clan_member_table[MAX_CLAN][CLAN_MEMBER_TABLE_LENGTH];
HERO_DATA *hero_first;
HERO_DATA *hero_last;
LEGEND_DATA legend_table[LEGEND_TABLE_LENGTH];
PKSCORE_DATA pkscore_table[PKSCORE_TABLE_LENGTH];
WANTED_DATA *wanted_list_first;
WANTED_DATA *wanted_list_last;
INFAMY_TABLE infamy_table[INFAMY_TABLE_LENGTH];

/*
 * Skill bases
 */
int gsn_mage_base;
int gsn_cleric_base;
int gsn_thief_base;
int gsn_warrior_base;
int gsn_psionic_base;
int gsn_shifter_base;
int gsn_brawler_base;
int gsn_ranger_base;
int gsn_necro_base;
int gsn_warlock_base;
int gsn_templar_base;
int gsn_druid_base;
int gsn_ninja_base;
int gsn_bounty_base;
int gsn_thug_base;
int gsn_knight_base;
int gsn_infernalist_base;
int gsn_witch_base;
int gsn_werewolf_base;
int gsn_vampire_base;
int gsn_monk_base;
int gsn_martist_base;
int gsn_barbarian_base;
int gsn_bard_base;
int gsn_smithy_base;
int gsn_engineer_base;
int gsn_runesmith_base;
int gsn_teacher_base;

/*
 *  Regular skill gsns
 */
int gsn_hunt;
int gsn_transfix;
int gsn_trap;
int gsn_decapitate;
int gsn_meditate;
int gsn_knock;
int gsn_flight;
int gsn_assassinate;
int gsn_backstab;
int gsn_double_backstab;
int gsn_circle;
int gsn_second_circle;
int gsn_constrict;
int gsn_climb;
int gsn_dirt;
int gsn_blink;
int gsn_dodge;
int gsn_acrobatics;
int gsn_dual;
int gsn_hide;
int gsn_peek;
int gsn_pick_lock;
int gsn_sneak;
int gsn_tail;
int gsn_stalk;
int gsn_steal;
int gsn_disable;
int gsn_disarm;
int gsn_poison_weapon;
int gsn_stun;
int gsn_trip;
int gsn_advanced_consider;
int gsn_bash;
int gsn_berserk;
int gsn_enhanced_damage;
int gsn_enhanced_hit;
int gsn_fast_healing;
int gsn_headbutt;
int gsn_second_headbutt;
int gsn_kiai;
int gsn_kick;
int gsn_parry;
int gsn_dual_parry;
int gsn_pre_empt;
int gsn_rescue;
int gsn_second_attack;
int gsn_third_attack;
int gsn_fourth_attack;
int gsn_feint;
int gsn_find_traps;
int gsn_second_spell;
int gsn_third_spell;
int gsn_fourth_spell;
int gsn_unarmed_combat;
int gsn_warcry;
int gsn_whirlwind;
int gsn_grip;
int gsn_smash;
int gsn_shield_block;
int gsn_joust;
int gsn_forge;
int gsn_sharpen;
int gsn_riposte;
int gsn_destrier;
int gsn_blindness;
int gsn_deafness;
int gsn_brew;
int gsn_charm_person;
int gsn_curse;
int gsn_detect_hidden;
int gsn_detect_invis;
int gsn_detect_sneak;
int gsn_fireshield;
int gsn_seraphic_mantle;
int gsn_malefic_immolation;
int gsn_fly;
int gsn_infravision;
int gsn_intimidate;
int gsn_extort;
int gsn_invis;
int gsn_entrapment;
int gsn_mass_invis;
int gsn_poison;
int gsn_paralysis;
int gsn_scribe;
int gsn_sleep;
int gsn_addfame;
int gsn_addqp;
int gsn_advance;
int gsn_allow;
int gsn_at;
int gsn_bamfin;
int gsn_bamfout;
int gsn_ban;
int gsn_cando;
int gsn_deny;
int gsn_disconnect;
int gsn_echo;
int gsn_force;
int gsn_freeze;
int gsn_goto;
int gsn_holylight;
int gsn_immtalk;
int gsn_dirtalk;
int gsn_killsocket;
int gsn_leader;
int gsn_guide;
int gsn_log;
int gsn_memory;
int gsn_mfind;
int gsn_mrank;
int gsn_mload;
int gsn_mnstat;
int gsn_mset;
int gsn_oclanitem;
int gsn_mstat;
int gsn_mwhere;
int gsn_newlock;
int gsn_noemote;
int gsn_notell;
int gsn_numlock;
int gsn_ofind;
int gsn_oscore;
int gsn_osfind;
int gsn_oload;
int gsn_oset;
int gsn_ostat;
int gsn_osstat;
int gsn_owhere;
int gsn_pardon;
int gsn_peace;
int gsn_purge;
int gsn_reboot;
int gsn_recho;
int gsn_rename;
int gsn_reset;
int gsn_restore;
int gsn_return;
int gsn_ronin;
int gsn_rset;
int gsn_rstat;
int gsn_shutdown;
int gsn_silence;
int gsn_slay;
int gsn_slookup;
int gsn_snoop;
int gsn_sset;
int gsn_sstime;
int gsn_switch;
int gsn_transfer;
int gsn_trust;
int gsn_users;
int gsn_wizhelp;
int gsn_wizify;
int gsn_wizinvis;
int gsn_wizlock;
int gsn_zones;
int gsn_wizbrew;
int gsn_chameleon_power;
int gsn_domination;
int gsn_heighten;
int gsn_shadow_form;
int gsn_infernal_fury;
int gsn_possession;
int gsn_steal_strength;
int gsn_abyssal_hand;
int gsn_demon_flames;
int gsn_steal_soul;
int gsn_summon_demon;
int gsn_gouge;
int gsn_choke;
int gsn_grapple;
int gsn_flying_headbutt;
int gsn_grab;
int gsn_battle_aura;
int gsn_punch;
int gsn_second_punch;
int gsn_push;
int gsn_focus;
int gsn_break_wrist;
int gsn_snap_neck;
int gsn_pugalism;
int gsn_combo;
int gsn_combo2;
int gsn_combo3;
int gsn_combo4;
int gsn_atemi;
int gsn_kansetsu;
int gsn_tetsui;
int gsn_shuto;
int gsn_yokogeri;
int gsn_mawasigeri;
int gsn_fear;
int gsn_deter;
int gsn_astral_sidestep;
int gsn_mist_walk;
int gsn_gaias_warning;
int gsn_resist_magic;
int gsn_resist_toxin;
int gsn_summon_avatar;
int gsn_feed;
int gsn_suck;
int gsn_lunge;
int gsn_aura_of_fear;
int gsn_double_lunge;
int gsn_rage;
int gsn_howl;
int gsn_mount;
int gsn_dismount;
int gsn_sunray;
int gsn_prayer;
int gsn_frenzy;
int gsn_bless;
int gsn_mass_sanctuary;
int gsn_mass_heal;
int gsn_mass_power_heal;
int gsn_swim;
int gsn_dowse;
int gsn_thrust;
int gsn_shoot;
int gsn_second_shot;
int gsn_third_shot;
int gsn_accuracy;
int gsn_snare;
int gsn_classify;
int gsn_gather_herbs;
int gsn_group_archery;
int gsn_group_music;
int gsn_group_herb_lore;
int gsn_song_of_revelation;
int gsn_song_of_rejuvenation;
int gsn_song_of_tranquility;
int gsn_song_of_shadows;
int gsn_song_of_sustenance;
int gsn_song_of_flight;
int gsn_chant_of_protection;
int gsn_chant_of_battle;
int gsn_chant_of_vigour;
int gsn_chant_of_entrapment;
int gsn_chant_of_enfeeblement;
int gsn_chant_of_pain;
int gsn_breathe_water;
int gsn_morph;
int gsn_spy;
int gsn_coil;
int gsn_strangle;
int gsn_forage;
int gsn_bite;
int gsn_maul;
int gsn_wolfbite;
int gsn_ravage;
int gsn_web;
int gsn_venom;
int gsn_breathe;
int gsn_dive;
int gsn_tailwhip;
int gsn_dragon_aura;
int gsn_gate;
int gsn_levitation;
int gsn_locate_object;
int gsn_pass_door;
int gsn_summon;
int gsn_summon_familiar;
int gsn_teleport;
int gsn_sense_traps;
int gsn_word_of_recall;
int gsn_chill_touch;
int gsn_dispel_evil;
int gsn_dispel_magic;
int gsn_energy_drain;
int gsn_harm;
int gsn_haste;
int gsn_weaken;
int gsn_feeblemind;
int gsn_spiritwrack;
int gsn_wither;
int gsn_bladethirst;
int gsn_hex;
int gsn_death_field;
int gsn_decay;
int gsn_disintegrate;
int gsn_imflict_pain;
int gsn_psychic_drain;
int gsn_acid_blast;
int gsn_inner_fire;
int gsn_synaptic_blast;
int gsn_prismatic_spray;
int gsn_holy_word;
int gsn_unholy_word;
int gsn_armor;
int gsn_burning_hands;
int gsn_dragon_shield;
int gsn_call_lightning;
int gsn_chain_lighhtning;
int gsn_colour_spray;
int gsn_continual_light;
int gsn_control_weather;
int gsn_earthquake;
int gsn_fireball;
int gsn_flamestrike;
int gsn_giant_strength;
int gsn_lightning_bolt;
int gsn_magic_missile;
int gsn_protection;
int gsn_sanctuary;
int gsn_shield;
int gsn_shocking_grasp;
int gsn_stone_skin;
int gsn_acid_breath;
int gsn_fire_breath;
int gsn_frost_breath;
int gsn_gas_breath;
int gsn_lightning_breath;
int gsn_general_purpose;
int gsn_high_explosive;
int gsn_moonray;
int gsn_natures_fury;
int gsn_dark_globe;
int gsn_globe;
int gsn_firestorm;
int gsn_meteor_storm;
int gsn_ultrablast;
int gsn_control_flames;
int gsn_create_sound;
int gsn_detonate;
int gsn_ballistic_attack;
int gsn_ego_whip;
int gsn_energy_containment;
int gsn_intellect_fortress;
int gsn_mental_barrier;
int gsn_project_force;
int gsn_psychic_crush;
int gsn_thought_shield;
int gsn_astral_vortex;
int gsn_pattern;
int gsn_cause_light;
int gsn_cause_serious;
int gsn_cause_critical;
int gsn_change_sex;
int gsn_cure_blindness;
int gsn_cure_deafness;
int gsn_cure_critical;
int gsn_cure_light;
int gsn_cure_poison;
int gsn_cure_serious;
int gsn_heal;
int gsn_power_heal;
int gsn_refresh;
int gsn_weaken;
int gsn_bark_skin;
int gsn_harm;
int gsn_adrenaline_control;
int gsn_biofeedback;
int gsn_cell_adjustment;
int gsn_recharge_mana;
int gsn_vitalize;
int gsn_complete_healing;
int gsn_ectoplasmic_form;
int gsn_energy_containment;
int gsn_enhanced_strength;
int gsn_flesh_armor;
int gsn_psychic_healing;
int gsn_share_strength;
int gsn_sense_traps;
int gsn_call_lightning;
int gsn_chain_lightning;
int gsn_continual_light;
int gsn_control_weather;
int gsn_earthquake;
int gsn_fireball;
int gsn_flamestrike;
int gsn_lightning_bolt;
int gsn_moonray;
int gsn_animate_dead;
int gsn_create_food;
int gsn_create_water;
int gsn_create_spring;
int gsn_agitation;
int gsn_enhance_armor;
int gsn_adrenaline_control;
int gsn_agitation;
int gsn_aura_sight;
int gsn_awe;
int gsn_ballistic_attack;
int gsn_biofeedback;
int gsn_cell_adjustment;
int gsn_combat_mind;
int gsn_recharge_mana;
int gsn_complete_healing;
int gsn_control_flames;
int gsn_create_sound;
int gsn_death_field;
int gsn_decay;
int gsn_detonate;
int gsn_disintegrate;
int gsn_displacement;
int gsn_ectoplasmic_form;
int gsn_ego_whip;
int gsn_energy_containment;
int gsn_enhance_armor;
int gsn_ehanced_strength;
int gsn_flesh_armor;
int gsn_inertial_barrier;
int gsn_inflict_pain;
int gsn_intellect_fortress;
int gsn_lend_health;
int gsn_levitation;
int gsn_mental_barrier;
int gsn_mind_thrust;
int gsn_project_force;
int gsn_psionic_blast;
int gsn_psychic_crush;
int gsn_psychic_drain;
int gsn_psychich_healing;
int gsn_share_strength;
int gsn_thought_shield;
int gsn_ultrablast;
int gsn_animate_weapon;
int gsn_dark_ritual;
int gsn_floating_disc;
int gsn_create_portkey;
int gsn_nexus;
int gsn_transport;
int gsn_know_alignment;
int gsn_ventriloquate;
int gsn_feeblemind;
int gsn_enchant_weapon;
int gsn_detect_evil;
int gsn_detect_good;
int gsn_detect_magic;
int gsn_detect_poison;
int gsn_faerie_fire;
int gsn_faerie_fog;
int gsn_know_alignment;
int gsn_identify;
int gsn_wrath_of_god;
int gsn_bless_weapon;
int gsn_recharge_item;
int gsn_remove_curse;
int gsn_lore;
int gsn_aura_sight;
int gsn_enhance_armor;
int gsn_word_of_recall;
int gsn_pantheoninfo;
int gsn_pantheonrank;
int gsn_prayer_combat;
int gsn_prayer_weaken;
int gsn_prayer_protection;
int gsn_prayer_passage;
int gsn_prayer_destruction;
int gsn_prayer_plague;
int gsn_resist_heat;
int gsn_resist_cold;
int gsn_resist_lightning;
int gsn_resist_acid;
int gsn_hells_fire;
int gsn_chaos_blast;
int gsn_detect_curse;
int gsn_knife_toss;
int gsn_soar;
int gsn_bomb;
int gsn_snap_shot;
int gsn_crush;
int gsn_swoop;
int gsn_smelt;
int gsn_strengthen;
int gsn_imbue;
int gsn_empower;
int gsn_steel_cache;
int gsn_uncommon_set;
int gsn_rare_set;
int gsn_bloodforged_set;
int gsn_astral_set;
int gsn_steel_broadsword;
int gsn_titanium_rapier;
int gsn_repelling;
int gsn_craft_weapon;
int gsn_counterbalance;
int gsn_weaponchain;
int gsn_shieldchain;
int gsn_hurl;
int gsn_serate;
int gsn_engrave;
int gsn_discharge;
int gsn_trigger;
int gsn_dart;
int gsn_arrow;
int gsn_turret;
int gsn_launcher;
int gsn_reflector;
int gsn_arrestor;
int gsn_driver;
int gsn_emergency;
int gsn_deploy;
int gsn_forager;
int gsn_spyglass;
int gsn_base;
int gsn_miner;
int gsn_pyro_rune;
int gsn_cryo_rune;
int gsn_bolt_rune;
int gsn_stab_rune;
int gsn_rend_rune;
int gsn_mend_rune;
int gsn_cure_rune;
int gsn_inscribe;
int gsn_runic_blade;
int gsn_ward_rune;
int gsn_group_rune_casting;
int gsn_slow;
int gsn_stabilise;
int gsn_flukeslap;
int gsn_swallow;
int gsn_serrate;
int gsn_innate_knowledge;
int gsn_spit_mucus;
int gsn_steam_breath;
int gsn_adamantite_katana;
int gsn_electrum_sword;
int gsn_starmetal_dual_blade;
int gsn_blade_module;
int gsn_shuriken_module;
int gsn_spear_module;
int gsn_arrestor_module;
int gsn_driver_module;
int gsn_reflector_module;
int gsn_shield_module;
int gsn_lightning_lunge;
int gsn_fiery_strike;
int gsn_death_strike;
int gsn_conducting_blast;
int gsn_group_runic_arts;
int gsn_adamantite_runic_blade;
int gsn_electrum_runic_blade;
int gsn_starmetal_runic_blade;
int gsn_reforge;
int gsn_tfind;
int gsn_rfind;
int gsn_enhanced_swiftness;
int gsn_enhanced_critical;
int gsn_traplist;
int gsn_trapset;
int gsn_trapstat;
int gsn_trapremove;
int gsn_psychometry;
int gsn_nausea;
int gsn_starve;
int gsn_parch;
int gsn_inebriate;
int gsn_glaciation;
int gsn_conflagration;
int gsn_flood;
int gsn_confusion;
int gsn_freedom;
int gsn_fleshrot;
int gsn_target;
int gsn_regenerate;
int gsn_restoration;
int gsn_eye_trauma;
int gsn_head_trauma;
int gsn_arm_trauma;
int gsn_leg_trauma;
int gsn_heart_trauma;
int gsn_tail_trauma;
int gsn_torso_trauma;
int gsn_harvest;
int gsn_carve;
int gsn_release;
int gsn_clairvoyance;
int gsn_quicken;
int gsn_chant_of_dragonsbane;
int gsn_tenketsu;
int gsn_resolve;
int gsn_bonus_damage;
int gsn_bonus_attack;
int gsn_bonus_resilience;
int gsn_bonus_exotic;
int gsn_bonus_initiate;
int gsn_sense_wisdom;
int gsn_sonic_blast;
int gsn_bubble_jet;
int gsn_banish;
int gsn_stench = -1;
int gsn_mummy_rot = -1;
int gsn_holy_burns = -1;
int gsn_strength_drain = -1;
int gsn_lamia_touch = -1;
int gsn_mimic_glue = -1;
int gsn_tentacle_grip = -1;
int gsn_unmaking_ray = -1;
int gsn_detect_undead;
int gsn_turn_undead;
int gsn_chant_of_turning;
int gsn_protect_vs_evil;
int gsn_protect_vs_good;
int gsn_mass_protect_vs_evil;
int gsn_mass_protect_vs_good;
int gsn_protect_vs_undead;
int gsn_ward_against_undead;

/*
 *  Spell groups
 */
int gsn_group_evocation;
int gsn_group_death;
int gsn_group_dark;
int gsn_group_lycanthropy;
int gsn_group_vampyre;
int gsn_group_breath;
int gsn_group_destruction;
int gsn_group_majorp;
int gsn_group_craft;
int gsn_group_divination;
int gsn_group_alteration;
int gsn_group_summoning;
int gsn_group_illusion;
int gsn_group_enchant;
int gsn_group_conjuration;
int gsn_group_protection;
int gsn_group_divine;
int gsn_group_disease;
int gsn_group_harmful;
int gsn_group_healing;
int gsn_group_advanced_heal;
int gsn_group_curative;
int gsn_group_mana;
int gsn_group_mentald;
int gsn_group_matter;
int gsn_group_energy;
int gsn_group_telepathy;
int gsn_group_advtele;
int gsn_group_body;
int gsn_group_forms;
int gsn_group_stealth;
int gsn_group_hunting;
int gsn_group_arts;
int gsn_group_combos;
int gsn_group_riding;
int gsn_group_poison;
int gsn_group_combat;
int gsn_group_thievery;
int gsn_group_armed;
int gsn_group_unarmed;
int gsn_group_inner;
int gsn_group_knowledge;
int gsn_group_nature;
int gsn_group_defense;
int gsn_group_pugalism;
int gsn_group_metal;
int gsn_group_advcombat;
int gsn_spellcraft;
int gsn_group_morph;
int gsn_group_resistance;
int gsn_group_weaponsmith;
int gsn_group_armoursmith;
int gsn_group_inscription;
int gsn_runic_arts;
int gsn_group_turret_tech;
int gsn_group_mech_tech;
int gsn_group_adv_smith;
int gsn_group_weaponlore;
int gsn_group_last;

/*
 *  Form knowledge gsns
 */
int gsn_form_chameleon;
int gsn_form_hawk;
int gsn_form_cat;
int gsn_form_snake;
int gsn_form_bat;
int gsn_form_scorpion;
int gsn_form_spider;
int gsn_form_bear;
int gsn_form_tiger;
int gsn_form_dragon;
int gsn_form_demon;
int gsn_form_phoenix;
int gsn_form_hydra;
int gsn_form_wolf;
int gsn_form_direwolf;
int gsn_form_elemental_air;
int gsn_form_elemental_water;
int gsn_form_elemental_fire;
int gsn_form_elemental_earth;
int gsn_form_fly;
int gsn_form_griffin;

/*
 * Locals.
 */
MOB_INDEX_DATA *mob_index_hash[MAX_KEY_HASH];
OBJ_INDEX_DATA *obj_index_hash[MAX_KEY_HASH];
OBJSET_INDEX_DATA *objset_index_hash[MAX_KEY_HASH];
ROOM_INDEX_DATA *room_index_hash[MAX_KEY_HASH];
char *string_hash[MAX_KEY_HASH];

AREA_DATA *area_first;
AREA_DATA *area_last;

char *string_space;
char *top_string;
char str_empty[1];

int top_affect;
int top_area;
int top_ed;
int top_exit;
int top_help;
int top_mob_index;
int top_obj_index;
int top_objset_index;
int top_reset;
int top_room;
int top_shop;
int top_game;

int mprog_name_to_type(char *name);
MPROG_DATA *mprog_file_read(char *f, MPROG_DATA *mprg, MOB_INDEX_DATA *pMobIndex);
void load_mobprogs(FILE *fp);
void mprog_read_programs(FILE *fp, MOB_INDEX_DATA *pMobIndex);
void load_mob_spec(FILE *fp, MOB_INDEX_DATA *pMobIndex);

/*
 * Memory management.
 * Increase MAX_STRING if you have to.
 * Tune the others only if you understand what you're doing.
 */
#define MAX_STRING 8000000 /* Shared by area text and live tables at boot. */

#if defined(machintosh)
#define MAX_PERM_BLOCK 131072
#define MAX_MEM_LIST 11

void *rgFreeList[MAX_MEM_LIST];
const int rgSizeList[MAX_MEM_LIST] =
    {
        16, 32, 64, 128, 256, 1024, 2048, 4096, 8192, 16384, 32768 - 64};

#else
#define MAX_PERM_BLOCK 131072 /* was 131072 */
#define MAX_MEM_LIST 13       /* was 12 */

void *rgFreeList[MAX_MEM_LIST];
const int rgSizeList[MAX_MEM_LIST] =
    {
        16, 32, 64, 128, 256, 1024, 2048, 4096, 8192, 16384, 32768, 65536, 131072
        /* was 16, 32, 64, 128, 256, 1024, 2048, 4096, 8192, 16384, 32768, 65536 */
};
#endif

int nAllocString;
int sAllocString;
int nAllocPerm;
int sAllocPerm;

/*
 * Semi-locals.
 */
bool fBootDb;
FILE *fpArea;
char strArea[MAX_INPUT_LENGTH];

/*
 * Local booting procedures.
 */
void load_area args((FILE * fp));
void load_area_special args((FILE * fp));
void load_helps args((FILE * fp));
void load_recall args((FILE * fp));
void load_mobiles args((FILE * fp));
void load_objects args((FILE * fp));
void load_resets args((FILE * fp));
void load_object_sets args((FILE * fp));
void load_rooms args((FILE * fp));
void load_exits_sfx args((FILE * fp));
void load_rooms_ambient args((FILE * fp));
void load_shops args((FILE * fp));
void load_specials args((FILE * fp));
void load_games args((FILE * fp));
void load_notes args((void));
void load_down_time args((void));
void fix_exits args((void));
static void initialise_mob_specials args((void));

/* The old field held 39 characters. Only restore a name if the saved
 * text matches the start of this mob's longer name. */
static void restore_infamy_names(void)
{
        const size_t old_limit = 39;

        for (int i = 0; i < INFAMY_TABLE_LENGTH; i++)
        {
                INFAMY_TABLE *entry = &infamy_table[i];
                MOB_INDEX_DATA *mob;
                const char *name;
                size_t length;

                if (entry->vnum <= 0 || strlen(entry->name) != old_limit)
                        continue;

                mob = get_mob_index(entry->vnum);
                if (!mob)
                        continue;

                length = strlen(mob->short_descr);
                if (length <= old_limit || length >= sizeof(entry->name))
                        continue;

                name = capitalize_initial(mob->short_descr);
                if (!strncmp(entry->name, name, old_limit))
                        memcpy(entry->name, name, length + 1);
        }
}

/*
 * Big mama top level function.
 */
void boot_db(void)
{
        /*
         * Init some data space stuff.
         */
        {
                if (!(string_space = calloc(1, MAX_STRING)))
                {
                        bug("Boot_db: can't alloc %d string space.", MAX_STRING);
                        exit(1);
                }
                top_string = string_space;
                fBootDb = TRUE;
        }

        /*
         * Check secure gameplay randomness before loading the world.
         */
        {
                rng_init();
                log_string("Gameplay RNG: OpenSSL RAND_bytes.");
        }

        /*
         * Set time and weather.
         */
        {
                long lhour, lday, lmonth;

                lhour = (current_time - 650336715) / (PULSE_TICK / PULSE_PER_SECOND);
                time_info.hour = lhour % 24;
                lday = lhour / 24;
                time_info.day = lday % 35;
                lmonth = lday / 35;
                time_info.month = lmonth % 17;
                time_info.year = lmonth / 17;

                if (time_info.hour < 5)
                        weather_info.sunlight = SUN_DARK;
                else if (time_info.hour < 6)
                        weather_info.sunlight = SUN_RISE;
                else if (time_info.hour < 19)
                        weather_info.sunlight = SUN_LIGHT;
                else if (time_info.hour < 20)
                        weather_info.sunlight = SUN_SET;
                else
                        weather_info.sunlight = SUN_DARK;

                if (time_info.day < 5)
                        weather_info.moonlight = MOON_NEW;
                else if (time_info.day < 9)
                        weather_info.moonlight = MOON_WAXING_CRESCENT;
                else if (time_info.day < 12)
                        weather_info.moonlight = MOON_FIRST_QUARTER;
                else if (time_info.day < 16)
                        weather_info.moonlight = MOON_WAXING_GIBBOUS;
                else if (time_info.day < 21)
                        weather_info.moonlight = MOON_FULL;
                else if (time_info.day < 25)
                        weather_info.moonlight = MOON_WANING_GIBBOUS;
                else if (time_info.day < 30)
                        weather_info.moonlight = MOON_LAST_QUARTER;
                else
                        weather_info.moonlight = MOON_WANING_CRESCENT;

                weather_info.change = 0;
                weather_info.mmhg = 960;

                if (time_info.month >= 7 && time_info.month <= 12)
                        weather_info.mmhg += number_range(1, 50);
                else
                        weather_info.mmhg += number_range(1, 80);

                if (weather_info.mmhg <= 980)
                        weather_info.sky = SKY_LIGHTNING;
                else if (weather_info.mmhg <= 1000)
                        weather_info.sky = SKY_RAINING;
                else if (weather_info.mmhg <= 1020)
                        weather_info.sky = SKY_CLOUDY;
                else
                        weather_info.sky = SKY_CLOUDLESS;
        }

        /*
         *  Auctioning
         */
        {
                auction = (AUCTION_DATA *)calloc(1, sizeof(AUCTION_DATA));
                if (!auction)
                {
                        bug("malloc'ing AUCTION_DATA didn't give %d bytes", sizeof(AUCTION_DATA));
                        exit(1);
                }
        }

        /*
         * Assign gsns for skills which have them.
         */
        {
                int sn;

                for (sn = 0; sn < MAX_SKILL; sn++)
                {
                        if (skill_table[sn].pgsn)
                                *skill_table[sn].pgsn = sn;
                }
        }

        /*
         * Cache prerequisites for skill tree visualization
         */
        {
                cache_prerequisites();
        }

        /*
         * Validate the static mob-type resistance definitions before
         * loading mobiles which refer to them.
         */
        {
                validate_mob_template_tables();

                if (validate_creature_traits() != 0)
                        exit(1);

                if (validate_mob_ghost_phases() != 0)
                        exit(1);

                if (validate_mob_special_templates() != 0)
                        exit(1);

                validate_mob_attack_part_tables();

                if (validate_mob_hp_modifiers() != 0)
                        exit(1);

                if (validate_mob_damage_modifiers() != 0)
                        exit(1);

                if (validate_mob_combat_modifiers() != 0)
                        exit(1);

                if (validate_mob_dimensions() != 0)
                        exit(1);

                if (validate_mob_languages() != 0)
                        exit(1);

                validate_mob_resistance_table();
        }

        /*
         * Read in all the area files.
         */
        {
                FILE *fpList;

                if (!(fpList = fopen(AREA_LIST, "r")))
                {
                        perror(AREA_LIST);
                        exit(1);
                }

                for (;;)
                {
                        strcpy(strArea, fread_word(fpList));
                        if (strArea[0] == '$')
                                break;

                        if (strArea[0] == '-')
                        {
                                fpArea = stdin;
                        }
                        else
                        {
                                if (!(fpArea = fopen(strArea, "r")))
                                {
                                        perror(strArea);
                                        exit(1);
                                }
                        }

                        for (;;)
                        {
                                char *word;

                                if (fread_letter(fpArea) != '#')
                                {
                                        bug("Boot_db: # not found.", 0);
                                        exit(1);
                                }

                                word = fread_word(fpArea);

                                if (word[0] == '$')
                                        break;
                                else if (!str_cmp(word, "AREA"))
                                        load_area(fpArea);
                                else if (!str_cmp(word, "AREA_SPECIAL"))
                                        load_area_special(fpArea);
                                else if (!str_cmp(word, "HELPS"))
                                        load_helps(fpArea);
                                else if (!str_cmp(word, "RECALL"))
                                        load_recall(fpArea);
                                else if (!str_cmp(word, "MOBILES"))
                                        load_mobiles(fpArea);
                                else if (!str_cmp(word, "MOBPROGS"))
                                        load_mobprogs(fpArea);
                                else if (!str_cmp(word, "OBJECTS"))
                                        load_objects(fpArea);
                                else if (!str_cmp(word, "RESETS"))
                                        load_resets(fpArea);
                                else if (!str_cmp(word, "OBJECT_SETS"))
                                        load_object_sets(fpArea);
                                else if (!str_cmp(word, "ROOMS"))
                                        load_rooms(fpArea);
                                else if (!str_cmp(word, "ROOMS_AMBIENT"))
                                        load_rooms_ambient(fpArea);
                                else if (!str_cmp(word, "EXITS_SFX"))
                                        load_exits_sfx(fpArea);
                                else if (!str_cmp(word, "SHOPS"))
                                        load_shops(fpArea);
                                else if (!str_cmp(word, "SPECIALS"))
                                        load_specials(fpArea);
                                else if (!str_cmp(word, "GAMES"))
                                        load_games(fpArea);
                                else
                                {
                                        bug("Boot_db: bad section name.", 0);
                                        exit(1);
                                }
                        }

                        if (fpArea != stdin)
                                fclose(fpArea);
                        fpArea = NULL;
                }
                fclose(fpList);
        }

        /*
         * All #MOBILES and #SPECIALS sections are available.
         * Resolve effective special sets before the first area resets.
         */
        initialise_mob_specials();

        /*
         * Init fame table
         */
        {
                int i;

                for (i = 0; i < FAME_TABLE_LENGTH; i++)
                {
                        fame_table[i].fame = 0;
                        sprintf(fame_table[i].name, "*");
                }
        }

        /*
         * Init legend table
         */
        {
                int i;

                for (i = 0; i < LEGEND_TABLE_LENGTH; i++)
                {
                        sprintf(legend_table[i].name, "*");
                        legend_table[i].fame = 0;
                        legend_table[i].class = 0;
                        legend_table[i].subclassed = 0;
                }
        }

        /*
         * Init pkscore table
         */
        {
                int i;

                for (i = 0; i < PKSCORE_TABLE_LENGTH; i++)
                {
                        sprintf(pkscore_table[i].name, "*");
                        pkscore_table[i].pkills = 0;
                        pkscore_table[i].pkscore = 0;
                        pkscore_table[i].class = 0;
                        pkscore_table[i].subclassed = 0;
                }
        }

        /*
         * Init clan pkill table
         */
        {
                int i;
                int j;

                for (i = 0; i < MAX_CLAN; i++)
                {
                        for (j = 0; j < CLAN_PKILL_TABLE_LENGTH; j++)
                        {
                                clan_pkill_table[i][j].pkills = 0;
                                sprintf(clan_pkill_table[i][j].name, "*");
                        }
                }
        }

        /*
         * Init clan vanq table
         */
        {
                int i;
                int j;

                for (i = 0; i < MAX_CLAN; i++)
                {
                        for (j = 0; j < CLAN_VANQ_TABLE_LENGTH; j++)
                        {
                                clan_vanq_table[i][j].killed = 0;
                                sprintf(clan_vanq_table[i][j].name, "*");
                        }
                }
        }

        /*
         * Init infamy table
         */
        {
                int i;

                for (i = 0; i < INFAMY_TABLE_LENGTH; i++)
                {
                        infamy_table[i].kills = 0;
                        infamy_table[i].vnum = 0;
                        sprintf(infamy_table[i].name, "*");
                        sprintf(infamy_table[i].loc, "*");
                }
        }

        /*
         * Load all tables
         */
        {
                load_fame_table();
                load_hero_table();
                load_legend_table();
                load_pkscore_table();
                load_all_clan_tables();
                load_wanted_table();
                load_infamy_table();
        }

        /*
         * Initialise Deity system
         */
        {
                if (!init_pantheon() && deities_active())
                {
                        log_deity("failed to init pantheon: deactivating Deity system");
                        deity_system_halted = TRUE;
                }
        }

        /*
         *  Tournament system
         */
        {
                tournament_init();
        }

        /*
         *  Init review buffers
         */
        {
                int i;

                for (i = 0; i < REVIEW_CHANNEL_COUNT; i++)
                        review_buffer_public[i][0].buffer[0] = '\0';

                for (i = 0; i < MAX_CLAN; i++)
                        review_buffer_clan[i][0].buffer[0] = '\0';
        }

        /*
         * Fix up exits.
         * Declare db booting over.
         * Reset all areas once.
         * Load up the notes file.
         * Write the race information json
         */
        {
                fix_exits();
                /* Compare the drawing with the original exits before the first R reset. */
                load_area_layouts(area_first, room_index_hash);
        map_policy_load();
                fBootDb = FALSE;
                /* A retired mob can still have an entry in the table. */
                restore_infamy_names();
                area_update();
                load_boards();
                save_notes();
                json_write_races();
                MOBtrigger = TRUE;
                load_down_time();
        }

        return;
}

/*
 *  Mobprogs
 */

int mprog_name_to_type(char *name)
{
        if (!str_cmp(name, "in_file_prog"))
                return IN_FILE_PROG;
        if (!str_cmp(name, "act_prog"))
                return ACT_PROG;
        if (!str_cmp(name, "speech_prog"))
                return SPEECH_PROG;
        if (!str_cmp(name, "rand_prog"))
                return RAND_PROG;
        if (!str_cmp(name, "fight_prog"))
                return FIGHT_PROG;
        if (!str_cmp(name, "hitprcnt_prog"))
                return HITPRCNT_PROG;
        if (!str_cmp(name, "death_prog"))
                return DEATH_PROG;
        if (!str_cmp(name, "entry_prog"))
                return ENTRY_PROG;
        if (!str_cmp(name, "greet_prog"))
                return GREET_PROG;
        if (!str_cmp(name, "all_greet_prog"))
                return ALL_GREET_PROG;
        if (!str_cmp(name, "give_prog"))
                return GIVE_PROG;
        if (!str_cmp(name, "bribe_prog"))
                return BRIBE_PROG;
        if (!str_cmp(name, "move_prog"))
                return MOVE_PROG;
        if (!str_cmp(name, "contact_prog"))
                return CONTACT_PROG;

        return (ERROR_PROG);
}

MPROG_DATA *mprog_file_read(char *f, MPROG_DATA *mprg, MOB_INDEX_DATA *pMobIndex)
{
        char MOBProgfile[MAX_INPUT_LENGTH];
        MPROG_DATA *mprg2;
        FILE *progfile;
        char letter;
        bool done = FALSE;

        sprintf(MOBProgfile, "%s%s", MOB_DIR, f);

        progfile = fopen(MOBProgfile, "r");
        if (!progfile)
        {
                bug("Mob: %d couldnt open mobprog file", pMobIndex->vnum);
                exit(1);
        }

        mprg2 = mprg;

        switch (letter = fread_letter(progfile))
        {
        case '>':
                break;

        case '|':
                bug("empty mobprog file.", 0);
                exit(1);
                break;

        default:
                bug("in mobprog file syntax error.", 0);
                exit(1);
                break;
        }

        while (!done)
        {
                mprg2->type = mprog_name_to_type(fread_word(progfile));

                switch (mprg2->type)
                {
                case ERROR_PROG:
                        bug("mobprog file type error", 0);
                        exit(1);
                        break;

                case IN_FILE_PROG:
                        bug("mprog file contains a call to file.", 0);
                        exit(1);
                        break;

                default:
                        pMobIndex->progtypes = pMobIndex->progtypes | mprg2->type;
                        mprg2->arglist = fread_string(progfile);
                        mprg2->comlist = fread_string(progfile);

                        switch (letter = fread_letter(progfile))
                        {
                        case '>':
                                mprg2->next = (MPROG_DATA *)alloc_perm(sizeof(MPROG_DATA));
                                mprg2 = mprg2->next;
                                mprg2->next = NULL;
                                break;

                        case '|':
                                done = TRUE;
                                break;

                        default:
                                bug("in mobprog file syntax error.", 0);
                                exit(1);
                                break;
                        }
                        break;
                }
        }

        fclose(progfile);
        return mprg2;
}

/*
 * Snarf a MOBprogram section from an area file.
 */
void load_mobprogs(FILE *fp)
{
        MOB_INDEX_DATA *iMob;
        MPROG_DATA *original;
        MPROG_DATA *working;
        char letter;
        int value;
        int stat;

        for (;;)
        {
                switch (letter = fread_letter(fp))
                {
                default:
                        bug("Load_mobprogs: bad command '%c'.", letter);
                        exit(1);
                        break;

                case 'S':
                case 's':
                        fread_to_eol(fp);
                        return;

                case '*':
                        fread_to_eol(fp);
                        break;

                case 'M':
                case 'm':
                        value = fread_number(fp, &stat);
                        if ((iMob = get_mob_index(value)) == NULL)
                        {
                                bug("Load_mobprogs: vnum %d doesnt exist", value);
                                exit(1);
                        }

                        if ((original = iMob->mobprogs))
                                for (; original->next != NULL; original = original->next)
                                        ;

                        working = (MPROG_DATA *)alloc_perm(sizeof(MPROG_DATA));

                        if (original)
                                original->next = working;
                        else
                                iMob->mobprogs = working;

                        working = mprog_file_read(fread_word(fp), working, iMob);
                        working->next = NULL;
                        fread_to_eol(fp);
                        break;
                }
        }

        return;
}

void mprog_read_programs(FILE *fp, MOB_INDEX_DATA *pMobIndex)
{
        MPROG_DATA *mprg;
        char letter;
        bool done = FALSE;

        if ((letter = fread_letter(fp)) != '>')
        {
                bug("Load_mobiles: vnum %d MOBPROG char", pMobIndex->vnum);
                exit(1);
        }

        pMobIndex->mobprogs = (MPROG_DATA *)alloc_perm(sizeof(MPROG_DATA));
        mprg = pMobIndex->mobprogs;

        while (!done)
        {
                mprg->type = mprog_name_to_type(fread_word(fp));

                switch (mprg->type)
                {
                case ERROR_PROG:
                        bug("Load_mobiles: vnum %d MOBPROG type.", pMobIndex->vnum);
                        exit(1);
                        break;

                case IN_FILE_PROG:
                        mprg = mprog_file_read(fread_string(fp), mprg, pMobIndex);
                        fread_to_eol(fp);

                        switch (letter = fread_letter(fp))
                        {
                        case '>':
                                mprg->next = (MPROG_DATA *)alloc_perm(sizeof(MPROG_DATA));
                                mprg = mprg->next;
                                mprg->next = NULL;
                                break;

                        case '|':
                                mprg->next = NULL;
                                fread_to_eol(fp);
                                done = TRUE;
                                break;

                        default:
                                bug("Load_mobiles: vnum %d bad MOBPROG.", pMobIndex->vnum);
                                exit(1);
                                break;
                        }
                        break;

                default:
                        pMobIndex->progtypes = pMobIndex->progtypes | mprg->type;
                        mprg->arglist = fread_string(fp);
                        fread_to_eol(fp);
                        mprg->comlist = fread_string(fp);
                        fread_to_eol(fp);

                        switch (letter = fread_letter(fp))
                        {
                        case '>':
                                mprg->next = (MPROG_DATA *)alloc_perm(sizeof(MPROG_DATA));
                                mprg = mprg->next;
                                mprg->next = NULL;
                                break;

                        case '|':
                                mprg->next = NULL;
                                fread_to_eol(fp);
                                done = TRUE;
                                break;

                        default:
                                bug("Load_mobiles: vnum %d bad MOBPROG.", pMobIndex->vnum);
                                exit(1);
                                break;
                        }
                        break;
                }
        }

        return;
}

/*
 * Snarf an 'area' header line.
 */
void load_area(FILE *fp)
{
        AREA_DATA *pArea;
        int stat;

        pArea = alloc_perm(sizeof(*pArea));
        layout_area_key(pArea, strArea);
        pArea->reset_first = NULL;
        pArea->reset_last = NULL;
        pArea->author = fread_string(fp);
        pArea->name = fread_string(fp);
        pArea->recall = DEFAULT_RECALL;
        pArea->low_level = fread_number(fp, &stat);
        pArea->high_level = fread_number(fp, &stat);
        pArea->low_enforced = fread_number(fp, &stat);
        pArea->high_enforced = fread_number(fp, &stat);
        pArea->age = 15;
        pArea->nplayer = 0;
        pArea->low_r_vnum = 0;
        pArea->low_o_vnum = 0;
        pArea->low_m_vnum = 0;
        pArea->hi_r_vnum = 0;
        pArea->hi_o_vnum = 0;
        pArea->hi_m_vnum = 0;

        pArea->container_reset_timer = number_range(1, 10);
        pArea->area_flags = 0;
        pArea->exp_modifier = 100;

        pArea->reset_message = NULL;
        pArea->reset_sound = NULL;
        pArea->reset_sound_volume = -1;

        /*
         * Area media defaults.
         *
         * Both layers are disabled until their filename and a positive
         * volume are supplied in #AREA_SPECIAL.
         */
        pArea->ambient_sound = NULL;
        pArea->ambient_volume = 0;

        pArea->music_sound = NULL;
        pArea->music_volume = 0;

        if (!area_first)
                area_first = pArea;
        if (area_last)
                area_last->next = pArea;

        area_last = pArea;
        pArea->next = NULL;

        top_area++;
        return;
}

/*
 * Snarf a help section.
 */
void load_helps(FILE *fp)
{
        HELP_DATA *pHelp;
        int stat;

        for (;;)
        {
                pHelp = alloc_perm(sizeof(*pHelp));
                pHelp->level = fread_number(fp, &stat);
                pHelp->keyword = fread_string(fp);

                if (pHelp->keyword[0] == '$')
                        break;

                pHelp->text = fread_string(fp);

                if (!str_cmp(pHelp->keyword, "greeting"))
                        help_greeting = pHelp->text;
                if (!help_first)
                        help_first = pHelp;
                if (help_last)
                        help_last->next = pHelp;

                help_last = pHelp;
                pHelp->next = NULL;
                top_help++;
        }

        return;
}

/*
 * Snarf a recall point.
 */
void load_recall(FILE *fp)
{
        AREA_DATA *pArea;
        char buf[MAX_STRING_LENGTH];
        int stat;

        pArea = area_last;
        pArea->recall = fread_number(fp, &stat);

        if (pArea->recall < 1)
        {
                sprintf(buf, "Load_recall:  %s invalid recall point", pArea->name);
                bug(buf, 0);
                pArea->recall = DEFAULT_RECALL;
        }

        return;
}

/*
 * Area specials:
 * Area-wide flags and exp modifier.
 * Gez 2001
 */
void load_area_special(FILE *fp)
{
        char buf[MAX_STRING_LENGTH];
        char *next;
        int num;
        int stat;

        while (1)
        {
                next = fread_word(fp);

                if (next[0] == '\0' || !str_cmp(next, "$"))
                        break;

                /* Keywords much better than numbers, aren't they? */

                if (!str_cmp(next, "school"))
                        SET_BIT(area_last->area_flags, AREA_FLAG_SCHOOL);

                else if (!str_cmp(next, "no_quest"))
                        SET_BIT(area_last->area_flags, AREA_FLAG_NO_QUEST);

                else if (!str_cmp(next, "hidden"))
                        SET_BIT(area_last->area_flags, AREA_FLAG_HIDDEN);

                else if (!str_cmp(next, "safe"))
                        SET_BIT(area_last->area_flags, AREA_FLAG_SAFE);

                else if (!str_cmp(next, "no_teleport"))
                        SET_BIT(area_last->area_flags, AREA_FLAG_NO_TELEPORT);

                else if (!str_cmp(next, "no_magic"))
                        SET_BIT(area_last->area_flags, AREA_FLAG_NO_MAGIC);

                else if (!str_cmp(next, "exp_mod"))
                {
                        num = fread_number(fp, &stat);

                        if (num < 0)
                        {
                                sprintf(buf, "load_area_special: area '%s' has bad exp_mod '%d' (ignoring)",
                                        area_last->name, num);
                                log_string(buf);
                        }
                        else
                                area_last->exp_modifier = num;
                }

                else if (!str_cmp(next, "reset_msg"))
                {
                        if (area_last->reset_message)
                                free_string(area_last->reset_message);

                        area_last->reset_message = fread_string(fp);
                }

                else if (!str_cmp(next, "reset_sound"))
                {
                        const char *fname;

                        /*
                         * Optional per-area override for notify.area.reset.
                         * This is a relative path beneath the Client.Media
                         * default URL. Spaces are not supported.
                         */
                        fname = fread_word(fp);

                        if (area_last->reset_sound)
                                free_string(area_last->reset_sound);

                        area_last->reset_sound = str_dup(fname);
                }

                else if (!str_cmp(next, "reset_sound_vol"))
                {
                        num = fread_number(fp, &stat);

                        if (num < 0 || num > 100)
                        {
                                sprintf(buf,
                                        "load_area_special: area '%s' has bad reset_sound_vol '%d' (ignoring)",
                                        area_last->name,
                                        num);
                                log_string(buf);
                        }
                        else
                        {
                                /*
                                 * 0 disables the reset sound.
                                 * 1..100 overrides the registry volume.
                                 */
                                area_last->reset_sound_volume = num;
                        }
                }

                else if (!str_cmp(next, "ambient"))
                {
                        /* Default area ambience filename (no spaces; relative path) */
                        const char *fname = fread_word(fp);

                        if (area_last->ambient_sound)
                                free_string(area_last->ambient_sound);

                        area_last->ambient_sound = str_dup(fname);
                        /* Note: volume remains whatever it currently is (typically 0/off)
                        until an explicit 'ambient_vol' line is parsed. */
                }

                else if (!str_cmp(next, "ambient_vol"))
                {
                        num = fread_number(fp, &stat);

                        if (num < 0 || num > 100)
                        {
                                sprintf(buf, "load_area_special: area '%s' has bad ambient_vol '%d' (ignoring)",
                                        area_last->name, num);
                                log_string(buf);
                        }
                        else
                        {
                                area_last->ambient_volume = num; /* 0 = off; 1..100 valid */
                        }
                }

                else if (!str_cmp(next, "music"))
                {
                        const char *fname;

                        /*
                         * Default area music filename.
                         *
                         * This is a relative path beneath the Client.Media
                         * default URL. Spaces are not supported in this field.
                         */
                        fname = fread_word(fp);

                        if (area_last->music_sound)
                                free_string(area_last->music_sound);

                        area_last->music_sound = str_dup(fname);
                }

                else if (!str_cmp(next, "music_vol"))
                {
                        num = fread_number(fp, &stat);

                        if (num < 0 || num > 100)
                        {
                                sprintf(buf,
                                        "load_area_special: area '%s' has bad music_vol '%d' (ignoring)",
                                        area_last->name,
                                        num);
                                log_string(buf);
                        }
                        else
                        {
                                /*
                                 * Zero disables area music.
                                 * Values 1..100 are valid source volumes.
                                 */
                                area_last->music_volume = num;
                        }
                }

                else
                {
                        sprintf(buf, "load_area_special: area '%s' has unknown flag '%s' (ignoring)",
                                area_last->name, next);
                        log_string(buf);
                }
        }
}

int mob_lookup(const char *name)
{
        int sn;

        if (!name || name[0] == '\0')
                return -1;

        for (sn = 0; sn < MAX_MOB; sn++)
        {
                if (!mob_table[sn].name)
                        continue;

                if (!str_cmp(name, mob_table[sn].name))
                        return sn;
        }

        return -1;
}

/*
 *  Load the mob_spec
 */
void load_mob_spec(FILE *fp, MOB_INDEX_DATA *pMobIndex)
{
        int ms;
        char letter;
        char *name;
        char *rank;
        char buf2[100];
        buf2[0] = '\0';

        letter = fread_letter(fp);

        while (letter == '<')
        {
                name = fread_string(fp);
                rank = fread_string(fp);
                ms = mob_lookup(name);

                if (ms < 0)
                {
                        sprintf(buf2, "[*****] BUG: Fread_mob_spec: unknown spec: mob vnum %d: %s",
                                pMobIndex->vnum, name);
                        log_string(buf2);
                }
                else
                        pMobIndex->mobspec = name;

                pMobIndex->rank = rank;

                letter = fread_letter(fp);
        }
        ungetc(letter, fp);
}

/*
 *  Load the teachers skills
 */
void load_teacher(FILE *fp, MOB_INDEX_DATA *pMobIndex)
{
        int sn;
        int value;
        int stat;
        char letter;
        char *buf;
        char buf2[100];

        letter = fread_letter(fp);

        /* init all skills to zero :) */
        for (sn = 0; sn < MAX_SKILL; sn++)
                pMobIndex->skills->learned[sn] = 0;

        while (letter == '&')
        {
                value = fread_number(fp, &stat);
                buf = fread_word(fp);
                sn = skill_lookup(buf);

                if (sn < 0)
                {
                        sprintf(buf2, "[*****] BUG: Fread_teacher: unknown skill: mob vnum %d: %s (%d)",
                                pMobIndex->vnum, buf, value);
                        log_string(buf2);
                }
                else
                        pMobIndex->skills->learned[sn] = value;

                letter = fread_letter(fp);
        }

        ungetc(letter, fp);
}

/*
 * Read a resistance-mask token from an optional mobile field.
 */
static unsigned long int read_mob_resistance_mask(
    FILE *fp,
    MOB_INDEX_DATA *index,
    const char *field)
{
        const char *text;
        unsigned long int mask;
        char buf[MAX_STRING_LENGTH];

        text = fread_word(fp);

        if (!parse_mob_resistance_mask(text, &mask))
        {
                snprintf(
                    buf,
                    sizeof(buf),
                    "[MOB TEMPLATE] vnum %d: invalid %s value '%s'. "
                    "Use defined RES_* values as decimal numbers, "
                    "optionally joined by '|', without spaces.",
                    index->vnum,
                    field,
                    text);
                log_string(buf);
                exit(1);
        }

        return mask;
}

/*
 * Read an attack-part mask from an optional mobile field.
 */
static unsigned long int read_mob_attack_parts_mask(
    FILE *fp,
    MOB_INDEX_DATA *index)
{
        const char *text;
        unsigned long int mask;
        char buf[MAX_STRING_LENGTH];

        text = fread_word(fp);

        if (!parse_mob_attack_parts_mask(text, &mask))
        {
                snprintf(
                    buf,
                    sizeof(buf),
                    "[MOB TEMPLATE] vnum %d: invalid MobAttackParts "
                    "value '%s'. Use defined combat PART_* values as "
                    "decimal numbers, optionally joined by '|', "
                    "without spaces.",
                    index->vnum,
                    text);
                log_string(buf);
                exit(1);
        }

        return mask;
}

/*
 * Read one individual HP adjustment from an optional mobile field.
 */
static int read_mob_hp_modifier(FILE *fp, MOB_INDEX_DATA *index)
{
        const char *text;
        int modifier;
        char buf[MAX_STRING_LENGTH];

        text = fread_word(fp);

        if (!parse_mob_hp_modifier(text, &modifier))
        {
                snprintf(
                    buf, sizeof(buf),
                    "[MOB TEMPLATE] vnum %d: invalid MobHPMod value '%s'. "
                    "Use inherit or a signed decimal integer from %d to %d.",
                    index->vnum,
                    text ? text : "(missing)",
                    MOB_HP_MOD_MIN,
                    INT_MAX);
                log_string(buf);
                exit(1);
        }

        return modifier;
}

/*
 * Read one individual attack-damage adjustment.
 */
static int read_mob_damage_modifier(FILE *fp, MOB_INDEX_DATA *index)
{
        const char *text;
        int modifier;
        char buf[MAX_STRING_LENGTH];

        text = fread_word(fp);

        if (!parse_mob_damage_modifier(text, &modifier))
        {
                snprintf(
                    buf, sizeof(buf),
                    "[MOB TEMPLATE] vnum %d: invalid MobDamMod value '%s'. "
                    "Use inherit or a signed decimal integer from %d to %d.",
                    index->vnum,
                    text ? text : "(missing)",
                    MOB_DAMAGE_MOD_MIN,
                    INT_MAX);
                log_string(buf);
                exit(1);
        }

        return modifier;
}

/*
 * Read one individual critical/swiftness score adjustment.
 */
static int read_mob_combat_modifier(
    FILE *fp,
    MOB_INDEX_DATA *index,
    const char *field)
{
        const char *text;
        int modifier;
        char buf[MAX_STRING_LENGTH];

        text = fread_word(fp);

        if (!parse_mob_combat_modifier(text, &modifier))
        {
                snprintf(
                    buf, sizeof(buf),
                    "[MOB TEMPLATE] vnum %d: invalid %s value '%s'. "
                    "Use inherit or a signed decimal integer from %d to %d.",
                    index->vnum,
                    field,
                    text ? text : "(missing)",
                    MOB_COMBAT_MOD_MIN,
                    MOB_COMBAT_MOD_MAX);
                log_string(buf);
                exit(1);
        }

        return modifier;
}

/* Read one optional, absolute dimension value or the inheritance keyword. */
static int read_mob_dimension(
    FILE *fp,
    MOB_INDEX_DATA *index,
    const char *field)
{
        const char *text;
        int value;
        char buf[MAX_STRING_LENGTH];

        text = fread_word(fp);

        if (!parse_mob_dimension(text, &value))
        {
                snprintf(
                    buf, sizeof(buf),
                    "[MOB TEMPLATE] vnum %d: invalid %s value '%s'. "
                    "Use inherit or a decimal integer from 0 to %d.",
                    index->vnum, field,
                    text ? text : "(missing)", INT_MAX);
                log_string(buf);
                exit(1);
        }

        return value;
}

/* Read one optional raw language code or the inheritance keyword. */
static int read_mob_language(FILE *fp, MOB_INDEX_DATA *index)
{
        const char *text;
        int value;
        char buf[MAX_STRING_LENGTH];

        text = fread_word(fp);

        if (!parse_mob_language(text, &value))
        {
                snprintf(
                    buf, sizeof(buf),
                    "[MOB TEMPLATE] vnum %d: invalid MobLanguage value '%s'. "
                    "Use inherit or a decimal integer from 0 to %d.",
                    index->vnum, text ? text : "(missing)", INT_MAX);
                log_string(buf);
                exit(1);
        }

        return value;
}

/* Read an individual initial phase, not a live phase transition. */
static int read_mob_ghost_phase(FILE *fp, MOB_INDEX_DATA *index)
{
        const char *text;
        int phase;
        char buf[MAX_STRING_LENGTH];

        text = fread_word(fp);

        if (!parse_mob_ghost_phase(text, &phase))
        {
                snprintf(
                    buf, sizeof(buf),
                    "[MOB TEMPLATE] vnum %d: invalid MobGhostPhase '%s'. "
                    "Use inherit, none, ethereal or semi_material.",
                    index->vnum,
                    text ? text : "(missing)");
                log_string(buf);
                exit(1);
        }

        return phase;
}

/*
 * Snarf a mob section.
 */
void load_mobiles(FILE *fp)
{
        MOB_INDEX_DATA *pMobIndex;
        char buf[MAX_STRING_LENGTH];
        /*      char buf2[100]; */
        for (;;)
        {
                char letter;
                int vnum;
                int iHash;
                int stat;

                letter = fread_letter(fp);
                if (letter != '#')
                {
                        bug("Load_mobiles: # not found.", 0);
                        exit(1);
                }

                vnum = fread_number(fp, &stat);
                if (vnum == 0)
                        break;

                fBootDb = FALSE;
                if (get_mob_index(vnum))
                {
                        bug("Load_mobiles: vnum %d duplicated.", vnum);
                        exit(1);
                }
                fBootDb = TRUE;

                pMobIndex = alloc_perm(sizeof(*pMobIndex));
                pMobIndex->vnum = vnum;

                pMobIndex->area_resists = 0;
                pMobIndex->area_vulnerabilities = 0;
                pMobIndex->area_immunes = 0;
                pMobIndex->area_attack_parts = 0;
                pMobIndex->area_hp_mod = MOB_TEMPLATE_UNSET;
                pMobIndex->area_dam_mod = MOB_TEMPLATE_UNSET;
                pMobIndex->area_crit_mod = MOB_TEMPLATE_UNSET;
                pMobIndex->area_haste_mod = MOB_TEMPLATE_UNSET;
                pMobIndex->area_height = MOB_TEMPLATE_UNSET;
                pMobIndex->area_length = MOB_TEMPLATE_UNSET;
                pMobIndex->area_weight = MOB_TEMPLATE_UNSET;
                pMobIndex->area_size = MOB_TEMPLATE_UNSET;
                pMobIndex->area_language = MOB_TEMPLATE_UNSET;
                pMobIndex->area_ghost_phase = MOB_TEMPLATE_UNSET;

                for (stat = 0; stat < MOB_SPECIAL_SLOTS; stat++)
                {
                        pMobIndex->area_special_name[stat] = NULL;
                        pMobIndex->area_spec_chance[stat] =
                            MOB_TEMPLATE_UNSET;
                }

                memset(
                    &pMobIndex->specials,
                    0,
                    sizeof(pMobIndex->specials));

                pMobIndex->spec_fun_exp_modifier = 0;

                for (stat = 0; stat < SECT_MAX; stat++)
                        pMobIndex->footstep_key[stat] = NULL;

                if (fBootDb)
                {
                        if (!area_last->low_m_vnum)
                                area_last->low_m_vnum = vnum;
                        if (vnum > area_last->hi_m_vnum)
                                area_last->hi_m_vnum = vnum;
                }

                pMobIndex->player_name = fread_string(fp);
                pMobIndex->short_descr = fread_string(fp);
                pMobIndex->long_descr = fread_string(fp);
                pMobIndex->description = fread_string(fp);

                pMobIndex->long_descr[0] = UPPER(pMobIndex->long_descr[0]);
                pMobIndex->description[0] = UPPER(pMobIndex->description[0]);

                /*
                 * Retain the original individual masks before applying
                 * engine restrictions or template inheritance.
                 */
                pMobIndex->area_act = fread_number64(fp, &stat);
                pMobIndex->act = pMobIndex->area_act | ACT_IS_NPC;

                pMobIndex->area_affected_by = fread_number64(fp, &stat);
                pMobIndex->affected_by = pMobIndex->area_affected_by;
                REMOVE_BIT(pMobIndex->affected_by, AFF_CHARM);

                pMobIndex->pShop = NULL;
                pMobIndex->alignment = fread_number(fp, &stat);
                letter = fread_letter(fp);
                pMobIndex->level = number_fuzzy(fread_number(fp, &stat));

                fread_number(fp, &stat); /* Unused */
                fread_number(fp, &stat); /* Unused */
                fread_number(fp, &stat); /* Unused */
                /* pMobIndex->rank                 = fread_letter( fp );    Now used to determine rank of a mob - Brutus Oct 2022 */
                fread_letter(fp);        /* Unused */
                fread_number(fp, &stat); /* Unused */
                fread_letter(fp);        /* Unused */
                fread_number(fp, &stat); /* Unused */
                fread_number(fp, &stat); /* Unused */
                fread_letter(fp);        /* Unused */
                fread_number(fp, &stat); /* Unused */
                fread_letter(fp);        /* Unused */
                fread_number(fp, &stat); /* Unused */

                pMobIndex->area_body_form = fread_number64(fp, &stat);
                pMobIndex->body_form = pMobIndex->area_body_form;

                fread_number(fp, &stat); /* Unused */
                fread_number(fp, &stat); /* Unused */
                fread_number(fp, &stat); /* Unused */

                pMobIndex->sex = fread_number(fp, &stat);

                if (letter != 'S')
                {
                        bug("Load_mobiles: vnum %d non-S.", vnum);
                        exit(1);
                }

                /* This is for mob-programs - Brutus */

                letter = fread_letter(fp);
                if (letter == '>')
                {
                        ungetc(letter, fp);
                        mprog_read_programs(fp, pMobIndex);
                }
                else
                        ungetc(letter, fp);

                pMobIndex->mobspec = NULL;

                /* This is for a mob_spec */
                letter = fread_letter(fp);
                if (letter == '<')
                {
                        ungetc(letter, fp);
                        /*   sprintf(buf2, "[*****] INFO: Read in Mob_spec %d",
                                   vnum);
                           log_string (buf2); */
                        load_mob_spec(fp, pMobIndex);
                }
                else
                        ungetc(letter, fp);

                /* this is for teachers...... :)  geoff */
                pMobIndex->skills = NULL;
                letter = fread_letter(fp);
                if (letter == '&')
                {
                        pMobIndex->skills = alloc_perm(sizeof(LEARNED_DATA));
                        ungetc(letter, fp);
                        sprintf(buf, "[teacher] %s (vnum %d).",
                                pMobIndex->short_descr, pMobIndex->vnum);
                        log_string(buf);
                        load_teacher(fp, pMobIndex);
                }
                else
                        ungetc(letter, fp);

                for (;;)
                {
                        char *word;

                        letter = fread_letter(fp);

                        if (letter == '#' || letter == '>' || letter == '<' || letter == '&')
                        {
                                ungetc(letter, fp);
                                break;
                        }

                        ungetc(letter, fp);
                        word = fread_word(fp);

                        if (!str_cmp(word, "MobResists"))
                        {
                                pMobIndex->area_resists =
                                    read_mob_resistance_mask(
                                        fp, pMobIndex, "MobResists");
                        }
                        else if (!str_cmp(word, "MobVulnerabilities"))
                        {
                                pMobIndex->area_vulnerabilities =
                                    read_mob_resistance_mask(
                                        fp, pMobIndex, "MobVulnerabilities");
                        }
                        else if (!str_cmp(word, "MobImmunes"))
                        {
                                pMobIndex->area_immunes =
                                    read_mob_resistance_mask(
                                        fp, pMobIndex, "MobImmunes");
                        }
                        else if (!str_cmp(word, "MobAttackParts"))
                        {
                                pMobIndex->area_attack_parts =
                                    read_mob_attack_parts_mask(
                                        fp, pMobIndex);
                        }
                        else if (!str_cmp(word, "MobHPMod"))
                        {
                                pMobIndex->area_hp_mod =
                                    read_mob_hp_modifier(fp, pMobIndex);
                        }
                        else if (!str_cmp(word, "MobDamMod"))
                        {
                                pMobIndex->area_dam_mod =
                                    read_mob_damage_modifier(fp, pMobIndex);
                        }
                        else if (!str_cmp(word, "MobCritMod"))
                        {
                                pMobIndex->area_crit_mod =
                                    read_mob_combat_modifier(
                                        fp, pMobIndex, "MobCritMod");
                        }
                        else if (!str_cmp(word, "MobSwiftMod"))
                        {
                                pMobIndex->area_haste_mod =
                                    read_mob_combat_modifier(
                                        fp, pMobIndex, "MobSwiftMod");
                        }
                        else if (!str_cmp(word, "MobHeight"))
                        {
                                pMobIndex->area_height =
                                    read_mob_dimension(
                                        fp, pMobIndex, "MobHeight");
                        }
                        else if (!str_cmp(word, "MobLength"))
                        {
                                pMobIndex->area_length =
                                    read_mob_dimension(
                                        fp, pMobIndex, "MobLength");
                        }
                        else if (!str_cmp(word, "MobWeight"))
                        {
                                pMobIndex->area_weight =
                                    read_mob_dimension(
                                        fp, pMobIndex, "MobWeight");
                        }

                        else if (!str_cmp(word, "MobSize"))
                        {
                                pMobIndex->area_size =
                                    read_mob_dimension(
                                        fp, pMobIndex, "MobSize");
                        }
                        else if (!str_cmp(word, "MobLanguage"))
                        {
                                pMobIndex->area_language =
                                    read_mob_language(fp, pMobIndex);
                        }
                        else if (!str_cmp(word, "MobGhostPhase"))
                        {
                                pMobIndex->area_ghost_phase =
                                    read_mob_ghost_phase(fp, pMobIndex);
                        }
                        else if (!str_cmp(word, "FStepInside"))
                                pMobIndex->footstep_key[SECT_INSIDE] = fread_string(fp);
                        else if (!str_cmp(word, "FStepCity"))
                                pMobIndex->footstep_key[SECT_CITY] = fread_string(fp);
                        else if (!str_cmp(word, "FStepField"))
                                pMobIndex->footstep_key[SECT_FIELD] = fread_string(fp);
                        else if (!str_cmp(word, "FStepForest"))
                                pMobIndex->footstep_key[SECT_FOREST] = fread_string(fp);
                        else if (!str_cmp(word, "FStepHills"))
                                pMobIndex->footstep_key[SECT_HILLS] = fread_string(fp);
                        else if (!str_cmp(word, "FStepMountain"))
                                pMobIndex->footstep_key[SECT_MOUNTAIN] = fread_string(fp);
                        else if (!str_cmp(word, "FStepWater"))
                                pMobIndex->footstep_key[SECT_WATER_SWIM] = fread_string(fp);
                        else if (!str_cmp(word, "FStepNoSwim"))
                                pMobIndex->footstep_key[SECT_WATER_NOSWIM] = fread_string(fp);
                        else if (!str_cmp(word, "FStepUnderwater"))
                                pMobIndex->footstep_key[SECT_UNDERWATER] = fread_string(fp);
                        else if (!str_cmp(word, "FStepAir"))
                                pMobIndex->footstep_key[SECT_AIR] = fread_string(fp);
                        else if (!str_cmp(word, "FStepDesert"))
                                pMobIndex->footstep_key[SECT_DESERT] = fread_string(fp);
                        else if (!str_cmp(word, "FStepSwamp"))
                                pMobIndex->footstep_key[SECT_SWAMP] = fread_string(fp);
                        else if (!str_cmp(word, "FStepUnderwaterGround"))
                                pMobIndex->footstep_key[SECT_UNDERWATER_GROUND] = fread_string(fp);
                        else
                        {
                                bug("Load_mobiles: unknown optional mobile field.", 0);
                                fread_to_eol(fp);
                        }
                }

                /*
                 * The complete entry, including its optional mob-spec,
                 * has now been read. Resolve its effective flag state.
                 */
                initialise_mob_index_flags(pMobIndex);

                iHash = vnum % MAX_KEY_HASH;
                pMobIndex->next = mob_index_hash[iHash];
                mob_index_hash[iHash] = pMobIndex;
                top_mob_index++;
                kill_table[URANGE(0, pMobIndex->level, MAX_LEVEL - 1)].number++;

                if (pMobIndex->player_name[0] == '\0')
                {
                        char buf[MAX_STRING_LENGTH];

                        sprintf(buf, "Mob #%d (%s) has empty name string (ignores players)",
                                vnum,
                                pMobIndex->short_descr);
                        log_string(buf);
                }
        }
}

/*
 * Snarf an obj section.
 */
void load_objects(FILE *fp)
{
        OBJ_INDEX_DATA *pObjIndex;
        char buf[MAX_STRING_LENGTH];
        /*char buf2 [MAX_STRING_LENGTH];
        char buf3 [MAX_STRING_LENGTH];*/
        int stat;

        for (;;)
        {
                char *value[4];
                char letter;
                int vnum;
                int iHash;
                int item_affects = 0;

                letter = fread_letter(fp);
                if (letter != '#')
                {
                        bug("Load_objects: # not found.", 0);
                        exit(1);
                }

                vnum = fread_number(fp, &stat);
                if (vnum == 0)
                        break;

                fBootDb = FALSE;
                if (get_obj_index(vnum))
                {
                        bug("Load_objects: vnum %d duplicated.", vnum);
                        exit(1);
                }

                fBootDb = TRUE;
                pObjIndex = alloc_perm(sizeof(*pObjIndex));
                pObjIndex->vnum = vnum;
                pObjIndex->spawn_count = 0;
                pObjIndex->max_instances = 0;
                pObjIndex->material = NULL;

                if (fBootDb)
                {
                        if (!area_last->low_o_vnum)
                                area_last->low_o_vnum = vnum;
                        if (vnum > area_last->hi_o_vnum)
                                area_last->hi_o_vnum = vnum;
                }

                pObjIndex->name = fread_string(fp);
                pObjIndex->short_descr = fread_string(fp);
                pObjIndex->description = fread_string(fp);
                /* Action description */ fread_string(fp);
                pObjIndex->description[0] = UPPER(pObjIndex->description[0]);
                pObjIndex->item_type = fread_number(fp, &stat);
                pObjIndex->extra_flags = fread_number64(fp, &stat);

                /*if (pObjIndex->extra_flags > 4200000000)
                {
                        sprintf(buf2,"%s is %lu",pObjIndex->name, pObjIndex->extra_flags);
                        log_string(buf2);

                }*/

                if (IS_SET(pObjIndex->extra_flags, ITEM_TRAP))
                {
                        pObjIndex->trap_eff = fread_number(fp, &stat);
                        pObjIndex->trap_dam = fread_number(fp, &stat);
                        pObjIndex->trap_charge = fread_number(fp, &stat);
                }
                else
                {
                        pObjIndex->trap_dam = 0;
                        pObjIndex->trap_eff = 0;
                        pObjIndex->trap_charge = 0;
                }

                if (IS_SET(pObjIndex->extra_flags, ITEM_EGO))
                {
                        sprintf(buf, "Found ego item: %s [%d]",
                                pObjIndex->short_descr,
                                pObjIndex->vnum);
                        log_string(buf);
                        pObjIndex->ego_flags = fread_number(fp, &stat);
                }
                else
                        pObjIndex->ego_flags = 0;

                pObjIndex->wear_flags = fread_number(fp, &stat);
                value[0] = fread_string(fp);
                value[1] = fread_string(fp);
                value[2] = fread_string(fp);
                value[3] = fread_string(fp);
                pObjIndex->weight = fread_number(fp, &stat);
                pObjIndex->cost = fread_number(fp, &stat);
                pObjIndex->shop_level = fread_number(fp, &stat);
                pObjIndex->level = pObjIndex->shop_level;

                /*
                 * Check here for the redundancy of invisible light sources - Kahn
                 */
                if (pObjIndex->item_type == ITEM_LIGHT && IS_SET(pObjIndex->extra_flags, ITEM_INVIS))
                {
                        bug("Vnum %d : light source with ITEM_INVIS set", vnum);
                        REMOVE_BIT(pObjIndex->extra_flags, ITEM_INVIS);
                }

                for (;;)
                {
                        char letter;
                        letter = fread_letter(fp);

                        if (letter == 'A')
                        {
                                AFFECT_DATA *paf;
                                int location;
                                int modifier;

                                location = fread_number(fp, &stat);
                                modifier = fread_number(fp, &stat);
                                /* random affects - will conintue to honor objects set with the following flags*/
                                /* I need to PASS IN THE LEVEL OF THE MOB THIS GOES TO */
                                /*  sprintf(buf, "Vnum %d Level %d", vnum, pObjIndex->level);
  log_string(buf); */

                                /*             if ( (location == APPLY_SANCTUARY)
                                                     || (location == APPLY_FLAMING)
                                                     || ( location == APPLY_FLY)
                                                     || ( location == APPLY_SNEAK)
                                                     || ( location == APPLY_GLOBE)
                                                     || ( location == APPLY_BREATHE_WATER)
                                                     || ( location == APPLY_INVIS)
                                                      )
                                             { */

                                paf = alloc_perm(sizeof(*paf));
                                paf->type = -1;
                                paf->duration = -1;
                                paf->location = location;
                                paf->modifier = modifier;
                                paf->bitvector = 0;
                                paf->next = pObjIndex->affected;
                                pObjIndex->affected = paf;
                                top_affect++;
                                item_affects++;
                                /*  } */
                        }
                        else if (letter == 'M')
                        {
                                /* log_string("Reading max_instances..."); */
                                pObjIndex->max_instances = fread_number(fp, &stat);

                                /* Consume newline to ensure clean state */
                                fread_to_eol(fp);

                                /* bug("Set max_instances to %d", pObjIndex->max_instances);
                                bug("for vnum %d", pObjIndex->vnum); */
                        }
                        else if (letter == 'T')
                        {
                                /* Material composition tag */
                                pObjIndex->material = fread_string(fp);
                        }
                        else if (letter == 'E')
                        {
                                EXTRA_DESCR_DATA *ed;

                                ed = alloc_perm(sizeof(*ed));
                                ed->keyword = fread_string(fp);
                                ed->description = fread_string(fp);
                                ed->next = pObjIndex->extra_descr;
                                pObjIndex->extra_descr = ed;
                                top_ed++;
                        }
                        else
                        {
                                ungetc(letter, fp);
                                break;
                        }
                }

                /*
                 * Translate character strings *value[] into integers:  sn's for
                 * items with spells, or straight conversion for other items.
                 * - Thelonius
                 */
                switch (pObjIndex->item_type)
                {
                default:
                        pObjIndex->value[0] = atoi(value[0]);
                        pObjIndex->value[1] = atoi(value[1]);
                        pObjIndex->value[2] = atoi(value[2]);
                        pObjIndex->value[3] = atoi(value[3]);
                        break;

                case ITEM_POTION:
                        pObjIndex->weight = 2;
                        pObjIndex->value[0] = atoi(value[0]);
                        pObjIndex->value[1] = skill_lookup(value[1]);
                        pObjIndex->value[2] = skill_lookup(value[2]);
                        pObjIndex->value[3] = skill_lookup(value[3]);
                        break;

                case ITEM_PILL:
                case ITEM_SCROLL:
                case ITEM_PAINT:
                case ITEM_SMOKEABLE:
                        pObjIndex->weight = 1;
                        pObjIndex->value[0] = atoi(value[0]);
                        pObjIndex->value[1] = skill_lookup(value[1]);
                        pObjIndex->value[2] = skill_lookup(value[2]);
                        pObjIndex->value[3] = skill_lookup(value[3]);
                        break;

                case ITEM_STAFF:
                case ITEM_WAND:
                case ITEM_COMBAT_PULSE:
                case ITEM_DEFENSIVE_PULSE:
                        pObjIndex->value[0] = atoi(value[0]);
                        pObjIndex->value[1] = atoi(value[1]);
                        pObjIndex->value[2] = atoi(value[2]);
                        pObjIndex->value[3] = skill_lookup(value[3]);
                        break;
                }

                iHash = vnum % MAX_KEY_HASH;
                pObjIndex->next = obj_index_hash[iHash];
                obj_index_hash[iHash] = pObjIndex;
                top_obj_index++;
        }

        return;
}

/*
 * Snarf a reset section.
 */
void load_resets(FILE *fp)
{
        RESET_DATA *pReset;
        int stat;
        int last_mob_level = 1;
        /*            char buf[256]; */

        if (!area_last)
        {
                bug("Load_resets: no #AREA seen yet.", 0);
                exit(1);
        }

        for (;;)
        {
                EXIT_DATA *pexit;
                ROOM_INDEX_DATA *pRoomIndex;
                char letter;
                MOB_INDEX_DATA *pMobIndex;
                OBJ_INDEX_DATA *pObjIndex;

                letter = fread_letter(fp);

                if (letter == 'S')
                        break;

                if (letter == '*')
                {
                        fread_to_eol(fp);
                        continue;
                }

                pReset = alloc_perm(sizeof(*pReset));
                pReset->command = letter;
                pReset->door = NULL;
                /*
                 * if_flag
                 * fread_number( fp, &stat );
                 * (replaced by arg0 assignment by Gezhp 2000
                 */

                pReset->arg0 = fread_number(fp, &stat);
                pReset->arg1 = fread_number(fp, &stat);
                pReset->arg2 = fread_number(fp, &stat);
                pReset->arg3 = (letter == 'G' || letter == 'R' || letter == 'F')
                                   ? 0
                                   : fread_number(fp, &stat);
                fread_to_eol(fp);

                /*
                 * Validate parameters.
                 * We're calling the index functions for the side effect.
                 */
                switch (letter)
                {
                default:
                        bug("Load_resets: bad command '%c'.", letter);
                        last_mob_level = 1;
                        exit(1);
                        break;

                case 'M':

                        get_mob_index(pReset->arg1);
                        get_room_index(pReset->arg3);
                        /* random affects - get the mob rank, to determine random affects - Brutus Oct 2022*/
                        pMobIndex = get_mob_index(pReset->arg1);
                        last_mob_level = pMobIndex->level;

                        break;

                case 'O':
                        get_obj_index(pReset->arg1);
                        get_room_index(pReset->arg3);
                        break;

                case 'I':
                        get_obj_index(pReset->arg0);
                        get_room_index(pReset->arg2);

                        if (pReset->arg1 < 0)
                        {
                                bug("Load resets: 'I': item level invalid: %d",
                                    pReset->arg1);
                                exit(1);
                        }

                        if (pReset->arg3 < 1)
                        {
                                bug("Load resets: 'I': max count invalid: %d",
                                    pReset->arg3);
                                exit(1);
                        }

                        break;

                case 'P':
                        get_obj_index(pReset->arg1);
                        get_obj_index(pReset->arg3);
                        last_mob_level = 1;
                        break;

                case 'F':
                        get_obj_index(pReset->arg1);
                        get_obj_index(pReset->arg3);
                case 'G':
                        pObjIndex = get_obj_index(pReset->arg1);
                        break;
                case 'E':
                        pObjIndex = get_obj_index(pReset->arg1);
                        /* Keep the equipment level for loot and quests. Leave shop_level alone. */
                        pObjIndex->level = last_mob_level;
                        break;

                case 'D':
                        pRoomIndex = get_room_index(pReset->arg1);

                        if (pReset->arg2 < 0 || pReset->arg2 > 5 || !(pexit = pRoomIndex->exit[pReset->arg2]) || !IS_SET(pexit->exit_info, EX_ISDOOR))
                        {
                                bug("Load_resets: 'D': exit %d not door.", pReset->arg2);
                                exit(1);
                        }

                        if (pReset->arg3 < 0 || pReset->arg3 > 2)
                        {
                                bug("Load_resets: 'D': bad 'locks': %d.", pReset->arg3);
                                exit(1);
                        }

                        pReset->door = pexit;
                        break;

                case 'R':
                        pRoomIndex = get_room_index(pReset->arg1);

                        if (pReset->arg2 < -6 || pReset->arg2 > 6)
                        {
                                bug("Load_resets: 'R': bad exit %d.", pReset->arg2);
                                exit(1);
                        }

                        break;
                }

                if (!area_last->reset_first)
                        area_last->reset_first = pReset;
                if (area_last->reset_last)
                        area_last->reset_last->next = pReset;

                area_last->reset_last = pReset;
                pReset->next = NULL;
                top_reset++;
        }

        return;
}

void load_object_sets(FILE *fp)
{
        OBJSET_INDEX_DATA *pObjSetIndex;

        if (!area_last)
        {
                bug("Load_Object_sets: no #AREA seen yet.", 0);
                exit(1);
        }

        for (;;)
        {
                char letter;
                int vnum;
                int stat;
                int iHash;

                letter = fread_letter(fp);
                if (letter != '#')
                {
                        bug("Load_objects: # not found.", 0);
                        exit(1);
                }

                vnum = fread_number(fp, &stat);
                if (vnum == 0)
                        break;

                fBootDb = FALSE;
                if (get_objset_index(vnum))
                {
                        bug("Load_objects: vnum %d duplicated.", vnum);
                        exit(1);
                }

                fBootDb = TRUE;

                pObjSetIndex = alloc_perm(sizeof(*pObjSetIndex));
                pObjSetIndex->vnum = vnum;

                pObjSetIndex->name = fread_string(fp);
                pObjSetIndex->description = fread_string(fp);
                pObjSetIndex->objects[0] = fread_number(fp, &stat);
                pObjSetIndex->objects[1] = fread_number(fp, &stat);
                pObjSetIndex->objects[2] = fread_number(fp, &stat);
                pObjSetIndex->objects[3] = fread_number(fp, &stat);
                pObjSetIndex->objects[4] = fread_number(fp, &stat);
                pObjSetIndex->bonus_num[0] = fread_number(fp, &stat);
                pObjSetIndex->bonus_num[1] = fread_number(fp, &stat);
                pObjSetIndex->bonus_num[2] = fread_number(fp, &stat);
                pObjSetIndex->bonus_num[3] = fread_number(fp, &stat);
                pObjSetIndex->bonus_num[4] = fread_number(fp, &stat);

                /*
                 * Validate parameters.
                 * We're calling the index functions for the side effect.
                 */
                for (;;)
                {
                        char letter;
                        letter = fread_letter(fp);

                        if (letter == 'A')
                        {
                                AFFECT_DATA *paf;

                                paf = alloc_perm(sizeof(*paf));
                                paf->type = -1;
                                paf->duration = -1;
                                paf->location = fread_number(fp, &stat);
                                paf->modifier = fread_number(fp, &stat);
                                paf->bitvector = 0;
                                paf->next = pObjSetIndex->affected;
                                pObjSetIndex->affected = paf;
                                top_affect++;
                        }
                        else
                        {
                                ungetc(letter, fp);
                                break;
                        }
                }
                iHash = vnum % MAX_KEY_HASH;
                pObjSetIndex->next = objset_index_hash[iHash];
                objset_index_hash[iHash] = pObjSetIndex;
                top_objset_index++;
        }
        return;
}

/*
 * Snarf a room section.
 */
void load_rooms(FILE *fp)
{
        ROOM_INDEX_DATA *pRoomIndex;
        int stat;

        if (!area_last)
        {
                bug("Load_resets: no #AREA seen yet.", 0);
                exit(1);
        }

        for (;;)
        {
                char letter;
                int vnum;
                int door;
                int iHash;

                letter = fread_letter(fp);
                if (letter != '#')
                {
                        bug("Load_rooms: # not found.", 0);
                        exit(1);
                }

                vnum = fread_number(fp, &stat);
                if (vnum == 0)
                        break;

                fBootDb = FALSE;
                if (get_room_index(vnum))
                {
                        bug("Load_rooms: vnum %d duplicated.", vnum);
                        exit(1);
                }
                fBootDb = TRUE;

                pRoomIndex = alloc_perm(sizeof(*pRoomIndex));
                pRoomIndex->people = NULL;
                pRoomIndex->contents = NULL;
                pRoomIndex->extra_descr = NULL;
                pRoomIndex->undead_ward_ticks = 0;
                pRoomIndex->area = area_last;
                pRoomIndex->vnum = vnum;

                if (fBootDb)
                {
                        if (!area_last->low_r_vnum)
                                area_last->low_r_vnum = vnum;
                        if (vnum > area_last->hi_r_vnum)
                                area_last->hi_r_vnum = vnum;
                }

                pRoomIndex->name = fread_string(fp);
                pRoomIndex->description = fread_string(fp);
                /* Area number */ fread_number(fp, &stat); /* Unused */
                pRoomIndex->room_flags = fread_number64(fp, &stat);

                if (IS_SET(pRoomIndex->area->area_flags, AREA_FLAG_NO_MAGIC))
                        SET_BIT(pRoomIndex->room_flags, ROOM_CONE_OF_SILENCE);

                pRoomIndex->sector_type = fread_number(fp, &stat);
                pRoomIndex->light = 0;

                /*
                 * Room-specific media defaults.
                 *
                 * Definitions may be added later by #ROOMS_AMBIENT.
                 */
                pRoomIndex->ambient_sound = NULL;
                pRoomIndex->ambient_volume = 0;

                pRoomIndex->music_sound = NULL;
                pRoomIndex->music_volume = 0;

                for (door = 0; door <= 5; door++)
                        pRoomIndex->exit[door] = NULL;

                for (;;)
                {
                        letter = fread_letter(fp);

                        if (letter == 'S' || letter == 's')
                        {
                                if (letter == 's')
                                        bug("Load_rooms: vnum %d has lowercase 's'", vnum);
                                break;
                        }

                        if (letter == 'D')
                        {
                                EXIT_DATA *pexit;
                                int locks;

                                door = fread_number(fp, &stat);
                                if (door < 0 || door > 5)
                                {
                                        bug("Fread_rooms: vnum %d has bad door number.", vnum);
                                        exit(1);
                                }

                                pexit = alloc_perm(sizeof(*pexit));
                                memset(pexit, 0, sizeof(*pexit));
                                pexit->description = fread_string(fp);
                                pexit->keyword = fread_string(fp);
                                pexit->exit_info = 0;
                                locks = fread_number(fp, &stat);
                                pexit->key = fread_number(fp, &stat);
                                pexit->vnum = fread_number(fp, &stat);

                                /* --- initialise sound fields (safe defaults) --- */
                                pexit->sfx_open = NULL;
                                pexit->sfx_open_vol = 0;
                                pexit->sfx_close = NULL;
                                pexit->sfx_close_vol = 0;

                                switch (locks)
                                {
                                case 1:
                                        pexit->exit_info = EX_ISDOOR;
                                        break;

                                case 2:
                                        pexit->exit_info = EX_ISDOOR | EX_PICKPROOF;
                                        break;

                                case 3:
                                        pexit->exit_info = EX_ISDOOR | EX_BASHPROOF;
                                        break;

                                case 4:
                                        pexit->exit_info = EX_ISDOOR | EX_PICKPROOF | EX_BASHPROOF;
                                        break;

                                case 5:
                                        pexit->exit_info = EX_ISDOOR | EX_PASSPROOF;
                                        break;

                                case 6:
                                        pexit->exit_info = EX_ISDOOR | EX_PICKPROOF | EX_PASSPROOF;
                                        break;

                                case 7:
                                        pexit->exit_info = EX_ISDOOR | EX_BASHPROOF | EX_PASSPROOF;
                                        break;

                                case 8:
                                        pexit->exit_info = EX_ISDOOR | EX_PICKPROOF | EX_BASHPROOF | EX_PASSPROOF;
                                        break;

                                case 9:
                                        pexit->exit_info = EX_WALL;
                                        break;

                                case 10:
                                        pexit->exit_info = EX_ISDOOR | EX_SECRET;
                                        break;

                                case 11:
                                        pexit->exit_info = EX_ISDOOR | EX_PICKPROOF | EX_BASHPROOF | EX_PASSPROOF | EX_SECRET;
                                        break;

                                case 12:
                                        pexit->exit_info = EX_SECRET;
                                        break;

                                case 13:
                                        pexit->exit_info = EX_WALL | EX_SECRET;
                                        break;
                                }

                                pRoomIndex->exit[door] = pexit;
                                top_exit++;
                        }
                        else if (letter == 'E')
                        {
                                EXTRA_DESCR_DATA *ed;

                                ed = alloc_perm(sizeof(*ed));
                                ed->keyword = fread_string(fp);
                                ed->description = fread_string(fp);
                                ed->next = pRoomIndex->extra_descr;
                                pRoomIndex->extra_descr = ed;
                                top_ed++;
                        }
                        else
                        {
                                bug("Load_rooms: vnum %d has flag not 'DES'.", vnum);
                                exit(1);
                        }
                }

                iHash = vnum % MAX_KEY_HASH;
                pRoomIndex->next = room_index_hash[iHash];
                room_index_hash[iHash] = pRoomIndex;
                top_room++;
        }

        return;
}

/* EXITS_SFX block:
 *      <vnum> <dir> <open|close> <file> <vol>
 *      ...
 *      $
 */
void load_exits_sfx(FILE *fp)
{
        int line_ok = 0;
        int line_bad = 0;

        for (;;)
        {
                const char *vtok = fread_word(fp);

                /* End of section */
                if (vtok[0] == '$')
                {
#ifdef log_string
                        {
                                char sbuf[128];
                                snprintf(sbuf, sizeof(sbuf), "load_exits_sfx: ok=%d bad=%d", line_ok, line_bad);
                                log_string(sbuf);
                        }
#endif
                        break;
                }

                /* Expect the first token to be a room vnum */
                if (!is_number((char *)vtok))
                {
#ifdef log_string
                        {
                                char sbuf[160];
                                snprintf(sbuf, sizeof(sbuf),
                                         "load_exits_sfx: expected vnum or '$', got '%s'", vtok);
                                log_string(sbuf);
                        }
#endif
                        bug("load_exits_sfx: bad leading token", 0);
                        fread_to_eol(fp);
                        ++line_bad;
                        continue;
                }

                const int vnum = atoi(vtok);
                ROOM_INDEX_DATA *room = get_room_index(vnum);
                if (room == NULL)
                {
                        bug("load_exits_sfx: bad room vnum %d", vnum);
                        fread_to_eol(fp);
                        ++line_bad;
                        continue;
                }

                /* ---- Read and copy tokens into owned buffers (avoid static buffer clobber) ---- */
                char dir_tok[MAX_INPUT_LENGTH];
                char act_tok[MAX_INPUT_LENGTH];
                char file_tok[MAX_INPUT_LENGTH];
                {
                        const char *w;

                        w = fread_word(fp);
                        strncpy(dir_tok, w, sizeof(dir_tok) - 1);
                        dir_tok[sizeof(dir_tok) - 1] = '\0';

                        w = fread_word(fp);
                        strncpy(act_tok, w, sizeof(act_tok) - 1);
                        act_tok[sizeof(act_tok) - 1] = '\0';

                        w = fread_word(fp);
                        strncpy(file_tok, w, sizeof(file_tok) - 1);
                        file_tok[sizeof(file_tok) - 1] = '\0';
                }

                int status = 0;
                int vol = fread_number(fp, &status);
                fread_to_eol(fp);

                /* Map direction with the MUD’s own resolver */
                int dir = get_dir((char *)dir_tok);

#ifdef log_string
                {
                        char sbuf[240];
                        snprintf(sbuf, sizeof(sbuf),
                                 "EXITS_SFX line: vnum=%d dir_tok=%s dir=%d action=%s file=%s vol=%d",
                                 vnum, dir_tok, dir, act_tok, file_tok, vol);
                        log_string(sbuf);
                }
#endif

                if (dir < 0 || dir > 5)
                {
#ifdef log_string
                        {
                                char sbuf[160];
                                snprintf(sbuf, sizeof(sbuf),
                                         "load_exits_sfx: vnum %d bad dir '%s'", vnum, dir_tok);
                                log_string(sbuf);
                        }
#endif
                        bug("load_exits_sfx: bad dir", 0);
                        ++line_bad;
                        continue;
                }

                if (room->exit[dir] == NULL)
                {
#ifdef log_string
                        {
                                char sbuf[160];
                                snprintf(sbuf, sizeof(sbuf),
                                         "load_exits_sfx: vnum %d has no exit %s",
                                         vnum, directions[dir].name);
                                log_string(sbuf);
                        }
#endif
                        bug("load_exits_sfx: missing exit", vnum);
                        ++line_bad;
                        continue;
                }

                EXIT_DATA *ex = room->exit[dir];

                /* Normalise volume and store per action */
                vol = URANGE(1, vol, 100);

                if (!str_cmp(act_tok, "open"))
                {
                        if (ex->sfx_open != NULL)
                        {
                                free_string(ex->sfx_open);
                        }
                        ex->sfx_open = str_dup(file_tok);
                        ex->sfx_open_vol = vol;

#ifdef log_string
                        {
                                char sbuf[256];
                                snprintf(sbuf, sizeof(sbuf),
                                         "EXITS_SFX: vnum=%d dir=%s set OPEN '%s' vol=%d",
                                         vnum, directions[dir].name, file_tok, ex->sfx_open_vol);
                                log_string(sbuf);
                        }
#endif
                        ++line_ok;
                }
                else if (!str_cmp(act_tok, "close"))
                {
                        if (ex->sfx_close != NULL)
                        {
                                free_string(ex->sfx_close);
                        }
                        ex->sfx_close = str_dup(file_tok);
                        ex->sfx_close_vol = vol;

#ifdef log_string
                        {
                                char sbuf[256];
                                snprintf(sbuf, sizeof(sbuf),
                                         "EXITS_SFX: vnum=%d dir=%s set CLOSE '%s' vol=%d",
                                         vnum, directions[dir].name, file_tok, ex->sfx_close_vol);
                                log_string(sbuf);
                        }
#endif
                        ++line_ok;
                }
                else if (!str_cmp(act_tok, "lock"))
                {
                        if (ex->sfx_lock)
                                free_string(ex->sfx_lock);
                        ex->sfx_lock = str_dup(file_tok);
                        ex->sfx_lock_vol = URANGE(1, vol, 100);
                        log_stringf("EXITS_SFX: vnum=%d dir=%s set LOCK '%s' vol=%d",
                                    vnum, directions[dir].name, file_tok, ex->sfx_lock_vol);
                        ++line_ok;
                }
                else if (!str_cmp(act_tok, "unlock"))
                {
                        if (ex->sfx_unlock)
                                free_string(ex->sfx_unlock);
                        ex->sfx_unlock = str_dup(file_tok);
                        ex->sfx_unlock_vol = URANGE(1, vol, 100);
                        log_stringf("EXITS_SFX: vnum=%d dir=%s set UNLOCK '%s' vol=%d",
                                    vnum, directions[dir].name, file_tok, ex->sfx_unlock_vol);
                        ++line_ok;
                }
                else
                {
#ifdef log_string
                        {
                                char sbuf[200];
                                snprintf(sbuf, sizeof(sbuf),
                                         "load_exits_sfx: vnum %d bad action '%s'", vnum, act_tok);
                                log_string(sbuf);
                        }
#endif
                        bug("load_exits_sfx: bad action", 0);
                        ++line_bad;
                }
        }
}

/*
 * Load room-specific looping media.
 *
 * Format:
 *
 *     #ROOMS_AMBIENT
 *     <room vnum> <relative path> <volume>
 *     ...
 *     $
 *
 * The path prefix determines the media layer:
 *
 *     ambient/...  -> environmental ambience
 *     music/...    -> musical layer
 *
 * Examples:
 *
 *     25741 ambient/room/25741.mp3 15
 *     25741 music/room/25741.mp3 20
 *
 * A room may have one entry for each layer.
 * Later duplicate entries replace earlier entries for that same layer.
 */
void load_rooms_ambient(FILE *fp)
{
        ROOM_INDEX_DATA *room;
        const char      *word;
        char             vnum_tok[MAX_INPUT_LENGTH];
        char             file_tok[MAX_INPUT_LENGTH];
        char             buf[MAX_STRING_LENGTH];
        int              vnum;
        int              vol;
        int              stat;

        for (;;)
        {
                /*
                 * Read the first token separately because fread_word()
                 * commonly returns storage that is reused by subsequent
                 * calls. Copy it before reading anything else.
                 */
                word = fread_word(fp);

                strncpy(vnum_tok, word, sizeof(vnum_tok) - 1);
                vnum_tok[sizeof(vnum_tok) - 1] = '\0';

                if (vnum_tok[0] == '\0' || !str_cmp(vnum_tok, "$"))
                        break;

                /*
                 * Read the filename before resolving the room so an invalid
                 * room still consumes the complete line and leaves the parser
                 * correctly aligned.
                 */
                word = fread_word(fp);

                strncpy(file_tok, word, sizeof(file_tok) - 1);
                file_tok[sizeof(file_tok) - 1] = '\0';

                stat = 0;
                vol = fread_number(fp, &stat);

                /*
                 * Discard comments or trailing material and advance to the
                 * next physical line.
                 */
                fread_to_eol(fp);

                if (!is_number(vnum_tok))
                {
                        sprintf(buf,
                                "load_rooms_ambient: expected room vnum or '$', got '%s' (ignoring line)",
                                vnum_tok);
                        log_string(buf);
                        continue;
                }

                vnum = atoi(vnum_tok);

                room = get_room_index(vnum);

                if (!room)
                {
                        sprintf(buf,
                                "load_rooms_ambient: unknown room vnum %d (ignoring line)",
                                vnum);
                        log_string(buf);
                        continue;
                }

                if (file_tok[0] == '\0')
                {
                        sprintf(buf,
                                "load_rooms_ambient: room %d has no media filename (ignoring line)",
                                vnum);
                        log_string(buf);
                        continue;
                }

                /*
                 * fread_number() leaves stat at zero on success and sets it
                 * non-zero when the number is malformed.
                 */
                if (stat != 0)
                {
                        sprintf(buf,
                                "load_rooms_ambient: room %d file '%s' has no valid volume (ignoring line)",
                                vnum,
                                file_tok);
                        log_string(buf);
                        continue;
                }

                if (vol < 0 || vol > 100)
                {
                        sprintf(buf,
                                "load_rooms_ambient: room %d file '%s' has invalid volume %d (ignoring line)",
                                vnum,
                                file_tok,
                                vol);
                        log_string(buf);
                        continue;
                }

                /*
                 * Require a complete directory prefix rather than merely
                 * checking the first few letters. This prevents paths such as
                 * "musicbox/foo.mp3" being mistaken for the music layer.
                 */
                if (!str_prefix("ambient/", file_tok))
                {
                        if (room->ambient_sound)
                                free_string(room->ambient_sound);

                        room->ambient_sound = str_dup(file_tok);
                        room->ambient_volume = vol;

                        sprintf(buf,
                                "ROOMS_AMBIENT: room %d ambient='%s' volume=%d",
                                vnum,
                                room->ambient_sound,
                                room->ambient_volume);
                        log_string(buf);
                }
                else if (!str_prefix("music/", file_tok))
                {
                        if (room->music_sound)
                                free_string(room->music_sound);

                        room->music_sound = str_dup(file_tok);
                        room->music_volume = vol;

                        sprintf(buf,
                                "ROOMS_AMBIENT: room %d music='%s' volume=%d",
                                vnum,
                                room->music_sound,
                                room->music_volume);
                        log_string(buf);
                }
                else
                {
                        sprintf(buf,
                                "load_rooms_ambient: room %d path '%s' must begin with 'ambient/' or 'music/' (ignoring line)",
                                vnum,
                                file_tok);
                        log_string(buf);
                }
        }
}

/*
 * Snarf a shop section.
 */
void load_shops(FILE *fp)
{
        SHOP_DATA *pShop;
        int stat;

        for (;;)
        {
                MOB_INDEX_DATA *pMobIndex;
                int iTrade;

                pShop = alloc_perm(sizeof(*pShop));
                pShop->keeper = fread_number(fp, &stat);
                if (pShop->keeper == 0)
                        break;

                for (iTrade = 0; iTrade < MAX_TRADE; iTrade++)
                        pShop->buy_type[iTrade] = fread_number(fp, &stat);

                pShop->profit_buy = fread_number(fp, &stat);
                pShop->profit_sell = fread_number(fp, &stat);
                pShop->open_hour = fread_number(fp, &stat);
                pShop->close_hour = fread_number(fp, &stat);
                fread_to_eol(fp);
                pMobIndex = get_mob_index(pShop->keeper);
                pMobIndex->pShop = pShop;

                if (!shop_first)
                        shop_first = pShop;
                if (shop_last)
                        shop_last->next = pShop;

                shop_last = pShop;
                pShop->next = NULL;
                top_shop++;
        }

        return;
}

/*
 * Read and retain one individual name choice.
 *
 * NULL means inherit.
 * An allocated empty string means explicitly none.
 */
static char *read_mob_special_name(FILE *fp, int vnum)
{
        const char *name;
        char buf[MAX_STRING_LENGTH];

        name = fread_word(fp);

        if (!str_cmp(name, "inherit"))
                return NULL;

        if (!str_cmp(name, "none"))
                return str_dup("");

        if (!spec_lookup(name))
        {
                snprintf(
                    buf, sizeof(buf),
                    "[MOB SPECIALS] vnum %d: unknown function '%s'.",
                    vnum, name);
                log_string(buf);
                exit(1);
        }

        return str_dup(name);
}

/*
 * Finalise all prototypes after every area section has loaded,
 * before the first area reset creates live mobiles.
 */
static void initialise_mob_specials(void)
{
        MOB_INDEX_DATA *index;
        char error[MAX_STRING_LENGTH];
        char buf[MAX_STRING_LENGTH];
        int hash;

        for (hash = 0; hash < MAX_KEY_HASH; hash++)
        {
                for (index = mob_index_hash[hash];
                     index;
                     index = index->next)
                {
                        if (!resolve_mob_index_specials(
                                index, error, sizeof(error)))
                        {
                                snprintf(
                                    buf, sizeof(buf),
                                    "[MOB SPECIALS] vnum %d: %.700s.",
                                    index->vnum, error);
                                log_string(buf);
                                exit(1);
                        }

                        index->spec_fun_exp_modifier =
                            mob_specials_exp_bonus(&index->specials);
                }
        }

        log_string(
            "[MOB SPECIALS] Three-slot initialisation complete.");
}

/*
 * M: legacy whole-set singleton/none/inherit selection.
 * N: replace one individual slot name.
 * P: replace the complete individual probability policy.
 *
 * All choices remain unresolved until all area sections have loaded.
 */
void load_specials(FILE *fp)
{
        MOB_INDEX_DATA *index;
        const char *text;
        char *name;
        char letter;
        char buf[MAX_STRING_LENGTH];
        int chance[MOB_SPECIAL_SLOTS];
        int vnum;
        int stat;
        int i;
        int slot;

        for (;;)
        {
                letter = fread_letter(fp);

                if (letter == 'S')
                        return;

                if (letter == '*')
                {
                        fread_to_eol(fp);
                        continue;
                }

                if (letter != 'M'
                &&  letter != 'N'
                &&  letter != 'P')
                {
                        bug(
                            "Load_specials: letter '%c' not *MNPS.",
                            letter);
                        exit(1);
                }

                vnum = fread_number(fp, &stat);
                index = get_mob_index(vnum);

                if (!index)
                {
                        bug("Load_specials: unknown mobile %d.", vnum);
                        exit(1);
                }

                if (letter == 'M')
                {
                        name = read_mob_special_name(fp, vnum);

                        for (i = 0; i < MOB_SPECIAL_SLOTS; i++)
                        {
                                if (index->area_special_name[i])
                                {
                                        free_string(
                                            index->area_special_name[i]);
                                }

                                index->area_special_name[i] =
                                    name ? str_dup("") : NULL;

                                index->area_spec_chance[i] =
                                    name ? 0 : MOB_TEMPLATE_UNSET;
                        }

                        if (name)
                        {
                                free_string(index->area_special_name[0]);
                                index->area_special_name[0] = name;

                                index->area_spec_chance[0] =
                                    name[0] ? 100 : 0;
                        }
                }
                else if (letter == 'N')
                {
                        slot = fread_number(fp, &stat);

                        if (slot < 1 || slot > MOB_SPECIAL_SLOTS)
                        {
                                bug(
                                    "Load_specials: slot must be 1..3 "
                                    "for vnum %d.",
                                    vnum);
                                exit(1);
                        }

                        name = read_mob_special_name(fp, vnum);

                        if (index->area_special_name[slot - 1])
                        {
                                free_string(
                                    index->area_special_name[slot - 1]);
                        }

                        index->area_special_name[slot - 1] = name;
                }
                else
                {
                        text = fread_word(fp);

                        if (!str_cmp(text, "inherit")
                        ||  !str_cmp(text, "auto"))
                        {
                                for (i = 0; i < MOB_SPECIAL_SLOTS; i++)
                                {
                                        chance[i] =
                                            !str_cmp(text, "inherit")
                                            ? MOB_TEMPLATE_UNSET
                                            : MOB_SPECIAL_AUTO;
                                }
                        }
                        else
                        {
                                for (i = 0; i < MOB_SPECIAL_SLOTS; i++)
                                {
                                        if (i > 0)
                                                text = fread_word(fp);

                                        if (!parse_mob_special_percent(
                                                text, &chance[i]))
                                        {
                                                snprintf(
                                                    buf, sizeof(buf),
                                                    "[MOB SPECIALS] vnum %d: "
                                                    "invalid probability '%s'.",
                                                    vnum, text);
                                                log_string(buf);
                                                exit(1);
                                        }
                                }
                        }

                        if (!mob_special_policy_valid(chance))
                        {
                                bug(
                                    "Load_specials: probabilities must "
                                    "total 100 (or all-zero for an empty "
                                    "set), vnum %d.",
                                    vnum);
                                exit(1);
                        }

                        for (i = 0; i < MOB_SPECIAL_SLOTS; i++)
                                index->area_spec_chance[i] = chance[i];
                }

                fread_to_eol(fp);
        }
}

void load_down_time(void)
{
        FILE *fp;

        down_time = str_dup("*");
        warning1 = str_dup("*");
        warning2 = str_dup("*");

        if (!(fp = fopen(DOWN_TIME_FILE, "r")))
                return;

        for (;;)
        {
                char *word;
                char letter;

                do
                {
                        letter = getc(fp);
                        if (feof(fp))
                        {
                                fclose(fp);
                                return;
                        }
                } while (isspace(letter));

                ungetc(letter, fp);

                word = fread_word(fp);

                if (!str_cmp(word, "DOWNTIME"))
                {
                        free_string(down_time);
                        down_time = fread_string(fp);
                }

                if (!str_cmp(word, "WARNINGA"))
                {
                        free_string(warning1);
                        warning1 = fread_string(fp);
                }

                if (!str_cmp(word, "WARNINGB"))
                {
                        free_string(warning2);
                        warning2 = fread_string(fp);
                }
        }
}

/*
 * Translate all room exits from virtual to real.
 * Has to be done after all rooms are read in.
 * Check for bad or suspicious reverse exits.
 */
void fix_exits(void)
{
        EXIT_DATA *pexit;
        ROOM_INDEX_DATA *pRoomIndex;
        int iHash;
        int door;

        for (iHash = 0; iHash < MAX_KEY_HASH; iHash++)
        {
                for (pRoomIndex = room_index_hash[iHash];
                     pRoomIndex;
                     pRoomIndex = pRoomIndex->next)
                {
                        bool fexit;

                        fexit = FALSE;
                        for (door = 0; door <= 5; door++)
                        {
                                if ((pexit = pRoomIndex->exit[door]))
                                {
                                        fexit = TRUE;
                                        if (pexit->vnum <= 0)
                                                pexit->to_room = NULL;
                                        else
                                                pexit->to_room = get_room_index(pexit->vnum);
                                }
                        }

                        if (!fexit)
                                SET_BIT(pRoomIndex->room_flags, ROOM_NO_MOB);
                }
        }
        return;
}

/*
 * Repopulate areas periodically.
 */
void area_update(void)
{
        AREA_DATA *pArea;

        sprintf(last_function, "entering area_update");

        for (pArea = area_first; pArea; pArea = pArea->next)
        {
                CHAR_DATA *pch;

                if (++pArea->age < 8)
                        continue;

                /*
                 * Check for PC's.
                 */
                if (pArea->nplayer > 0 && pArea->age == 14)
                {
                        for (pch = char_list; pch; pch = pch->next)
                        {
                                if (!IS_NPC(pch) && IS_AWAKE(pch) && pch->in_room && pch->in_room->area == pArea)
                                {
                                        if (pArea->reset_message && pArea->reset_message[0] != '\0')
                                                send_to_char(pArea->reset_message, pch);
                                        else if (can_hear(pch))
                                                send_to_char("You hear the patter of little feet.\n\r", pch);

                                        media_notify_area_reset(pch, pArea);
                                }
                        }
                }

                /*
                 * Check age and reset.
                 * Note: Mud School resets every 3 minutes (not 15).
                 */
                if (!pArea->nplayer || pArea->age > 14)
                {
                        ROOM_INDEX_DATA *pRoomIndex;

                        reset_area(pArea);
                        pArea->age = number_range(0, 3);
                        pRoomIndex = get_room_index(ROOM_VNUM_SCHOOL);

                        if (pRoomIndex && pArea == pRoomIndex->area)
                                pArea->age = 12;
                }
        }

        sprintf(last_function, "leaving area_update");
        return;
}

/*
 * Reset one area.
 */
void reset_area(AREA_DATA *pArea)
{
        CHAR_DATA *mob;
        RESET_DATA *pReset;
        int level;
        bool last;

        OBJ_DATA *obj;
        OBJ_INDEX_DATA *pObjIndex;
        ROOM_INDEX_DATA *pRoomIndex;

        mob = NULL;
        last = TRUE;
        level = 0;

        for (pReset = pArea->reset_first; pReset; pReset = pReset->next)
        {
                OBJ_DATA *obj_to;
                EXIT_DATA *pexit;
                MOB_INDEX_DATA *pMobIndex;
                OBJ_INDEX_DATA *pObjToIndex;

                switch (pReset->command)
                {
                default:
                        bug("Reset_area: bad command %c.", pReset->command);
                        break;

                case 'M':
                        if (!(pMobIndex = get_mob_index(pReset->arg1)))
                        {
                                bug("Reset_area: 'M': bad vnum %d.", pReset->arg1);
                                continue;
                        }

                        if (!(pRoomIndex = get_room_index(pReset->arg3)))
                        {
                                bug("Reset_area: 'R': bad vnum %d.", pReset->arg3);
                                continue;
                        }

                        if (!undead_can_spawn_in_room(pMobIndex, pRoomIndex))
                        {
                                mob = NULL;
                                level = 0;
                                last = FALSE;
                                break;
                        }

                        level = URANGE(0, pMobIndex->level - 2, LEVEL_HERO);

                        if (pMobIndex->count - pMobIndex->purchased_count >= pReset->arg2)
                        {
                                last = FALSE;
                                break;
                        }

                        if (IS_SET(pArea->area_flags, AREA_FLAG_NO_QUEST))
                                SET_BIT(pMobIndex->act, ACT_NO_QUEST);

                        mob = create_mobile(pMobIndex);
                        mob->exp_modifier = pArea->exp_modifier + pMobIndex->spec_fun_exp_modifier;

                        /*
                         * Check for pet shop.
                         */
                        {
                                ROOM_INDEX_DATA *pRoomIndexPrev;

                                pRoomIndexPrev = get_room_index(pRoomIndex->vnum - 1);
                                if (pRoomIndexPrev && IS_SET(pRoomIndexPrev->room_flags, ROOM_PET_SHOP))
                                        SET_BIT(mob->act, ACT_PET);
                        }

                        if (room_is_dark(pRoomIndex))
                        {
                                SET_BIT(
                                    mob->affected_by,
                                    AFF_INFRARED);

                                SET_BIT(
                                    mob->intrinsic_affected_by,
                                    AFF_INFRARED);
                        }

                        char_to_room(mob, pRoomIndex);;
                        level = URANGE(0, mob->level - 2, LEVEL_HERO);
                        last = TRUE;
                        break;

                case 'O':
                        if (!(pObjIndex = get_obj_index(pReset->arg1)))
                        {
                                bug("Reset_area: 'O': bad vnum %d.", pReset->arg1);
                                continue;
                        }

                        if (!(pRoomIndex = get_room_index(pReset->arg3)))
                        {
                                bug("Reset_area: 'R': bad vnum %d.", pReset->arg3);
                                continue;
                        }

                        if (((pArea->nplayer > 0) && (pObjIndex->item_type != ITEM_HOARD)) || (count_obj_list(pObjIndex, pRoomIndex->contents) > 0))
                        {
                                last = FALSE;
                                break;
                        }

                        if (IS_SET(pObjIndex->extra_flags, ITEM_DONOT_RANDOMISE))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(level), "common", CREATED_NO_RANDOMISER);
                                obj->cost = 0;
                        }
                        else if (IS_SET(pObjIndex->extra_flags, ITEM_FICKLE))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(level), "common", CREATED_FICKLE_RANDOMISER);
                                obj->cost = 0;
                        }
                        else if ((IS_SET(pObjIndex->extra_flags, ITEM_WEAK_RANDOMISE) || (level < RANDOMISER_MIN_LEVEL)))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(level), "common", CREATED_WEAK_RANDOMISER);
                                obj->cost = 0;
                        }
                        else
                        {
                                obj = create_object(pObjIndex, number_fuzzy(level), "common", CREATED_STRONG_RANDOMISER);
                                obj->cost = 0;
                        }

                        if (obj->level > LEVEL_HERO)
                        {
                                obj->level = LEVEL_HERO;
                        }

                        obj_to_room(obj, pRoomIndex);
                        last = TRUE;
                        break;

                case 'I':
                        /*
                         * New item to room reset by Gezhp 2000
                         * I <item vnum> <item level> <room vnum> <max count in room>
                         */
                        if (!(pObjIndex = get_obj_index(pReset->arg0)))
                        {
                                bug("Reset_area: 'I': bad item vnum: %d", pReset->arg0);
                                continue;
                        }

                        if (pReset->arg1 < 0)
                        {
                                bug("Reset_area: 'I': bad item level: %d", pReset->arg1);
                                continue;
                        }

                        if (!(pRoomIndex = get_room_index(pReset->arg2)))
                        {
                                bug("Reset_area: 'R': bad room vnum: %d", pReset->arg2);
                                continue;
                        }

                        if (pReset->arg3 < 0)
                        {
                                bug("Reset_area: 'I': bad max count: %d", pReset->arg3);
                                continue;
                        }

                        if (((pArea->nplayer > 0) && (pObjIndex->item_type != ITEM_HOARD)) || (count_obj_list(pObjIndex, pRoomIndex->contents) >= pReset->arg3))
                        {
                                last = FALSE;
                                break;
                        }

                        if (IS_SET(pObjIndex->extra_flags, ITEM_DONOT_RANDOMISE))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(pReset->arg1), "common", CREATED_NO_RANDOMISER);
                                obj->cost = 0;
                        }
                        else if (IS_SET(pObjIndex->extra_flags, ITEM_FICKLE))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(pReset->arg1), "common", CREATED_FICKLE_RANDOMISER);
                                obj->cost = 0;
                        }
                        else if ((IS_SET(pObjIndex->extra_flags, ITEM_WEAK_RANDOMISE) || (level < RANDOMISER_MIN_LEVEL)))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(pReset->arg1), "common", CREATED_WEAK_RANDOMISER);
                                obj->cost = 0;
                        }
                        else
                        {
                                obj = create_object(pObjIndex, number_fuzzy(pReset->arg1), "common", CREATED_STRONG_RANDOMISER);
                                obj->cost = 0;
                        }

                        if (obj->level > LEVEL_HERO)
                        {
                                obj->level = LEVEL_HERO;
                        }

                        obj_to_room(obj, pRoomIndex);
                        last = TRUE;
                        break;

                case 'P':
                        if (!(pObjIndex = get_obj_index(pReset->arg1)))
                        {
                                bug("Reset_area: 'P': bad vnum %d.", pReset->arg1);
                                continue;
                        }

                        if (!(pObjToIndex = get_obj_index(pReset->arg3)))
                        {
                                bug("Reset_area: 'P': bad vnum %d.", pReset->arg3);
                                continue;
                        }

                        if (pObjToIndex == pObjIndex)
                        {
                                bug("Reset_area: 'P': object loaded in itself %d.", pReset->arg3);
                                continue;
                        }

                        /* Below prevents you from being able to load multiple copies of one item in a container.
                           If you comment it out, you will have some containers filling up with items, wicker basket
                           in gnome village for example. Needs to be fixed properly. */

                        if ((pArea->nplayer > 0) || !(obj_to = get_obj_type(pObjToIndex)) || (count_obj_list(pObjIndex, obj_to->contains) > 0))
                        {
                                last = FALSE;
                                break;
                        }

                        if (IS_SET(pObjIndex->extra_flags, ITEM_DONOT_RANDOMISE))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(obj_to->level), "common", CREATED_NO_RANDOMISER);
                                obj_to_obj(obj, obj_to);
                        }
                        else if (IS_SET(pObjIndex->extra_flags, ITEM_FICKLE))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(obj_to->level), "common", CREATED_FICKLE_RANDOMISER);
                                obj_to_obj(obj, obj_to);
                        }
                        else if ((IS_SET(pObjIndex->extra_flags, ITEM_WEAK_RANDOMISE) || (level < RANDOMISER_MIN_LEVEL)))
                        {
                                obj = create_object(pObjIndex, number_fuzzy(obj_to->level), "common", CREATED_WEAK_RANDOMISER);
                                obj_to_obj(obj, obj_to);
                        }
                        else
                        {
                                obj = create_object(pObjIndex, number_fuzzy(obj_to->level), "common", CREATED_STRONG_RANDOMISER);
                                obj_to_obj(obj, obj_to);
                        }

                        if (obj->level > LEVEL_HERO)
                        {
                                obj->level = LEVEL_HERO;
                        }

                        last = TRUE;
                        break;

                case 'G':
                case 'E':
                        if (!(pObjIndex = get_obj_index(pReset->arg1)))
                        {
                                bug("Reset_area: 'E' or 'G': bad vnum %d.", pReset->arg1);
                                continue;
                        }

                        if (!last)
                                break;

                        if (!mob)
                        {
                                char buf[MAX_STRING_LENGTH];
                                bug("Reset_area: 'E' or 'G': null mob for vnum %d.",
                                    pReset->arg1);
                                sprintf(buf, "In area: %s\n", pArea->name);
                                log_string(buf);
                                last = FALSE;
                                break;
                        }

                        if (mob->pIndexData->pShop)
                        {
                                /* A keeper can sell and wear copies of the same item. */
                                const int base_level = pReset->command == 'G'
                                    ? pObjIndex->shop_level : pObjIndex->level;
                                int olevel;

                                if (base_level == 0)
                                {
                                        switch (pObjIndex->item_type)
                                        {
                                        default:
                                                olevel = 0;
                                                break;

                                        case ITEM_PILL:
                                                olevel = number_range(0, 10);
                                                break;

                                        case ITEM_PAINT:
                                                olevel = number_range(0, 10);
                                                break;

                                        case ITEM_POTION:
                                                olevel = number_range(0, 10);
                                                break;

                                        case ITEM_SCROLL:
                                                olevel = number_range(5, 15);
                                                break;

                                        case ITEM_WAND:
                                        case ITEM_COMBAT_PULSE:
                                        case ITEM_DEFENSIVE_PULSE:
                                                olevel = number_range(10, 20);
                                                break;

                                        case ITEM_STAFF:
                                                olevel = number_range(15, 25);
                                                break;

                                        case ITEM_ARMOR:
                                                olevel = number_range(5, 15);
                                                break;

                                        case ITEM_WEAPON:
                                                if (pReset->command == 'G')
                                                        olevel = number_range(5, 15);
                                                else
                                                        olevel = number_fuzzy(level);
                                                break;
                                        }
                                }
                                else
                                {
                                        /* Bit of wobble on item levels hard-set for stores, unless the objects
                                         also have the donot_randomise flag on them -- Owl 30/12/23 */

                                        if (IS_SET(pObjIndex->extra_flags, ITEM_DONOT_RANDOMISE)
                                        ||  (IS_SET(pObjIndex->extra_flags, ITEM_FICKLE)
                                        &&   number_range(0, 2) == 0))
                                        {
                                                olevel = base_level;
                                        }
                                        else
                                        {
                                                olevel = number_fuzzy(base_level);
                                        }

                                        if (base_level >= LEVEL_HERO)
                                        {
                                                olevel = LEVEL_HERO;
                                        }
                                }

                                if (IS_SET(pObjIndex->extra_flags, ITEM_DONOT_RANDOMISE))
                                {
                                        obj = create_object(pObjIndex, olevel, "common", CREATED_NO_RANDOMISER);
                                }
                                else if (IS_SET(pObjIndex->extra_flags, ITEM_FICKLE))
                                {
                                        obj = create_object(pObjIndex, olevel, "common", CREATED_FICKLE_RANDOMISER);
                                }
                                else if ((IS_SET(pObjIndex->extra_flags, ITEM_WEAK_RANDOMISE) || (olevel < RANDOMISER_MIN_LEVEL)))
                                {
                                        obj = create_object(pObjIndex, olevel, "common", CREATED_WEAK_RANDOMISER);
                                }
                                else
                                {
                                        obj = create_object(pObjIndex, olevel, "common", CREATED_STRONG_RANDOMISER);
                                }

                                if (obj->level > LEVEL_HERO)
                                {
                                        obj->level = LEVEL_HERO;
                                }

                                if (pReset->command == 'G')
                                        SET_BIT(obj->extra_flags, ITEM_INVENTORY);
                        }
                        else
                        {
                                /* Make sure MUD School loot is level 1 */
                                if ((IS_SET(pArea->area_flags, AREA_FLAG_SCHOOL) && level <= 5))
                                {
                                        obj = create_object(pObjIndex, 1, "common", CREATED_NO_RANDOMISER);
                                }
                                else if ((IS_SET(pObjIndex->extra_flags, ITEM_DONOT_RANDOMISE)))
                                {
                                        obj = create_object(pObjIndex, number_fuzzy(level), rank_char(mob), CREATED_NO_RANDOMISER);
                                }
                                else if ((IS_SET(pObjIndex->extra_flags, ITEM_FICKLE)))
                                {
                                        obj = create_object(pObjIndex, number_fuzzy(level), rank_char(mob), CREATED_FICKLE_RANDOMISER);
                                }
                                else if ((IS_SET(pObjIndex->extra_flags, ITEM_WEAK_RANDOMISE)) || (level < RANDOMISER_MIN_LEVEL))
                                {
                                        obj = create_object(pObjIndex, number_fuzzy(level), rank_char(mob), CREATED_WEAK_RANDOMISER);
                                }
                                else
                                {
                                        obj = create_object(pObjIndex, number_fuzzy(level), rank_char(mob), CREATED_STRONG_RANDOMISER);
                                }

                                if (obj->level > LEVEL_HERO)
                                {
                                        obj->level = LEVEL_HERO;
                                }
                        }

                        obj_to_char(obj, mob);

                        if (pReset->command == 'E')
                        {
                                equip_char(mob, obj, pReset->arg3);
                                apply_spawn_body_weapon_region(mob, obj, pReset->arg3);

                                switch (pReset->arg3)
                                {
                                case WEAR_WIELD:
                                        mob->exp_modifier += 10;
                                        break;

                                case WEAR_DUAL:
                                case WEAR_SHIELD:
                                        mob->exp_modifier += 5;
                                        break;

                                case WEAR_HOLD:
                                        if (obj->item_type == ITEM_WAND || obj->item_type == ITEM_STAFF || obj->item_type == ITEM_POTION || obj->item_type == ITEM_PILL || obj->item_type == ITEM_SCROLL)
                                        {
                                                mob->exp_modifier += 5;
                                        }
                                        break;
                                }
                        }

                        last = TRUE;
                        break;

                case 'D':
                        if (!(pRoomIndex = get_room_index(pReset->arg1)))
                        {
                                bug("Reset_area: 'D': bad vnum %d.", pReset->arg1);
                                continue;
                        }

                        /* R resets move exits, but this reset follows its door. */
                        if (!(pexit = pReset->door))
                                break;

                        /* Bashed doors persist across resets */
                        if (!IS_SET(pexit->exit_info, EX_BASHED))
                                switch (pReset->arg3)
                                {
                                case 0:
                                        REMOVE_BIT(pexit->exit_info, EX_CLOSED);
                                        REMOVE_BIT(pexit->exit_info, EX_LOCKED);
                                        break;

                                case 1:
                                        SET_BIT(pexit->exit_info, EX_CLOSED);
                                        REMOVE_BIT(pexit->exit_info, EX_LOCKED);
                                        break;

                                case 2:
                                        SET_BIT(pexit->exit_info, EX_CLOSED);
                                        SET_BIT(pexit->exit_info, EX_LOCKED);
                                        break;
                                }

                        last = TRUE;
                        break;

                case 'R':
                        if (!(pRoomIndex = get_room_index(pReset->arg1)))
                        {
                                bug("Reset_area: 'R': bad vnum %d.", pReset->arg1);
                                continue;
                        }

                        {
                                int d0;
                                int d1;

                                if (pReset->arg2 < 0)
                                {
                                        int occupied[6];
                                        int count = 0;
                                        int limit = -pReset->arg2;

                                        /* Keep absent directions absent in this mode. */
                                        for (d0 = 0; d0 < limit; d0++)
                                                if (pRoomIndex->exit[d0])
                                                        occupied[count++] = d0;

                                        for (d0 = 0; d0 < count - 1; d0++)
                                        {
                                                d1 = number_range(d0, count - 1);
                                                pexit = pRoomIndex->exit[occupied[d0]];
                                                pRoomIndex->exit[occupied[d0]] = pRoomIndex->exit[occupied[d1]];
                                                pRoomIndex->exit[occupied[d1]] = pexit;
                                        }
                                }
                                else
                                {
                                        for (d0 = 0; d0 < pReset->arg2 - 1; d0++)
                                        {
                                                d1 = number_range(d0, pReset->arg2 - 1);
                                                pexit = pRoomIndex->exit[d0];
                                                pRoomIndex->exit[d0] = pRoomIndex->exit[d1];
                                                pRoomIndex->exit[d1] = pexit;
                                        }
                                }
                        }
                        break;
                }
        }

        /*
         *  Reset container lids, traps with exhausted charges.
         *  This is a bit of a cpu hog so do it only once every 10 resets.
         *  Gezhp 2000
         */
        if (--pArea->container_reset_timer < 1)
        {
                for (obj = object_list; obj; obj = obj->next)
                {
                        if (!obj->deleted && obj->in_room && obj->in_room->area == pArea)
                        {
                                if (obj->item_type == ITEM_CONTAINER)
                                        obj->value[1] = obj->pIndexData->value[1];

                                if (IS_SET(obj->extra_flags, ITEM_TRAP) && !obj->trap_charge)
                                        obj->trap_charge = obj->pIndexData->trap_charge;
                        }
                }

                pArea->container_reset_timer = 10;
        }
}

/* The shared index owns the population count, including runtime variants. */
static CHAR_DATA *spawn_mobile(MOB_INDEX_DATA *index, MOB_INDEX_DATA *pMobIndex,
                               int level, int roll, int span);

/* Create an instance of a mobile. */
CHAR_DATA *create_mobile(MOB_INDEX_DATA *pMobIndex)
{
        return create_mobile_at_level(pMobIndex, 0);
}

/* A positive level is fixed; zero retains the normal random variation. */
CHAR_DATA *create_mobile_at_level(MOB_INDEX_DATA *pMobIndex, int level)
{
        return spawn_mobile(pMobIndex, pMobIndex, level, 0, 0);
}

/* Arena opponents share a vnum, but each can inherit its own profile. */
CHAR_DATA *create_mobile_as(MOB_INDEX_DATA *index, const char *archetype)
{
        MOB_INDEX_DATA variant;
        char error[MAX_STRING_LENGTH];

        if (!index || mob_lookup(archetype) < 0)
                return NULL;

        if (index->mobspec && !str_cmp(index->mobspec, archetype))
                return create_mobile(index);

        variant = *index;
        variant.mobspec = str_dup(archetype);
        initialise_mob_index_flags(&variant);
        if (!resolve_mob_index_specials(&variant, error, sizeof(error)))
        {
                log_string(error);
                free_string(variant.mobspec);
                return NULL;
        }

        /* The live character takes ownership of the variant's name. */
        return spawn_mobile(index, &variant, 0, 0, 0);
}

CHAR_DATA *restore_pet_mobile(MOB_INDEX_DATA *index, int level, int roll, int span)
{
        return spawn_mobile(index, index, level, roll, span);
}

/* A fresh spawn rolls once. Keep the exact fraction for later levels so
 * rounding never accumulates. Only replace the base underneath worn gear
 * and spells. This also keeps a real zero roll distinct from a new draw. */
void mobile_level_stats(CHAR_DATA *mob, MOB_INDEX_DATA *index, int level)
{
        int low = level * level / 4;
        int width = level * level - low;
        int hp, crit, swift;
        if (mob->hp_span == 0)
        {
                mob->hp_roll = number_range(low, level * level) - low;
                mob->hp_span = UMAX(1, width);
        }

        if (mob->spawn_max_hit)
                mob->armor -= interpolate(mob->level, 100, -100);
        else
                mob->armor = 0;
        mob->level = level;
        mob->armor += interpolate(level, 100, -100);
        hp = level * 8 + low
           + (int)(((int64_t)mob->hp_roll * width + mob->hp_span / 2) / mob->hp_span);
        mob->spawn_base_hit = hp * rank_table[rank_sn_index(index)].hp_bonus;
        mob->spawn_hp_mod = index->hp_mod;
        hp = apply_mob_hp_modifier(mob->spawn_base_hit, mob->spawn_hp_mod);
        mob->max_hit = hp + (mob->spawn_max_hit ? mob->max_hit - mob->spawn_max_hit : 0);
        mob->spawn_max_hit = hp;

        mob->spawn_crit_mod = index->crit_mod;
        mob->spawn_haste_mod = index->haste_mod;
        crit = MOB_SPAWN_BASE_CRIT + mob->spawn_crit_mod;
        swift = MOB_SPAWN_BASE_SWIFTNESS + mob->spawn_haste_mod;
        mob->crit += crit - mob->spawn_crit;
        mob->swiftness += swift - mob->spawn_swiftness;
        mob->spawn_crit = crit;
        mob->spawn_swiftness = swift;
}

static CHAR_DATA *spawn_mobile(MOB_INDEX_DATA *index, MOB_INDEX_DATA *pMobIndex,
                               int level, int roll, int span)
{
        CHAR_DATA *mob;
        if (!pMobIndex)
        {
                bug("Create_mobile: NULL pMobIndex.", 0);
                exit(1);
        }

        if (!char_free)
        {
                mob = alloc_perm(sizeof(*mob));
        }
        else
        {
                mob = char_free;
                char_free = char_free->next;
        }

        clear_char(mob);

        if (pMobIndex->player_name
        &&  pMobIndex->player_name[0] != '\0')
        {
                mob->target_id = allocate_target_id();
        }
        else
        {
                mob->target_id = 0;
        }

        mob->pIndexData = index;

        mob->name = pMobIndex->player_name;
        mob->short_descr = pMobIndex->short_descr;
        mob->long_descr = pMobIndex->long_descr;
        mob->description = pMobIndex->description;
        mob->mobspec = pMobIndex->mobspec;
        mob->footstep_gait = pMobIndex->footstep_gait;
        mob->specials = pMobIndex->specials;
        mob->prompt = str_dup("<%hhp %mm %vmv> ");
        mob->rank = pMobIndex->rank;
        mob->level = level > 0 ? level : number_fuzzy(pMobIndex->level);
        mob->act = pMobIndex->act;
        mob->affected_by = pMobIndex->affected_by;
        mob->alignment = pMobIndex->alignment;
        mob->sex = pMobIndex->sex;
        mob->body_form = pMobIndex->body_form;

        mob->resists = pMobIndex->resists;
        mob->vulnerabilities = pMobIndex->vulnerabilities;
        mob->immunes = pMobIndex->immunes;
        mob->attack_parts = pMobIndex->attack_parts;
        mob->dam_mod = pMobIndex->dam_mod;

        mob->height = pMobIndex->height;
        mob->length = pMobIndex->length;
        mob->weight = pMobIndex->weight;
        mob->size = pMobIndex->size;
        mob->language = pMobIndex->language;

        /*
         * Copy the resolved initial phase once. Live transitions are
         * separate and must not rewrite the prototype's initial value.
         */
        if (pMobIndex->initial_ghost_phase < GHOST_PHASE_NONE
        ||  pMobIndex->initial_ghost_phase > GHOST_PHASE_SEMI_MATERIAL)
        {
                bug("Create_mobile: invalid initial ghost phase for vnum %d.",
                    pMobIndex->vnum);
                exit(1);
        }

        mob->ghost_phase = (GHOST_PHASE)pMobIndex->initial_ghost_phase;

        mob->hp_roll = roll;
        mob->hp_span = span;
        mobile_level_stats(mob, pMobIndex, mob->level);
        mob->hit = mob->max_hit;

        if (IS_SET(mob->act, ACT_CLAN_GUARD))
                REMOVE_BIT(mob->affected_by, AFF_HIDE);

        /*
         * Record the mobile's final prototype-derived AFF state as its
         * currently active intrinsic provider mask.
         *
         * This is deliberately after spawn-time prototype corrections such
         * as removing Hide from clan guards.
         */
        mob->intrinsic_affected_by = mob->affected_by;

        mob->next = char_list;
        char_list = mob;
        index->count++;
        return mob;
}

/*
 * Create an instance of an object.
 */
OBJ_DATA *create_object(OBJ_INDEX_DATA *pObjIndex, int level, char *rank, int randomise)
{
        static OBJ_DATA obj_zero;
        OBJ_DATA *obj;
        int i;
        AFFECT_DATA *af;
        AFFECT_DATA *paf;
        AFFECT_DATA *waf;
        const int complete_heal_sn = skill_lookup("complete heal");
        /*        char buf [MAX_STRING_LENGTH]; */

        if (!pObjIndex)
        {
                bug("Create_object: NULL pObjIndex.", 0);
                exit(1);
        }

        /* Limit check for runtime-spawn cap */
        if (pObjIndex->max_instances > 0 && pObjIndex->spawn_count >= pObjIndex->max_instances)
        {
                /* bug("create_object: max_instances hit for vnum %d, returning dummy object.",
                pObjIndex->vnum); */

                OBJ_DATA *obj = alloc_perm(sizeof(*obj));
                *obj = obj_zero;

                obj->pIndexData = pObjIndex;
                obj->level = 0;
                obj->name = str_dup("capped-out object");
                obj->short_descr = str_dup("(capped-out object)");
                obj->description = str_dup("An object that failed to load due to spawn cap.");
                obj->item_type = ITEM_TRASH;
                obj->wear_loc = -1;
                SET_BIT(obj->extra_flags, ITEM_NODROP | ITEM_NOREMOVE); // optional
                obj->deleted = TRUE;                                    // Optional: mark it for cleanup later
                return obj;
        }

        if (!obj_free)
        {
                obj = alloc_perm(sizeof(*obj));
        }
        else
        {
                obj = obj_free;
                obj_free = obj_free->next;
        }

        *obj = obj_zero;
        obj->target_id = allocate_target_id();
        obj->pIndexData = pObjIndex;
        obj->in_room = NULL;
        obj->level = level;
        obj->wear_loc = -1;

        obj->name = pObjIndex->name;
        obj->short_descr = pObjIndex->short_descr;
        obj->description = pObjIndex->description;
        obj->item_type = pObjIndex->item_type;
        obj->extra_flags = pObjIndex->extra_flags;
        obj->wear_flags = pObjIndex->wear_flags;
        obj->value[0] = pObjIndex->value[0];
        obj->value[1] = pObjIndex->value[1];
        obj->value[2] = pObjIndex->value[2];
        obj->value[3] = pObjIndex->value[3];
        obj->weight = pObjIndex->weight;
        obj->material = pObjIndex->material;

        obj->cost = number_fuzzy(10) * number_fuzzy(level) + number_range(1, 20);

        obj->trap_eff = pObjIndex->trap_eff;
        obj->trap_dam = pObjIndex->trap_dam;
        obj->trap_charge = pObjIndex->trap_charge;
        obj->ego_flags = pObjIndex->ego_flags;
        obj->deleted = FALSE;
        obj->identified = FALSE;

        /*
            Should set obj->how_created as below from merc.h:
            CREATED_PRE_DD5                 1
            CREATED_NO_RANDOMISER           2
            CREATED_STRONG_RANDOMISER       3
            CREATED_WEAK_RANDOMISER         4
            CREATED_SKILL                   5
            CREATED_FICKLE_RANDOMISER       6
        */
        obj->how_created = randomise;

        /* transfer the index affects to the object
        If randomising DO NOT TRANSFER*/

        if (obj->how_created == CREATED_FICKLE_RANDOMISER)
        {
                switch (number_range(0, 2))
                {
                    case 0:
                        obj->how_created = CREATED_NO_RANDOMISER;
                        break;

                    case 1:
                        obj->how_created = CREATED_WEAK_RANDOMISER;
                        break;

                    default:
                        obj->how_created = CREATED_STRONG_RANDOMISER;
                        break;
                }
        }

        if (obj->how_created <= CREATED_NO_RANDOMISER)
        {
                for (paf = obj->pIndexData->affected; paf; paf = paf->next)
                {
                        if (!affect_free)
                                af = alloc_perm(sizeof(*af));
                        else
                        {
                                af = affect_free;
                                affect_free = affect_free->next;
                        }
                        af->type = paf->type;
                        af->duration = paf->duration;
                        af->location = paf->location;
                        af->modifier = paf->modifier;
                        af->bitvector = paf->bitvector;
                        af->next = obj->affected;
                        obj->affected = af;
                }
        }

        /*
         * Mess with object properties.
         */
        switch (obj->item_type)
        {
        default:
                bug("Read_object: vnum %d bad type.", pObjIndex->vnum);
                break;

        case ITEM_CONTAINER:
        case ITEM_FURNITURE:
        case ITEM_TRASH:
        case ITEM_DRINK_CON:
        case ITEM_KEY:
        case ITEM_FOOD:
        case ITEM_BOAT:
        case ITEM_CORPSE_NPC:
        case ITEM_CORPSE_PC:
        case ITEM_FOUNTAIN:
        case ITEM_CLIMBING_EQ:
        case ITEM_MOB:
        case ITEM_ANVIL:
        case ITEM_CLAN_OBJECT:
        case ITEM_PORTAL:
        case ITEM_POISON_POWDER:
        case ITEM_INSTRUMENT:
        case ITEM_LOCK_PICK:
        case ITEM_WHETSTONE:
        case ITEM_MITHRIL:
        case ITEM_FORGE:
        case ITEM_ARRESTOR_UNIT:
        case ITEM_REFLECTOR_UNIT:
        case ITEM_DEFENSIVE_TURRET_MODULE:
        case ITEM_TURRET_MODULE:
        case ITEM_TURRET:
        case ITEM_SMOKEABLE:
        case ITEM_REMAINS:
                break;

        case ITEM_PIPE_CLEANER:
                obj->value[1] = number_fuzzy(number_fuzzy(obj->value[1]));
                obj->value[0] = obj->value[1];
                obj->value[3] = number_fuzzy(number_fuzzy(obj->value[3]));
                obj->value[2] = obj->value[3];
                break;

        case ITEM_PIPE:
                obj->value[1] = number_fuzzy(number_fuzzy(obj->value[1]));
                obj->value[0] = obj->value[1];
                obj->value[2] = number_fuzzy(number_fuzzy(obj->value[2]));
                obj->value[3] = number_fuzzy(number_fuzzy(obj->value[3]));
                break;

        case ITEM_SPELLCRAFT:
                if (!IS_OBJ_STAT(obj, ITEM_DONOT_RANDOMISE))
                {
                        obj->value[0] = number_fuzzy(number_fuzzy(obj->value[0]));
                }
                break;

        case ITEM_CRAFT:
                if (!IS_OBJ_STAT(obj, ITEM_DONOT_RANDOMISE))
                {
                        obj->value[0] = number_fuzzy(number_fuzzy(obj->value[0]));
                }
                break;

        case ITEM_LIGHT:
                if ((obj->how_created <= CREATED_NO_RANDOMISER) || IS_OBJ_STAT(obj, ITEM_DONOT_RANDOMISE))
                {
                        /* sprintf(log_buf,"VNUM of NR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        obj->how_created = CREATED_NO_RANDOMISER;
                        break;
                }
                else if (obj->how_created == CREATED_STRONG_RANDOMISER)
                {
                        /* sprintf(log_buf,"VNUM of SR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        randomise_object(obj, level, rank);
                        break;
                }
                else if ((obj->how_created == CREATED_WEAK_RANDOMISER) || IS_OBJ_STAT(obj, ITEM_WEAK_RANDOMISE))
                {
                        /* sprintf(log_buf,"VNUM of WR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        for (paf = obj->pIndexData->affected; paf; paf = paf->next)
                        {
                                if (!affect_free)
                                        waf = alloc_perm(sizeof(*waf));
                                else
                                {
                                        waf = affect_free;
                                        affect_free = affect_free->next;
                                }
                                waf->type = paf->type;
                                waf->duration = paf->duration;
                                waf->location = paf->location;
                                if (waf->location != APPLY_NONE && paf->modifier != 0 && strcmp(affect_loc_name(paf->location), "(unknown)"))
                                {
                                        waf->modifier = random_qnd(paf->modifier, rank, paf->location);
                                }
                                else
                                {
                                        waf->modifier = paf->modifier;
                                }
                                waf->bitvector = paf->bitvector;
                                waf->next = obj->affected;
                                obj->affected = waf;
                        }
                }
                else
                {
                        break;
                }

        case ITEM_TREASURE:
                obj->cost *= (number_range(3, 6) / 2);
                break;

        case ITEM_SCROLL:
                obj->value[0] = number_fuzzy(obj->value[0]);
                break;

        case ITEM_SHIELD_UNIT:
        case ITEM_DRIVER_UNIT:
                obj->value[0] = (level / 7);

        case ITEM_WAND:
        case ITEM_COMBAT_PULSE:
        case ITEM_DEFENSIVE_PULSE:
                obj->value[0] = number_fuzzy(obj->value[0]);
                obj->value[1] = number_fuzzy(obj->value[1]);
                obj->value[2] = obj->value[1];
                break;

        case ITEM_DIGGER:
                obj->value[0] = number_fuzzy(obj->value[0]);
                obj->value[3] = number_fuzzy(obj->value[3]);
                break;

        case ITEM_HOARD:
                obj->value[0] = number_fuzzy(obj->value[0]);
                break;

        case ITEM_STAFF:

                /*
                 * Complete heal staff charge hack; Gezhp 2001
                 *
                 * 1 charge    ->  1 charge
                 * 2 charges   ->  1-2 charges
                 * 3+ charges  ->  number_fuzzy - 1 (3 -> 1-3, 4 -> 2-4, ...)
                 */
                if (complete_heal_sn > -1 && complete_heal_sn == obj->value[3])
                {
                        if (obj->value[1] == 2)
                                obj->value[1] = number_range(1, 2);

                        else if (obj->value[1] > 2)
                                obj->value[1] = number_fuzzy(obj->value[1]) - 1;
                }
                else
                        obj->value[1] = number_fuzzy(obj->value[1]);

                obj->value[0] = number_fuzzy(obj->value[0]);
                obj->value[2] = obj->value[1];

                if (IS_SET(obj->ego_flags, EGO_ITEM_CONSTRUCTED))
                {
                        break;
                }
                if ((obj->how_created <= CREATED_NO_RANDOMISER) || IS_OBJ_STAT(obj, ITEM_DONOT_RANDOMISE))
                {
                        /* sprintf(log_buf,"VNUM of NR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        obj->how_created = CREATED_NO_RANDOMISER;
                        break;
                }
                else if (obj->how_created == CREATED_STRONG_RANDOMISER)
                {
                        /* sprintf(log_buf,"VNUM of SR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        randomise_object(obj, level, rank);
                        break;
                }
                else if ((obj->how_created == CREATED_WEAK_RANDOMISER) || IS_OBJ_STAT(obj, ITEM_WEAK_RANDOMISE))
                {
                        /* sprintf(log_buf,"VNUM of WR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */

                        for (paf = obj->pIndexData->affected; paf; paf = paf->next)
                        {
                                if (!affect_free)
                                        waf = alloc_perm(sizeof(*waf));
                                else
                                {
                                        waf = affect_free;
                                        affect_free = affect_free->next;
                                }
                                waf->type = paf->type;
                                waf->duration = paf->duration;
                                waf->location = paf->location;
                                if (waf->location != APPLY_NONE && paf->modifier != 0 && strcmp(affect_loc_name(paf->location), "(unknown)"))
                                {
                                        waf->modifier = random_qnd(paf->modifier, rank, paf->location);
                                }
                                else
                                {
                                        waf->modifier = paf->modifier;
                                }
                                waf->bitvector = paf->bitvector;
                                waf->next = obj->affected;
                                obj->affected = waf;
                        }
                }
                else
                {
                        break;
                }
                break;

        case ITEM_WEAPON:
                /* proceed if not constructed - as it will take damage fields from blueprint table */
                obj->value[1] = number_fuzzy(number_fuzzy(1 * level / 4 + 2));
                obj->value[2] = number_fuzzy(number_fuzzy(3 * level / 4 + 6));
                if (IS_SET(obj->ego_flags, EGO_ITEM_CONSTRUCTED))
                {
                        break;
                }
                if ((obj->how_created <= CREATED_NO_RANDOMISER) || IS_OBJ_STAT(obj, ITEM_DONOT_RANDOMISE))
                {
                        /* sprintf(log_buf,"VNUM of NR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        obj->how_created = CREATED_NO_RANDOMISER;
                        break;
                }
                else if (obj->how_created == CREATED_STRONG_RANDOMISER)
                {
                        /* sprintf(log_buf,"VNUM of SR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        randomise_object(obj, level, rank);
                        break;
                }
                else if ((obj->how_created == CREATED_WEAK_RANDOMISER) || IS_OBJ_STAT(obj, ITEM_WEAK_RANDOMISE))
                {
                        /* sprintf(log_buf,"VNUM of WR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */

                        for (paf = obj->pIndexData->affected; paf; paf = paf->next)
                        {
                                if (!affect_free)
                                        waf = alloc_perm(sizeof(*waf));
                                else
                                {
                                        waf = affect_free;
                                        affect_free = affect_free->next;
                                }
                                waf->type = paf->type;
                                waf->duration = paf->duration;
                                waf->location = paf->location;
                                if (waf->location != APPLY_NONE && paf->modifier != 0 && strcmp(affect_loc_name(paf->location), "(unknown)"))
                                {
                                        waf->modifier = random_qnd(paf->modifier, rank, paf->location);
                                }
                                else
                                {
                                        waf->modifier = paf->modifier;
                                }
                                waf->bitvector = paf->bitvector;
                                waf->next = obj->affected;
                                obj->affected = waf;
                        }
                }
                else
                {
                        break;
                }
                break;

        /*
         * Although we can't wield armourer's hammers, area resets may
         * equip them as weapons; let's prepare for wierdness; Gezhp 2001
         */
        case ITEM_ARMOURERS_HAMMER:
                obj->value[1] = number_fuzzy(number_fuzzy(1 * level / 4 + 2));
                obj->value[2] = number_fuzzy(number_fuzzy(3 * level / 4 + 6));
                obj->value[3] = 7;
                break;

        case ITEM_ARMOR:
                obj->value[0] = number_fuzzy(level / 5 + 2);
                /* proceed if not constructed - as it will take damage fields from blueprint table */
                if (IS_SET(obj->ego_flags, EGO_ITEM_CONSTRUCTED))
                {
                        break;
                }

                if ((obj->how_created <= CREATED_NO_RANDOMISER) || IS_OBJ_STAT(obj, ITEM_DONOT_RANDOMISE))
                {
                        /* sprintf(log_buf,"VNUM of NR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        obj->how_created = CREATED_NO_RANDOMISER;
                        break;
                }
                else if (obj->how_created == CREATED_STRONG_RANDOMISER)
                {
                        /* sprintf(log_buf,"VNUM of SR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        randomise_object(obj, level, rank);
                        break;
                }
                else if ((obj->how_created == CREATED_WEAK_RANDOMISER) || IS_OBJ_STAT(obj, ITEM_WEAK_RANDOMISE))
                {
                        /* sprintf(log_buf,"VNUM of WR obj: %d \n", obj->pIndexData->vnum);
                        log_string(log_buf); */
                        for (paf = obj->pIndexData->affected; paf; paf = paf->next)
                        {
                                if (!affect_free)
                                        waf = alloc_perm(sizeof(*waf));
                                else
                                {
                                        waf = affect_free;
                                        affect_free = affect_free->next;
                                }
                                waf->type = paf->type;
                                waf->duration = paf->duration;
                                waf->location = paf->location;
                                if (waf->location != APPLY_NONE && paf->modifier != 0 && strcmp(affect_loc_name(paf->location), "(unknown)"))
                                {
                                        waf->modifier = random_qnd(paf->modifier, rank, paf->location);
                                }
                                else
                                {
                                        waf->modifier = paf->modifier;
                                }
                                waf->bitvector = paf->bitvector;
                                waf->next = obj->affected;
                                obj->affected = waf;
                        }
                }
                else
                {
                        break;
                }

        case ITEM_POTION:
        case ITEM_PILL:
        case ITEM_PAINT:
                obj->value[0] = number_fuzzy(number_fuzzy(obj->value[0]));
                break;

        case ITEM_MONEY:
                /* Make coin amounts fuzzy if not "pure"; Gezhp */
                for (i = 0; i < 4; i++)
                {
                        if (obj->value[i] > 10)
                        {
                                if (!IS_OBJ_STAT(obj, ITEM_DONOT_RANDOMISE))
                                {
                                        obj->value[i] = number_range(obj->value[i] * 0.9,
                                                                     obj->value[i] * 1.1);
                                }
                        }

                        if (obj->value[i] < 0)
                                obj->value[i] = 0;
                }
                break;

        case ITEM_AUCTION_TICKET:
                obj->value[0] = obj->cost;
                break;
        }

        obj->next = object_list;
        object_list = obj;
        pObjIndex->count++;
        pObjIndex->spawn_count++;

        return obj;
}

/*
 * Clear a new character.
 */
void clear_char(CHAR_DATA *ch)
{
        static CHAR_DATA ch_zero;

        *ch = ch_zero;
        ch->spectral_minion_timer = 5;
        ch->ghost_phase = GHOST_PHASE_NONE;
        ch->name = &str_empty[0];
        ch->short_descr = &str_empty[0];
        ch->long_descr = &str_empty[0];
        ch->description = &str_empty[0];
        ch->mobspec = &str_empty[0];
        ch->prompt = str_dup("> ");
        ch->last_note = 0;
        ch->logon = current_time;
        ch->armor = 100;
        ch->position = POS_STANDING;
        ch->level = 0;
        ch->status = 0;
        ch->hit = 20;
        ch->max_hit = 20;
        ch->mana = 100;
        ch->max_mana = 100;
        ch->move = 150;
        ch->max_move = 150;
        ch->rage = 50;
        ch->max_rage = 100;
        ch->leader = NULL;
        ch->master = NULL;
        ch->inside = NULL; /* creature char is inside, for do_swallow & AFF_SWALLOW */
        ch->mount = NULL;
        ch->deleted = FALSE;
        ch->exp_modifier = 100;

        ch->colors[COLOR_AUCTION] = 13;
        ch->colors[COLOR_GOSSIP] = 11;
        ch->colors[COLOR_SHOUT] = 9;
        ch->colors[COLOR_IMMTALK] = 12;
        ch->colors[COLOR_SAY] = 15;
        ch->colors[COLOR_TELL] = 10;
        ch->colors[COLOR_CLAN] = 7;
        ch->colors[COLOR_DIRTALK] = 25;
        ch->colors[COLOR_SERVER] = 6;
        ch->colors[COLOR_ARENA] = 13;
        ch->colors[COLOR_NEWBIE] = 14; /* --Owl 2/3/22, didn't want it same colour as 'say' */
}

/*
 * Free a character.
 */
void free_char(CHAR_DATA *ch)
{
        OBJ_DATA *obj;
        OBJ_DATA *obj_next;
        AFFECT_DATA *paf;

        clear_rescue_retaliation(ch);
        if (ch->pcdata)
                pet_free(ch->pcdata);

        unequip_all_for_removal(ch);

        for (obj = ch->carrying; obj; obj = obj_next)
        {
                obj_next = obj->next_content;
                if (obj->deleted)
                        continue;
                extract_obj(obj);
        }

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (paf->deleted)
                        continue;
                affect_remove(ch, paf);
        }

        free_string(ch->name);
        free_string(ch->short_descr);
        free_string(ch->long_descr);
        free_string(ch->description);
        free_string(ch->mobspec);
        free_string(ch->prompt);

        if (ch->pcdata)
        {
                for (obj = ch->pcdata->vault; obj; obj = obj_next)
                {
                        obj_next = obj->next_content;
                        if (obj->deleted)
                                continue;
                        extract_obj(obj);
                }

                free_string(ch->pcdata->pwd);
                free_string(ch->pcdata->bamfin);
                free_string(ch->pcdata->bamfout);
                free_string(ch->pcdata->title);
                exploration_free(ch->pcdata);
                free_tell_history(ch->pcdata);
                gateway_free(ch);
                ch->pcdata->next = pcdata_free;
                pcdata_free = ch->pcdata;
        }

        ch->next = char_free;
        char_free = ch;

        return;
}

/*
 * Get an extra description from a list.
 */
const EXTRA_DESCR_DATA *get_extra_descr(const char *name, const EXTRA_DESCR_DATA *ed)
{
        for (; ed; ed = ed->next)
        {
                if (is_name(name, ed->keyword))
                        return ed;
        }
        return NULL;
}

/*
 * Translates mob virtual number to its mob index struct.
 * Hash table lookup.
 */
MOB_INDEX_DATA *get_mob_index(int vnum)
{
        MOB_INDEX_DATA *pMobIndex;

        for (pMobIndex = mob_index_hash[vnum % MAX_KEY_HASH];
             pMobIndex;
             pMobIndex = pMobIndex->next)
        {
                if (pMobIndex->vnum == vnum)
                        return pMobIndex;
        }

        if (fBootDb)
        {
                bug("Get_mob_index: bad vnum %d.", vnum);
                exit(1);
        }

        return NULL;
}

/*
 * Translates mob virtual number to its obj index struct.
 * Hash table lookup.
 */
OBJ_INDEX_DATA *get_obj_index(int vnum)
{
        OBJ_INDEX_DATA *pObjIndex;

        for (pObjIndex = obj_index_hash[vnum % MAX_KEY_HASH];
             pObjIndex;
             pObjIndex = pObjIndex->next)
        {
                if (pObjIndex->vnum == vnum)
                        return pObjIndex;
        }

        if (fBootDb)
        {
                bug("Get_obj_index: bad vnum %d.", vnum);
                exit(1);
        }

        return NULL;
}

OBJSET_INDEX_DATA *get_objset_index(int vnum)
{
        OBJSET_INDEX_DATA *pObjSetIndex;

        for (pObjSetIndex = objset_index_hash[vnum % MAX_KEY_HASH];
             pObjSetIndex;
             pObjSetIndex = pObjSetIndex->next)
        {
                if (pObjSetIndex->vnum == vnum)
                        return pObjSetIndex;
        }

        if (fBootDb)
        {
                bug("Get_objset_index: bad vnum %d.", vnum);
                exit(1);
        }

        return NULL;
}

/*
 * Translates mob virtual number to its room index struct.
 * Hash table lookup.
 */
ROOM_INDEX_DATA *get_room_index(int vnum)
{
        ROOM_INDEX_DATA *pRoomIndex;

        if (vnum < 0)
                return NULL;

        for (pRoomIndex = room_index_hash[vnum % MAX_KEY_HASH];
             pRoomIndex;
             pRoomIndex = pRoomIndex->next)
        {
                if (pRoomIndex->vnum == vnum)
                        return pRoomIndex;
        }

        if (fBootDb)
        {
                bug("Get_room_index: bad vnum %d.", vnum);
                exit(1);
        }

        return NULL;
}

/*
 * Read a letter from a file.
 */
char fread_letter(FILE *fp)
{
        char c;

        do
        {
                c = getc(fp);
        } while (isspace(c));

        return c;
}

/*
 * Read a number from a file.
 */
int fread_number(FILE *fp, int *status)
{
        int c;
        bool sign;
        int number;
        int stat;

        do
        {
                c = getc(fp);
        } while (isspace(c));

        number = 0;

        sign = FALSE;
        if (c == '+')
        {
                c = getc(fp);
        }
        else if (c == '-')
        {
                sign = TRUE;
                c = getc(fp);
        }

        if (!isdigit(c))
        {
                *status = 1;
                bug("Fread_number: bad format.", 0);
                bug("   If bad object, check for missing '~' in value[] fields.", 0);
                return 0;
        }

        while (isdigit(c))
        {
                number = number * 10 + c - '0';
                c = getc(fp);
        }

        if (sign)
                number = 0 - number;

        if (c == '|')
                number += fread_number(fp, &stat);
        else if (c != ' ')
                ungetc(c, fp);

        return number;
}

/*
 * Read a BIG number from a file.
 */
unsigned long int fread_number64(FILE *fp, int *status)
{
        int c;
        bool sign;
        /*char buf [MAX_INPUT_LENGTH];*/
        unsigned long int number;
        int stat;

        do
        {
                c = getc(fp);
        } while (isspace(c));

        number = 0;

        sign = FALSE;
        if (c == '+')
        {
                c = getc(fp);
        }
        else if (c == '-')
        {
                sign = TRUE;
                c = getc(fp);
        }

        if (!isdigit(c))
        {
                *status = 1;
                bug("Fread_number: bad format.", 0);
                bug("   If bad object, check for missing '~' in value[] fields.", 0);
                return 0;
        }

        while (isdigit(c))
        {
                number = number * 10 + c - '0';
                c = getc(fp);
        }

        if (sign)
                number = 0 - number;

        if (c == '|')
                number += fread_number64(fp, &stat);
        else if (c != ' ')
                ungetc(c, fp);

        /*if (number > BIT_31)
        {
            sprintf(buf, "fread_number64 says: %lu", number);
            log_string(buf);
        }*/
        return number;
}

/*
 * Read and allocate space for a string from a file.
 * These strings are read-only and shared.
 * Strings are hashed:
 *   each string prepended with hash pointer to prev string,
 *   hash code is simply the string length.
 * This function takes 40% to 50% of boot-up time.
 */
char *fread_string(FILE *fp)
{
        char *plast;
        char c;

        plast = top_string + sizeof(char *);
        if (plast > &string_space[MAX_STRING - MAX_STRING_LENGTH])
        {
                bug("Fread_string: MAX_STRING %d exceeded.", MAX_STRING);
                exit(1);
        }

        /*
         * Skip blanks.
         * Read first char.
         */
        do
        {
                c = getc(fp);
        } while (isspace(c));

        if ((*plast++ = c) == '~')
                return &str_empty[0];

        for (;;)
        {
                /*
                 * Back off the char type lookup,
                 *   it was too dirty for portability.
                 *   -- Furey
                 */
                switch (*plast = getc(fp))
                {
                default:
                        plast++;
                        break;

                case EOF:
                        bug("Fread_string: EOF", 0);
                        exit(1);
                        break;

                case '\n':
                        plast++;
                        *plast++ = '\r';
                        break;

                case '\r':
                        break;

                case '~':
                        plast++;
                        {
                                union
                                {
                                        char *pc;
                                        char rgc[sizeof(char *)];
                                } u1;
                                int ic;
                                int iHash;
                                char *pHash;
                                char *pHashPrev;
                                char *pString;

                                plast[-1] = '\0';
                                iHash = UMIN(MAX_KEY_HASH - 1, plast - 1 - top_string);
                                for (pHash = string_hash[iHash]; pHash; pHash = pHashPrev)
                                {
                                        for (ic = 0; ic < sizeof(char *); ic++)
                                                u1.rgc[ic] = pHash[ic];
                                        pHashPrev = u1.pc;
                                        pHash += sizeof(char *);

                                        if (top_string[sizeof(char *)] == pHash[0] && !strcmp(top_string + sizeof(char *) + 1, pHash + 1))
                                                return pHash;
                                }

                                if (fBootDb)
                                {
                                        pString = top_string;
                                        top_string = plast;
                                        u1.pc = string_hash[iHash];
                                        for (ic = 0; ic < sizeof(char *); ic++)
                                                pString[ic] = u1.rgc[ic];
                                        string_hash[iHash] = pString;

                                        nAllocString += 1;
                                        sAllocString += top_string - pString;
                                        return pString + sizeof(char *);
                                }
                                else
                                {
                                        return str_dup(top_string + sizeof(char *));
                                }
                        }
                }
        }
}

/*
 * Read to end of line (for comments).
 */
void fread_to_eol(FILE *fp)
{
        char c;

        do
        {
                c = getc(fp);
        } while (c != '\n' && c != '\r');

        do
        {
                c = getc(fp);
        } while (c == '\n' || c == '\r');

        ungetc(c, fp);
        return;
}

/*
 * Read one word (into static buffer).
 */
char *fread_word(FILE *fp)
{
        static char word[MAX_INPUT_LENGTH];
        char *pword;
        char cEnd;

        do
        {
                cEnd = getc(fp);
        } while (isspace(cEnd));

        if (cEnd == '\'' || cEnd == '"')
        {
                pword = word;
        }
        else
        {
                word[0] = cEnd;
                pword = word + 1;
                cEnd = ' ';
        }

        for (; pword < word + MAX_INPUT_LENGTH; pword++)
        {
                *pword = getc(fp);
                if (cEnd == ' ' ? isspace(*pword) : *pword == cEnd)
                {
                        if (cEnd == ' ')
                                ungetc(*pword, fp);
                        *pword = '\0';
                        return word;
                }
        }

        bug("Fread_word: word too long.", 0);
        bug(word, 0);
        exit(1);
        return NULL;
}

/*
 * Allocate some ordinary memory,
 *   with the expectation of freeing it someday.
 */
void *alloc_mem(int sMem)
{
        void *pMem;
        int iList;

        for (iList = 0; iList < MAX_MEM_LIST; iList++)
        {
                if (sMem <= rgSizeList[iList])
                        break;
        }

        if (iList == MAX_MEM_LIST)
        {
                write_last_command();
                bug("Alloc_mem: size %d too large.", sMem);
                abort();
        }

        if (!rgFreeList[iList])
        {
                pMem = alloc_perm(rgSizeList[iList]);
        }
        else
        {
                pMem = rgFreeList[iList];
                rgFreeList[iList] = *((void **)rgFreeList[iList]);
        }

        return pMem;
}

/*
 * Free some memory.
 * Recycle it back onto the free list for blocks of that size.
 */
void free_mem(void *pMem, int sMem)
{
        int iList;

        for (iList = 0; iList < MAX_MEM_LIST; iList++)
        {
                if (sMem <= rgSizeList[iList])
                        break;
        }

        if (iList == MAX_MEM_LIST)
        {
                bug("Free_mem: size %d too large.", sMem);
                exit(1);
        }

        *((void **)pMem) = rgFreeList[iList];
        rgFreeList[iList] = pMem;

        return;
}

/*
 * Allocate some permanent memory.
 * Permanent memory is never freed,
 *   pointers into it may be copied safely.
 */
void *alloc_perm(int sMem)
{
        void *pMem;
        static char *pMemPerm;
        static int iMemPerm;

        while (sMem % sizeof(long) != 0)
                sMem++;
        if (sMem > MAX_PERM_BLOCK)
        {
                bug("Alloc_perm: %d too large.", sMem);
                exit(1);
        }

        if (!pMemPerm || iMemPerm + sMem > MAX_PERM_BLOCK)
        {
                iMemPerm = 0;
                if (!(pMemPerm = calloc(1, MAX_PERM_BLOCK)))
                {
                        perror("Alloc_perm");
                        exit(1);
                }
        }

        pMem = pMemPerm + iMemPerm;
        iMemPerm += sMem;
        nAllocPerm += 1;
        sAllocPerm += sMem;
        return pMem;
}

/*
 * Duplicate a string into dynamic memory.
 * Fread_strings are read-only and shared.
 */
char *str_dup(const char *str)
{
        char *str_new;

        if (str[0] == '\0')
                return &str_empty[0];

        if (str >= string_space && str < top_string)
                return (char *)str;

        str_new = alloc_mem(strlen(str) + 1);
        strcpy(str_new, str);
        return str_new;
}

/*
 * Free a string.
 * Null is legal here to simplify callers.
 * Read-only shared strings are not touched.
 */
void free_string(char *pstr)
{
        if (!pstr || pstr == &str_empty[0] || (pstr >= string_space && pstr < top_string))
                return;

        free_mem(pstr, strlen(pstr) + 1);
        return;
}

void do_areas(CHAR_DATA *ch, char *argument)
{
        AREA_DATA *pArea;
        char buf[MAX_STRING_LENGTH * 2];
        char buf1[MAX_STRING_LENGTH];
        char buf_all[MAX_STRING_LENGTH];
        int level = 0;
        const char *search = NULL;
        size_t len;
        bool found = FALSE;

        while (isspace((unsigned char)*argument))
                argument++;
        len = strlen(argument);
        while (len && isspace((unsigned char)argument[len - 1]))
                argument[--len] = '\0';

        /* Keep the whole phrase together, including spaces and apostrophes. */
        if (len && is_number(argument) && (len > 1 || isdigit((unsigned char)*argument)))
                level = atoi(argument);
        else if (len)
        {
                if (len > 2 && (*argument == '\'' || *argument == '"') && argument[len - 1] == *argument)
                {
                        argument[len - 1] = '\0';
                        argument++;
                }
                search = argument;
        }

        if (level)
        {
                sprintf(buf, "----------------------------------------------------\n\r   {CAreas Around Level %d{x\n\r----------------------------------------------------\n\r", level);
        }
        else
        {
                sprintf(buf, "----------------------------------------------------\n\r   {C%s{x\n\r----------------------------------------------------\n\r",
                        search ? "Area Search Results" : "Complete Area List");
        }

        sprintf(buf_all, "\n\r");

        for (pArea = area_first; pArea; pArea = pArea->next)
        {
                if (IS_SET(pArea->area_flags, AREA_FLAG_HIDDEN))
                        continue;

                if (search && str_infix(search, pArea->name) && str_infix(search, pArea->author))
                        continue;

                if (level && (pArea->low_level == ROOM_LABEL_CLAN || pArea->low_level > level
                    || (pArea->high_level < level && pArea->high_level != ROOM_LABEL_PLUS
                        && pArea->low_level != ROOM_LABEL_ALL)))
                        continue;

                if (pArea->low_level == ROOM_LABEL_CLAN)
                        sprintf(buf1, "{W({x  clan {W){x{x   ");

                else if (pArea->low_level == ROOM_LABEL_NONE)
                        sprintf(buf1, "{W({x  none {W){x   ");

                else if (pArea->low_level == ROOM_LABEL_ALL)
                        sprintf(buf1, "{W({x  all  {W){x   ");

                else if (pArea->low_level == ROOM_LABEL_NOTELEPORT)
                        sprintf(buf1, "{W({xnot finished{W){x ");

                else if (pArea->high_level == ROOM_LABEL_PLUS)
                        sprintf(buf1, "{W({x%3d  + {W){x   ", pArea->low_level);

                else
                        sprintf(buf1, "{W({x%3d %3d{W){x   ", pArea->low_level, pArea->high_level);

                /* All-level and clan areas go at the end of the list. */
                char *list = (pArea->low_level == ROOM_LABEL_ALL || pArea->low_level == ROOM_LABEL_CLAN)
                        ? buf_all : buf;

                strcat(list, buf1);
                sprintf(buf1, "{W%-30s{x {G%-20s{x\n\r", pArea->name, pArea->author);
                strcat(list, buf1);
                found = TRUE;
        }

        if (search && !found)
        {
                send_to_char("No area names or authors match your search.\n\r", ch);
                return;
        }

        strcat(buf, buf_all);
        send_to_char(buf, ch);

        return;
}

void do_memory(CHAR_DATA *ch, char *argument)
{
        CHAR_DATA *rch;
        char buf[MAX_STRING_LENGTH];
        int mob_count = 0, obj_count = 0;
        static int mob_max = 0, obj_max = 0;
        OBJ_DATA *obj;
        CHAR_DATA *mob;
        int desc_count;
        DESCRIPTOR_DATA *d;

        rch = get_char(ch);

        if (!authorized(rch, gsn_memory))
                return;

        sprintf(buf,
                "Affects {W%5d{x      Areas   {W%5d{x      ExDes   {W%5d{x\n\r"
                "Exits   {W%5d{x      Helps   {W%5d{x      Mobs    {W%5d{x\n\r"
                "Objs    {W%5d{x      Resets  {W%5d{x      Rooms   {W%5d{x\n\r"
                "Shops   {W%5d{x      ObjSets {W%5d{x\n\r",
                top_affect, top_area, top_ed,
                top_exit, top_help, top_mob_index,
                top_obj_index, top_reset, top_room,
                top_shop, top_objset_index);
        send_to_char(buf, ch);

        sprintf(buf, "\n\rStrings {C%7d{x strings of {c%8d{x bytes (max {W%d{x)\n\r",
                nAllocString, sAllocString, MAX_STRING);
        send_to_char(buf, ch);

        sprintf(buf, "Perms   {C%7d{x  blocks of {c%8d{x bytes\n\r",
                nAllocPerm, sAllocPerm);
        send_to_char(buf, ch);

        for (mob = char_list; mob; mob = mob->next)
                mob_count++;

        if (mob_count > mob_max)
                mob_max = mob_count;

        for (obj = object_list; obj; obj = obj->next)
                obj_count++;

        if (obj_count > obj_max)
                obj_max = obj_count;

        sprintf(buf, "\n\rMobile list: {W%5d{x  (highest {C%5d{x)\n\r"
                     "Object list: {W%5d{x  (highest {C%5d{x)\n\r",
                mob_count, mob_max,
                obj_count, obj_max);
        send_to_char(buf, ch);

        send_to_char("\n\rDescriptor information:\n\r", ch);

        for (d = descriptor_list, desc_count = 1; d; d = d->next, desc_count++)
        {
                sprintf(buf, "{G%2d{x  char={W%-12s{x  desc={W%-3d{x  connected={W%-2d{x  host={C%-s{x\n\r",
                        desc_count,
                        d->original ? d->original->name : d->character ? d->character->name
                                                                       : "{c(none){x",
                        d->descriptor,
                        d->connected,
                        d->host ? d->host : "{c(none){x");
                send_to_char(buf, ch);
        }
}

/*
 * Stick a little fuzz on a number.
 */
int number_fuzzy(int number)
{
        switch (number_bits(2))
        {
        case 0:
                number -= 1;
                break;
        case 3:
                number += 1;
                break;
        }

        return UMAX(1, number);
}

/*
 * Roll some dice.
 */
int dice(int number, int size)
{
        int idice;
        int sum;

        switch (size)
        {
        case 0:
                return 0;
        case 1:
                return number;
        }

        for (idice = 0, sum = 0; idice < number; idice++)
                sum += number_range(1, size);

        return sum;
}

/*
 * Simple linear interpolation.
 */
int interpolate(int level, int value_00, int value_47)
{
        return value_00 + level * (value_47 - value_00) / 47;
}

/*
 * Removes the tildes from a string.
 * Used for player-entered strings that go into disk files.
 */
void smash_tilde(char *str)
{
        for (; *str != '\0'; str++)
        {
                if (*str == '~')
                        *str = '-';
        }

        return;
}

/*
 * Compare strings, case insensitive.
 * Return TRUE if different
 *   (compatibility with historical functions).
 */
bool str_cmp(const char *astr, const char *bstr)
{
        if (!astr)
        {
                bug("Str_cmp: null astr.", 0);
                return TRUE;
        }

        if (!bstr)
        {
                bug("Str_cmp: null bstr.", 0);
                return TRUE;
        }

        for (; *astr || *bstr; astr++, bstr++)
        {
                if (LOWER(*astr) != LOWER(*bstr))
                        return TRUE;
        }

        return FALSE;
}

/*
 * Compare strings, case insensitive, for prefix matching.
 * Return TRUE if astr not a prefix of bstr
 *   (compatibility with historical functions).
 */
bool str_prefix(const char *astr, const char *bstr)
{
        if (!astr)
        {
                bug("Str_prefix: null astr.", 0);
                return TRUE;
        }

        if (!bstr)
        {
                bug("Str_prefix: null bstr.", 0);
                return TRUE;
        }

        for (; *astr; astr++, bstr++)
        {
                if (LOWER(*astr) != LOWER(*bstr))
                        return TRUE;
        }

        return FALSE;
}

/*
 * Compare strings, case insensitive, for match anywhere.
 * Returns TRUE is astr not part of bstr.
 *   (compatibility with historical functions).
 */
bool str_infix(const char *astr, const char *bstr)
{
        char c0;
        int sstr1;
        int sstr2;
        int ichar;

        if ((c0 = LOWER(astr[0])) == '\0')
                return FALSE;

        sstr1 = strlen(astr);
        sstr2 = strlen(bstr);

        for (ichar = 0; ichar <= sstr2 - sstr1; ichar++)
        {
                if (c0 == LOWER(bstr[ichar]) && !str_prefix(astr, bstr + ichar))
                        return FALSE;
        }

        return TRUE;
}

/*
 * Compare strings, case insensitive, for suffix matching.
 * Return TRUE if astr not a suffix of bstr
 *   (compatibility with historical functions).
 */
bool str_suffix(const char *astr, const char *bstr)
{
        int sstr1;
        int sstr2;

        sstr1 = strlen(astr);
        sstr2 = strlen(bstr);

        if (sstr1 <= sstr2 && !str_cmp(astr, bstr + sstr2 - sstr1))
                return FALSE;
        else
                return TRUE;
}

/*
 * Returns an initial-capped string.
 */
char *capitalize(const char *str)
{
        static char strcap[MAX_STRING_LENGTH];
        int i;

        for (i = 0; str[i] != '\0'; i++)
                strcap[i] = LOWER(str[i]);
        strcap[i] = '\0';
        strcap[0] = UPPER(strcap[0]);
        return strcap;
}

/*
 * Capitalizes initial of string only
 */
char *capitalize_initial(const char *str)
{
        static char strcap[MAX_STRING_LENGTH];
        int i;

        for (i = 0; str[i] != '\0'; i++)
                strcap[i] = str[i];
        strcap[i] = '\0';
        strcap[0] = UPPER(strcap[0]);
        return strcap;
}

/*
 * Initial letter of a string, lower-cased.
 */
char *initial (const char *str)
{
        static char initial [2];

        initial[0] = LOWER(str[0]);
        initial[1] = '\0';
        return initial;
}

/*
 * Append a string to a file.
 */
bool append_file(CHAR_DATA *ch, const char *file, const char *str)
{
        FILE *fp;
        bool saved = FALSE;

        if (IS_NPC(ch) || !str || !*str)
                return FALSE;

        if (fpReserve)
                fclose(fpReserve);

        fp = fopen(file, "a");
        if (!fp)
                perror(file);
        else
        {
                saved = fprintf(fp, "[%5d] %s: %s\n",
                                ch->in_room ? ch->in_room->vnum : 0,
                                ch->name, str) >= 0;
                if (!saved)
                        perror(file);

                if (fclose(fp) == EOF)
                {
                        perror(file);
                        saved = FALSE;
                }
        }

        fpReserve = fopen(NULL_FILE, "r");
        if (!saved)
                send_to_char("Could not save to the file.\n\r", ch);

        return saved;
}

/*
 * Reports a bug.
 */
void bug(const char *str, int param)
{
        FILE *fp;
        char buf[MAX_STRING_LENGTH];

        if (fpArea)
        {
                int iLine;
                int iChar;

                if (fpArea == stdin)
                {
                        iLine = 0;
                }
                else
                {
                        iChar = ftell(fpArea);
                        fseek(fpArea, 0, 0);
                        for (iLine = 0; ftell(fpArea) < iChar; iLine++)
                        {
                                while (getc(fpArea) != '\n')
                                        ;
                        }
                        fseek(fpArea, iChar, 0);
                }

                sprintf(buf, "[*****] FILE: %s LINE: %d", strArea, iLine);
                log_string(buf);
                if ((fp = fopen("../src/shutdown.txt", "a")))
                {
                        fprintf(fp, "[*****] %s\n", buf);
                        fclose(fp);
                }
        }

        strcpy(buf, "[*****] BUG: ");
        sprintf(buf + strlen(buf), str, param);
        log_string(buf);

        /* We used to close the fpReserve file handle here then reopen it after writing to the bug file,
           but this can cause the wrong error to be logged (and a hard crash to occur) under some conditions.
           We probably don't need to ever reserve a file handle on a modern server.
           It is better to just assume we will not hit open file limits rather than risk exploding... */
        if ((fp = fopen(BUG_FILE, "a")))
        {
                fprintf(fp, "%s\n", buf);
                fclose(fp);
        }
}

/*
 * Writes a string to the log.
 */
void log_string(const char *str)
{
        char *strtime;

        strtime = ctime(&current_time);
        strtime[strlen(strtime) - 6] = '\0';
        fprintf(stderr, "%s :: %s\n", &strtime[4], str);
}

/* printf-style logger that funnels to your existing log_string() */
void log_stringf(const char *fmt, ...)
{
        char buf[512];
        va_list ap;

        va_start(ap, fmt);
        vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);

        log_string(buf);
}

void do_mrank(CHAR_DATA *ch, char *argument)
{

        char arg[MAX_INPUT_LENGTH];
        char buf[MAX_STRING_LENGTH];
        AREA_DATA *pArea, *first_sort;
        CHAR_DATA *victim;
        int count;
        OBJ_DATA *in_obj;
        OBJ_DATA *obj;
        int obj_counter = 1;

        first_sort = area_first;
        count = 0;

        one_argument(argument, arg);

        for (pArea = first_sort; pArea; pArea = pArea->next)
        {

                if (multi_keyword_match(arg, pArea->name))
                {
                        sprintf(buf, "<15>%-30s<0>| <42>Rooms:<0> %5d-%-5d"
                                     " <33>Objs:<0> %5d-%-5d <228>Mobs:<0> %5d-%-5d\n\r",
                                (pArea->name ? pArea->name : "<160>(invalid)<0>"),
                                pArea->low_r_vnum, pArea->hi_r_vnum,
                                pArea->low_o_vnum, pArea->hi_o_vnum,
                                pArea->low_m_vnum, pArea->hi_m_vnum);

                        send_to_char(buf, ch);

                        sprintf(buf, "\n\r{W[Special Mobs]{x-----------------------------------------------------\n\r");
                        send_to_char(buf, ch);

                        for (victim = char_list; victim; victim = victim->next)
                        {
                                if (victim->in_room->vnum > pArea->low_r_vnum && victim->in_room->vnum < pArea->hi_r_vnum)
                                {
                                        if (IS_NPC(victim) && victim->in_room && (rank_sn(victim) > 1))
                                        {
                                                sprintf(buf, "[%5d] %-28s at [%5d] %s\n\r",

                                                        victim->pIndexData->vnum,
                                                        victim->short_descr,
                                                        victim->in_room->vnum,
                                                        rank_table[rank_sn(victim)].who_format);
                                                send_to_char(buf, ch);
                                        }
                                }
                        }

                        sprintf(buf, "\n\r{W[Special Objects (Epic or Legendary)]{x-----------------------------\n\r");
                        send_to_char(buf, ch);

                        for (obj = object_list; obj; obj = obj->next)
                        {

                                if (obj->pIndexData->vnum < pArea->low_o_vnum || obj->pIndexData->vnum > pArea->hi_o_vnum)
                                        continue;
                                if (calc_item_score(obj) < ITEM_SCORE_EPIC)
                                        continue;

                                for (in_obj = obj; in_obj->in_obj; in_obj = in_obj->in_obj)
                                        ;

                                if (in_obj->carried_by)
                                {
                                        if (!can_see(ch, in_obj->carried_by))
                                                continue;

                                        sprintf(buf, "[%-3d] {g%s{x carried by {c%s{x at [%5d] (Obj Score:%4d)\n\r",
                                                obj_counter,
                                                obj->short_descr,
                                                PERS(in_obj->carried_by, ch),
                                                in_obj->carried_by->in_room->vnum, calc_item_score(obj));
                                }
                                else
                                {
                                        sprintf(buf, "[%-3d] {g%s{x in {c%s{x at [%5d] (Obj Score:%4d)\n\r",
                                                obj_counter,
                                                obj->short_descr,
                                                (!in_obj->in_room) ? "somewhere" : in_obj->in_room->name,
                                                (!in_obj->in_room) ? 0 : in_obj->in_room->vnum, calc_item_score(obj));
                                }

                                obj_counter++;
                                buf[0] = UPPER(buf[0]);
                                send_to_char(buf, ch);
                        }
                        count++;
                }
        }

        sprintf(buf, "Areas listed: %d\n\r", count);
        send_to_char(buf, ch);
        return;
}

/*
 * Display vnums currently assigned to areas            -Altrag & Thoric
 * Sorted, and flagged if loaded.
 */
void show_vnums(CHAR_DATA *ch, int low, int high, bool shownl,
                char *loadst, char *notloadst)
{
        char buf[MAX_STRING_LENGTH];
        AREA_DATA *pArea, *first_sort;
        int count;

        first_sort = area_first;
        count = 0;

        for (pArea = first_sort; pArea; pArea = pArea->next)
        {
                if (pArea->low_r_vnum < low)
                        continue;

                if (pArea->hi_r_vnum > high)
                        continue;

                else if (!shownl)
                        continue;

                sprintf(buf, "<15>%-30s<0>| <42>Rooms:<0> %5d-%-5d"
                             " <33>Objs:<0> %5d-%-5d <228>Mobs:<0> %5d-%-5d%s\n\r",
                        (pArea->name ? pArea->name : "<160>(invalid)<0>"),
                        pArea->low_r_vnum, pArea->hi_r_vnum,
                        pArea->low_o_vnum, pArea->hi_o_vnum,
                        pArea->low_m_vnum, pArea->hi_m_vnum,
                        loadst);

                send_to_char(buf, ch);

                /*
                 * Used by Gezhp to extract area vnum info to file
                 * printf ("\t'%s',\t\t%d,\t%d,\n",
                 * pArea->name ? pArea->name : "(invalid)",
                 * pArea->low_m_vnum,
                 * pArea->hi_m_vnum);
                 */

                count++;
        }

        sprintf(buf, "Areas listed: %d\n\r", count);
        send_to_char(buf, ch);
        return;
}

/*
 * Shows installed areas, sorted.  Mark unloaded areas with an X
 */
void do_zones(CHAR_DATA *ch, char *argument)
{
        char arg1[MAX_INPUT_LENGTH];
        char arg2[MAX_INPUT_LENGTH];
        int low = 0;
        int high = 60000;

        argument = one_argument(argument, arg1);
        argument = one_argument(argument, arg2);

        if (arg1[0] != '\0')
        {
                low = atoi(arg1);

                if (arg2[0] != '\0')
                        high = atoi(arg2);
        }

        show_vnums(ch, low, high, TRUE, "", " X");
}

GAME_DATA *new_game(void)
{
        GAME_DATA *pGame;

        if (!game_free)
        {
                pGame = alloc_perm(sizeof(*pGame));
                top_game++;
        }
        else
        {
                pGame = game_free;
                game_free = game_free->next;
        }

        pGame->next = NULL;
        pGame->croupier = 0;
        pGame->game_fun = NULL;
        pGame->bankroll = 5000 * COIN_GOLD;
        pGame->max_wait = 100;
        pGame->cheat = 0;

        return pGame;
}

void free_game(GAME_DATA *pGame)
{
        pGame->next = game_free;
        game_free = pGame;
        return;
}

/*
 * Snarf games proc declarations.
 */
void load_games(FILE *fp)
{
        int croupier = 0;

        for (;;)
        {
                MOB_INDEX_DATA *pMobIndex;
                GAME_DATA *pGame;
                char letter;
                int stat;
                char buf[MAX_STRING_LENGTH];

                pGame = alloc_perm(sizeof(GAME_DATA));

                switch (letter = fread_letter(fp))
                {
                default:
                        bug("Load_games: letter '%c' not *MS.", letter);
                        exit(1);

                case 'S':
                        return;

                case '*':
                        break;

                case 'M':
                        croupier = fread_number(fp, &stat);
                        if (croupier == 0)
                        {
                                free_mem(pGame, sizeof(GAME_DATA));
                                return;
                        }
                        pMobIndex = get_mob_index(croupier);
                        pMobIndex->pGame = pGame;
                        pGame->croupier = croupier;
                        pGame->game_fun = game_lookup(fread_word(fp));
                        pGame->bankroll = (int64_t)fread_number(fp, &stat) * COIN_GOLD;
                        pGame->max_wait = fread_number(fp, &stat);
                        pGame->cheat = fread_number(fp, &stat);

                        sprintf(buf, "[croupier] %s (vnum %d).",
                                pMobIndex->short_descr,
                                pMobIndex->vnum);
                        log_string(buf);

                        if (pGame->game_fun == 0)
                        {
                                bug("Load_games: 'M': vnum %d.", pMobIndex->vnum);
                                exit(1);
                        }
                        fread_to_eol(fp);
                        break;
                }

                if (!game_first)
                        game_first = pGame;
                if (game_last)
                        game_last->next = pGame;

                game_last = pGame;
                pGame->next = NULL;
                top_game++;
        }

        return;
}

/* Strong gear rolls use their own pool; IMBUE retains its existing table. */
enum gear_theme
{
        GEAR_MARTIAL = 1,
        GEAR_DEFENSIVE = 2,
        GEAR_CASTER = 4,
        GEAR_EVASIVE = 8,
        GEAR_ELEMENTAL = 16
};

static const struct
{
        int location;
        int themes;
} gear_stats[] =
{
        {APPLY_DAMROLL, GEAR_MARTIAL},
        {APPLY_HITROLL, GEAR_MARTIAL},
        {APPLY_AC, GEAR_DEFENSIVE | GEAR_EVASIVE},
        {APPLY_STR, GEAR_MARTIAL},
        {APPLY_DEX, GEAR_MARTIAL | GEAR_EVASIVE},
        {APPLY_INT, GEAR_CASTER},
        {APPLY_WIS, GEAR_CASTER | GEAR_ELEMENTAL},
        {APPLY_CON, GEAR_DEFENSIVE | GEAR_EVASIVE},
        {APPLY_CRIT, GEAR_MARTIAL},
        {APPLY_MANA, GEAR_CASTER | GEAR_ELEMENTAL},
        {APPLY_HIT, GEAR_DEFENSIVE},
        {APPLY_RESIST_ACID, GEAR_ELEMENTAL | GEAR_DEFENSIVE},
        {APPLY_RESIST_LIGHTNING, GEAR_ELEMENTAL | GEAR_DEFENSIVE},
        {APPLY_RESIST_HEAT, GEAR_ELEMENTAL | GEAR_DEFENSIVE},
        {APPLY_RESIST_COLD, GEAR_ELEMENTAL | GEAR_DEFENSIVE},
        {APPLY_SWIFTNESS, GEAR_EVASIVE}
};

#define GEAR_STAT_COUNT (sizeof(gear_stats) / sizeof(gear_stats[0]))
#define GEAR_MAX_BONUSES 4

/* Cap individual stats separately from the item's overall power budget. */
static int gear_stat_cap(int location, int level, bool penalty)
{
        switch (location)
        {
        case APPLY_STR:
        case APPLY_DEX:
        case APPLY_INT:
        case APPLY_WIS:
        case APPLY_CON:
                return penalty ? 3 : 6 + level / 20;

        case APPLY_HITROLL:
        case APPLY_DAMROLL:
                return penalty ? UMAX(1, level / 6) : level * 3 / 5;

        case APPLY_AC:
                return penalty ? level / 2 : level * 2;

        case APPLY_HIT:
        case APPLY_MANA:
                /* Resource penalties must remain small even across a full set. */
                return penalty ? UMAX(1, level / 12) : level * 2;

        case APPLY_CRIT:
        case APPLY_SWIFTNESS:
                return penalty ? UMAX(1, level / 12) : UMAX(1, level / 8);

        case APPLY_RESIST_ACID:
        case APPLY_RESIST_LIGHTNING:
        case APPLY_RESIST_HEAT:
        case APPLY_RESIST_COLD:
                /* Resistances are boolean in combat, not damage percentages. */
                return penalty ? 0 : 1;
        }
        return 0;
}

static void add_random_gear_affect(OBJ_DATA *obj, int location, int magnitude,
                                  bool penalty)
{
        AFFECT_DATA *paf;

        if (!magnitude)
                return;

        if (!affect_free)
                paf = alloc_perm(sizeof(*paf));
        else
        {
                paf = affect_free;
                affect_free = affect_free->next;
        }

        memset(paf, 0, sizeof(*paf));
        paf->type = -1;
        paf->duration = -1;
        paf->location = location;
        paf->modifier = (location == APPLY_AC ? -magnitude : magnitude);
        if (penalty)
                paf->modifier = -paf->modifier;
        paf->next = obj->affected;
        obj->affected = paf;
        SET_BIT(obj->extra_flags, ITEM_MAGIC);
}

/* Keep the original affect budgets and low-level fickle behaviour. */
static void randomise_beginner_object(OBJ_DATA *obj, int level, char *rank)
{
        int roll = number_range(0, 1000);
        int bonus = rank_bonus(rank);
        int count, target;
        bool used[MAX_RANDOMS] = {false};

        if (roll > 999 - LEGENDARY_CHANCE * bonus && !strcmp(rank, "boss"))
        {
                count = 4;
                target = number_range(ITEM_SCORE_LEGENDARY, 1000);
        }
        else if (roll > 999 - EPIC_CHANCE * bonus && !strcmp(rank, "elite"))
        {
                count = 3;
                target = number_range(ITEM_SCORE_EPIC, ITEM_SCORE_LEGENDARY);
        }
        else if (roll > 999 - RARE_CHANCE * bonus)
        {
                count = 2;
                target = number_range(ITEM_SCORE_RARE, ITEM_SCORE_EPIC);
        }
        else if (roll > 999 - UNCOMMON_CHANCE * bonus)
        {
                count = 1;
                target = number_range(ITEM_SCORE_UNCOMMON, ITEM_SCORE_RARE);
        }
        else
                return;

        for (int i = 0; i < count; i++)
        {
                int index, location, cost;
                do
                {
                        index = number_range(0, MAX_RANDOMS - 1);
                } while (used[index]);
                used[index] = true;
                location = random_list[index].apply_buff;
                cost = UMAX(1, calc_aff_score(location, level));
                add_random_gear_affect(obj, location,
                                       UMAX(1, target / count / cost), false);
        }
}

/* Cumulative chances per 10,000. Higher ranks never lose access to a tier. */
static int random_gear_tier(char *rank)
{
        int legendary = 1, epic = 11;
        int bonus = rank_bonus(rank);
        int roll = number_range(1, 10000);

        if (!strcmp(rank, "rare"))
        {
                legendary = 3;
                epic = 53;
        }
        else if (!strcmp(rank, "elite"))
        {
                legendary = 8;
                epic = 308;
        }
        else if (!strcmp(rank, "boss"))
        {
                legendary = 50;
                epic = 450;
        }
        else if (!strcmp(rank, "world"))
        {
                legendary = 80;
                epic = 580;
        }

        if (roll <= legendary)
                return 4;
        if (roll <= epic)
                return 3;
        if (roll <= RARE_CHANCE * bonus * 10)
                return 2;
        if (roll <= UNCOMMON_CHANCE * bonus * 10)
                return 1;
        return 0;
}

static int random_gear_quality(void)
{
        int roll = number_percent();

        /* Heavy tails on strong rolls only; mean multiplier is about 1.02. */
        if (roll <= 10)
                return number_range(35, 60);
        if (roll <= 25)
                return number_range(65, 85);
        if (roll <= 75)
                return number_range(85, 115);
        if (roll <= 95)
                return number_range(120, 150);
        return number_range(160, 200);
}

/* Choose a penalty outside the item's favoured theme where possible. */
static int random_gear_penalty(int level, int theme, int budget,
                               int *magnitude)
{
        int candidates[GEAR_STAT_COUNT];
        int count = 0;

        for (size_t i = 0; i < GEAR_STAT_COUNT; i++)
        {
                int location = gear_stats[i].location;
                int cost = UMAX(1, calc_aff_score(location, level));
                if (gear_stat_cap(location, level, true) > 0
                &&  cost <= budget
                &&  !(gear_stats[i].themes & theme))
                        candidates[count++] = (int)i;
        }

        if (!count)
        {
                *magnitude = 0;
                return -1;
        }

        int index = candidates[number_range(0, count - 1)];
        int location = gear_stats[index].location;
        int cost = UMAX(1, calc_aff_score(location, level));
        *magnitude = UMIN(gear_stat_cap(location, level, true),
                         UMAX(1, budget / cost));
        return index;
}

/* Randomly choose distinct affordable stats, with a soft thematic preference. */
static int select_gear_stat(bool used[], int theme, int level, int budget)
{
        int candidates[GEAR_STAT_COUNT];
        int weights[GEAR_STAT_COUNT];
        int count = 0, total = 0;

        for (size_t i = 0; i < GEAR_STAT_COUNT; i++)
        {
                int location = gear_stats[i].location;
                int cost = UMAX(1, calc_aff_score(location, level));

                if (used[i] || cost > budget)
                        continue;

                candidates[count] = (int)i;
                weights[count] = (gear_stats[i].themes & theme) ? 4 : 1;
                total += weights[count++];
        }

        if (!total)
                return -1;

        int roll = number_range(1, total);
        for (int i = 0; i < count; i++)
        {
                roll -= weights[i];
                if (roll <= 0)
                        return candidates[i];
        }
        return -1;
}

/* Only newly created strong-randomised gear uses the high-variance roll. */
void randomise_object(OBJ_DATA *obj, int level, char *rank)
{
        bool used[GEAR_STAT_COUNT] = {false};
        int chosen[GEAR_MAX_BONUSES], costs[GEAR_MAX_BONUSES];
        int caps[GEAR_MAX_BONUSES], amounts[GEAR_MAX_BONUSES];
        int weights[GEAR_MAX_BONUSES];
        int tier, target, budget, theme = 0, count = 0, weight_total = 0;
        int penalty_index = -1, penalty_amount = 0;

        if (level <= 0)
                return;

        if (level < RANDOMISER_MIN_LEVEL)
        {
                randomise_beginner_object(obj, level, rank);
                return;
        }

        tier = random_gear_tier(rank);
        if (!tier)
        {
                /* Most common drops remain unmodified; some are flawed. */
                if (number_percent() <= 8)
                {
                        penalty_index = random_gear_penalty(level, 0,
                            number_range(60, 120), &penalty_amount);
                        if (penalty_index >= 0)
                                add_random_gear_affect(obj,
                                    gear_stats[penalty_index].location,
                                    penalty_amount, true);
                }
                return;
        }

        switch (tier)
        {
        case 4:
                target = number_range(ITEM_SCORE_LEGENDARY, 1000);
                break;
        case 3:
                target = number_range(ITEM_SCORE_EPIC, ITEM_SCORE_LEGENDARY);
                break;
        case 2:
                target = number_range(ITEM_SCORE_RARE, ITEM_SCORE_EPIC);
                break;
        default:
                target = number_range(ITEM_SCORE_UNCOMMON, ITEM_SCORE_RARE);
                break;
        }

        target = target * random_gear_quality() / 100;
        budget = target;
        if (number_percent() <= 40)
                theme = 1 << number_range(0, 4);

        /* A drawback funds a larger positive bonus, not a free extra penalty. */
        if (number_percent() <= 20)
        {
                penalty_index = random_gear_penalty(level, theme,
                    target * number_range(15, 35) / 100, &penalty_amount);
                if (penalty_index >= 0)
                {
                        used[penalty_index] = true;
                        budget += penalty_amount * UMAX(1,
                            calc_aff_score(gear_stats[penalty_index].location,
                                           level));
                }
        }

        /* Reserve one affordable point for each distinct chosen stat. */
        for (int i = 0; i < tier; i++)
        {
                int index = select_gear_stat(used, theme, level, budget);
                int location;
                if (index < 0)
                        break;
                used[index] = true;
                location = gear_stats[index].location;
                chosen[count] = location;
                costs[count] = UMAX(1, calc_aff_score(location, level));
                caps[count] = gear_stat_cap(location, level, false);
                amounts[count] = 1;
                weights[count] = number_range(1, 100);
                weight_total += weights[count];
                budget -= costs[count++];
        }

        /* Unequal allocations let a roll specialise rather than split evenly. */
        int remaining = budget;
        for (int i = 0; i < count; i++)
        {
                int extra = UMIN(caps[i] - 1,
                                 budget * weights[i] / weight_total / costs[i]);
                amounts[i] += extra;
                remaining -= extra * costs[i];
        }

        /* Spend affordable rounding/cap residue, favouring the larger share. */
        for (;;)
        {
                int best = -1;
                for (int i = 0; i < count; i++)
                {
                        if (amounts[i] < caps[i] && costs[i] <= remaining
                        &&  (best < 0 || weights[i] > weights[best]))
                                best = i;
                }

                if (best < 0)
                        break;

                int extra = UMIN(caps[best] - amounts[best],
                                 remaining / costs[best]);
                amounts[best] += extra;
                remaining -= extra * costs[best];
        }

        /*
         * When a cap consumes much of the budget (especially a binary
         * resistance), spend the surplus on one additional distinct stat.
         * Keep the maximum of four positive affects even on exceptional gear.
         */
        if (count < GEAR_MAX_BONUSES && remaining >= target / 4)
        {
                int index = select_gear_stat(used, theme, level, remaining);
                if (index >= 0)
                {
                        int location = gear_stats[index].location;
                        int cost = UMAX(1, calc_aff_score(location, level));
                        chosen[count] = location;
                        amounts[count++] = UMIN(gear_stat_cap(location, level,
                                                             false),
                                                remaining / cost);
                }
        }

        for (int i = 0; i < count; i++)
                add_random_gear_affect(obj, chosen[i], amounts[i], false);
        if (count && penalty_index >= 0)
                add_random_gear_affect(obj, gear_stats[penalty_index].location,
                                       penalty_amount, true);
}

/*
 * This function is here to aid in debugging.
 * If the last expression in a function is another function call,
 *   gcc likes to generate a JMP instead of a CALL.
 * This is called "tail chaining."
 * It hoses the debugger call stack for that call.
 * So I make this the last call in certain critical functions,
 *   where I really need the call stack to be right for debugging!
 *
 * If you don't understand this, then LEAVE IT ALONE.
 * Don't remove any calls to tail_chain anywhere.
 *
 * -- Furey
 */

void tail_chain(void)
{
        return;
}

/* EFO db.c */
