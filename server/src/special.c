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


#if defined( macintosh )
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"
#include "sound.h"


/*
 * Local
 */

void wear_obj           args( ( CHAR_DATA *ch, OBJ_DATA *obj, bool fReplace ) );

/*
 * The following special functions are available for mobiles.
 *
 * REMEMBER: check mob_special_exp_bonus() in mob.c and update
 * mob_special_name() and spec_lookup() if you add a special.
 */

DECLARE_SPEC_FUN( spec_breath_any           );
DECLARE_SPEC_FUN( spec_prism_flash          );
DECLARE_SPEC_FUN( spec_breath_acid          );
DECLARE_SPEC_FUN( spec_breath_fire          );
DECLARE_SPEC_FUN( spec_breath_frost         );
DECLARE_SPEC_FUN( spec_breath_gas           );
DECLARE_SPEC_FUN( spec_breath_lightning     );
DECLARE_SPEC_FUN( spec_breath_steam         );
DECLARE_SPEC_FUN( spec_executioner_local );
DECLARE_SPEC_FUN( spec_grell );
DECLARE_SPEC_FUN( spec_flind );
DECLARE_SPEC_FUN( spec_horn_gore );
DECLARE_SPEC_FUN( spec_terrifying_roar );
DECLARE_SPEC_FUN( spec_confusing_gaze );
DECLARE_SPEC_FUN( spec_confusing_presence );
DECLARE_SPEC_FUN( spec_draining_breath );
DECLARE_SPEC_FUN( spec_homunculus_sleep_bite );
DECLARE_SPEC_FUN( spec_basilisk_stiffening_gaze );
DECLARE_SPEC_FUN( spec_stiffening_gaze );
DECLARE_SPEC_FUN( spec_medusa_snake_bite );
DECLARE_SPEC_FUN( spec_paralysing_gas );
DECLARE_SPEC_FUN( spec_holy_trumpet );
DECLARE_SPEC_FUN( spec_lulling_drone );
DECLARE_SPEC_FUN( spec_breath_crystal );
DECLARE_SPEC_FUN( spec_sprite );
DECLARE_SPEC_FUN( spec_vine_grip );
DECLARE_SPEC_FUN( spec_innate_fade );
DECLARE_SPEC_FUN( spec_wisp_lightning );
DECLARE_SPEC_FUN( spec_lightning_discharge );
DECLARE_SPEC_FUN( spec_golem_haste );
DECLARE_SPEC_FUN( spec_acid_spray );
DECLARE_SPEC_FUN( spec_gas_cloud );
DECLARE_SPEC_FUN( spec_squid );
DECLARE_SPEC_FUN( spec_tentacle_grip );
DECLARE_SPEC_FUN( spec_fire_surge );
DECLARE_SPEC_FUN( spec_elemental_burst );
DECLARE_SPEC_FUN( spec_otyugh );
DECLARE_SPEC_FUN( spec_cast_adept           );
DECLARE_SPEC_FUN( spec_cast_construct_adept );
DECLARE_SPEC_FUN( spec_cast_hooker          );
DECLARE_SPEC_FUN( spec_buddha               );
DECLARE_SPEC_FUN( spec_kungfu_poison        );
DECLARE_SPEC_FUN( spec_clan_guard           );
DECLARE_SPEC_FUN( spec_manticore            );
DECLARE_SPEC_FUN( spec_giant                );
DECLARE_SPEC_FUN( spec_alhoon               );
DECLARE_SPEC_FUN( spec_cast_cleric          );
DECLARE_SPEC_FUN( spec_cast_cleric_helper   );
DECLARE_SPEC_FUN( spec_cast_judge           );
DECLARE_SPEC_FUN( spec_cast_mage            );
DECLARE_SPEC_FUN( spec_cast_slow            );
DECLARE_SPEC_FUN( spec_mimic );
DECLARE_SPEC_FUN( spec_lamia );
DECLARE_SPEC_FUN( spec_behir );
DECLARE_SPEC_FUN( spec_bodak_gaze );
DECLARE_SPEC_FUN( spec_gibbering_mouther );
DECLARE_SPEC_FUN( spec_cloaker );
DECLARE_SPEC_FUN( spec_eye_of_fear_and_flame );
DECLARE_SPEC_FUN( spec_eye_killer );
DECLARE_SPEC_FUN( spec_beholder );
DECLARE_SPEC_FUN( spec_cast_druid           );
DECLARE_SPEC_FUN( spec_cast_water_sprite    );
DECLARE_SPEC_FUN( spec_cast_psionicist      );
DECLARE_SPEC_FUN( spec_psionic_thief );
DECLARE_SPEC_FUN( spec_cleric_adept );
DECLARE_SPEC_FUN( spec_cast_undead          );
DECLARE_SPEC_FUN( spec_executioner          );
DECLARE_SPEC_FUN( spec_fido                 );
DECLARE_SPEC_FUN( spec_ghoul                );
DECLARE_SPEC_FUN( spec_ghast                );
DECLARE_SPEC_FUN( spec_wight                );
DECLARE_SPEC_FUN( spec_wraith               );
DECLARE_SPEC_FUN( spec_spectre              );
DECLARE_SPEC_FUN( spec_mummy                );
DECLARE_SPEC_FUN( spec_banshee              );
DECLARE_SPEC_FUN( spec_death_knight         );
DECLARE_SPEC_FUN( spec_lich                 );
DECLARE_SPEC_FUN( spec_dracolich            );
DECLARE_SPEC_FUN( spec_triton_guard         );
DECLARE_SPEC_FUN( spec_triton_conch         );
DECLARE_SPEC_FUN( spec_triton_champion      );
DECLARE_SPEC_FUN( spec_triton_gatewarden    );
DECLARE_SPEC_FUN( spec_triton_architect     );
DECLARE_SPEC_FUN( spec_guard                );
DECLARE_SPEC_FUN( spec_janitor              );
DECLARE_SPEC_FUN( spec_poison               );
DECLARE_SPEC_FUN( spec_poison_contact       );
DECLARE_SPEC_FUN( spec_bear                 );
DECLARE_SPEC_FUN( spec_elephant             );
DECLARE_SPEC_FUN( spec_constrictor          );
DECLARE_SPEC_FUN( spec_electric_eel         );
DECLARE_SPEC_FUN( spec_breath_gas_anatomical );
DECLARE_SPEC_FUN( spec_cooshee              );
DECLARE_SPEC_FUN( spec_brownie              );
DECLARE_SPEC_FUN( spec_firedrake );
DECLARE_SPEC_FUN( spec_poison_bite );
DECLARE_SPEC_FUN( spec_poison_tail );
DECLARE_SPEC_FUN( spec_breath_acid_anatomical );
DECLARE_SPEC_FUN( spec_breath_fire_anatomical );
DECLARE_SPEC_FUN( spec_breath_frost_anatomical );
DECLARE_SPEC_FUN( spec_breath_lightning_anatomical );
DECLARE_SPEC_FUN( spec_breath_steam_anatomical );
DECLARE_SPEC_FUN( spec_breath_any_anatomical );
DECLARE_SPEC_FUN( spec_breath_gold_anatomical );
DECLARE_SPEC_FUN( spec_poison_palm          );
DECLARE_SPEC_FUN( spec_poison_claw          );
DECLARE_SPEC_FUN( spec_breath_brass );
DECLARE_SPEC_FUN( spec_breath_silver );
DECLARE_SPEC_FUN( spec_breath_copper );
DECLARE_SPEC_FUN( spec_iron_golem_gas );
DECLARE_SPEC_FUN( spec_strangling_hands );
DECLARE_SPEC_FUN( spec_rust_monster );
DECLARE_SPEC_FUN( spec_paralysing_bite );
DECLARE_SPEC_FUN( spec_myconid_spores );
DECLARE_SPEC_FUN( spec_engulf );
DECLARE_SPEC_FUN( spec_camel_spit );
DECLARE_SPEC_FUN( spec_repairman            );
DECLARE_SPEC_FUN( spec_thief                );
DECLARE_SPEC_FUN( spec_bounty               );
DECLARE_SPEC_FUN( spec_grail                );
DECLARE_SPEC_FUN( spec_cast_orb             );
DECLARE_SPEC_FUN( spec_assassin             );
DECLARE_SPEC_FUN( spec_warrior              );
DECLARE_SPEC_FUN( spec_vampire              );
DECLARE_SPEC_FUN( spec_vampire_thief        );
DECLARE_SPEC_FUN( spec_vampire_hooker       );
DECLARE_SPEC_FUN( spec_vampire_adept        );
DECLARE_SPEC_FUN( spec_cast_archmage        );
DECLARE_SPEC_FUN( spec_cast_priestess       );
DECLARE_SPEC_FUN( spec_mast_vampire         );
DECLARE_SPEC_FUN( spec_bloodsucker          );
DECLARE_SPEC_FUN( spec_bloodsucker_bite     );
DECLARE_SPEC_FUN( spec_spectral_minion      );
DECLARE_SPEC_FUN( spec_celestial_repairman  );
DECLARE_SPEC_FUN( spec_sahuagin             );
DECLARE_SPEC_FUN( spec_evil_evil_gezhp      );
DECLARE_SPEC_FUN( spec_demon                );
DECLARE_SPEC_FUN( spec_guardian_daemon      );
DECLARE_SPEC_FUN( spec_cast_electric        );
DECLARE_SPEC_FUN( spec_small_whale          );
DECLARE_SPEC_FUN( spec_large_whale          );
DECLARE_SPEC_FUN( spec_swallow );
DECLARE_SPEC_FUN( spec_duergar );
DECLARE_SPEC_FUN( spec_faerie_dragon );
DECLARE_SPEC_FUN( spec_kappa                );
DECLARE_SPEC_FUN( spec_aboleth              );
DECLARE_SPEC_FUN( spec_laghathti            );
DECLARE_SPEC_FUN( spec_superwimpy           );
DECLARE_SPEC_FUN( spec_uzollru              );
DECLARE_SPEC_FUN( spec_sahuagin_baron       );
DECLARE_SPEC_FUN( spec_sahuagin_prince      );
DECLARE_SPEC_FUN( spec_green_grung          );
DECLARE_SPEC_FUN( spec_sahuagin_infantry    );
DECLARE_SPEC_FUN( spec_sahuagin_cavalry     );
DECLARE_SPEC_FUN( spec_sahuagin_guard       );
DECLARE_SPEC_FUN( spec_sahuagin_lieutenant  );
DECLARE_SPEC_FUN( spec_sahuagin_cleric      );
DECLARE_SPEC_FUN( spec_sahuagin_high_cleric );
DECLARE_SPEC_FUN( spec_red_grung            );
DECLARE_SPEC_FUN( spec_blue_grung           );
DECLARE_SPEC_FUN( spec_purple_grung         );
DECLARE_SPEC_FUN( spec_orange_grung         );
DECLARE_SPEC_FUN( spec_gold_grung           );


/*
 * Given a name, return the appropriate spec fun.
 */

SPEC_FUN *spec_lookup (const char *name )
{
        if (!str_cmp(name, "spec_breath_any"))           return spec_breath_any;
        if (!str_cmp(name, "spec_prism_flash"))          return spec_prism_flash;
        if (!str_cmp(name, "spec_lurker_wrap")) return spec_lurker_wrap;
        if (!str_cmp(name, "spec_water_weird_wrap")) return spec_water_weird_wrap;
        if (!str_cmp(name, "spec_succubus_fascination")) return spec_succubus_fascination;
        if (!str_cmp(name, "spec_siren_song")) return spec_siren_song;
        if (!str_cmp(name, "spec_poison_spit")) return spec_poison_spit;
        if (!str_cmp(name, "spec_fascinating_gaze")) return spec_fascinating_gaze;
        if (!str_cmp(name, "spec_draining_bite")) return spec_draining_bite;
        if (!str_cmp(name, "spec_retriever_rays")) return spec_retriever_rays;
        if (!str_cmp(name, "spec_breath_acid"))          return spec_breath_acid;
        if (!str_cmp(name, "spec_breath_fire"))          return spec_breath_fire;
        if (!str_cmp(name, "spec_breath_frost"))         return spec_breath_frost;
        if (!str_cmp(name, "spec_breath_gas"))           return spec_breath_gas;
        if (!str_cmp(name, "spec_breath_lightning"))     return spec_breath_lightning;
        if (!str_cmp(name, "spec_breath_steam"))         return spec_breath_steam;
        if (!str_cmp(name, "spec_executioner_local")) return spec_executioner_local;
        if (!str_cmp(name, "spec_grell")) return spec_grell;
        if (!str_cmp(name, "spec_flind")) return spec_flind;
        if (!str_cmp(name, "spec_horn_gore")) return spec_horn_gore;
        if (!str_cmp(name, "spec_terrifying_roar")) return spec_terrifying_roar;
        if (!str_cmp(name, "spec_confusing_presence")) return spec_confusing_presence;
        if (!str_cmp(name, "spec_draining_breath")) return spec_draining_breath;
        if (!str_cmp(name, "spec_confusing_gaze")) return spec_confusing_gaze;
        if (!str_cmp(name, "spec_homunculus_sleep_bite")) return spec_homunculus_sleep_bite;
        if (!str_cmp(name, "spec_basilisk_stiffening_gaze")) return spec_basilisk_stiffening_gaze;
        if (!str_cmp(name, "spec_stiffening_gaze")) return spec_stiffening_gaze;
        if (!str_cmp(name, "spec_medusa_snake_bite")) return spec_medusa_snake_bite;
        if (!str_cmp(name, "spec_paralysing_gas")) return spec_paralysing_gas;
        if (!str_cmp(name, "spec_holy_trumpet")) return spec_holy_trumpet;
        if (!str_cmp(name, "spec_lulling_drone")) return spec_lulling_drone;
        if (!str_cmp(name, "spec_breath_crystal")) return spec_breath_crystal;
        if (!str_cmp(name, "spec_sprite")) return spec_sprite;
        if (!str_cmp(name, "spec_vine_grip")) return spec_vine_grip;
        if (!str_cmp(name, "spec_innate_fade")) return spec_innate_fade;
        if (!str_cmp(name, "spec_wisp_lightning")) return spec_wisp_lightning;
        if (!str_cmp(name, "spec_lightning_discharge")) return spec_lightning_discharge;
        if (!str_cmp(name, "spec_golem_haste")) return spec_golem_haste;
        if (!str_cmp(name, "spec_acid_spray")) return spec_acid_spray;
        if (!str_cmp(name, "spec_gas_cloud")) return spec_gas_cloud;
        if (!str_cmp(name, "spec_squid")) return spec_squid;
        if (!str_cmp(name, "spec_tentacle_grip")) return spec_tentacle_grip;
        if (!str_cmp(name, "spec_fire_surge")) return spec_fire_surge;
        if (!str_cmp(name, "spec_elemental_burst")) return spec_elemental_burst;
        if (!str_cmp(name, "spec_otyugh")) return spec_otyugh;
        if (!str_cmp(name, "spec_cast_adept"))           return spec_cast_adept;
        if (!str_cmp(name, "spec_cast_construct_adept")) return spec_cast_construct_adept;
        if (!str_cmp(name, "spec_cast_hooker"))          return spec_cast_hooker;
        if (!str_cmp(name, "spec_buddha"))               return spec_buddha;
        if (!str_cmp(name, "spec_kungfu_poison"))        return spec_kungfu_poison;
        if (!str_cmp(name, "spec_cast_cleric"))          return spec_cast_cleric;
        if (!str_cmp(name, "spec_cast_cleric_helper"))   return spec_cast_cleric_helper;
        if (!str_cmp(name, "spec_cast_judge"))           return spec_cast_judge;
        if (!str_cmp(name, "spec_cast_mage"))            return spec_cast_mage;
        if (!str_cmp(name, "spec_cast_slow"))           return spec_cast_slow;
        if (!str_cmp(name, "spec_mimic")) return spec_mimic;
        if (!str_cmp(name, "spec_lamia")) return spec_lamia;
        if (!str_cmp(name, "spec_behir")) return spec_behir;
        if (!str_cmp(name, "spec_bodak_gaze")) return spec_bodak_gaze;
        if (!str_cmp(name, "spec_gibbering_mouther")) return spec_gibbering_mouther;
        if (!str_cmp(name, "spec_cloaker")) return spec_cloaker;
        if (!str_cmp(name, "spec_eye_of_fear_and_flame")) return spec_eye_of_fear_and_flame;
        if (!str_cmp(name, "spec_eye_killer")) return spec_eye_killer;
        if (!str_cmp(name, "spec_beholder")) return spec_beholder;
        if (!str_cmp(name, "spec_faerie_dragon"))        return spec_faerie_dragon;
        if (!str_cmp(name, "spec_cast_druid"))           return spec_cast_druid;
        if (!str_cmp(name, "spec_cast_water_sprite"))    return spec_cast_water_sprite;
        if (!str_cmp(name, "spec_cast_psionicist"))      return spec_cast_psionicist;
        if (!str_cmp(name, "spec_psionic_thief")) return spec_psionic_thief;
        if (!str_cmp(name, "spec_cleric_adept")) return spec_cleric_adept;
        if (!str_cmp(name, "spec_cast_undead"))          return spec_cast_undead;
        if (!str_cmp(name, "spec_executioner"))          return spec_executioner;
        if (!str_cmp(name, "spec_fido"))                 return spec_fido;
        if (!str_cmp(name, "spec_alhoon"))               return spec_alhoon;
        if (!str_cmp(name, "spec_manticore"))            return spec_manticore;
        if (!str_cmp(name, "spec_giant"))                return spec_giant;
        if (!str_cmp(name, "spec_clan_guard"))           return spec_clan_guard;
        if (!str_cmp(name, "spec_triton_guard"))         return spec_triton_guard;
        if (!str_cmp(name, "spec_triton_conch"))         return spec_triton_conch;
        if (!str_cmp(name, "spec_triton_champion"))      return spec_triton_champion;
        if (!str_cmp(name, "spec_triton_gatewarden"))    return spec_triton_gatewarden;
        if (!str_cmp(name, "spec_triton_architect"))     return spec_triton_architect;
        if (!str_cmp(name, "spec_guard"))                return spec_guard;
        if (!str_cmp(name, "spec_ghoul"))                return spec_ghoul;
        if (!str_cmp(name, "spec_ghast"))                return spec_ghast;
        if (!str_cmp(name, "spec_wight"))                return spec_wight;
        if (!str_cmp(name, "spec_wraith"))               return spec_wraith;
        if (!str_cmp(name, "spec_spectre"))              return spec_spectre;
        if (!str_cmp(name, "spec_mummy"))                return spec_mummy;
        if (!str_cmp(name, "spec_banshee"))              return spec_banshee;
        if (!str_cmp(name, "spec_death_knight"))         return spec_death_knight;
        if (!str_cmp(name, "spec_lich"))                 return spec_lich;
        if (!str_cmp(name, "spec_dracolich"))            return spec_dracolich;
        if (!str_cmp(name, "spec_janitor"))              return spec_janitor;
        if (!str_cmp(name, "spec_poison"))               return spec_poison;
        if (!str_cmp(name, "spec_poison_contact"))       return spec_poison_contact;
        if (!str_cmp(name, "spec_bear"))                 return spec_bear;
        if (!str_cmp(name, "spec_elephant"))             return spec_elephant;
        if (!str_cmp(name, "spec_constrictor"))          return spec_constrictor;
        if (!str_cmp(name, "spec_electric_eel"))         return spec_electric_eel;
        if (!str_cmp(name, "spec_breath_gas_anatomical")) return spec_breath_gas_anatomical;
        if (!str_cmp(name, "spec_cooshee"))              return spec_cooshee;
        if (!str_cmp(name, "spec_brownie"))              return spec_brownie;
        if (!str_cmp(name, "spec_firedrake")) return spec_firedrake;
        if (!str_cmp(name, "spec_poison_bite")) return spec_poison_bite;
        if (!str_cmp(name, "spec_poison_tail")) return spec_poison_tail;
        if (!str_cmp(name, "spec_breath_acid_anatomical")) return spec_breath_acid_anatomical;
        if (!str_cmp(name, "spec_breath_fire_anatomical")) return spec_breath_fire_anatomical;
        if (!str_cmp(name, "spec_breath_frost_anatomical")) return spec_breath_frost_anatomical;
        if (!str_cmp(name, "spec_breath_lightning_anatomical")) return spec_breath_lightning_anatomical;
        if (!str_cmp(name, "spec_breath_steam_anatomical")) return spec_breath_steam_anatomical;
        if (!str_cmp(name, "spec_breath_any_anatomical")) return spec_breath_any_anatomical;
        if (!str_cmp(name, "spec_breath_gold_anatomical")) return spec_breath_gold_anatomical;
        if (!str_cmp(name, "spec_poison_palm"))          return spec_poison_palm;
        if (!str_cmp(name, "spec_poison_claw"))          return spec_poison_claw;
        if (!str_cmp(name, "spec_breath_brass")) return spec_breath_brass;
        if (!str_cmp(name, "spec_breath_silver")) return spec_breath_silver;
        if (!str_cmp(name, "spec_breath_copper")) return spec_breath_copper;
        if (!str_cmp(name, "spec_iron_golem_gas")) return spec_iron_golem_gas;
        if (!str_cmp(name, "spec_strangling_hands")) return spec_strangling_hands;
        if (!str_cmp(name, "spec_rust_monster")) return spec_rust_monster;
        if (!str_cmp(name, "spec_paralysing_bite")) return spec_paralysing_bite;
        if (!str_cmp(name, "spec_myconid_spores")) return spec_myconid_spores;
        if (!str_cmp(name, "spec_engulf")) return spec_engulf;
        if (!str_cmp(name, "spec_camel_spit")) return spec_camel_spit;
        if (!str_cmp(name, "spec_repairman"))            return spec_repairman;
        if (!str_cmp(name, "spec_thief"))                return spec_thief;
        if (!str_cmp(name, "spec_bounty"))               return spec_bounty;
        if (!str_cmp(name, "spec_grail"))                return spec_grail;
        if (!str_cmp(name, "spec_cast_orb"))             return spec_cast_orb;
        if (!str_cmp(name, "spec_assassin"))             return spec_assassin;
        if (!str_cmp(name, "spec_warrior"))              return spec_warrior;
        if (!str_cmp(name, "spec_vampire"))              return spec_vampire;
        if (!str_cmp(name, "spec_vampire_thief")) return spec_vampire_thief;
        if (!str_cmp(name, "spec_vampire_hooker")) return spec_vampire_hooker;
        if (!str_cmp(name, "spec_vampire_adept")) return spec_vampire_adept;
        if (!str_cmp(name, "spec_cast_archmage"))        return spec_cast_archmage;
        if (!str_cmp(name, "spec_cast_priestess"))       return spec_cast_priestess;
        if (!str_cmp(name, "spec_mast_vampire"))         return spec_mast_vampire;
        if (!str_cmp(name, "spec_bloodsucker"))          return spec_bloodsucker;
        if (!str_cmp(name, "spec_bloodsucker_bite"))     return spec_bloodsucker_bite;
        if (!str_cmp(name, "spec_spectral_minion"))      return spec_spectral_minion;
        if (!str_cmp(name, "spec_celestial_repairman"))  return spec_celestial_repairman;
        if (!str_cmp(name, "spec_sahuagin"))             return spec_sahuagin;
        if (!str_cmp(name, "spec_evil_evil_gezhp"))      return spec_evil_evil_gezhp;
        if (!str_cmp(name, "spec_demon"))                return spec_demon;
        if (!str_cmp(name, "spec_guardian_daemon"))      return spec_guardian_daemon;
        if (!str_cmp(name, "spec_cast_electric"))        return spec_cast_electric;
        if (!str_cmp(name, "spec_small_whale"))          return spec_small_whale;
        if (!str_cmp(name, "spec_large_whale"))          return spec_large_whale;
        if (!str_cmp(name, "spec_swallow")) return spec_swallow;
        if (!str_cmp(name, "spec_duergar")) return spec_duergar;
        if (!str_cmp(name, "spec_kappa"))                return spec_kappa;
        if (!str_cmp(name, "spec_aboleth"))              return spec_aboleth;
        if (!str_cmp(name, "spec_laghathti"))            return spec_laghathti;
        if (!str_cmp(name, "spec_superwimpy"))           return spec_superwimpy;
        if (!str_cmp(name, "spec_uzollru"))              return spec_uzollru;
        if (!str_cmp(name, "spec_sahuagin_baron"))       return spec_sahuagin_baron;
        if (!str_cmp(name, "spec_sahuagin_prince"))      return spec_sahuagin_prince;
        if (!str_cmp(name, "spec_green_grung"))          return spec_green_grung;
        if (!str_cmp(name, "spec_sahuagin_infantry"))    return spec_sahuagin_infantry;
        if (!str_cmp(name, "spec_sahuagin_cavalry"))     return spec_sahuagin_cavalry;
        if (!str_cmp(name, "spec_sahuagin_guard"))       return spec_sahuagin_guard;
        if (!str_cmp(name, "spec_sahuagin_lieutenant"))  return spec_sahuagin_lieutenant;
        if (!str_cmp(name, "spec_sahuagin_cleric"))      return spec_sahuagin_cleric;
        if (!str_cmp(name, "spec_sahuagin_high_cleric")) return spec_sahuagin_high_cleric;
        if (!str_cmp(name, "spec_red_grung"))            return spec_red_grung;
        if (!str_cmp(name, "spec_blue_grung"))           return spec_blue_grung;
        if (!str_cmp(name, "spec_purple_grung"))         return spec_purple_grung;
        if (!str_cmp(name, "spec_orange_grung"))         return spec_orange_grung;
        if (!str_cmp(name, "spec_gold_grung"))           return spec_gold_grung;


        return 0;

}

/*
 * Return the canonical name for one function pointer.
 */
const char *mob_special_name(SPEC_FUN *special)
{
        if (!special)
                return "none";

        if (special == spec_breath_any) return "spec_breath_any";
        if (special == spec_prism_flash) return "spec_prism_flash";
        if (special == spec_lurker_wrap) return "spec_lurker_wrap";
        if (special == spec_water_weird_wrap) return "spec_water_weird_wrap";
        if (special == spec_succubus_fascination) return "spec_succubus_fascination";
        if (special == spec_siren_song) return "spec_siren_song";
        if (special == spec_poison_spit) return "spec_poison_spit";
        if (special == spec_fascinating_gaze) return "spec_fascinating_gaze";
        if (special == spec_draining_bite) return "spec_draining_bite";
        if (special == spec_retriever_rays) return "spec_retriever_rays";
        if (special == spec_breath_acid) return "spec_breath_acid";
        if (special == spec_breath_fire) return "spec_breath_fire";
        if (special == spec_breath_frost) return "spec_breath_frost";
        if (special == spec_breath_gas) return "spec_breath_gas";
        if (special == spec_breath_lightning) return "spec_breath_lightning";
        if (special == spec_breath_steam) return "spec_breath_steam";
        if (special == spec_executioner_local) return "spec_executioner_local";
        if (special == spec_grell) return "spec_grell";
        if (special == spec_flind) return "spec_flind";
        if (special == spec_horn_gore) return "spec_horn_gore";
        if (special == spec_terrifying_roar) return "spec_terrifying_roar";
        if (special == spec_confusing_presence) return "spec_confusing_presence";
        if (special == spec_draining_breath) return "spec_draining_breath";
        if (special == spec_confusing_gaze) return "spec_confusing_gaze";
        if (special == spec_homunculus_sleep_bite) return "spec_homunculus_sleep_bite";
        if (special == spec_basilisk_stiffening_gaze) return "spec_basilisk_stiffening_gaze";
        if (special == spec_stiffening_gaze) return "spec_stiffening_gaze";
        if (special == spec_medusa_snake_bite) return "spec_medusa_snake_bite";
        if (special == spec_paralysing_gas) return "spec_paralysing_gas";
        if (special == spec_holy_trumpet) return "spec_holy_trumpet";
        if (special == spec_lulling_drone) return "spec_lulling_drone";
        if (special == spec_breath_crystal) return "spec_breath_crystal";
        if (special == spec_sprite) return "spec_sprite";
        if (special == spec_vine_grip) return "spec_vine_grip";
        if (special == spec_innate_fade) return "spec_innate_fade";
        if (special == spec_wisp_lightning) return "spec_wisp_lightning";
        if (special == spec_lightning_discharge) return "spec_lightning_discharge";
        if (special == spec_golem_haste) return "spec_golem_haste";
        if (special == spec_acid_spray) return "spec_acid_spray";
        if (special == spec_gas_cloud) return "spec_gas_cloud";
        if (special == spec_squid) return "spec_squid";
        if (special == spec_tentacle_grip) return "spec_tentacle_grip";
        if (special == spec_fire_surge) return "spec_fire_surge";
        if (special == spec_elemental_burst) return "spec_elemental_burst";
        if (special == spec_otyugh) return "spec_otyugh";
        if (special == spec_cast_adept) return "spec_cast_adept";
        if (special == spec_cast_construct_adept) return "spec_cast_construct_adept";
        if (special == spec_cast_hooker) return "spec_cast_hooker";
        if (special == spec_buddha) return "spec_buddha";
        if (special == spec_kungfu_poison) return "spec_kungfu_poison";
        if (special == spec_cast_cleric) return "spec_cast_cleric";
        if (special == spec_cast_cleric_helper) return "spec_cast_cleric_helper";
        if (special == spec_cast_judge) return "spec_cast_judge";
        if (special == spec_cast_mage) return "spec_cast_mage";
        if (special == spec_cast_slow) return "spec_cast_slow";
        if (special == spec_mimic) return "spec_mimic";
        if (special == spec_lamia) return "spec_lamia";
        if (special == spec_behir) return "spec_behir";
        if (special == spec_bodak_gaze) return "spec_bodak_gaze";
        if (special == spec_gibbering_mouther) return "spec_gibbering_mouther";
        if (special == spec_cloaker) return "spec_cloaker";
        if (special == spec_eye_of_fear_and_flame) return "spec_eye_of_fear_and_flame";
        if (special == spec_eye_killer) return "spec_eye_killer";
        if (special == spec_beholder) return "spec_beholder";
        if (special == spec_faerie_dragon) return "spec_faerie_dragon";
        if (special == spec_cast_druid) return "spec_cast_druid";
        if (special == spec_cast_water_sprite) return "spec_cast_water_sprite";
        if (special == spec_cast_psionicist) return "spec_cast_psionicist";
        if (special == spec_psionic_thief) return "spec_psionic_thief";
        if (special == spec_cleric_adept) return "spec_cleric_adept";
        if (special == spec_cast_undead) return "spec_cast_undead";
        if (special == spec_executioner) return "spec_executioner";
        if (special == spec_fido) return "spec_fido";
        if (special == spec_ghoul) return "spec_ghoul";
        if (special == spec_ghast) return "spec_ghast";
        if (special == spec_wight) return "spec_wight";
        if (special == spec_wraith) return "spec_wraith";
        if (special == spec_spectre) return "spec_spectre";
        if (special == spec_mummy) return "spec_mummy";
        if (special == spec_banshee) return "spec_banshee";
        if (special == spec_death_knight) return "spec_death_knight";
        if (special == spec_lich) return "spec_lich";
        if (special == spec_dracolich) return "spec_dracolich";
        if (special == spec_alhoon) return "spec_alhoon";
        if (special == spec_manticore) return "spec_manticore";
        if (special == spec_giant) return "spec_giant";
        if (special == spec_clan_guard) return "spec_clan_guard";
        if (special == spec_triton_guard) return "spec_triton_guard";
        if (special == spec_triton_conch) return "spec_triton_conch";
        if (special == spec_triton_champion) return "spec_triton_champion";
        if (special == spec_triton_gatewarden) return "spec_triton_gatewarden";
        if (special == spec_triton_architect) return "spec_triton_architect";
        if (special == spec_guard) return "spec_guard";
        if (special == spec_janitor) return "spec_janitor";
        if (special == spec_poison) return "spec_poison";
        if (special == spec_poison_contact) return "spec_poison_contact";
        if (special == spec_bear) return "spec_bear";
        if (special == spec_elephant) return "spec_elephant";
        if (special == spec_constrictor) return "spec_constrictor";
        if (special == spec_electric_eel) return "spec_electric_eel";
        if (special == spec_breath_gas_anatomical) return "spec_breath_gas_anatomical";
        if (special == spec_cooshee) return "spec_cooshee";
        if (special == spec_brownie) return "spec_brownie";
        if (special == spec_firedrake) return "spec_firedrake";
        if (special == spec_poison_bite) return "spec_poison_bite";
        if (special == spec_poison_tail) return "spec_poison_tail";
        if (special == spec_breath_acid_anatomical) return "spec_breath_acid_anatomical";
        if (special == spec_breath_fire_anatomical) return "spec_breath_fire_anatomical";
        if (special == spec_breath_frost_anatomical) return "spec_breath_frost_anatomical";
        if (special == spec_breath_lightning_anatomical) return "spec_breath_lightning_anatomical";
        if (special == spec_breath_steam_anatomical) return "spec_breath_steam_anatomical";
        if (special == spec_breath_any_anatomical) return "spec_breath_any_anatomical";
        if (special == spec_breath_gold_anatomical) return "spec_breath_gold_anatomical";
        if (special == spec_poison_palm) return "spec_poison_palm";
        if (special == spec_poison_claw) return "spec_poison_claw";
        if (special == spec_breath_brass) return "spec_breath_brass";
        if (special == spec_breath_silver) return "spec_breath_silver";
        if (special == spec_breath_copper) return "spec_breath_copper";
        if (special == spec_iron_golem_gas) return "spec_iron_golem_gas";
        if (special == spec_strangling_hands) return "spec_strangling_hands";
        if (special == spec_rust_monster) return "spec_rust_monster";
        if (special == spec_paralysing_bite) return "spec_paralysing_bite";
        if (special == spec_myconid_spores) return "spec_myconid_spores";
        if (special == spec_engulf) return "spec_engulf";
        if (special == spec_camel_spit) return "spec_camel_spit";
        if (special == spec_repairman) return "spec_repairman";
        if (special == spec_thief) return "spec_thief";
        if (special == spec_bounty) return "spec_bounty";
        if (special == spec_grail) return "spec_grail";
        if (special == spec_cast_orb) return "spec_cast_orb";
        if (special == spec_assassin) return "spec_assassin";
        if (special == spec_warrior) return "spec_warrior";
        if (special == spec_vampire) return "spec_vampire";
        if (special == spec_vampire_thief) return "spec_vampire_thief";
        if (special == spec_vampire_hooker) return "spec_vampire_hooker";
        if (special == spec_vampire_adept) return "spec_vampire_adept";
        if (special == spec_cast_archmage) return "spec_cast_archmage";
        if (special == spec_cast_priestess) return "spec_cast_priestess";
        if (special == spec_mast_vampire) return "spec_mast_vampire";
        if (special == spec_bloodsucker) return "spec_bloodsucker";
        if (special == spec_bloodsucker_bite) return "spec_bloodsucker_bite";
        if (special == spec_spectral_minion) return "spec_spectral_minion";
        if (special == spec_celestial_repairman) return "spec_celestial_repairman";
        if (special == spec_sahuagin) return "spec_sahuagin";
        if (special == spec_evil_evil_gezhp) return "spec_evil_evil_gezhp";
        if (special == spec_demon) return "spec_demon";
        if (special == spec_guardian_daemon) return "spec_guardian_daemon";
        if (special == spec_cast_electric) return "spec_cast_electric";
        if (special == spec_small_whale) return "spec_small_whale";
        if (special == spec_large_whale) return "spec_large_whale";
        if (special == spec_swallow) return "spec_swallow";
        if (special == spec_duergar) return "spec_duergar";
        if (special == spec_kappa) return "spec_kappa";
        if (special == spec_aboleth) return "spec_aboleth";
        if (special == spec_laghathti) return "spec_laghathti";
        if (special == spec_superwimpy) return "spec_superwimpy";
        if (special == spec_uzollru) return "spec_uzollru";
        if (special == spec_sahuagin_baron) return "spec_sahuagin_baron";
        if (special == spec_sahuagin_prince) return "spec_sahuagin_prince";
        if (special == spec_green_grung) return "spec_green_grung";
        if (special == spec_sahuagin_infantry) return "spec_sahuagin_infantry";
        if (special == spec_sahuagin_cavalry) return "spec_sahuagin_cavalry";
        if (special == spec_sahuagin_guard) return "spec_sahuagin_guard";
        if (special == spec_sahuagin_lieutenant) return "spec_sahuagin_lieutenant";
        if (special == spec_sahuagin_cleric) return "spec_sahuagin_cleric";
        if (special == spec_sahuagin_high_cleric) return "spec_sahuagin_high_cleric";
        if (special == spec_red_grung) return "spec_red_grung";
        if (special == spec_blue_grung) return "spec_blue_grung";
        if (special == spec_purple_grung) return "spec_purple_grung";
        if (special == spec_orange_grung) return "spec_orange_grung";
        if (special == spec_gold_grung) return "spec_gold_grung";

        return "(unregistered)";
}

/*
 * Preserve the legacy one-name display interface.
 * Complete three-slot diagnostics are provided separately by mstat.
 */
char *spec_fun_name(CHAR_DATA *ch)
{
        int i;

        if (ch && IS_NPC(ch))
        {
                for (i = 0; i < MOB_SPECIAL_SLOTS; i++)
                {
                        if (ch->specials.fun[i]
                        &&  ch->specials.chance[i] > 0)
                        {
                                return (char *)mob_special_name(
                                    ch->specials.fun[i]);
                        }
                }
        }

        return "none";
}



/*
 * Core procedure for dragons.
 */
bool dragon( CHAR_DATA *ch, char *spell_name )
{
        CHAR_DATA *victim;
        int sn;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(2))
                        break;
        }

        if (!victim)
                return FALSE;

        if ( ( sn = skill_lookup( spell_name ) ) < 0 )
                return FALSE;

        if (sn == skill_lookup("acid breath"))
        {
                if (HAS_HEAD(ch))
                        act("$n rears and a stream of acid spurts from $s mouth!",
                            ch, NULL, NULL, TO_ROOM);
                else
                        act("A stream of acid surges from $n!", ch, NULL, NULL, TO_ROOM);
        }

        else if (sn == skill_lookup("fire breath"))
        {
                if (HAS_HEAD(ch))
                        act("Fire bursts forth from $n's open maw!",
                            ch, NULL, NULL, TO_ROOM);
                else
                        act("Flames roar out from $n!",
                            ch, NULL, NULL, TO_ROOM);
        }

        else if (sn == skill_lookup("frost breath"))
        {
                if (HAS_HEAD(ch))
                        act("An icy blast shoots forth from $n's mouth!",
                            ch, NULL, NULL, TO_ROOM);
                else
                        act("An icy blast shoots forth from $n!", ch, NULL, NULL, TO_ROOM);
        }

        else if (sn == skill_lookup("lightning breath"))
        {
                if (HAS_HEAD(ch))
                        act("Bolts of lightning streak from $n's mouth!", ch, NULL, NULL, TO_ROOM);
                else
                        act("Bolts of lightning flash from $n!", ch, NULL, NULL, TO_ROOM);
        }

        else if (sn == skill_lookup("steam breath"))
        {
                if (HAS_HEAD(ch))
                        act("{CSuperheated steam blasts from $n's mouth!{x",
                            ch, NULL, NULL, TO_ROOM);
                else
                        act("{CSuperheated steam blasts from $n!{x",
                            ch, NULL, NULL, TO_ROOM);

                sound_emit_room(ch->in_room,
                                "sfx.spell.cast.steam_breath",
                                -1,
                                NULL);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}



/*
 * Special procedures for mobiles.
 */
/* A single flash replaces that opportunity's breath attack. */
bool spec_prism_flash(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int sn;
        if (!ch || !IS_NPC(ch) || ch->deleted || !ch->in_room
        || !IS_AWAKE(ch) || ch->position == POS_DEAD || ch->wait > 0
        || IS_AFFECTED(ch, AFF_CHARM | AFF_HOLD | AFF_DAZED))
                return FALSE;
        victim = ch->fighting;
        if (!victim || victim->deleted || victim->hit <= 0
        || victim->position == POS_DEAD || victim->in_room != ch->in_room
        || !can_see(ch, victim))
                return FALSE;
        sn = skill_lookup("colour spray");
        if (sn < 0)
                return FALSE;
        act("Prismatic light bursts from $n's scales!", ch, NULL, victim, TO_ROOM);
        cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, victim);
        return TRUE;
}

bool spec_breath_any( CHAR_DATA *ch )
{
        switch ( number_bits( 3 ) )
        {
            case 0: return spec_breath_fire             ( ch );
            case 1:
            case 2: return spec_breath_lightning        ( ch );
            case 3: return spec_breath_gas              ( ch );
            case 4: return spec_breath_acid             ( ch );
            case 5:
            case 6: return spec_breath_steam            ( ch );
            case 7: return spec_breath_frost            ( ch );
        }

        return FALSE;
}



bool spec_breath_acid( CHAR_DATA *ch )
{
        return dragon( ch, "acid breath" );
}


bool spec_breath_fire( CHAR_DATA *ch )
{
        return dragon( ch, "fire breath" );
}


bool spec_breath_frost( CHAR_DATA *ch )
{
        return dragon( ch, "frost breath" );
}


bool spec_breath_steam( CHAR_DATA *ch )
{
        return dragon( ch, "steam breath" );
}



bool spec_breath_gas( CHAR_DATA *ch )
{
        int sn;

        if ( ch->position != POS_FIGHTING )
                return FALSE;

        if ( ( sn = skill_lookup( "gas breath" ) ) < 0 )
                return FALSE;

        act("A vile cloud of poisonous gas erupts from $n's wide-open jaws!",
            ch, NULL, NULL, TO_ROOM);

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, NULL );

        return TRUE;
}



bool spec_breath_lightning( CHAR_DATA *ch )
{
        return dragon( ch, "lightning breath" );
}



bool spec_cast_adept( CHAR_DATA *ch )
{
        CHAR_DATA *victim;

        if ( !IS_AWAKE( ch ) )
                return FALSE;

        if ( ch->position == POS_FIGHTING )
                return FALSE;

        for ( victim = ch->in_room->people; victim; victim = victim->next_in_room )
        {
                if ( victim != ch && can_see( ch, victim ) && number_bits( 1 ) == 0 )
                        break;
        }

        if ( !victim || IS_NPC( victim ) )
                return FALSE;

        /* All the adept spells below have a spoken word. */
        if (mispronounced_spell(ch, -1))
                return TRUE;

        /* Give either sensory cure the same chance, even while asleep. */
        switch ( number_range( 0, 9 ) )
        {
            case 0:
                act( "$n utters the word 'Edahs'.", ch, NULL, NULL, TO_HEARING );
                if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "armor" ), "cast" ); }
                cast_native_spell(spell_armor,  skill_lookup( "armor" ), ch->level, ch, victim );
                return TRUE;

            case 1:
                if (helpful_spell_harms_target(gsn_bless, ch, victim))
                    return FALSE;
                act( "$n utters the word 'Lwo'.",    ch, NULL, NULL, TO_HEARING );
                if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "bless" ), "cast" ); }
                cast_native_spell(spell_bless,  skill_lookup( "bless" ), ch->level, ch, victim );
                return TRUE;

            case 9:
                if (!hearing_can_be_restored(victim))
                        return FALSE;
                act("$n utters the word 'Resona'.", ch, NULL, NULL, TO_HEARING);
                if (IS_AWAKE(victim))
                        sound_spell_sfx(ch, gsn_cure_deafness, "cast");
                cast_native_spell(spell_cure_deafness, gsn_cure_deafness,
                    ch->level, ch, victim);
                return TRUE;

            case 2:
                act( "$n utters the word 'Phzeg'.",   ch, NULL, NULL, TO_HEARING );
                if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "cure blindness" ), "cast" ); }
                cast_native_spell(spell_cure_blindness,  skill_lookup( "cure blindness" ),
                                     ch->level, ch, victim );
                return TRUE;

            case 3:
                if (helpful_spell_harms_target(gsn_cure_light, ch, victim))
                    return FALSE;
                act( "$n utters the word 'Nixmas'.",    ch, NULL, NULL, TO_HEARING );
                if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "cure light" ), "cast" ); }
                cast_native_spell(spell_cure_light,  skill_lookup( "cure light" ), ch->level, ch, victim );
                return TRUE;

            case 4:
                act( "$n utters the word 'Suturb'.",  ch, NULL, NULL, TO_HEARING );
                if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "cure poison" ), "cast" ); }
                cast_native_spell(spell_cure_poison,  skill_lookup( "cure poison" ), ch->level, ch, victim );
                return TRUE;

            case 5:
                act( "$n utters the word 'Aitseh'.", ch, NULL, NULL, TO_HEARING );
                if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "refresh" ), "cast" ); }
                cast_native_spell(spell_refresh,  skill_lookup( "refresh" ), ch->level, ch, victim );
                return TRUE;

            case 6:
                if (helpful_spell_harms_target(gsn_cure_serious, ch, victim))
                    return FALSE;
                act("$n says the word 'Tnemrot'.", ch, NULL, NULL, TO_HEARING);
                if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "cure serious" ), "cast" ); }
                cast_native_spell(spell_cure_serious,  skill_lookup( "cure serious" ), ch->level, ch, victim );
                return TRUE;

            case 7:
                act("$n utters the word 'Enroht'.", ch, NULL, NULL, TO_HEARING );
                if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "cure mana" ), "cast" ); }
                cast_native_spell(spell_cure_mana,  skill_lookup( "cure mana" ), ch->level, ch, victim );
                return TRUE;

            case 8:
                if (helpful_spell_harms_target(gsn_regenerate, ch, victim))
                    return FALSE;
                if (number_percent() < 20)
                {
                    act("$n utters the word 'Sifircas'.", ch, NULL, NULL, TO_HEARING );
                    if( victim->position > POS_SLEEPING ) { sound_spell_sfx( ch, skill_lookup( "regenerate" ), "cast" ); }
                    cast_native_spell(spell_regenerate,  skill_lookup( "regenerate" ), ch->level, ch, victim );
                }
                return TRUE;
        }

        return FALSE;
}



bool spec_cast_hooker(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if(!IS_AWAKE(ch) || ch->fighting)
                return FALSE;

        for(victim=ch->in_room->people;victim;victim=victim->next_in_room)
        {
                if(victim != ch && can_see(ch, victim) && number_bits(1) == 0)
                        break;
        }

        if(!victim || IS_NPC(victim))
                return FALSE;

        switch (number_bits(3))
        {
            case 0:
                act("$n begins to slowly rub your crotch.", ch, NULL, NULL, TO_ROOM);
                cast_native_spell(spell_armor, skill_lookup("armor"), ch->level, ch, victim);
                return TRUE;

            case 1:
                if (helpful_spell_harms_target(gsn_bless, ch, victim))
                    return FALSE;
                act("$n spanks you on your bottom. OUCH!", ch, NULL, NULL, TO_ROOM);
                cast_native_spell(spell_bless, skill_lookup("bless"), ch->level, ch, victim);
                return TRUE;

            case 2:
                act("$n gently caresses your face.", ch, NULL, NULL, TO_ROOM);
                if (!IS_AFFECTED(victim, AFF_BLIND) && hearing_can_be_restored(victim))
                    cast_native_spell(spell_cure_deafness, gsn_cure_deafness, ch->level, ch, victim);
                else
                    cast_native_spell(spell_cure_blindness, gsn_cure_blindness, ch->level, ch, victim);
                return TRUE;

            case 3:
                act("$n eyes you up and down, seductively.", ch, NULL, NULL, TO_ROOM);
                cast_native_spell(spell_cure_mana, skill_lookup("cure mana"), ch->level, ch, victim);
                return TRUE;

            case 4:
                act("$n playfully starts to suck on your finger.",ch,NULL,NULL,TO_ROOM);
                cast_native_spell(spell_cure_poison, skill_lookup("cure poison"), ch->level, ch, victim);
                return TRUE;

            case 5:
                act("$n moves closer, licking her lips.", ch, NULL, NULL, TO_ROOM);
                cast_native_spell(spell_refresh, skill_lookup("refresh"), ch->level, ch, victim);
                return TRUE;

            case 6:
                if (helpful_spell_harms_target(gsn_cure_serious, ch, victim))
                    return FALSE;
                if ( CAN_SPEAK(ch) ) { act("$n says, 'Hey baby, want a date?'", ch, NULL, NULL, TO_ROOM | TO_HEARING); }
                cast_native_spell(spell_cure_serious, skill_lookup("cure serious"), ch->level, ch, victim);
                return TRUE;

            case 7:
                if ( CAN_SPEAK(ch) ) { act("$n says, 'I go all the way for 500 coins.'", ch, NULL, NULL,
                    TO_ROOM | TO_HEARING); }
                cast_native_spell(spell_cure_mana, skill_lookup("cure mana"), ch->level, ch, victim);
                return TRUE;

        }

        return FALSE;

}

bool spec_cast_cleric( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;

                switch ( number_bits( 4 ) )
                {
                    case  0: min_level =  0; spell = number_bits(1) ? "blindness" : "deafness";      break;
                    case  1: min_level =  3; spell = "cause serious";  break;
                    case  2: min_level =  7; spell = "earthquake";     break;
                    case  3: min_level =  9; spell = "cause critical"; break;
                    case  4: min_level = 10; spell = "dispel evil";    break;
                    case  5: min_level = 12; spell = "curse";          break;
                    case  6:
                    case  7: min_level = 13; spell = "flamestrike";    break;
                    case  8:
                    case  9:
                    case 10: min_level = 15; spell = "harm";           break;
                    default: min_level = 16; spell = "dispel magic";   break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        if (mispronounced_spell(ch, sn))
                return TRUE;
        sound_spell_sfx( ch, sn, "cast" );
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}



/* Assistance never replaces a combat cleric opportunity or follows a failed cast. */
bool spec_cast_cleric_helper(CHAR_DATA *ch)
{
        CHAR_DATA *attacker;

        if (!ch || !IS_NPC(ch) || ch->deleted || !ch->in_room
        ||  ch->hit <= 0 || ch->position == POS_DEAD || !IS_AWAKE(ch))
                return FALSE;

        if (ch->fighting)
                return spec_cast_cleric(ch);
        for (attacker = ch->in_room->people; attacker;
             attacker = attacker->next_in_room)
        {
                if (attacker != ch && !attacker->deleted && attacker->hit > 0
                &&  attacker->position != POS_DEAD && attacker->fighting == ch)
                        return spec_cast_cleric(ch);
        }
        return spec_cast_adept(ch);
}

bool spec_cast_judge( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        spell = "high explosive";

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}



bool spec_cast_mage( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                int min_level;

                switch ( number_bits( 4 ) )
                {
                    case  0: min_level =  0; spell = number_bits(1) ? "blindness" : "deafness";      break;
                    case  1: min_level =  3; spell = "chill touch";    break;
                    case  2: min_level =  7; spell = "weaken";         break;
                    case  3:
                    case  4: min_level = 10; spell = "lightning bolt"; break;
                    case  5: min_level = 15; spell = "fireball";       break;
                    case  6: min_level = 25; spell = "acid blast";     break;
                    case  7: min_level = 20; spell = "dispel magic";   break;
                    case  8: min_level = 25; spell = "energy drain";   break;
                    default: min_level = 10; spell = "colour spray";   break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}



bool spec_cast_druid( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = FALSE;

                switch ( number_range (0, 10) )
                {
                    case  0:
                    case  1:
                        min_level =  0;
                        spell = "faerie fire";
                        break;

                    case  2:
                        min_level =  5;
                        spell = "bark skin";
                        target_self = TRUE;
                        break;

                    case  3:
                        min_level =  10;
                        spell = "flamestrike";
                        break;

                    case  4:
                        min_level = 11;
                        spell = "inertial barrier";
                        target_self = TRUE;
                        break;

                    case  5:
                        min_level = 15;
                        spell = "fear";
                        break;

                    case  6:
                        min_level = 18;
                        spell = "moonray";
                        break;

                    case  7:
                        min_level = 18;
                        spell = "sunray";
                        break;

                    default:
                        min_level = 20;
                        spell = "wither";
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (target_self)
                act ("$c concentrates intensely.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c gestures towards $N.", ch, NULL, victim, TO_NOTVICT);
                act ("$c gestures towards you.", ch, NULL, victim, TO_VICT);
        }

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;
}

bool spec_cast_water_sprite( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = FALSE;

                switch ( number_range (0, 13) )
                {
                    case  0:
                    case  1:
                        min_level =  0;
                        spell = "faerie fire";
                        break;

                    case  2:
                        min_level =  5;
                        spell = "shocking grasp";
                        break;

                    case  3:
                        min_level =  10;
                        spell = "chill touch";
                        break;

                    case  4:
                        min_level = 11;
                        spell = "armor";
                        target_self = TRUE;
                        break;

                    case  5:
                        min_level = 15;
                        spell = "fear";
                        break;

                    case  6:
                        min_level = 18;
                        spell = "feeblemind";
                        break;

                    case  7:
                        min_level = 18;
                        spell = "steal strength";
                        break;

                    case  8:
                        min_level = 20;
                        spell = "paralysis";
                        break;

                    case  9:
                        min_level = 25;
                        spell = "energy drain";
                        break;

                    case  10:
                        min_level = 35;
                        spell = "slow";
                        break;

                    default:
                        min_level = 25;
                        spell = "fury of nature";
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (!target_self && spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);

        if (target_self)
                act ("$c concentrates intensely.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c gestures towards $N.", ch, NULL, victim, TO_NOTVICT);
                act ("$c gestures towards you.", ch, NULL, victim, TO_VICT);
        }

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;
}



bool spec_cast_undead( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                int min_level;

                switch ( number_bits( 4 ) )
                {
                    case  0: min_level =  0; spell = "curse";          break;
                    case  1:
                    case  2: min_level =  6; spell = "chill touch";    break;
                    case  3: min_level =  9; spell = "blindness";      break;
                    case  4: min_level = 12; spell = "poison";         break;
                    case  5: min_level = 15; spell = "energy drain";   break;
                    case  6:
                    case  7: min_level = 18; spell = "harm";           break;
                    default: min_level = 20; spell = "gate";           break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}



bool spec_executioner( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        MOB_INDEX_DATA *guard_index;
        char      *crime;
        char       buf [ MAX_STRING_LENGTH ];

        if ( !IS_AWAKE( ch ) || ch->fighting )
                return FALSE;

        crime = "";
        for ( victim = ch->in_room->people; victim; victim = victim->next_in_room )
        {
                if ( victim->deleted )
                        continue;

                if ( !IS_NPC( victim ) && IS_SET( victim->status, PLR_KILLER ) )
                {
                        crime = "KILLER";
                        break;
                }

                if ( !IS_NPC( victim ) && IS_SET( victim->status, PLR_THIEF))
                {
                        crime = "THIEF";
                        break;
                }
        }

        if ( !victim )
                return FALSE;

        if ( CAN_SPEAK(ch) )
        {
                sprintf( buf, "%s is a %s!  PROTECT THE INNOCENT!  MORE BLOOOOD!!!",
                        victim->name, crime );
                do_shout( ch, buf );
        }

        multi_hit( ch, victim, TYPE_UNDEFINED );

        /* Check the executioner's current room after the fight. */
        if (ch->deleted || !ch->in_room)
                return TRUE;

        guard_index = get_mob_index(MOB_VNUM_CITYGUARD);
        if (!guard_index)
        {
                bug("Spec_executioner: missing cityguard mobile %d.", MOB_VNUM_CITYGUARD);
                return TRUE;
        }

        if (!room_allows_spawn(guard_index, ch->in_room))
                return TRUE;

        char_to_room(create_mobile(guard_index), ch->in_room);
        char_to_room(create_mobile(guard_index), ch->in_room);

        return TRUE;
}



bool spec_fido( CHAR_DATA *ch )
{
        OBJ_DATA *obj;
        OBJ_DATA *obj_next;
        OBJ_DATA *corpse;
        OBJ_DATA *corpse_next;
        ROOM_INDEX_DATA *room;
        int deaths;

        if (!ch || ch->deleted || !ch->in_room || !IS_AWAKE(ch))
                return FALSE;

        for ( corpse = ch->in_room->contents; corpse; corpse = corpse_next )
        {
                corpse_next = corpse->next_content;

                if ( corpse->deleted )
                        continue;

                if ( corpse->item_type != ITEM_CORPSE_NPC )
                        continue;

                room = ch->in_room;
                deaths = action_deaths(ch);
                act( "$n savagely devours a corpse.", ch, NULL, NULL, TO_ROOM );
                if (!action_character_in_room(ch, room, deaths)
                || corpse->deleted || corpse->in_room != room
                || corpse->item_type != ITEM_CORPSE_NPC)
                        return TRUE;
                for ( obj = corpse->contains; obj; obj = obj_next )
                {
                        obj_next = obj->next_content;

                        if ( obj->deleted )
                                continue;

                        obj_from_obj( obj );
                        obj_to_room( obj, ch->in_room );
                }

                extract_obj( corpse );
                return TRUE;
        }

        return FALSE;
}

/*
 * The ghoul's special handles idle feeding. Paralysis is applied only
 * by the confirmed natural-hit path in fight.c.
 */
bool spec_ghoul(CHAR_DATA *ch)
{
        if (!ch || !IS_NPC(ch) || ch->deleted || !ch->in_room
        ||  !IS_AWAKE(ch) || ch->fighting || ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED)
        ||  !HAS_HEAD(ch))
        {
                return FALSE;
        }

        return spec_fido(ch);
}

/*
 * Share the ghoul's idle feeding conditions.
 * The contact helper selects the ghast's stronger paralysis separately.
 */
bool spec_ghast(CHAR_DATA *ch)
{
        return spec_ghoul(ch);
}

/*
 * Shared living-target Energy Drain behaviour for undead specials.
 *
 * The existing Energy Drain spell remains authoritative for RES_DRAIN |
 * RES_MAGIC resistance, saves, damage and shared Drained condition.
 */
#define WIGHT_DRAIN_CHANCE 20
#define SPECTRE_DRAIN_CHANCE 30

static bool native_energy_drain_special(
    CHAR_DATA *ch,
    int chance,
    const char *room_message,
    const char *victim_message)
{
        CHAR_DATA *victim;
        int sn;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  !IS_AWAKE(ch)
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED))
        {
                return FALSE;
        }

        if (chance < 1 || chance > 100)
                return FALSE;

        victim = ch->fighting;

        if (!victim
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        /*
         * These specials attack living foes. Direct Energy Drain casts
         * still restore undead rather than applying this condition.
         */
        if (IS_UNDEAD(victim))
                return FALSE;

        if (number_percent() > chance)
                return FALSE;

        sn = gsn_energy_drain;

        if (sn < 0
        ||  sn >= MAX_SKILL
        ||  !skill_table[sn].spell_fun)
        {
                return FALSE;
        }

        if (room_message && room_message[0] != '\0')
        {
                act(
                    room_message,
                    ch, NULL, victim, TO_NOTVICT);
        }

        if (victim_message && victim_message[0] != '\0')
        {
                act(
                    victim_message,
                    ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,
            sn,
            ch->level,
            ch,
            victim);

        return TRUE;
}

/*
 * Wight life drain.
 */
bool spec_wight(CHAR_DATA *ch)
{
        return native_energy_drain_special(
            ch,
            WIGHT_DRAIN_CHANCE,
            "{d$n reaches toward $N with a deathly-cold hand.{x",
            "{d$n's dead hand closes on you and tears at your life force!{x");
}

/*
 * Wraith behaviour.
 *
 * A wraith normally remains ethereal while out of combat, materialising
 * into its semi-material combat state when it acquires an opponent.
 *
 * An explicit live/prototype phase of GHOST_PHASE_NONE disables automatic
 * phasing without disabling the wraith's life-drain special.
 *
 * Life drain reuses spec_wight(), which in turn uses the existing Energy
 * Drain implementation and its resistance/save/cooldown behaviour.
 */
bool spec_wraith(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  ch->position == POS_DEAD
        ||  !IS_AWAKE(ch)
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED))
        {
                return FALSE;
        }

        if (ch->ghost_phase != GHOST_PHASE_NONE
        &&  ch->ghost_phase != GHOST_PHASE_ETHEREAL
        &&  ch->ghost_phase != GHOST_PHASE_SEMI_MATERIAL)
        {
                return FALSE;
        }

        /*
         * Outside combat, a normally phased wraith retreats completely
         * from the material side. GHOST_PHASE_NONE is an explicit opt-out.
         */
        if (!ch->fighting)
        {
                if (ch->ghost_phase == GHOST_PHASE_SEMI_MATERIAL)
                {
                        if (!set_ghost_phase(
                                ch,
                                GHOST_PHASE_ETHEREAL))
                        {
                                return FALSE;
                        }

                        act(
                            "{d$n's outline thins and they fade beyond "
                            "the material world.{x",
                            ch, NULL, NULL, TO_ROOM);
                }

                /*
                 * Phasing out does not consume the rest of mobile_update().
                 * The wraith may still wander or perform ordinary idle AI.
                 */
                return FALSE;
        }

        victim = ch->fighting;

        if (!victim
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        /*
         * Entering combat from the ethereal side requires one special
         * opportunity to become physically interactive again.
         */
        if (ch->ghost_phase == GHOST_PHASE_ETHEREAL)
        {
                if (!set_ghost_phase(
                        ch,
                        GHOST_PHASE_SEMI_MATERIAL))
                {
                        return FALSE;
                }

                act(
                    "{d$n coalesces into a shadowy, half-material form.{x",
                    ch, NULL, NULL, TO_ROOM);

                return TRUE;
        }

        /*
         * Semi-material wraiths, and explicitly unphased wraiths, use
         * the same audited Energy Drain behaviour as wights.
         */
        return spec_wight(ch);
}

/*
 * Spectre behaviour.
 *
 * Spectres use the wraith phase model but have a stronger life-drain
 * opportunity while materialised.
 *
 * GHOST_PHASE_NONE remains an explicit opt-out from automatic phasing
 * without disabling the life-drain special.
 */
bool spec_spectre(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        update_creature_sunlight(ch);
        /* Returning FALSE leaves ordinary movement and fleeing available. */
        if (creature_sunlight_powerless(ch))
                return FALSE;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  ch->position == POS_DEAD
        ||  !IS_AWAKE(ch)
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED))
        {
                return FALSE;
        }

        if (ch->ghost_phase != GHOST_PHASE_NONE
        &&  ch->ghost_phase != GHOST_PHASE_ETHEREAL
        &&  ch->ghost_phase != GHOST_PHASE_SEMI_MATERIAL)
        {
                return FALSE;
        }

        /*
         * Outside combat, a normally phased spectre becomes ethereal.
         * Explicit GHOST_PHASE_NONE disables automatic transitions.
         */
        if (!ch->fighting)
        {
                if (ch->ghost_phase == GHOST_PHASE_SEMI_MATERIAL)
                {
                        if (!set_ghost_phase(
                                ch,
                                GHOST_PHASE_ETHEREAL))
                        {
                                return FALSE;
                        }

                        act(
                            "{d$n's spectral form fades beyond "
                            "the material world.{x",
                            ch, NULL, NULL, TO_ROOM);
                }

                return FALSE;
        }

        victim = ch->fighting;

        if (!victim
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        /*
         * Materialisation consumes this special opportunity.
         */
        if (ch->ghost_phase == GHOST_PHASE_ETHEREAL)
        {
                if (!set_ghost_phase(
                        ch,
                        GHOST_PHASE_SEMI_MATERIAL))
                {
                        return FALSE;
                }

                act(
                    "{d$n condenses from a spectral haze into "
                    "a half-material form.{x",
                    ch, NULL, NULL, TO_ROOM);

                return TRUE;
        }

        /*
         * Semi-material and explicitly unphased spectres use the stronger
         * spectre drain chance.
         */
        return native_energy_drain_special(
            ch,
            SPECTRE_DRAIN_CHANCE,
            "{d$n reaches into $N's body with a spectral hand.{x",
            "{d$n's spectral touch tears violently at your life force!{x");
}

/*
 * Mummy active behaviour.
 *
 * Fear is scheduled through the ordinary mobile-special dispatcher.
 * Mummy rot is a separate physical-contact effect applied from fight.c
 * after a successful damaging weaponless NPC attack.
 */
#define MUMMY_FEAR_CHANCE 20
#define MUMMY_ROT_CONTACT_CHANCE 25

bool spec_mummy(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  ch->position == POS_DEAD
        ||  !IS_AWAKE(ch)
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED))
        {
                return FALSE;
        }

        victim = ch->fighting;

        if (!victim
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD
        ||  is_mindless(victim)
        ||  (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT)))
        {
                return FALSE;
        }

        if (number_percent() > MUMMY_FEAR_CHANCE)
                return FALSE;

        if (gsn_fear < 0 || gsn_fear >= MAX_SKILL)
                return FALSE;

        cast_native_spell(spell_fear, gsn_fear, ch->level, ch, victim);
        return TRUE;
}

/*
 * Called after a successful damaging weaponless NPC attack.
 *
 * The live special weight controls whether this creature currently has
 * mummy-rot contact capability. The separate 25-percent roll controls
 * whether a qualifying contact attempts transmission.
 */
void mummy_rot_after_hit(CHAR_DATA *ch, CHAR_DATA *victim, int actual_damage)
{
        AFFECT_DATA af;
        int mummy_weight;
        int i;

        if (!ch
        ||  !victim
        ||  actual_damage <= 0
        ||  ch == victim
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  victim->deleted
        ||  !ch->in_room
        ||  ch->in_room != victim->in_room
        ||  ch->hit <= 0
        ||  victim->hit <= 0
        ||  ch->position == POS_DEAD
        ||  victim->position == POS_DEAD
        ||  gsn_mummy_rot < 0
        ||  gsn_mummy_rot >= MAX_SKILL
        ||  !mob_specials_valid(&ch->specials))
        {
                return;
        }

        if ((IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        ||  IS_INORGANIC(victim)
        ||  is_affected(victim, gsn_mummy_rot))
        {
                return;
        }

        mummy_weight = 0;

        for (i = 0; i < MOB_SPECIAL_SLOTS; i++)
        {
                if (ch->specials.fun[i] == spec_mummy)
                        mummy_weight += ch->specials.chance[i];
        }

        if (mummy_weight <= 0)
                return;

        if (number_percent() > mummy_weight)
                return;

        if (number_percent() > MUMMY_ROT_CONTACT_CHANCE)
                return;

        if (!IS_NPC(victim)
        &&  (number_percent()
             < victim->pcdata->learned[gsn_resist_toxin]
        ||   is_affected(victim, gsn_bonus_exotic)))
        {
                if (victim->gag < 2)
                {
                        sound_combat_resist_toxin_sfx(victim);
                        send_to_char(
                            "<46>You resist the rotting disease.<0>\n\r",
                            victim);
                }
                return;
        }

        if (saves_resistance_effect(
                ch,
                ch->level,
                victim,
                RES_POISON | RES_CURSE | RES_DARK))
        {
                if (victim->gag < 2)
                {
                        send_to_char(
                            "You resist the mummy's rotting touch.\n\r",
                            victim);
                }
                return;
        }

        memset(&af, 0, sizeof(af));
        af.type = gsn_mummy_rot;
        af.duration = number_range(6, 10);
        af.location = APPLY_CON;
        af.modifier = -2;
        af.bitvector = 0;
        affect_to_char(victim, &af);

        /* One bounded scar when rot takes hold; later ticks add none. */
        mark_aggravated_damage(
            victim, UMIN(actual_damage, UMIN(5, UMAX(1, ch->level / 20))));

        act(
            "{dBlack decay spreads beneath $N's skin where you touched $M.{x",
            ch, NULL, victim, TO_CHAR);

        act(
            "{dBlack decay spreads beneath your skin where $n touched you!{x",
            ch, NULL, victim, TO_VICT);

        act(
            "{dBlack decay spreads beneath $N's skin where $n touched $M.{x",
            ch, NULL, victim, TO_NOTVICT);
}

#define BANSHEE_WAIL_CHANCE 20

/* Sonic/psychic fear attack. */
bool spec_banshee(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  ch->position == POS_DEAD
        ||  !IS_AWAKE(ch)
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED))
        {
                return FALSE;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
                return FALSE;

        victim = ch->fighting;

        if (!victim
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD
        ||  !can_hear(victim) || is_mindless(victim)
        ||  (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT)))
        {
                return FALSE;
        }

        if (number_percent() > BANSHEE_WAIL_CHANCE)
                return FALSE;

        act(
            "$n throws back $s head and lets out a terrible wail!",
            ch, NULL, NULL, TO_ROOM);

        act(
            "You let out a terrible wail!",
            ch, NULL, NULL, TO_CHAR);

        if (saves_supernatural_effect(
                ch,
                ch->level,
                victim,
                RES_SONIC | RES_PSYCHIC,
                SUPERNATURAL_FEAR))
        {
                act(
                    "You withstand $n's terrible wail.",
                    ch, NULL, victim, TO_VICT);

                act(
                    "$N withstands your terrible wail.",
                    ch, NULL, victim, TO_CHAR);

                return TRUE;
        }

        act(
            "Terror seizes you at the sound of $n's wail!",
            ch, NULL, victim, TO_VICT);

        if (number_percent() <= 25)
                deafen_briefly(victim);
        do_flee(victim, "Fear");

        return TRUE;
}

/* Mix fighter moves with a small undead spell list. */
bool spec_death_knight(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        OBJ_DATA *shield;
        const char *spell;
        int action;
        int sn;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  ch->position == POS_DEAD
        ||  !IS_AWAKE(ch)
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED))
        {
                return FALSE;
        }

        victim = ch->fighting;

        if (!victim
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        action = number_range(0, 5);

        switch (action)
        {
        case 0:
                shield = get_eq_char(ch, WEAR_SHIELD);

                if (shield && !IS_HUGE(victim))
                        do_smash(ch, victim->name);
                else
                        one_hit(ch, victim, TYPE_UNDEFINED, FALSE);

                return TRUE;

        case 1:
                if (IS_AFFECTED(ch, AFF_LEG_TRAUMA))
                        one_hit(ch, victim, TYPE_UNDEFINED, FALSE);
                else
                        do_kick(ch, victim->name);

                return TRUE;

        case 2:
                one_hit(ch, victim, TYPE_UNDEFINED, FALSE);
                return TRUE;

        case 3:
                spell = "curse";
                break;

        case 4:
                spell = ch->level >= 6
                    ? "chill touch"
                    : "curse";
                break;

        default:
                if (ch->level >= 18)
                        spell = "harm";
                else if (ch->level >= 6)
                        spell = "chill touch";
                else
                        spell = "curse";
                break;
        }

        if (IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
        {
                one_hit(ch, victim, TYPE_UNDEFINED, FALSE);
                return TRUE;
        }

        sn = skill_lookup(spell);

        if (sn < 0
        ||  sn >= MAX_SKILL
        ||  !skill_table[sn].spell_fun)
        {
                return FALSE;
        }

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,
            sn,
            ch->level,
            ch,
            victim);

        return TRUE;
}

/* Cast useful spells at the lich's current opponent. */
bool spec_lich(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        const char *spells[5];
        int count;
        int sn;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  ch->hit <= 0
        ||  ch->position < POS_FIGHTING
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED)
        ||  IS_AFFECTED(ch, AFF_NON_CORPOREAL)
        ||  IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
        {
                return FALSE;
        }

        victim = ch->fighting;

        if (!victim
        ||  victim == ch
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        count = 0;

        if (!IS_AFFECTED(victim, AFF_CURSE))
                spells[count++] = "curse";

        if (ch->level >= 6 && !spell_restores_undead(gsn_chill_touch, victim))
                spells[count++] = "chill touch";

        if (ch->level >= 9
        &&  !IS_AFFECTED(victim, AFF_BLIND)
        &&  (!IS_NPC(victim) || HAS_EYES(victim)))
        {
                spells[count++] = "blindness";
        }

        if (ch->level >= 15)
                spells[count++] = "fireball";

        if (ch->level >= 25)
                spells[count++] = "acid blast";

        if (count == 0)
                return FALSE;

        sn = skill_lookup(spells[number_range(0, count - 1)]);

        if (sn < 0
        ||  sn >= MAX_SKILL
        ||  !skill_table[sn].spell_fun)
        {
                return FALSE;
        }

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,
            sn,
            ch->level,
            ch,
            victim);

        return TRUE;
}

#define DRACOLICH_GAZE_CHANCE 20

/* The gaze works even when silence prevents the lich spells. */
bool spec_dracolich(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        AFFECT_DATA af;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  ch->hit <= 0
        ||  ch->position < POS_FIGHTING
        ||  !IS_AWAKE(ch)
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED)
        ||  IS_AFFECTED(ch, AFF_NON_CORPOREAL))
        {
                return FALSE;
        }

        victim = ch->fighting;

        if (!victim
        ||  victim == ch
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        if (number_percent() > DRACOLICH_GAZE_CHANCE)
                return spec_lich(ch);

        /*
         * No can_see() check: an invisible opponent can still see the gaze.
         */
        if (IS_AFFECTED(ch, AFF_BLIND)
        ||  IS_AFFECTED(victim, AFF_BLIND)
        ||  (IS_NPC(victim) && !HAS_EYES(victim))
        ||  (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        ||  IS_AFFECTED(victim, AFF_HOLD))
        {
                return spec_lich(ch);
        }

        act("The light in $n's empty eye sockets fixes on $N.",
            ch, NULL, victim, TO_NOTVICT);
        act("The light in $n's empty eye sockets fixes on you.",
            ch, NULL, victim, TO_VICT);
        act("You fix $N with your paralysing gaze.",
            ch, NULL, victim, TO_CHAR);

        if (saves_resistance_effect(ch, ch->level, victim, RES_PARALYSIS))
        {
                act("You resist $n's paralysing gaze.",
                    ch, NULL, victim, TO_VICT);
                act("$N resists your gaze.",
                    ch, NULL, victim, TO_CHAR);
                return TRUE;
        }

        memset(&af, 0, sizeof(af));
        af.type = gsn_paralysis;
        af.duration = 1 + ch->level / 15;
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_HOLD;
        affect_to_char(victim, &af);

        act("$N goes rigid under your gaze.",
            ch, NULL, victim, TO_CHAR);
        act("Your muscles lock under $n's gaze!",
            ch, NULL, victim, TO_VICT);
        act("$N goes rigid under $n's gaze.",
            ch, NULL, victim, TO_NOTVICT);

        return TRUE;
}

/* Shares the existing combat-round paralysis marker with ghoul contact. */
void dracolich_paralysis_after_hit(CHAR_DATA *ch, CHAR_DATA *victim)
{
        AFFECT_DATA af;

        if (!ch
        ||  !victim
        ||  ch == victim
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  victim->deleted
        ||  !ch->in_room
        ||  ch->in_room != victim->in_room
        ||  ch->hit <= 0
        ||  victim->hit <= 0
        ||  ch->position == POS_DEAD
        ||  victim->position == POS_DEAD
        ||  gsn_paralysis < 0
        ||  gsn_paralysis >= MAX_SKILL
        ||  !mob_has_special(ch, spec_dracolich))
        {
                return;
        }

        if ((IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        ||  IS_AFFECTED(victim, AFF_HOLD)
        ||  is_affected(victim, gsn_paralysis))
        {
                return;
        }

        if (saves_resistance_effect(ch, ch->level, victim, RES_PARALYSIS))
                return;

        memset(&af, 0, sizeof(af));
        af.type = gsn_paralysis;
        af.duration = dice(2, 6);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_HOLD | AFF_DAZED;
        affect_to_char(victim, &af);

        act("$N stiffens under your paralysing touch.",
            ch, NULL, victim, TO_CHAR);
        act("Your limbs stiffen under $n's paralysing touch!",
            ch, NULL, victim, TO_VICT);
        act("$N stiffens under $n's paralysing touch.",
            ch, NULL, victim, TO_NOTVICT);
}

/*
 * Passive carrion stench. AFF_STENCH belongs to the emitter; exposure
 * uses an ordinary, flag-free affect so targets never become emitters.
 */
#define STENCH_HITROLL_PENALTY 2

bool is_stench_exposure(const AFFECT_DATA *paf)
{
        return gsn_stench >= 0 && paf && !paf->deleted
            && paf->type == gsn_stench;
}

/* Remove only our own modifier, preserving every unrelated affect. */
void clear_stench_exposure(CHAR_DATA *ch, bool notify)
{
        AFFECT_DATA *paf;
        bool present;
        bool sick;

        if (!ch || gsn_stench < 0)
                return;

        present = FALSE;
        sick = FALSE;

        for (paf = ch->affected; paf; paf = paf->next)
        {
                if (!is_stench_exposure(paf))
                        continue;

                present = TRUE;
                if (paf->modifier < 0)
                        sick = TRUE;
        }

        if (!present)
                return;

        affect_strip(ch, gsn_stench);

        if (notify && sick && !ch->deleted && ch->in_room
        &&  ch->position != POS_DEAD)
        {
                send_to_char("The carrion stench no longer troubles you.\n\r", ch);
        }
}

/* Strongest eligible emitter sets the save level for a new exposure. */
/* A defensive scent expires without changing the creature's inherited flags. */
bool creature_emits_stench(CHAR_DATA *ch)
{
        return ch && IS_NPC(ch) && !ch->deleted
            && (IS_AFFECTED(ch, AFF_STENCH) || ch->defensive_stench_ticks > 0);
}

void creature_defensive_stench_after_hit(CHAR_DATA *attacker,
    CHAR_DATA *victim, int actual_damage)
{
        int chance;
        if (!attacker || !victim || attacker == victim || actual_damage <= 0
        || !IS_NPC(victim) || attacker->deleted || victim->deleted
        || !victim->in_room || attacker->in_room != victim->in_room
        || attacker->hit <= 0 || victim->hit <= 0
        || victim->position == POS_DEAD || !mob_interacts_players(victim)
        || IS_AFFECTED(victim, AFF_NON_CORPOREAL))
                return;
        chance = URANGE(0, creature_trait_value(victim,
            CREATURE_TRAIT_DEFENSIVE_STENCH_PERCENT), 100);
        if (chance <= 0 || number_percent() > chance)
                return;
        if (victim->defensive_stench_ticks == 0)
                act("$n releases a foul-smelling spray!",
                    victim, NULL, NULL, TO_ROOM);
        victim->defensive_stench_ticks = 1;
}

static CHAR_DATA *stench_source_for(CHAR_DATA *victim)
{
        CHAR_DATA *source;
        CHAR_DATA *strongest;

        if (!victim || victim->deleted || !victim->in_room
        ||  victim->hit <= 0 || victim->position == POS_DEAD
        ||  IS_AFFECTED(victim, AFF_STENCH)
        ||  creature_emits_stench(victim)
        ||  IS_AFFECTED(victim, AFF_NON_CORPOREAL)
        ||  IS_INORGANIC(victim)
        ||  (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        ||  !mob_interacts_players(victim))
        {
                return NULL;
        }

        strongest = NULL;

        for (source = victim->in_room->people;
             source;
             source = source->next_in_room)
        {
                if (!IS_NPC(source) || source->deleted
                ||  source->in_room != victim->in_room
                ||  source->hit <= 0 || source->position == POS_DEAD
                ||  !creature_emits_stench(source)
                ||  IS_AFFECTED(source, AFF_NON_CORPOREAL)
                ||  !mob_interacts_players(source))
                {
                        continue;
                }

                if (!strongest || source->level > strongest->level)
                        strongest = source;
        }

        return strongest;
}

/* One reconciliation per combat pulse, including characters not fighting. */
void update_stench(void)
{
        CHAR_DATA *ch;
        CHAR_DATA *source;
        AFFECT_DATA af;
        bool resisted;

        if (gsn_stench < 0)
                return;

        for (ch = char_list; ch; ch = ch->next)
        {
                if (ch->deleted)
                        continue;

                source = stench_source_for(ch);

                if (!source)
                {
                        clear_stench_exposure(ch, TRUE);
                        continue;
                }

                /* A zero-modifier record also remembers a successful save. */
                if (is_affected(ch, gsn_stench))
                        continue;

                resisted = FALSE;

                if (!IS_NPC(ch)
                &&  (is_affected(ch, gsn_bonus_exotic)
                     || number_percent()
                        < ch->pcdata->learned[gsn_resist_toxin]))
                {
                        resisted = TRUE;
                }

                if (!resisted)
                {
                        resisted = saves_resistance_effect(
                            source, source->level, ch, RES_POISON);
                }

                memset(&af, 0, sizeof(af));
                af.type = gsn_stench;
                af.duration = -1;
                af.location = APPLY_HITROLL;
                af.modifier = resisted ? 0 : -STENCH_HITROLL_PENALTY;
                af.bitvector = 0;
                affect_to_char(ch, &af);

                if (!ch->deleted && ch->in_room && ch->gag < 2)
                {
                        send_to_char(
                            resisted
                                ? "You withstand the carrion stench.\n\r"
                                : "The carrion stench makes you retch.\n\r",
                            ch);
                }
        }
}

/*
 * Any mobile with ACT_FEAR_AURA frightens opponents who can see it.
 * The attempt belongs to the fight, not to a special-function turn.
 */
void update_fear_auras(void)
{
        CHAR_DATA *victim;
        CHAR_DATA *next;
        CHAR_DATA *source;

        for (victim = char_list; victim; victim = next)
        {
                next = victim->next;

                if (victim->deleted)
                        continue;

                source = victim->fighting;

                if (!source
                ||  source == victim
                ||  !IS_NPC(source)
                ||  source->deleted
                ||  !victim->in_room
                ||  source->in_room != victim->in_room
                ||  victim->hit <= 0
                ||  source->hit <= 0
                ||  victim->position == POS_DEAD
                ||  source->position == POS_DEAD
                ||  !IS_SET(source->act, ACT_FEAR_AURA))
                {
                        victim->fear_aura_checked = FALSE;
                        continue;
                }

                if (victim->fear_aura_checked)
                        continue;

                if (IS_AFFECTED(victim, AFF_BLIND)
                ||  is_mindless(victim)
                ||  (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
                ||  !can_see(victim, source))
                {
                        continue;
                }

                /* Do not demand another save if fleeing proves impossible. */
                victim->fear_aura_checked = TRUE;

                if (saves_supernatural_effect(
                        source,
                        UMIN(MAX_LEVEL, source->level + 1),
                        victim,
                        RES_MAGIC | RES_PSYCHIC,
                        SUPERNATURAL_FEAR))
                {
                        act("You stand firm against the dread of $n.",
                            source, NULL, victim, TO_VICT);
                        act("$N stands firm against your terrible presence.",
                            source, NULL, victim, TO_CHAR);
                        continue;
                }

                act("Terror seizes you at the sight of $n!",
                    source, NULL, victim, TO_VICT);
                act("$N recoils in terror from you.",
                    source, NULL, victim, TO_CHAR);
                act("$N recoils in terror from $n.",
                    source, NULL, victim, TO_NOTVICT);

                do_flee(victim, "Fear");
        }
}

/*
 * Ghoul and lich touches share this short paralysis affect. Its duration is
 * counted by violence_update(), not by the hourly affect update.
 */
bool is_contact_paralysis(const AFFECT_DATA *paf)
{
        return paf && !paf->deleted
            && paf->type == gsn_paralysis
            && paf->location == APPLY_NONE
            && paf->modifier == 0
            && paf->bitvector == (AFF_HOLD | AFF_DAZED);
}

/* Called once per combat pulse, before any attacks in that pulse. */
void update_combat_affects(void)
{
        CHAR_DATA *ch;
        AFFECT_DATA *paf;
        AFFECT_DATA *next;
        AFFECT_DATA *other;

        for (ch = char_list; ch; ch = ch->next)
        {
                if (ch->deleted)
                        continue;

                for (paf = ch->affected; paf; paf = next)
                {
                        next = paf->next;

                        if (deafness_is_brief(paf))
                        {
                                if (--paf->duration <= 0)
                                {
                                        affect_remove(ch, paf);
                                        if (can_hear(ch))
                                                send_to_char("The ringing fades and you can hear again.\n\r", ch);
                                }
                                continue;
                        }

                        if (!is_contact_paralysis(paf))
                                continue;

                        if (paf->duration > 0)
                                paf->duration--;

                        if (paf->duration > 0)
                                continue;

                        affect_remove(ch, paf);

                        /* Preserve these flags if another active affect uses them. */
                        for (other = ch->affected; other; other = other->next)
                        {
                                if (!other->deleted)
                                {
                                        SET_BIT(ch->affected_by,
                                            other->bitvector
                                            & (AFF_HOLD | AFF_DAZED));
                                }
                        }

                        if (ch->in_room && ch->position != POS_DEAD)
                        {
                                send_to_char(
                                    "The paralysis wears off.\n\r", ch);
                        }
                }
        }
}

/*
 * Called after a damaging natural claw/bite. Choose at most one contact
 * effect using the live special weights, then make one resistance save.
 */
void ghoul_touch_after_hit(CHAR_DATA *ch, CHAR_DATA *victim, int dt)
{
        AFFECT_DATA af;
        unsigned long int required_part;
        int ghoul_chance;
        int ghast_chance;
        int roll;
        int i;
        bool ghast_touch;

        if (!ch || !victim || ch == victim || !IS_NPC(ch)
        ||  ch->deleted || victim->deleted
        ||  !ch->in_room || ch->in_room != victim->in_room
        ||  ch->hit <= 0 || victim->hit <= 0
        ||  ch->position == POS_DEAD || victim->position == POS_DEAD
        ||  IS_AFFECTED(victim, AFF_HOLD)
        ||  IS_AFFECTED(victim, AFF_DAZED)
        ||  is_affected(victim, gsn_paralysis)
        ||  !mob_specials_valid(&ch->specials))
        {
                return;
        }

        if (dt == TYPE_HIT + 5)
                required_part = PART_CLAWS;
        else if (dt == TYPE_HIT + 10)
                required_part = PART_FANGS;
        else
                return;

        if (!(mob_usable_attack_parts(ch) & required_part))
                return;

        ghoul_chance = 0;
        ghast_chance = 0;

        for (i = 0; i < MOB_SPECIAL_SLOTS; i++)
        {
                if (ch->specials.fun[i] == spec_ghoul)
                        ghoul_chance += ch->specials.chance[i];
                else if (ch->specials.fun[i] == spec_ghast)
                        ghast_chance += ch->specials.chance[i];
        }

        if (ghoul_chance + ghast_chance == 0)
                return;

        /* A single 100-percent contact type needs no selection roll. */
        if (ghoul_chance == 100 || ghast_chance == 100)
                roll = 1;
        else
                roll = number_range(1, 100);

        if (roll <= ghast_chance)
        {
                ghast_touch = TRUE;
        }
        else if (roll <= ghast_chance + ghoul_chance)
        {
                ghast_touch = FALSE;
        }
        else
        {
                /* The remaining weight belongs to other special functions. */
                return;
        }

        /* Elves resist the ghoul's touch, but not the ghast's stronger form. */
        if (!ghast_touch
        &&  (victim->race == RACE_ELF
             || victim->race == RACE_WILD_ELF
             || victim->race == RACE_DROW
             || creature_trait_value(victim, CREATURE_TRAIT_GHOUL_TOUCH_IMMUNITY) > 0))
        {
                return;
        }

        if (saves_resistance_effect(ch, ch->level, victim, RES_PARALYSIS))
        {
                if (victim->gag < 2)
                {
                        send_to_char(
                            "You resist the paralysing touch.\n\r", victim);
                }
                return;
        }

        memset(&af, 0, sizeof(af));
        af.type = gsn_paralysis;
        af.duration = ghast_touch
            ? number_range(5, 10) : number_range(3, 8);
        af.location = APPLY_NONE;
        af.modifier = 0;
        af.bitvector = AFF_HOLD | AFF_DAZED;
        affect_to_char(victim, &af);

        act("$N stiffens under your paralysing touch.",
            ch, NULL, victim, TO_CHAR);
        act("You stiffen under $n's paralysing touch!",
            ch, NULL, victim, TO_VICT);
        act("$N stiffens under $n's paralysing touch.",
            ch, NULL, victim, TO_NOTVICT);
}

/* The proof is personal, lasts ten minutes and disappears on logout. */
static void end_triton_bout(CHAR_DATA *player, CHAR_DATA *champion, bool won)
{
        player->pcdata->in_bout = FALSE;
        stop_fighting(champion, TRUE);
        champion->hit = champion->max_hit;
        if (won)
        {
                player->pcdata->monolith_pass = current_time + 600;
                act("$n marks $N's wrist with white coral.",
                    champion, NULL, player, TO_NOTVICT);
                send_to_char("Orsan yields. He bows low and traces a band of white coral about your wrist.\n\r"
                             "You have ten minutes to pass between the stones above before the mark fades.\n\r", player);
        }
        else
                send_to_char("Orsan turns his spear aside and bows to you, as gravely as to a prince\n\r"
                             "of his own blood. The bout is ended.\n\r", player);
}

void triton_challenge(CHAR_DATA *ch, const char *words)
{
        if (IS_NPC(ch) || !ch->in_room || ch->in_room->vnum != ROOM_VNUM_COURT_OF_PROOF)
                return;
        if (!str_cmp(words, "yield") && ch->pcdata->in_bout && ch->fighting
        && mob_has_special(ch->fighting, spec_triton_champion))
        {
                end_triton_bout(ch, ch->fighting, FALSE);
                return;
        }
        if (str_cmp(words, "challenge"))
                return;
        CHAR_DATA *m = find_ready_mob(ch->in_room, MOB_VNUM_TRITON_CHAMPION,
                                      spec_triton_champion);
        if (!m || ch->level < 80 || ch->position != POS_STANDING || ch->fighting
        || is_noncorporeal_player(ch) || ch->hit <= ch->max_hit / 2 || IS_AFFECTED(ch, AFF_CHARM)
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE) || !can_see(m, ch))
        {
                send_to_char("The bout cannot begin. Consult the rules on the tablet and make sure\n\r"
                             "the champion is free to face you.\n\r", ch);
                return;
        }
        m->hit = m->max_hit;
        send_to_char("Orsan touches the haft of his spear to his brow and steps inside the circle.\n\r"
                     "The champion has sworn to stay his hand should you yield.\n\r", ch);
        set_fighting(m, ch);
        set_fighting(ch, m);
        if (m->fighting != ch || ch->fighting != m)
        {
                stop_fighting(m, TRUE);
                return;
        }
        ch->pcdata->in_bout = TRUE;
}

/* Check the blow and any reflected fire together, before either can kill.
 * An extra attacker never wins passage for someone else. */
bool triton_bout_over(CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!ch || !victim)
                return FALSE;
        CHAR_DATA *m = IS_NPC(ch) ? ch : victim;
        CHAR_DATA *p = m == ch ? victim : ch;
        if (!IS_NPC(m) || IS_NPC(p) || !p->pcdata || !p->pcdata->in_bout
        || p->fighting != m || m->fighting != p || !mob_has_special(m, spec_triton_champion))
                return FALSE;
        if (p->hit > p->max_hit * 15 / 100 && m->hit > m->max_hit * 15 / 100)
                return FALSE;
        bool won = p->hit > p->max_hit * 15 / 100;
        p->hit = UMAX(p->hit, UMAX(1, p->max_hit * 15 / 100));
        for (CHAR_DATA *other = m->in_room->people; other; other = other->next_in_room)
                if (!other->deleted && other != p && other->fighting == m)
                        won = FALSE;
        end_triton_bout(p, m, won);
        return TRUE;
}

bool spec_triton_champion(CHAR_DATA *ch)
{
        if (!IS_AWAKE(ch) || ch->fighting || ch->hit >= ch->max_hit)
                return FALSE;
        ch->hit = ch->max_hit;
        return TRUE;
}

bool spec_triton_gatewarden(CHAR_DATA *ch)
{
        if (!IS_AWAKE(ch) || !ch->fighting)
                return FALSE;
        do_kick(ch, "");
        return TRUE;
}

bool spec_triton_architect(CHAR_DATA *ch)
{
        if (!IS_AWAKE(ch) || ch->fighting || number_bits(5))
                return FALSE;
        act("$n shuts one eye to sight along a silver plummet's line.", ch, NULL, NULL, TO_ROOM);
        return TRUE;
}

bool spec_triton_guard(CHAR_DATA *ch)
{
        if (!IS_AWAKE(ch) || ch->fighting || IS_SET(ch->in_room->room_flags, ROOM_SAFE))
                return FALSE;
        for (CHAR_DATA *v = ch->in_room->people; v; v = v->next_in_room)
        {
                if (v->deleted || v == ch || IS_NPC(v) || !can_see(ch, v))
                        continue;
                CHAR_DATA *target = v->fighting;
                if (!IS_SET(v->status, PLR_THIEF | PLR_KILLER)
                && !(target && IS_NPC(target) && target->mobspec
                     && !str_cmp(target->mobspec, "triton")
                     && !mob_has_special(target, spec_triton_champion)))
                        continue;
                act("$n bars $N's path. 'Lay down your arms!'\n\r"
                    "'By the Lord Commander's seal, I take you into the keeping of Eakos!'",
                    ch, NULL, v, TO_ROOM);
                multi_hit(ch, v, TYPE_UNDEFINED);
                return TRUE;
        }
        return FALSE;
}

bool spec_triton_conch(CHAR_DATA *ch)
{
        CHAR_DATA *opponent = ch->fighting;
        if (!IS_AWAKE(ch) || !opponent)
                return spec_triton_guard(ch);
        if (opponent->deleted || opponent->in_room != ch->in_room
        || !get_eq_char(ch, WEAR_HOLD) || get_eq_char(ch, WEAR_HOLD)->pIndexData->vnum != OBJ_VNUM_TRITON_CONCH
        || number_percent() > 20)
                return FALSE;

        int type = IS_NPC(opponent) ? mob_type_sn(opponent) : -1;
        if (type >= 0 && type < MAX_MOB && IS_AFFECTED(opponent, AFF_SWIM)
        && opponent->mobspec && str_cmp(opponent->mobspec, "giant_squid")
        && !str_cmp(mob_table[type].species, "fish") && number_bits(1))
        {
                act("$n sounds a piercing alarm on a banded conch!", ch, NULL, NULL, TO_ROOM);
                do_flee(opponent, "");
                return TRUE;
        }
        for (CHAR_DATA *m = ch->in_room->people; m; m = m->next_in_room)
                if (!m->deleted && IS_NPC(m) && m->pIndexData->vnum >= MOB_VNUM_TRITON_RESERVE_FIRST
                && m->pIndexData->vnum <= MOB_VNUM_TRITON_RESERVE_LAST)
                        return FALSE;
        int vnum = number_range(MOB_VNUM_TRITON_RESERVE_FIRST,
                                MOB_VNUM_TRITON_RESERVE_LAST);
        MOB_INDEX_DATA *index = get_mob_index(vnum);
        if (!index || index->count >= 2 || !room_allows_spawn(index, ch->in_room))
                return FALSE;
        CHAR_DATA *reserve = create_mobile(index);
        /* The reserves answer the horn without passing through an area reset. */
        OBJ_INDEX_DATA *harness = get_obj_index(OBJ_VNUM_TRITON_HARNESS);
        if (harness)
        {
                OBJ_DATA *bands = create_object(harness, UMAX(1, reserve->level - 2),
                                               "common", CREATED_NO_RANDOMISER);
                if (bands)
                {
                        obj_to_char(bands, reserve);
                        equip_char(reserve, bands, WEAR_BODY);
                }
        }
        char_to_room(reserve, ch->in_room);
        act("$n sounds the muster!\n\r$C surges out of the current!", ch, NULL, reserve, TO_ROOM);
        multi_hit(reserve, opponent, TYPE_UNDEFINED);
        return TRUE;
}

bool spec_guard( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        CHAR_DATA *ech;
        char      *crime;
        char       buf [ MAX_STRING_LENGTH ];
        int        max_evil;

        if (!IS_AWAKE(ch))
                return FALSE;

        max_evil = 300;
        ech      = NULL;
        crime    = "";

        /*
         * Guards got some combat training - Shade July 03
         */

        if (!ch->fighting)
        {

                for ( victim = ch->in_room->people; victim; victim = victim->next_in_room )
                {
                        if ( victim->deleted )
                                continue;

                        if ( !IS_NPC( victim ) && IS_SET( victim->status, PLR_KILLER ) )
                        {
                                crime = "KILLER";
                                break;
                        }

                        if ( !IS_NPC( victim ) && IS_SET( victim->status, PLR_THIEF))
                        {
                                crime = "THIEF";
                                break;
                        }

                        if ( victim->fighting
                        && victim->fighting != ch
                        && IS_NPC(victim->fighting)
                        && victim->alignment < max_evil
                        && (!IS_NPC(victim) ||
                                (IS_NPC(victim) && victim->pIndexData->vnum != ch->pIndexData->vnum)))
                        {
                                max_evil = victim->alignment;
                                ech      = victim;
                        }
                }

                if ( victim )
                {
                        sprintf( buf, "%s is a %s!  %s must be put to DEATH!",
                                victim->name, crime, victim->name );
                        do_shout( ch, buf );
                        multi_hit( ch, victim, TYPE_UNDEFINED );
                        return TRUE;
                }

                if ( ech )
                {
                        if( CAN_SPEAK(ch))
                        {
                                act( "{Y$c screams, '$C must DIE!'{x", ch, NULL, ech, TO_NOTVICT | TO_HEARING );
                                act( "{Y$c screams, 'You must DIE!'{x", ch, NULL, ech, TO_VICT | TO_HEARING );
                        }
                        else
                        {
                                act( "{Y$c suddenly attacks $C!{x", ch, NULL, ech, TO_NOTVICT );
                                act( "{Y$c suddenly attacks you!{x", ch, NULL, ech, TO_VICT );
                        }

                        multi_hit( ch, ech, TYPE_UNDEFINED );
                        return TRUE;
                }
        }
        else
        {
                victim = ch->fighting;

                if (!victim || number_bits(1))
                        return FALSE;

                switch( number_bits(2) )
                {
                case 0:
                        if( CAN_SPEAK(ch)) { do_say(ch,"Feel my head!!"); }
                        do_headbutt(ch, victim->name);
                        return TRUE;

                case 1:
                        if( CAN_SPEAK(ch)) { do_say(ch, "Eat this!!"); }
                        do_smash( ch, victim->name);
                        return TRUE;

                default:
                        if( CAN_SPEAK(ch)) { do_say(ch, "Mighty foot engaged!!"); }
                        do_kick( ch, "");
                        return TRUE;

                }

        }

        return FALSE;
}


/* Combat-only context keeps the four-second mobile update from firing twice. */
static bool manticore_combat_pulse;

/* Find an attached tail weapon without tying this ability to an area or vnum. */
static OBJ_DATA *manticore_tail_weapon(CHAR_DATA *ch)
{
        OBJ_DATA *obj;

        if (!HAS_TAIL(ch) || IS_AFFECTED(ch, AFF_TAIL_TRAUMA))
                return NULL;
        for (obj = ch->carrying; obj; obj = obj->next_content)
        {
                if (!obj->deleted && obj->item_type == ITEM_WEAPON
                &&  IS_OBJ_STAT(obj, ITEM_BODY_PART) && obj->value[0] == 6
                &&  (obj->wear_loc == WEAR_WIELD || obj->wear_loc == WEAR_DUAL)
                &&  bodypart_weapon_usable(ch, obj))
                        return obj;
        }
        return NULL;
}

/* One bounded volley; all ordinary safety, resistance and death handling stays. */
bool spec_manticore(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        ROOM_INDEX_DATA *room;
        OBJ_DATA *tail;
        int chance;
        int spikes;
        int i;
        int killed;

        if (!manticore_combat_pulse || !ch || !IS_NPC(ch)
        ||  ch->deleted || !ch->in_room || !IS_AWAKE(ch)
        ||  ch->manticore_volley_running
        ||  IS_AFFECTED(ch, AFF_HOLD | AFF_DAZED))
                return FALSE;
        chance = creature_trait_value(ch, CREATURE_TRAIT_TAIL_SPIKE_VOLLEY);
        victim = ch->fighting;
        if (chance <= 0 || !victim || victim == ch || victim->deleted
        ||  victim->position == POS_DEAD || victim->hit <= 0
        ||  victim->in_room != ch->in_room || is_noncorporeal_player(victim)
        ||  !(tail = manticore_tail_weapon(ch)) || is_safe(ch, victim))
                return FALSE;

        if (ch->manticore_volley_day != time_info.day
        ||  ch->manticore_volley_month != time_info.month
        ||  ch->manticore_volley_year != time_info.year)
        {
                ch->manticore_volley_day = time_info.day;
                ch->manticore_volley_month = time_info.month;
                ch->manticore_volley_year = time_info.year;
                ch->manticore_volleys = 0;
        }
        if (ch->manticore_volleys >= 4
        ||  number_percent() > URANGE(0, chance, 100))
                return FALSE;

        room = ch->in_room;
        killed = IS_NPC(victim) || !victim->pcdata ? 0 : victim->pcdata->killed;
        ch->manticore_volleys++;
        ch->manticore_volley_running = TRUE;
        spikes = number_range(1, 6);
        act("$n whips $s tail and sends a spray of spikes at $N!",
            ch, NULL, victim, TO_NOTVICT);
        act("$n whips $s tail and sends a spray of spikes at you!",
            ch, NULL, victim, TO_VICT);

        for (i = 0; i < spikes; i++)
        {
                if (ch->deleted || victim->deleted || !IS_AWAKE(ch)
                ||  victim->position == POS_DEAD || victim->hit <= 0
                ||  ch->in_room != room || victim->in_room != room
                ||  ch->fighting != victim
                ||  (!IS_NPC(victim) && victim->pcdata
                     && victim->pcdata->killed != killed)
                ||  IS_AFFECTED(ch, AFF_HOLD | AFF_DAZED)
                ||  manticore_tail_weapon(ch) != tail || is_safe(ch, victim))
                        break;

                /* The detached spike is physical; the tail's item magic is not. */
                damage_from_object(ch, victim,
                    number_range(UMAX(1, ch->level / 10),
                                 UMAX(1, ch->level / 5)),
                    TYPE_HIT + 11, FALSE, NULL);
        }
        ch->manticore_volley_running = FALSE;
        return TRUE;
}

/* Keep combat timing separate from the weighted mobile-special scheduler. */
void update_manticore_volleys(void)
{
        CHAR_DATA *ch;
        CHAR_DATA *next;

        if (manticore_combat_pulse)
                return;
        manticore_combat_pulse = TRUE;
        for (ch = char_list; ch; ch = next)
        {
                next = ch->next;
                if (ch->deleted || !IS_NPC(ch) || !ch->fighting
                ||  creature_trait_value(ch, CREATURE_TRAIT_TAIL_SPIKE_VOLLEY) <= 0)
                        continue;
                if (mob_has_special(ch, spec_clan_guard))
                        spec_clan_guard(ch);
                else if (mob_has_special(ch, spec_manticore))
                        spec_manticore(ch);
        }
        manticore_combat_pulse = FALSE;
}


/* The ordinary mobile scheduler must not grant extra combat-round throws. */
static bool giant_rock_combat_pulse;

/* Both actions need a material body that can see and handle a physical rock. */
static bool giant_rock_body_ready(CHAR_DATA *ch)
{
        if (!ch || !IS_NPC(ch) || ch->deleted || !ch->in_room
        ||  ch->hit <= 0 || ch->position == POS_DEAD || !IS_AWAKE(ch)
        ||  !HAS_ARMS(ch) || !HAS_HEAD(ch)
        ||  IS_AFFECTED(ch, AFF_ARM_TRAUMA | AFF_HEAD_TRAUMA | AFF_EYE_TRAUMA
            | AFF_BLIND | AFF_HOLD | AFF_DAZED | AFF_NON_CORPOREAL))
                return FALSE;

        update_creature_sunlight(ch);
        return ch->ghost_phase == GHOST_PHASE_NONE;
}

/* Only the native rock path calls this; blunt damage alone is never a rock.
 * Catching is passive: an active special override, wait or charm does not
 * remove it. A caught rock creates no item, ammunition or automatic attack.
 */
bool giant_catches_rock(CHAR_DATA *thrower, CHAR_DATA *victim)
{
        int chance;

        if (!thrower || !victim || thrower == victim || thrower->deleted
        ||  thrower->hit <= 0 || thrower->position == POS_DEAD
        ||  !thrower->in_room || thrower->in_room != victim->in_room
        ||  thrower->fighting != victim || !giant_rock_body_ready(victim)
        ||  !can_see(victim, thrower) || is_safe(thrower, victim)
        ||  object_attack_is_immune(thrower, victim, TYPE_HIT + 8, NULL))
                return FALSE;

        chance = creature_trait_value(victim, CREATURE_TRAIT_ROCK_CATCH_PERCENT);
        if (chance <= 0 || number_percent() > URANGE(0, chance, 100))
                return FALSE;

        act("$N catches the hurtling rock and drops it harmlessly.",
            thrower, NULL, victim, TO_NOTVICT);
        act("You catch the hurtling rock and drop it harmlessly.",
            thrower, NULL, victim, TO_VICT);
        return TRUE;
}

/* One explicit, nonmagical projectile at the current same-room opponent. */
bool spec_giant(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int chance;
        int rock_dice;
        int rock_sides;
        int daily_ammo;

        if (!giant_rock_combat_pulse || !giant_rock_body_ready(ch)
        ||  ch->giant_rock_running || ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM) || IS_SET(ch->act, ACT_NO_FIGHT)
        ||  !mob_has_special(ch, spec_giant))
                return FALSE;

        victim = ch->fighting;
        if (!victim || victim == ch || victim->deleted || victim->hit <= 0
        ||  victim->position == POS_DEAD || victim->in_room != ch->in_room
        ||  !can_see(ch, victim) || is_safe(ch, victim))
                return FALSE;

        chance = creature_trait_value(ch, CREATURE_TRAIT_ROCK_THROW_PERCENT);
        rock_dice = creature_trait_value(ch, CREATURE_TRAIT_ROCK_DAMAGE_DICE);
        rock_sides = creature_trait_value(ch, CREATURE_TRAIT_ROCK_DAMAGE_SIDES);
        daily_ammo = creature_trait_value(ch, CREATURE_TRAIT_ROCK_DAILY_AMMO);
        if (chance <= 0 || rock_dice <= 0 || rock_sides <= 0 || daily_ammo <= 0)
                return FALSE;

        if (ch->giant_rock_day != time_info.day
        ||  ch->giant_rock_month != time_info.month
        ||  ch->giant_rock_year != time_info.year)
        {
                ch->giant_rock_day = time_info.day;
                ch->giant_rock_month = time_info.month;
                ch->giant_rock_year = time_info.year;
                ch->giant_rocks_thrown = 0;
        }
        if (ch->giant_rocks_thrown >= URANGE(0, daily_ammo, 100)
        ||  number_percent() > URANGE(0, chance, 100))
                return FALSE;

        /* Spend before the catch/defence path, including misses and catches. */
        ch->giant_rocks_thrown++;
        ch->giant_rock_running = TRUE;
        act("$n hurls a heavy rock at $N!", ch, NULL, victim, TO_NOTVICT);
        act("$n hurls a heavy rock at you!", ch, NULL, victim, TO_VICT);
        if (!giant_catches_rock(ch, victim))
                damage_from_object(ch, victim,
                    UMAX(1, ch->level / 2)
                        + dice(URANGE(1, rock_dice, 100), URANGE(1, rock_sides, 100)),
                    TYPE_HIT + 8, FALSE, NULL);

        /* Damage can kill, move or extract either actor; there is no follow-up.
         * Character reclamation is deferred, so releasing this guard is safe.
         */
        ch->giant_rock_running = FALSE;
        return TRUE;
}

void update_giant_rocks(void)
{
        CHAR_DATA *ch;
        CHAR_DATA *next;

        if (giant_rock_combat_pulse)
                return;
        giant_rock_combat_pulse = TRUE;
        for (ch = char_list; ch; ch = next)
        {
                next = ch->next;
                if (ch->deleted || !IS_NPC(ch) || !ch->fighting
                ||  !mob_has_special(ch, spec_giant))
                        continue;
                spec_giant(ch);
        }
        giant_rock_combat_pulse = FALSE;
}

/* Keep this mental/magical mix available to any suitable creature. */
bool spec_alhoon(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int psionic_chance;

        if (!ch || !IS_NPC(ch) || ch->deleted || !ch->in_room
        ||  ch->hit <= 0 || !IS_AWAKE(ch) || ch->wait > 0
        ||  !HAS_HEAD(ch) || !IS_SET(ch->body_form, PART_BRAINS)
        ||  IS_SET(ch->act, ACT_NO_FIGHT)
        ||  IS_AFFECTED(ch, AFF_CHARM | AFF_HOLD | AFF_DAZED
            | AFF_HEAD_TRAUMA | AFF_NON_CORPOREAL)
        ||  IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
                return FALSE;

        psionic_chance = creature_trait_value(ch, CREATURE_TRAIT_PSIONIC_CASTING_PERCENT);
        victim = ch->fighting;
        if (psionic_chance <= 0 || !victim || victim == ch || victim->deleted
        ||  !victim->in_room || victim->in_room != ch->in_room
        ||  victim->hit <= 0 || victim->position == POS_DEAD
        ||  is_safe(ch, victim))
                return FALSE;

        if (number_percent() <= URANGE(0, psionic_chance, 100))
                return spec_cast_psionicist(ch);
        return spec_cast_mage(ch);
}

bool spec_clan_guard( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char       buf [ MAX_STRING_LENGTH ];
        int        tmp;

        if ( !IS_AWAKE( ch ) )
                return FALSE;
        if (ch->fighting)
        {
                if (creature_trait_value(ch, CREATURE_TRAIT_PSIONIC_CASTING_PERCENT) > 0)
                        return spec_alhoon(ch);
                return spec_manticore(ch);
        }

        for ( victim = ch->in_room->people; victim; victim = victim->next_in_room )
        {
                if ( !IS_NPC( victim )
                    && victim->level <= LEVEL_HERO
                    && victim->clan
                    && !clan_table[victim->clan].independent
                    && clan_table[victim->clan].guard_room != victim->in_room->vnum )
                        break;
        }

        if ( victim )
        {
                tmp = number_percent();
                if (tmp < 33)
                        sprintf( buf, "%s of the %s clan is invading!  I must protect the clan!  %s must DIE!",
                                victim->name, clan_table[victim->clan].who_name, victim->name );

                else if (tmp < 66)
                        sprintf( buf, "Ack!  %s of the %s clan has penetrated our lair!  I must repel the invader!",
                                victim->name, clan_table[victim->clan].who_name );

                else
                        sprintf( buf, "We're being attacked!  %s of the %s clan has infiltrated our head-quarters!  DEATH to %s!",
                                victim->name, clan_table[victim->clan].who_name, victim->name );

                if ( CAN_SPEAK(ch) ) { do_chat( ch, buf ); }
                multi_hit( ch, victim, TYPE_UNDEFINED );

                return TRUE;
        }

        return FALSE;
}


bool spec_janitor( CHAR_DATA *ch )
{
        OBJ_DATA *trash;
        OBJ_DATA *trash_next;

        if ( !IS_AWAKE( ch ) )
                return FALSE;

        for ( trash = ch->in_room->contents; trash; trash = trash_next )
        {
                trash_next = trash->next_content;

                if (trash->deleted)
                        continue;

                if (!IS_SET(trash->wear_flags, ITEM_TAKE))
                        continue;

                if (trash->owner[0] != '\0')
                        continue;

                if (trash->item_type == ITEM_DRINK_CON
                    || trash->item_type == ITEM_TRASH
                    || trash->cost < 10 )
                {
                        act( "$n picks up some trash.", ch, NULL, NULL, TO_ROOM );
                        obj_from_room( trash );
                        obj_to_char( trash, ch );
                        return TRUE;
                }
        }

        return FALSE;
}


enum poison_contact_kind
{
        POISON_CONTACT_BITE,
        POISON_CONTACT_TAIL,
        POISON_CONTACT_PALM,
        POISON_CONTACT_SURFACE,
        POISON_CONTACT_SNAKE_HAIR
};

static bool poison_contact_special(CHAR_DATA *ch, enum poison_contact_kind kind)
{
        CHAR_DATA *victim;

        if (!ch || !ch->in_room)
                return FALSE;

        if (kind == POISON_CONTACT_PALM
        && (!HAS_ARMS(ch) || IS_AFFECTED(ch, AFF_ARM_TRAUMA)))
                return FALSE;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(2))
                        break;
        }

        if (!victim)
                return FALSE;

        if (kind == POISON_CONTACT_PALM)
        {
                act("You strike $N with your poisoned palm!", ch, NULL, victim, TO_CHAR);
                act("$n strikes you with a poisoned palm!", ch, NULL, victim, TO_VICT);
                act("$n strikes $N with a poisoned palm!", ch, NULL, victim, TO_NOTVICT);
        }
        else if (kind == POISON_CONTACT_SNAKE_HAIR)
        {
                act("The snakes in your hair bite $N!", ch, NULL, victim, TO_CHAR);
                act("The snakes in $n's hair bite you!", ch, NULL, victim, TO_VICT);
                act("The snakes in $n's hair bite $N!", ch, NULL, victim, TO_NOTVICT);
        }
        else if (kind == POISON_CONTACT_SURFACE)
        {
                act("Contact with you exposes $N to poison.", ch, NULL, victim, TO_CHAR);
                act("Contact with $n exposes you to poison!", ch, NULL, victim, TO_VICT);
                act("Contact with $n exposes $N to poison.", ch, NULL, victim, TO_NOTVICT);
        }
        else if (kind == POISON_CONTACT_TAIL
        || creature_trait_value(ch, CREATURE_TRAIT_NATURAL_ATTACK_TYPE) == 16)
        {
                act("You sting $N!", ch, NULL, victim, TO_CHAR);
                act("$n stings you!", ch, NULL, victim, TO_VICT);
                act("$n stings $N!", ch, NULL, victim, TO_NOTVICT);
        }
        else
        {
                act("You bite $N!", ch, NULL, victim, TO_CHAR);
                act("$n bites you!", ch, NULL, victim, TO_VICT);
                act("$n bites $N!", ch, NULL, victim, TO_NOTVICT);
        }
        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
        return TRUE;
}


bool spec_poison(CHAR_DATA *ch)
{
        return poison_contact_special(ch, POISON_CONTACT_BITE);
}

/* A poisonous surface can make contact without a mouth or hands. */
bool spec_poison_contact(CHAR_DATA *ch)
{
        return poison_contact_special(ch, POISON_CONTACT_SURFACE);
}



/* These variants keep authored powers, but need a usable mouth. */
static bool usable_breath_head(CHAR_DATA *ch)
{
        return ch && !ch->deleted && ch->in_room
            && HAS_HEAD(ch) && !IS_AFFECTED(ch, AFF_HEAD_TRAUMA);
}

bool spec_breath_acid_anatomical(CHAR_DATA *ch)
{
        return usable_breath_head(ch) ? spec_breath_acid(ch) : FALSE;
}

bool spec_breath_fire_anatomical(CHAR_DATA *ch)
{
        return usable_breath_head(ch) ? spec_breath_fire(ch) : FALSE;
}

/* The same gas breath, with the shared mouth and head-injury check. */
bool spec_breath_gas_anatomical(CHAR_DATA *ch)
{
        return usable_breath_head(ch) ? spec_breath_gas(ch) : FALSE;
}

/* Keep the full frost breath, but it still needs a usable mouth. */
bool spec_breath_frost_anatomical(CHAR_DATA *ch)
{
        return usable_breath_head(ch) ? spec_breath_frost(ch) : FALSE;
}

/* Lightning breath needs the same usable mouth as the other breaths. */
bool spec_breath_lightning_anatomical(CHAR_DATA *ch)
{
        return usable_breath_head(ch) ? spec_breath_lightning(ch) : FALSE;
}

/* Steam keeps its old power, but still needs a usable mouth. */
bool spec_breath_steam_anatomical(CHAR_DATA *ch)
{
        return usable_breath_head(ch) ? spec_breath_steam(ch) : FALSE;
}

/* This keeps the authored breath choices, without a daily charge limit. */
bool spec_breath_any_anatomical(CHAR_DATA *ch)
{
        return usable_breath_head(ch) ? spec_breath_any(ch) : FALSE;
}

/* Gold dragons and their kin share a fire and gas breath mix. */
bool spec_breath_gold_anatomical(CHAR_DATA *ch)
{
        if (!usable_breath_head(ch))
                return FALSE;

        return number_bits(1) ? spec_breath_gas(ch) : spec_breath_fire(ch);
}

/* Keep the old breath selection, with a bounded native daily supply. */
bool spec_firedrake(CHAR_DATA *ch)
{
        int limit;
        bool cast;

        if (!ch || !IS_NPC(ch) || ch->deleted || !ch->in_room
        || ch->hit <= 0 || !IS_AWAKE(ch) || ch->wait > 0
        || ch->firedrake_breath_running || !usable_breath_head(ch))
                return FALSE;
        limit = creature_trait_value(ch, CREATURE_TRAIT_FIRE_BREATH_DAILY_CASTS);
        if (limit <= 0)
                return FALSE;
        if (ch->firedrake_breath_day != time_info.day
        || ch->firedrake_breath_month != time_info.month
        || ch->firedrake_breath_year != time_info.year)
        {
                ch->firedrake_breath_day = time_info.day;
                ch->firedrake_breath_month = time_info.month;
                ch->firedrake_breath_year = time_info.year;
                ch->firedrake_breaths = 0;
        }
        if (ch->firedrake_breaths >= UMIN(limit, 100))
                return FALSE;
        ch->firedrake_breath_running = TRUE;
        ch->firedrake_breaths++;
        cast = spec_breath_fire(ch);
        if (!cast)
                ch->firedrake_breaths--;
        ch->firedrake_breath_running = FALSE;
        return cast;
}

/* The trunk supplements the old demon caster without melting anyone's gear. */
bool spec_guardian_daemon(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int limit, sn, dam;

        if (!ch || !IS_NPC(ch) || ch->deleted || !ch->in_room
        || ch->hit <= 0 || !IS_AWAKE(ch) || ch->wait > 0
        || ch->guardian_spit_running)
                return FALSE;

        limit = creature_trait_value(ch, CREATURE_TRAIT_ACID_SPIT_DAILY_CASTS);
        if (ch->guardian_spit_day != time_info.day
        || ch->guardian_spit_month != time_info.month
        || ch->guardian_spit_year != time_info.year)
        {
                ch->guardian_spit_day = time_info.day;
                ch->guardian_spit_month = time_info.month;
                ch->guardian_spit_year = time_info.year;
                ch->guardian_spits = 0;
        }

        /* A damaged trunk does not silence the guardian's other magic. */
        if (limit <= 0 || ch->guardian_spits >= UMIN(limit, 100)
        || !(ch->body_form & PART_TRUNK)
        || !usable_breath_head(ch) || number_percent() > 20)
                return spec_demon(ch);

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted || victim == ch || victim->hit <= 0)
                        continue;
                if (victim->fighting == ch && !number_bits(1))
                        break;
        }
        if (!victim || (sn = skill_lookup("acid blast")) < 0)
                return FALSE;

        ch->guardian_spit_running = TRUE;
        ch->guardian_spits++;
        act("You spit hissing acid from your trunk at $N!", ch, NULL, victim, TO_CHAR);
        act("$n spits hissing acid from $s trunk at you!", ch, NULL, victim, TO_VICT);
        act("$n spits hissing acid from $s trunk at $N!", ch, NULL, victim, TO_NOTVICT);
        dam = dice(ch->level, 4);
        if (has_elemental_resistance(victim, gsn_resist_acid)
        || saves_spell(ch, ch->level, victim))
                dam /= 2;
        damage_with_resistance_types(ch, victim, dam, sn, FALSE, RES_ACID);
        ch->guardian_spit_running = FALSE;
        return TRUE;
}

static bool has_usable_poison_fangs(CHAR_DATA *ch)
{
        return usable_breath_head(ch) && (ch->body_form & PART_FANGS)
            && (mob_usable_attack_parts(ch) & PART_FANGS);
}

/* Keep native Venom, but a damaged tail cannot deliver the sting. */
bool spec_poison_tail(CHAR_DATA *ch)
{
        if (!ch || !(ch->body_form & PART_TAIL)
        || IS_AFFECTED(ch, AFF_TAIL_TRAUMA))
                return FALSE;
        return poison_contact_special(ch, POISON_CONTACT_TAIL);
}

bool spec_poison_bite(CHAR_DATA *ch)
{
        return has_usable_poison_fangs(ch) && spec_poison(ch);
}

/* These fangs drain life force through the existing Energy Drain spell. */
bool spec_draining_bite(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!has_usable_poison_fangs(ch) || !(victim = ch->fighting)
        || IS_SET(ch->act, ACT_NO_FIGHT)
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE)
        || (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        || IS_AFFECTED(ch, AFF_NON_CORPOREAL)
        || is_safe(ch, victim))
                return FALSE;

        return native_energy_drain_special(ch, 15,
            "$n's fangs draw life force from $N!",
            "$n's fangs bite into you and drain your life force!");
}

bool spec_medusa_snake_bite(CHAR_DATA *ch)
{
        return has_usable_poison_fangs(ch)
            && poison_contact_special(ch, POISON_CONTACT_SNAKE_HAIR);
}

bool spec_poison_palm(CHAR_DATA *ch)
{
        return poison_contact_special(ch, POISON_CONTACT_PALM);
}


bool spec_thief( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        int64_t    gold;
        CHAR_DATA before_victim;

        if ( ch->position != POS_STANDING )
                return FALSE;

        for ( victim = ch->in_room->people; victim; victim = victim->next_in_room )
        {
                if ( IS_NPC( victim )
                    || victim->level >= LEVEL_IMMORTAL
                    || number_bits( 3 ) != 0
                    || !can_see( ch, victim ) ) /* Thx Glop */
                        continue;

                if ( IS_AWAKE( victim ) && number_percent( ) >= ch->level )
                {
                        ROOM_INDEX_DATA *room = ch->in_room;
                        int source_deaths = action_deaths(ch);
                        int target_deaths = action_deaths(victim);

                        act(HAS_ARMS(ch) ? "You discover $n's hands in your wallet!"
                            : "You catch $n trying to steal from your wallet!",
                            ch, NULL, victim, TO_VICT);
                        if (!action_character_in_room(ch, room, source_deaths)
                        || !action_character_in_room(victim, room, target_deaths)
                        || ch->hit <= 0 || victim->hit <= 0)
                                return TRUE;
                        act(HAS_ARMS(ch) ? "$N discovers $n's hands in $S wallet!"
                            : "$N catches $n trying to steal from $S wallet!",
                            ch, NULL, victim, TO_NOTVICT);
                        return TRUE;
                }
                else
                {
                        gold = ( total_coins_char(victim) * number_range( 1, 20 ) ) / 100;
                        before_victim = *victim;
                        if (!can_receive_coins(7 * gold / 8, ch)
                        ||  !coins_from_char(gold, victim))
                                return FALSE;
                        if (!coins_to_char(7 * gold / 8, ch, COINS_ADD))
                        {
                                victim->plat = before_victim.plat;
                                victim->gold = before_victim.gold;
                                victim->silver = before_victim.silver;
                                victim->copper = before_victim.copper;
                                calc_coin_weight(victim);
                                return FALSE;
                        }

                        return TRUE;
                }
        }

        return FALSE;
}


/*
 * Psionicist spec_fun by Thelonius for EnvyMud.
 */
bool spec_cast_psionicist( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                int min_level;

                switch ( number_bits( 4 ) )
                {
                    case 0:
                    case 1:
                    case 2:
                        min_level =  0;
                        spell = "mind thrust";
                        break;

                    case 3:
                    case 4:
                min_level = 13;
                        spell = "ego whip";
                        break;

                    case 5:
                    case 6:
                        min_level = 14;
                        spell = "energy drain";
                        break;

                    case 7:
                    case 8: min_level = 25;
                        spell = "ultrablast";
                        break;

                    case 9:
                    case 10:
                        min_level = 35;
                        spell = "disintegrate";
                        break;

                    case 11:
                    case 12:
                        min_level = 50;
                        spell = "synaptic blast";
                        break;

                    default:
                        min_level = 15;
                        spell = "psionic blast";
                        break;

                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}

/*
 * Aboleth special.  Similar to psionic.
 */
bool spec_aboleth( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "ego whip";

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            buf[0] = '\0';
            target_self = FALSE;

                switch ( number_range (0, 9) )
                {
                    case  0:
                        min_level = 5;
                        if (is_affected(victim, gsn_psychic_drain))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"So strong, so confident..."); }
                                spell = "psychic drain";
                                break;
                        }

                    case  1:
                        min_level = 11;
                        if (is_affected(ch, gsn_biofeedback))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"I am not without my defenses, fleshling..."); }
                                spell = "biofeedback";
                                target_self = TRUE;
                                break;
                        }

                    case  2:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "What a sticky situation this is..."); }
                        do_spit_mucus( ch, victim->name);
                        return TRUE;

                    case  3:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Thinking?  Oh we can't have that!"); }
                        do_spit_mucus( ch, victim->name);
                        return TRUE;

                    case  4:
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Mmmmmm... energy..."); }
                        min_level = 14;
                        spell = "energy drain";
                        break;

                    case  5:
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"How about a shock to the system?"); }
                        min_level = 50;
                        spell = "synaptic blast";
                        break;

                    case  6:
                        min_level = 25;
                        if (is_affected(ch, gsn_combat_mind))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"Let me retrieve some relevant memories..."); }
                                spell = "combat mind";
                                target_self = TRUE;
                                break;
                        }

                    case  7:

                    default:
                        min_level = 1;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Behold the power of an ancient mind!"); }
                        spell = "ultrablast";
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (!target_self && spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        if (CAN_SPEAK(ch) && buf[0] != '\0')
                do_say(ch, buf);

        if (target_self)
                act ("$c lifts $s hideous head up and closes one of $s three eyes.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c motions towards $N with $s tentacles.", ch, NULL, victim, TO_NOTVICT);
                act ("$c motions towards you with $s tentacles.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;
}



/*
 * spec_fun to repair bashed doors by Thelonius for EnvyMud.
 */
bool spec_repairman( CHAR_DATA *ch )
{
        EXIT_DATA       *pexit;
        EXIT_DATA       *pexit_rev;
        ROOM_INDEX_DATA *to_room;
        int              door;

        if ( !IS_AWAKE( ch ) )
                return FALSE;

        door = number_range( 0, 5 );

        if ( !( pexit = ch->in_room->exit[door] ) )
                return FALSE;

        if ( IS_SET( pexit->exit_info, EX_BASHED ) )
        {
                REMOVE_BIT( pexit->exit_info, EX_BASHED );
                act( "You repair the $d.", ch, NULL, pexit->keyword, TO_CHAR );
                act( "$n repairs the $d.", ch, NULL, pexit->keyword, TO_ROOM );

                if (   ( to_room   = pexit->to_room               )
                    && ( pexit_rev = to_room->exit[directions[door].reverse] )
                    && pexit_rev->to_room == ch->in_room )
                {
                        CHAR_DATA *rch;

                        REMOVE_BIT( pexit_rev->exit_info, EX_BASHED );

                        for ( rch = to_room->people; rch; rch = rch->next_in_room )
                                act( "The $d is set back on its hinges.",
                                    rch, NULL, pexit_rev->keyword, TO_CHAR );
                }

                return TRUE;
        }

        return FALSE;
}


bool spec_grail (CHAR_DATA *ch)
{
        /*
         *  This special function used by Grail the Hunter.
         *  Written by Madboy/Jammer/Brutus, I'm guessing :)
         *
         *  Updated to include active extermination of killers and thieves
         *  by Gezhp, May 2000.
         *
         *  If more than one mob has this spec, some weirdness with the timer
         *  will occur.
         */

        CHAR_DATA       *victim;
        char            buf [MAX_STRING_LENGTH];
        int             random;
        static int      hunt_timer = 0;
        static int      warning_timer = -1;
        static int      attempts = 0;
        DESCRIPTOR_DATA *d;

        if( !IS_AWAKE( ch ))
                return FALSE;

        if (ch->fighting)
        {
                for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
                {
                        if (can_see(ch, victim)
                            && victim->fighting == ch
                            && !IS_NPC(victim)
                            && !number_bits(1))
                                break;
                }

                if (!victim)
                        victim = ch->fighting;

                random = number_range(0,3);

                switch (random)
                {
                    case 0:
                        do_say(ch, "I'm a bad motherfucker!");
                        do_headbutt(ch, victim->name);
                        break;

                    case 1:
                        do_say(ch, "Surprise!");
                        do_focus(ch, victim->name);
                        break;

                    default:
                        do_say(ch, "Feel my wrath!");
                        one_hit(ch, victim, gsn_thrust, FALSE);
                }

                return TRUE;
        }

        if (--hunt_timer > 0)
        {
                if (ch->in_room->vnum != 75)
                {
                        act ("$c fades from view.", ch, NULL, NULL, TO_ROOM);
                        do_mpgoto (ch, "75");
                }

                return FALSE;
        }


        /*
         *  See if any killers or thieves are about.  Leave newbies with flags
         *  alone, because we're nice people, deep down.
         */
        for (d = descriptor_list; d; d = d->next)
        {
                if (d->connected == CON_PLAYING
                    && d->character
                    && d->character->level > 14
                    && (number_bits(3) < 3 || warning_timer > -1)
                    && d->character->level <= LEVEL_HERO
                    && (IS_SET (d->character->status, PLR_KILLER)
                        || IS_SET (d->character->status, PLR_THIEF)))
                {
                        if (warning_timer < 0)
                                warning_timer = 15;

                        if (warning_timer > 0)
                        {
                                if (ch->in_room->vnum != 75)
                                {
                                        act ("$c fades from view.", ch, NULL, NULL, TO_ROOM);
                                        do_mpgoto (ch, "75");
                                }

                                if (warning_timer-- == 5)
                                        do_shout (ch, "The guilty must be PUNISHED!");

                                return FALSE;
                        }

                        if (++attempts == 5
                            || d->character->in_room->vnum == ROOM_VNUM_PURGATORY_A)
                        {
                                hunt_timer = 150;
                                warning_timer = -1;
                                attempts = 0;
                        }

                        act ("$c cackles and fades from view.", ch, NULL, NULL, TO_ROOM);

                        /*  No spam kills thanks  */
                        if (d->character->in_room->vnum == ROOM_VNUM_PURGATORY_A)
                        {
                                do_mpgoto (ch, "75");
                                return FALSE;
                        }

                        do_mpgoto (ch, d->character->name);

                        /*  Double check!  */
                        if (ch->in_room != d->character->in_room)
                                break;

                        act ("$c appears from nowhere!", ch, NULL, NULL, TO_ROOM);
                        do_mpkill (ch, d->character->name);
                        return TRUE;
                }
        }


        /*
         *  No killers or thieves here so let's wander.
         *  Checks for killers and thieves are still included below,
         *  if above code is to be removed.
         */

        warning_timer = -1;

        for( victim = ch->in_room->people; victim; victim = victim->next_in_room )
        {
                if( victim != ch && !IS_NPC( victim )
                   && IS_SET( victim->status, PLR_KILLER )
                   && can_see( ch, victim ) )
                {
                        sprintf( buf, "%s, you are a foul killer!  I must avenge your "
                                "murdered victims!",
                                capitalize_initial( victim->name ) );
                        do_shout( ch, buf );
                        do_mpkill( ch, victim->name );
                        return TRUE;
                }

                if( victim != ch
                   && !IS_NPC( victim )
                   && IS_SET( victim->status, PLR_THIEF )
                   && can_see( ch, victim ) )
                {
                        sprintf( buf, "%s, you are a rank thief!  I must avenge your victims!",
                                capitalize_initial( victim->name ) );
                        do_shout( ch, buf );
                        do_mpkill( ch, victim->name );
                        return TRUE;
                }

                if( victim != ch && can_see( ch, victim ) && number_bits( 1 ) == 0 )
                        break;
        }

        if( !victim  )
        {
                switch( number_bits( 3 ) )
                {
                    case 0:
                    case 1:
                    case 2:
                        act("$c says 'I must atone, I must repay my debt...'", ch, NULL, NULL,
                            TO_ROOM | TO_HEARING );
                        return TRUE;

                    case 3:
                        act("$c says 'I must hunt elsewhere!'", ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        if( IS_SET( ch->in_room->room_flags, ROOM_NO_RECALL )
                           || IS_SET( ch->in_room->room_flags, ROOM_CONE_OF_SILENCE ) ) {
                                act( "$c's form shimmers and slowly fades to nothing.",
                                    ch, NULL, NULL, TO_ROOM );
                                do_mpgoto( ch, "75" );
                        }
                        else
                                cast_native_spell(spell_teleport,  skill_lookup( "teleport" ), ch->level, ch, ch );
                        return TRUE;
                }
        }
        else
        {
                random = number_range(0,8);
                switch( random )
                {
                    case 0:
                        if (helpful_spell_harms_target(gsn_heal, ch, victim))
                            return FALSE;
                        act("$c tells you, 'Fear me, for I am the cruellest of this realm...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_heal,  skill_lookup( "heal" ), ch->level, ch, victim );
                        return TRUE;

                    case 1:
                        act("$c says, 'Blood, I must shed more blood for my masters...'", ch,
                            NULL, NULL, TO_ROOM | TO_HEARING);
                        cast_native_spell(spell_combat_mind,  skill_lookup( "combat mind" ), ch->level,
                                          ch, victim );
                        return TRUE;

                    case 2:
                        act("$c asks you 'Be vigilant.  There are many agents of evil in this plane.'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_detect_evil,  skill_lookup( "detect evil" ), ch->level,
                                          ch, victim );
                        return TRUE;

                    case 3:
                        if (helpful_spell_harms_target(gsn_bless, ch, victim))
                            return FALSE;
                        act("$c tells you 'May you walk with the gods, and fear them...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_bless,  skill_lookup( "bless" ), ch->level, ch, victim );
                        return TRUE;


                    case 4:
                        act("$c tells you 'I may never rest, I must hunt forever...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_shield,  skill_lookup( "shield" ), ch->level, ch, victim );
                        return TRUE;

                    case 5:
                        act("$c says 'My steel thirsts for sinners' blood!'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_sanctuary,  skill_lookup( "sanctuary" ), ch->level, ch, victim );
                        return TRUE;

                    case 6:
                        act("$c says 'My master, I must leave this sinful place...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        if( IS_SET( ch->in_room->room_flags, ROOM_NO_RECALL )
                           || IS_SET( ch->in_room->room_flags, ROOM_CONE_OF_SILENCE ) )
                        {
                                act( "$c's form shimmers and slowly fades to nothing.", ch, NULL,
                                    NULL, TO_ROOM );
                                do_mpgoto( ch, "75" );
                        }
                        else
                                cast_native_spell(spell_teleport,  skill_lookup( "teleport" ), ch->level, ch, ch );
                        return TRUE;

                    case 7:
                        if (helpful_spell_harms_target(gsn_regenerate, ch, victim))
                            return FALSE;
                        act("$c says 'Be restored, stranger, and of good cheer...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_regenerate,  skill_lookup( "regenerate" ), ch->level, ch, victim );
                        return TRUE;
                }
        }

        return FALSE;
}


bool spec_bounty (CHAR_DATA *ch)
{
        /*
         * Temporary Grail spec does not make him hunt killers.
         * spec_grail_PROPER (above) is the original function.
         */

        CHAR_DATA       *victim;
        char            buf [MAX_STRING_LENGTH];

        if( !IS_AWAKE( ch ) || ch->fighting )
                return FALSE;

        for( victim = ch->in_room->people; victim; victim = victim->next_in_room )
        {
                if( victim != ch && !IS_NPC( victim )
                   && IS_SET( victim->status, PLR_KILLER )
                   && can_see( ch, victim ) )
                {
                        sprintf( buf, "%s, you are a foul killer!  I must avenge your "
                                "murdered victims!",
                                capitalize_initial( victim->name ) );
                        do_shout( ch, buf );
                        do_mpkill( ch, victim->name );
                        return TRUE;
                }

                if( victim != ch
                   && !IS_NPC( victim )
                   && IS_SET( victim->status, PLR_THIEF )
                   && can_see( ch, victim ) )
                {
                        sprintf( buf, "%s, you are a rank thief!  I must avenge your victims!",
                                capitalize_initial( victim->name ) );
                        do_shout( ch, buf );
                        do_mpkill( ch, victim->name );
                        return TRUE;
                }

                if( victim != ch && can_see( ch, victim ) && number_bits( 1 ) == 0 )
                        break;
        }

        if( !victim  )
        {
                switch( number_bits( 3 ) )
                {
                    case 0:
                    case 1:
                    case 2:
                        act("$c says 'I must atone, I must repay my debt...'", ch, NULL, NULL,
                            TO_ROOM | TO_HEARING );
                        return TRUE;

                    case 3:
                        act("$c says 'I must hunt elsewhere!'", ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        if( IS_SET( ch->in_room->room_flags, ROOM_NO_RECALL )
                           || IS_SET( ch->in_room->room_flags, ROOM_CONE_OF_SILENCE ) ) {
                                act( "$c's form shimmers and slowly fades to nothing.",
                                    ch, NULL, NULL, TO_ROOM );
                                do_mpgoto( ch, "75" );
                        }
                        else
                                cast_native_spell(spell_teleport,  skill_lookup( "teleport" ), ch->level, ch, ch );
                        return TRUE;
                }
        }
        else
        {
                switch( number_bits( 3 ) )
                {
                    case 0:
                        if (helpful_spell_harms_target(gsn_heal, ch, victim))
                            return FALSE;
                        act("$c tells you 'Fear me, for I am the cruelest of this realm...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_heal,  skill_lookup( "heal" ), ch->level, ch, victim );
                        return TRUE;

                    case 1:
                        act("$c says 'Blood, I must shed more blood for my masters...'", ch,
                            NULL, NULL, TO_ROOM | TO_HEARING);
                        cast_native_spell(spell_combat_mind,  skill_lookup( "combat mind" ), ch->level,
                                          ch, victim );
                        return TRUE;

                    case 2:
                        act("$c asks you 'Be vigilant.  There are many agents of evil in this plane.'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_detect_evil,  skill_lookup( "detect evil" ), ch->level,
                                          ch, victim );
                        return TRUE;

                    case 3:
                        if (helpful_spell_harms_target(gsn_bless, ch, victim))
                            return FALSE;
                        act("$c tells you 'May you walk with the gods, and fear them...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_bless,  skill_lookup( "bless" ), ch->level, ch, victim );
                        return TRUE;


                    case 4:
                        act("$c tells you 'I may never rest, I must hunt forever...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_shield,  skill_lookup( "shield" ), ch->level, ch, victim );
                        return TRUE;

                    case 5:
                        act("$c says 'My steel thirsts for sinners' blood!'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        cast_native_spell(spell_sanctuary,  skill_lookup( "sanctuary" ), ch->level, ch, victim );
                        return TRUE;

                    case 6:
                        act("$c says 'My master, I must leave this sinful place...'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING );
                        if( IS_SET( ch->in_room->room_flags, ROOM_NO_RECALL )
                           || IS_SET( ch->in_room->room_flags, ROOM_CONE_OF_SILENCE ) )
                        {
                                act( "$c's form shimmers and slowly fades to nothing.", ch, NULL,
                                    NULL, TO_ROOM );
                                do_mpgoto( ch, "75" );
                        }
                        else
                                cast_native_spell(spell_teleport,  skill_lookup( "teleport" ), ch->level, ch, ch );
                        return TRUE;
                }
        }

        return FALSE;
}


bool spec_cast_orb( CHAR_DATA *ch )
{
        CHAR_DATA *victim;

        if ( !IS_AWAKE( ch ) || ch->fighting )
                return FALSE;

        for ( victim = ch->in_room->people; victim; victim = victim->next_in_room )
        {
                if ( victim != ch && can_see( ch, victim ) && number_bits( 1 ) == 0 )
                        break;

        }

        if ( !victim || IS_NPC( victim ) )
                return FALSE;

        if (hearing_can_be_restored(victim) && number_percent() <= 10)
        {
                act("$n pulses briefly.", ch, NULL, NULL, TO_ROOM);
                cast_native_spell(spell_cure_deafness, gsn_cure_deafness,
                    ch->level, ch, victim);
                return TRUE;
        }

        switch ( number_range( 0, 8 ) )
        {
            case 0:
                act( "$n pulses briefly.", ch, NULL, NULL, TO_ROOM );
                cast_native_spell(spell_armor,  skill_lookup( "armor" ), ch->level, ch, victim );
                return TRUE;

            case 1:
                if (helpful_spell_harms_target(gsn_bless, ch, victim))
                    return FALSE;
                act( "$n pulses briefly.",    ch, NULL, NULL, TO_ROOM );
                cast_native_spell(spell_bless,  skill_lookup( "bless" ), ch->level, ch, victim );
                return TRUE;

            case 2:
                if (helpful_spell_harms_target(gsn_heal, ch, victim))
                    return FALSE;
                act( "$n pulses briefly.",   ch, NULL, NULL, TO_ROOM );
                cast_native_spell(spell_heal,  skill_lookup( "heal" ),
                           ch->level, ch, victim );
                return TRUE;

            case 3:
                act( "$n pulses briefly.",    ch, NULL, NULL, TO_ROOM );
                cast_native_spell(spell_combat_mind,  skill_lookup( "combat mind" ),
                                  ch->level, ch, victim );
                return TRUE;

            case 4:
                act( "$n pulses briefly.",  ch, NULL, NULL, TO_ROOM );
                cast_native_spell(spell_cure_poison,  skill_lookup( "cure poison" ),
                                  ch->level, ch, victim );
                return TRUE;

            case 5:
                act( "$n pulses briefly.", ch, NULL, NULL, TO_ROOM );
                cast_native_spell(spell_refresh,  skill_lookup( "refresh" ), ch->level, ch, victim );
                return TRUE;

            case 6:
                act("$n pulses briefly.",ch,NULL,NULL,TO_ROOM);
                cast_native_spell(spell_sanctuary,  skill_lookup( "sanctuary" ),
                                ch->level, ch, victim );
                return TRUE;

            case 7:
                act("$n pulses briefly.", ch, NULL, NULL, TO_ROOM );
                cast_native_spell(spell_cure_mana,  skill_lookup( "cure mana" ),
                                ch->level, ch, victim );
                return TRUE;

            case 8:
                if (helpful_spell_harms_target(gsn_regenerate, ch, victim))
                    return FALSE;
                if (number_percent() < 20)
                {
                    act("$n pulses briefly.", ch, NULL, NULL, TO_ROOM );
                    cast_native_spell(spell_regenerate,  skill_lookup( "regenerate" ),
                                ch->level, ch, victim );
                }
                return TRUE;

        }

        return FALSE;
}


bool spec_buddha( CHAR_DATA *ch )
{
        if ( ch->position != POS_FIGHTING )
                return FALSE;

        switch ( number_bits( 3 ) )
        {
            case 0: return spec_breath_fire             ( ch );
            case 1:
            case 2: return spec_breath_lightning        ( ch );
            case 3: return spec_breath_gas              ( ch );
            case 4: return spec_breath_acid             ( ch );
            case 5: return spec_cast_cleric             ( ch );
            case 6: return spec_breath_steam            ( ch );
            case 7: return spec_breath_frost            ( ch );
        }

        return FALSE;
}


bool spec_kungfu_poison( CHAR_DATA *ch )
{
        CHAR_DATA *victim;

        if ( !HAS_ARMS(ch) || IS_AFFECTED(ch, AFF_ARM_TRAUMA)
            || ch->position != POS_FIGHTING
            || !( victim = ch->fighting )
            || !number_bits(2))
                return FALSE;

        act( "You hit $N with a poison palm technique!",  ch, NULL, victim, TO_CHAR    );
        act( "$n hits $N with the poison palm technique!",  ch, NULL, victim, TO_NOTVICT );
        act( "$n hits you with the poison palm technique!", ch, NULL, victim, TO_VICT    );

        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);

        return TRUE;
}

bool spec_assassin( CHAR_DATA *ch )
{
        char buf[MAX_STRING_LENGTH];
        CHAR_DATA *victim;
        CHAR_DATA *v_next;
        int rnd_say;
        int random;

        if (!ch->fighting && ch->pIndexData->vnum != BOT_VNUM)
        {
                for (victim=ch->in_room->people; victim; victim = v_next)
                {
                        v_next = victim->next_in_room;

                        if (ch->position < POS_STANDING)  /* Prevent backstabbing if stunned etc --Owl 10/4/22 */
                                continue;

                        if (IS_NPC(victim))
                                continue;

                        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
                                continue;

                        if (victim == ch)
                                continue;

                        if (victim->level > LEVEL_HERO)
                                continue;

                        if (victim->level > ch->level + 7)
                                continue;

                        if (victim->class == CLASS_THIEF)
                                continue;

                        break;
                }

                if (!victim)
                        return FALSE;

                rnd_say = number_range (1, 10);

                if ( rnd_say <= 5 && CAN_SPEAK(ch))
                        sprintf( buf, "Death is the true end...");

                else if ( rnd_say <= 6 && CAN_SPEAK(ch))
                        sprintf( buf, "Time to die...");

                else if ( rnd_say <= 7 && CAN_SPEAK(ch))
                        sprintf( buf, "Cabrone...");

                else if ( rnd_say <= 8 && CAN_SPEAK(ch))
                        sprintf( buf, "Welcome to your fate...");

                else if ( rnd_say <= 10 && CAN_SPEAK(ch))
                        sprintf( buf, "Ever dance with the devil?");

                do_say( ch, buf );

                one_hit( ch, victim, gsn_backstab, FALSE );

                return TRUE;
        }
        else
        {
                /* in combat bit - Shade Sept 99 */

                for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
                {
                        if (can_see(ch, victim)
                            && victim->fighting == ch
                            && !IS_NPC(victim)
                            && !number_bits(1))
                                break;
                }

                if (!victim)
                        return FALSE;

                random = number_range(0,3);

                switch (random)
                {
                    case 0:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Now you see me..."); }
                        do_dirt_kick(ch, victim->name);
                        break;

                    case 1:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Down you go..."); }
                        do_trip(ch, victim->name);
                        break;

                    default:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Hey, look over there!"); }
                        one_hit(ch, victim, gsn_circle, FALSE);
                }
        }

        return TRUE;
}


bool spec_warrior( CHAR_DATA *ch )
{
        CHAR_DATA *victim;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        switch( number_bits(2) )
        {
            case 0:
                if ( CAN_SPEAK(ch) ) { do_say(ch,"Feel my head!!"); }
                do_headbutt(ch, victim->name);
                return TRUE;

            case 1:
                if ( CAN_SPEAK(ch) ) { do_say(ch, "Eat this!!"); }
                do_smash( ch, victim->name);
                return TRUE;

            default:
                if ( CAN_SPEAK(ch) ) { do_say(ch, "Mighty foot engaged!!"); }
                do_kick( ch, "");
                return TRUE;

        }

        return FALSE;
}

static bool vampire_suck_attack(CHAR_DATA *ch, CHAR_DATA *victim)
{
        int hit_before;
        int deaths_before;

        if (!ch
        ||  !victim
        ||  ch->deleted
        ||  victim->deleted
        ||  !ch->in_room
        ||  ch->in_room != victim->in_room
        ||  ch->position == POS_DEAD
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        if (!has_blood(victim))
        {
                return FALSE;
        }

        act("You lunge for $N's throat!",
            ch, NULL, victim, TO_CHAR);
        act("$n lunges for $N's throat!",
            ch, NULL, victim, TO_NOTVICT);
        act("$n lunges for your throat!",
            ch, NULL, victim, TO_VICT);

        hit_before = victim->hit;
        deaths_before = IS_NPC(victim) ? 0 : victim->pcdata->killed;

        if (!feeding_bite_hit(ch, victim, gsn_suck, FALSE, 0, NULL))
                return TRUE;

        if (!victim->deleted
        &&  !IS_NPC(victim)
        &&  victim->pcdata->killed == deaths_before
        &&  victim->hit < hit_before
        &&  victim->sub_class == SUB_CLASS_VAMPIRE
        &&  (victim->rage / 10) > 0)
        {
                victim->rage -= victim->rage / 10;
        }

        return TRUE;
}

static bool vampire_gaze(CHAR_DATA *ch, CHAR_DATA *victim)
{
        if (!ch
        ||  !victim
        ||  ch->deleted
        ||  victim->deleted
        ||  !ch->in_room
        ||  ch->in_room != victim->in_room
        ||  ch->position == POS_DEAD
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        if ((IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        ||  is_mindless(victim)
        ||  IS_AFFECTED(ch, AFF_BLIND)
        ||  (IS_NPC(ch) && !HAS_EYES(ch))
        ||  IS_AFFECTED(victim, AFF_BLIND)
        ||  (IS_NPC(victim) && !HAS_EYES(victim)))
        {
                return FALSE;
        }

        act("$n fixes $N with an unnatural, hypnotic stare.",
            ch, NULL, victim, TO_NOTVICT);
        act("$n fixes you with an unnatural, hypnotic stare.",
            ch, NULL, victim, TO_VICT);
        act("You fix $N with your hypnotic stare.",
            ch, NULL, victim, TO_CHAR);

        if (saves_resistance_effect(
                ch,
                ch->level,
                victim,
                RES_CHARM | RES_PSYCHIC))
        {
                act("You tear your eyes away from $n's gaze.",
                    ch, NULL, victim, TO_VICT);
                act("$N resists your gaze.",
                    ch, NULL, victim, TO_CHAR);
                return TRUE;
        }

        act("{WFor a moment, you can do nothing but stare into $n's eyes.{x",
            ch, NULL, victim, TO_VICT);

        WAIT_STATE(victim, 2 * PULSE_VIOLENCE);

        return TRUE;
}

/* These coven members go about their usual work between fights. */
bool spec_vampire_thief(CHAR_DATA *ch)
{
        return ch->fighting ? spec_vampire(ch) : spec_thief(ch);
}

bool spec_vampire_hooker(CHAR_DATA *ch)
{
        return ch->fighting ? spec_vampire(ch) : spec_cast_hooker(ch);
}

bool spec_vampire_adept(CHAR_DATA *ch)
{
        return ch->fighting ? spec_vampire(ch) : spec_cast_adept(ch);
}

bool spec_vampire(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!ch
        ||  !IS_NPC(ch)
        ||  ch->deleted
        ||  !ch->in_room
        ||  ch->position == POS_DEAD
        ||  !IS_AWAKE(ch)
        ||  ch->wait > 0
        ||  IS_AFFECTED(ch, AFF_CHARM)
        ||  IS_AFFECTED(ch, AFF_HOLD)
        ||  IS_AFFECTED(ch, AFF_DAZED))
        {
                return FALSE;
        }

        victim = ch->fighting;

        if (!victim
        ||  victim->deleted
        ||  victim->in_room != ch->in_room
        ||  victim->hit <= 0
        ||  victim->position == POS_DEAD)
        {
                return FALSE;
        }

        switch (number_bits(2))
        {
        case 0:
        case 1:
                return vampire_suck_attack(ch, victim);

        case 2:
                return vampire_gaze(ch, victim);

        default:
                return FALSE;
        }
}

bool spec_cast_archmage (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char *spell;
        int sn;
        char buf[MAX_STRING_LENGTH];

        if (ch->level < 26)
                return FALSE;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                int min_level;
                int random = number_range(0,12);

                switch (random)
                {
                    case 0:
                    case 1:
                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Smoke on this..."); }
                        spell = "fireball";
                        break;

                    case 2:
                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Kaboom!!"); }
                        spell = "firestorm";
                        break;

                    case 3:
                        min_level = 35;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"This won't hurt a bit..."); }
                        spell = "dispel magic";
                        break;

                    case 4:
                        min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Feel your life force drain away!"); }
                        spell = "energy drain";
                        break;

                    case 5: min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"I am invincible!!"); }
                        spell = "meteor storm";
                        break;

                    case 6:
                        min_level = 45;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Come get some..."); }
                        spell = "prismatic spray";
                        break;

                    default:
                        min_level = 15;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Damn you're ugly..."); }
                        spell = "acid blast";
                }

                if (ch->level >= min_level)
                        break;
        }

        sn = skill_lookup(spell);

        if (!sn)
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        do_say(ch,buf);

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );
        return TRUE;
}


/*
 * Spec priestess - Shade
 */
bool spec_cast_priestess (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char *spell;
        int sn;
        int min_level;
        int random;
        char buf[MAX_STRING_LENGTH];

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                random = number_range(0,7);

                switch (random)
                {
                    case 0:
                        min_level = 1;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Heretic!"); }
                        spell = "curse";
                        break;

                    case 1:
                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "May God strike you blind!"); }
                        spell = "blindness";
                        break;

                    case 2:
                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "This won't hurt a bit..."); }
                        spell = "dispel magic";
                        break;

                    case 3:
                    case 4:
                        min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "I'm a mean bitch!"); }
                        spell = "unholy word";
                        break;

                    case 5:
                        min_level = 60;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "I sentence you to eternal damnation!"); }
                        spell = "hex";
                        break;

                    default: min_level = 20;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Die, infidel!"); }
                        spell = "flamestrike";
                }

                if (ch->level >= min_level)
                        break;
        }

        if ((sn = skill_lookup(spell)) < 0)
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        do_say(ch,buf);
        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}


/*
 * spec_mast_vampire - Shade & Owl Sept 99
 */
bool spec_mast_vampire(CHAR_DATA *ch)
{
        int random, sn, cast_spell;
        char *spell;
        CHAR_DATA *victim;
        CHAR_DATA *v_next;
        char buf[MAX_STRING_LENGTH];

        /* Starting fight */
        if (!(victim = ch->fighting))
        {
                for ( victim = ch->in_room->people; victim; victim = v_next )
                {
                        v_next = victim->next_in_room;

                        if (IS_NPC(victim))
                                continue;

                        if (victim->sub_class == SUB_CLASS_VAMPIRE)
                                continue;

                        if (IS_AFFECTED(victim, AFF_NON_CORPOREAL))
                                continue;

                        if (victim->level > LEVEL_HERO)
                                continue;

                        break;
                }

                if (!victim)
                        return FALSE;

                random = number_range(0, 3);

                switch (random)
                {
                    case 0:
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Ever dance with the devil by the pale moonlight?"); }
                        break;

                    case 1:
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "You dare invade my sanctuary!?"); }
                        break;

                    case 2:
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Velcome to your destiny, come join me beyond the grave."); }
                        break;

                    default:
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Ahhhh more blood!"); }
                }

                do_say(ch, buf);
                multi_hit(ch, victim, gsn_lunge);

                return TRUE;
        }


        random = number_range(0,3);
        cast_spell = 0;
        spell = "";

        switch(random)
        {
            case 0:
            case 1:
                if (CAN_SPEAK(ch))
                {
                        act("$n screams, 'The streets will run red with your {Rblood{x!'",
                            ch, NULL, NULL, TO_ROOM | TO_HEARING);
                }

                if (!vampire_suck_attack(ch, victim))
                        return FALSE;

                break;

            case 2:
                if ( CAN_SPEAK(ch) ) { sprintf(buf, "Flee puny mortal!"); }
                spell = "fear";
                cast_spell = 1;
                break;

            default:
                if ( CAN_SPEAK(ch) ) { sprintf(buf, "I will flay the flesh from your bones!"); }
                spell = "prismatic spray";
                cast_spell = 1;
                break;
        }


        if (cast_spell)
        {
                do_say(ch,buf);

                if ((sn = skill_lookup(spell)) < 0)
                        return FALSE;

                cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );
        }

        return TRUE;
}


/*
 * Bloodsucking worms.  -Owl 27/04/00
 */
bool spec_bloodsucker( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        int hit_before;
        int deaths_before;

        if (!(victim = ch->fighting)
        ||  !has_blood(victim) || number_percent() < 50)
                return FALSE;

        act( "You lunge at $N's neck!", ch, NULL, victim, TO_CHAR    );
        act( "$n lunges at $N's neck!", ch, NULL, victim, TO_NOTVICT );
        act( "$n lunges at your neck!", ch, NULL, victim, TO_VICT    );

        hit_before = victim->hit;
        deaths_before = IS_NPC(victim) ? 0 : victim->pcdata->killed;

        if (one_hit(ch, victim, gsn_suck, FALSE))
        {
                if (!ch->deleted
                &&  !victim->deleted
                &&  ch->in_room
                &&  ch->in_room == victim->in_room
                &&  (IS_NPC(victim)
                  || victim->pcdata->killed == deaths_before))
                {
                        aggro_damage(ch, victim, ch->level);
                }

                if (!victim->deleted
                &&  !IS_NPC(victim)
                &&  victim->pcdata->killed == deaths_before
                &&  victim->hit < hit_before
                &&  victim->sub_class == SUB_CLASS_VAMPIRE
                &&  (victim->rage / 10) > 0)
                {
                        victim->rage -= victim->rage / 10;
                }
        }

        return TRUE;
}


/* Keep the old bloodsucking attack, but it still needs a usable mouth. */
bool spec_bloodsucker_bite(CHAR_DATA *ch)
{
        if (!usable_breath_head(ch)
        || !(ch->body_form & PART_FANGS)
        || !(mob_usable_attack_parts(ch) & PART_FANGS))
                return FALSE;

        return spec_bloodsucker(ch);
}


/*
 *  Spectral minion special for "bastion.are".
 *  Gezhp May 2000
 */
bool spec_spectral_minion (CHAR_DATA* ch)
{
        const int rooms [40] =
        {
                30655, 30670, 30671, 30672, 30673, 30674, 30675, 30676, 30679, 30680,
                30681, 30682, 30683, 30684, 30686, 30687, 30688, 30689, 30690, 30693,
                30694, 30695, 30696, 30697, 30757, 30758, 30759, 30761, 30763, 30765,
                30767, 30770, 30771, 30773, 30775, 30777, 30779, 30783, 30784, 30769
        };

        ROOM_INDEX_DATA *allowed[sizeof rooms / sizeof rooms[0]];
        ROOM_INDEX_DATA *destination;
        ROOM_INDEX_DATA *candidate;
        int allowed_count = 0;
        int i;

        if (!ch || ch->deleted || !ch->in_room
        ||  !IS_NPC(ch) || ch->fighting || !IS_AWAKE(ch))
                return FALSE;

        /* Wait rather than pulling a riding arrangement apart. */
        if (ch->rider || ch->mount || is_affected(ch, gsn_mount))
                return FALSE;

        if (--ch->spectral_minion_timer > 0)
                return FALSE;

        ch->spectral_minion_timer = 5;

        /* Check the fixed list once, then choose among the usable rooms. */
        for (i = 0; i < (int)(sizeof rooms / sizeof rooms[0]); i++)
        {
                candidate = get_room_index(rooms[i]);

                if (!candidate || candidate == ch->in_room
                ||  !room_allows_entry(ch, candidate))
                        continue;

                allowed[allowed_count++] = candidate;
        }

        if (allowed_count == 0)
                return FALSE;

        destination = allowed[number_range(0, allowed_count - 1)];

        act ("{wA spectral figure shimmers and disappears before your eyes.{x",
             ch, NULL, NULL, TO_ROOM);
        GMCPSetArrival(ch->desc, ch->in_room->vnum,
                       destination->vnum, -1, "forced");
        char_from_room (ch);
        char_to_room (ch, destination);
        act ("{wA spectral figure materialises before you and issues a blood-chilling shriek.{x",
             ch, NULL, NULL, TO_ROOM);

        return TRUE;
}



bool spec_celestial_repairman (CHAR_DATA *ch)
{
        /*
         *  Wander the world fixing broken doors; Gezhp 2000
         */

        EXIT_DATA       *pexit;
        EXIT_DATA       *pexit_rev;
        ROOM_INDEX_DATA *to_room;
        int door;


        if (!IS_AWAKE(ch))
                return FALSE;

        switch (number_bits(3))
        {
            default:
                door = number_range (0, 5);

                if (!(pexit = ch->in_room->exit[door]))
                        return FALSE;

                if (IS_SET(pexit->exit_info, EX_BASHED))
                {
                        REMOVE_BIT(pexit->exit_info, EX_BASHED);
                        act ("You repair the $d.", ch, NULL, pexit->keyword, TO_CHAR);
                        act ("$n skilfully repairs the $d.", ch, NULL, pexit->keyword, TO_ROOM);

                        if ((to_room = pexit->to_room)
                            && (pexit_rev = to_room->exit[directions[door].reverse])
                            && pexit_rev->to_room == ch->in_room)
                        {
                                CHAR_DATA *rch;
                                REMOVE_BIT(pexit_rev->exit_info, EX_BASHED);

                                for (rch = to_room->people; rch; rch = rch->next_in_room)
                                        act ("The $d is set back on its hinges.",
                                             rch, NULL, pexit_rev->keyword, TO_CHAR);
                        }
                        return TRUE;
                }
                return FALSE;

            case 0:
                if (IS_SET(ch->in_room->room_flags, ROOM_NO_RECALL)
                    || IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE))
                {
                        act( "$c's form shimmers and slowly fades to nothing.",
                            ch, NULL, NULL, TO_ROOM );
                        do_mpgoto( ch, "75" );
                }
                else
                        cast_native_spell(spell_teleport,  skill_lookup( "teleport" ), ch->level, ch, ch );

                return TRUE;
        }
}


/*
 * Gezhp Dec 2000; for Sahuagin Colony area
 */
bool spec_sahuagin (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int sn;
        char *spell;
        bool target_self = FALSE;

        if (!IS_AWAKE(ch))
                return FALSE;

        if (ch->fighting)
        {
                for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
                {
                        if (victim->deleted)
                                continue;

                        if (victim->fighting == ch && (number_bits(3) < 3))
                                break;
                }

                if (!victim)
                        return FALSE;

                switch (number_bits(3))
                {
                    case 0:
                    case 1:
                        if (is_affected_source(
                                ch,
                                gsn_protection,
                                AFFECT_SOURCE_NONE,
                                0))
                        {
                                return FALSE;
                        }

                        spell = "protection";
                        act("$c's flesh begins to harden and swell!",
                            ch, NULL, NULL, TO_ROOM);
                        target_self = TRUE;
                        break;

                    case 2:
                    case 3:
                        if (helpful_spell_harms_target(gsn_heal, ch, ch))
                                return FALSE;

                        if (ch->hit >= effective_max_hit(ch))
                                return FALSE;

                        spell = "heal";
                        target_self = TRUE;
                        act("$c's wounds seem to disappear before your very eyes.",
                            ch, NULL, NULL, TO_ROOM);
                        break;

                    case 4:
                    case 5:
                        spell = "shocking grasp";
                        act("$c reaches for you with $s horrible claws...",
                            ch, NULL, victim, TO_VICT);
                        act("$c reaches for $N with $s horrible claws...",
                            ch, NULL, victim, TO_NOTVICT);
                        break;

                    case 6:
                        spell = "weaken";
                        act("$c reaches for you with $s horrible claws...",
                            ch, NULL, victim, TO_VICT);
                        act("$c reaches for $N with $s horrible claws...",
                            ch, NULL, victim, TO_NOTVICT);
                        break;

                    default:
                        if (is_affected(ch, gsn_berserk))
                                return FALSE;

                        do_berserk(ch, "");
                        return TRUE;
                }

                if ((sn = skill_lookup(spell)) < 0)
                        return FALSE;

                cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );
                return TRUE;
        }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (!IS_NPC(victim)
                    && victim->level < ch->level + 10
                    && can_see(ch, victim)
                    && !(IS_SET(ch->in_room->room_flags, ROOM_SAFE)
                         || IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE))
                    && victim->level <= LEVEL_HERO
                    && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        if (number_bits(3) < 3)
        {
                if ( CAN_SPEAK(ch) ) { do_say(ch, "Surface dweller, DIE!"); }
                multi_hit(victim, ch, TYPE_UNDEFINED);
                return TRUE;
        }

        act("$c growls deeply at $N...", ch, NULL, victim, TO_NOTVICT);
        act("$c growls deeply at you...", ch, NULL, victim, TO_VICT);
        return FALSE;
}


/*
 * Evil, evil self-healing and disintegration spec;
 * Designed for Dahij, poor old guy; Gezhp 2001
 */
bool spec_evil_evil_gezhp (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        const int sn_disintegrate = skill_lookup("disintegrate");
        const int sn_complete_heal = skill_lookup("complete heal");

        if (!IS_AWAKE(ch))
                return FALSE;

        if (ch->fighting)
        {
                for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
                {
                        if (victim->deleted)
                                continue;

                        if (victim->fighting == ch && number_bits(1))
                                break;
                }

                if (!victim)
                        return FALSE;

                if (number_bits(1) && sn_disintegrate >= 0)
                {
                        do_say(ch, "Die...");
                        act("White beams streak from $n!",
                            ch, NULL, NULL, TO_ROOM);
                        (*skill_table[sn_disintegrate].spell_fun)
                                (sn_disintegrate, ch->level, ch, victim);
                        return TRUE;
                }

                else if (sn_complete_heal >= 0
                         && ch->hit < effective_max_hit(ch) * 3 / 4)
                {
                        do_say(ch, "I cannot be defeated!");
                        (*skill_table[sn_complete_heal].spell_fun)
                                (sn_complete_heal, ch->level, ch, ch);
                        return TRUE;
                }
        }

        return FALSE;
}

/* demon spec, -Owl 3/2/08 */

bool spec_demon( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                int min_level;

                switch ( number_bits( 4 ) )
                {
                    case  0: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RCurse you, mortal scum!{x"); }
                                min_level =  0; spell = "curse";          break;
                    case  1:
                    case  2: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RFreeze, terrestrial vermin!{x"); }
                                min_level =  3; spell = "chill touch";    break;
                    case  3: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RBurn!{x"); }
                                min_level =  5; spell = "burning hands";  break;
                    case  4: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RGive me your power!{x"); }
                                min_level = 12; spell = "steal strength"; break;
                    case  5: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RAhh.. sweet lifeforce...{x"); }
                                min_level = 15; spell = "energy drain";   break;
                    case  6: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RYour life belongs to ME!{x"); }
                                min_level = 20; spell = "wither";         break;
                    case  7:
                    case  8: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RBe still, carrion!{x"); }
                                min_level = 18; spell = "abyssal hand";break;
                    case  9: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RFEEL MY MASTER'S CURSE!{x"); }
                                min_level = 40; spell = "hex";            break;
                    case  10:
                    case  11: min_level = 30; spell = "gate";             break;
                    case  12: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RPerish in flame!{x"); }
                                min_level = 50; spell = "fire breath";    break;
                    default: if ( CAN_SPEAK(ch) ) { do_say(ch,"{RBy the Dark Lord's power!{x"); }
                                min_level = 25; spell = "hellfire";     break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}

/* For 'electric' mobs, electric eels etc.  Owl 10/7/22 */

bool spec_cast_electric (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char *spell;
        int sn;
        char buf[MAX_STRING_LENGTH];

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                int min_level;
                int random = number_range(0,12);

                switch (random)
                {
                    case 0:
                    case 1:
                        min_level = 1;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Let's hold hands..."); }
                        spell = "shocking grasp";
                        break;

                    case 2:
                        min_level = 16;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"I need a recharge... you'll do!"); }
                        spell = "energy drain";
                        break;

                    case 3:
                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Hear me, gods of the storm!"); }
                        spell = "call lightning";
                        break;

                    case 4:
                        min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Let's charge your BRAIN!"); }
                        spell = "synaptic blast";
                        break;

                    case 5:
                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Let's share the love around..."); }
                        spell = "chain lightning";
                        break;

                    case 6:
                        min_level = 50;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Behold, the electric breath of DEATH!"); }
                        spell = "lightning breath";
                        break;

                    default:
                        min_level = 5;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Hahaha, feel my power!"); }
                        spell = "lightning bolt";
                }

                if (ch->level >= min_level)
                        break;
        }

        sn = skill_lookup(spell);

        if (!sn)
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        do_say(ch,buf);

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );
        return TRUE;
}

bool spec_small_whale( CHAR_DATA *ch )
{
        /* give to dolphins, humanoid-sized whales */
        CHAR_DATA *victim;
        int random;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        random = number_range(0,1);

        switch( random )
        {
            case 0:
                if ( CAN_SPEAK(ch) ) { do_say(ch,"It's slappin' time!"); }
                do_flukeslap(ch, victim->name);
                return TRUE;
            case 1:
                break;
            default:
                if ( CAN_SPEAK(ch) ) { do_say(ch,"It's slappin' time!"); }
                do_flukeslap(ch, victim->name);
                return TRUE;
        }

        return FALSE;
}

/* These native powers need an awake creature that can take an action. */
static bool native_power_ready(CHAR_DATA *ch)
{
        return ch && IS_NPC(ch) && !ch->deleted && ch->in_room
            && IS_AWAKE(ch) && ch->wait <= 0
            && !IS_AFFECTED(ch, AFF_CHARM)
            && !IS_AFFECTED(ch, AFF_HOLD)
            && !IS_AFFECTED(ch, AFF_DAZED);
}

/* A construct healer keeps free visitor aid and can tend an injured neighbour. */
bool spec_cast_construct_adept(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int construct_species;

        if (!native_power_ready(ch) || ch->hit <= 0
        || ch->position == POS_FIGHTING || ch->fighting || is_in_combat(ch)
        || ch->ghost_phase != GHOST_PHASE_NONE
        || IS_AFFECTED(ch, AFF_NON_CORPOREAL | AFF_HEAD_TRAUMA | AFF_ARM_TRAUMA)
        || !HAS_HEAD(ch) || !HAS_ARMS(ch) || !CAN_SPEAK(ch) || is_silenced(ch)
        || IS_SET(ch->in_room->room_flags, ROOM_CONE_OF_SILENCE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_NO_MAGIC)))
                return FALSE;

        construct_species = species_lookup("bipedal_construct");
        if (construct_species >= 0 && number_percent() <= 25)
        {
                for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
                {
                        if (victim == ch || victim->deleted || !IS_NPC(victim)
                        || victim->hit <= 0 || victim->hit >= victim->max_hit
                        || victim->position == POS_DEAD || victim->position == POS_FIGHTING
                        || victim->fighting || is_in_combat(victim)
                        || victim->ghost_phase != GHOST_PHASE_NONE
                        || IS_AFFECTED(victim, AFF_NON_CORPOREAL)
                        || IS_SET(victim->act, ACT_NO_HEAL)
                        || species_sn(victim) != construct_species
                        || !can_see(ch, victim)
                        || helpful_spell_harms_target(gsn_cure_serious, ch, victim))
                                continue;

                        act("$n speaks a healing prayer over $N.", ch, NULL, victim, TO_NOTVICT);
                        act("$n speaks a healing prayer over you.", ch, NULL, victim, TO_VICT);
                        sound_spell_sfx(ch, gsn_cure_serious, "cast");
                        return cast_native_spell(spell_cure_serious, gsn_cure_serious,
                                                 ch->level, ch, victim);
                }
        }

        return spec_cast_adept(ch);
}

/* A venomous claw needs a usable limb and an opponent it can reach. */
bool spec_poison_claw(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!native_power_ready(ch) || ch->hit <= 0
        || IS_SET(ch->act, ACT_NO_FIGHT)
        || !(ch->body_form & PART_CLAWS)
        || !(mob_usable_attack_parts(ch) & PART_CLAWS))
                return FALSE;

        victim = ch->fighting;
        if (!victim || victim == ch || victim->deleted || victim->hit <= 0
        || victim->position == POS_DEAD || victim->in_room != ch->in_room
        || is_safe(ch, victim) || number_bits(2))
                return FALSE;

        act("You rake $N with your poisoned claws!", ch, NULL, victim, TO_CHAR);
        act("$n rakes you with poisoned claws!", ch, NULL, victim, TO_VICT);
        act("$n rakes $N with poisoned claws!", ch, NULL, victim, TO_NOTVICT);
        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
        return TRUE;
}

/* These powers use the current opponent and the normal combat permissions. */
static CHAR_DATA *native_combat_opponent(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!native_power_ready(ch) || ch->hit <= 0
        || IS_SET(ch->act, ACT_NO_FIGHT)
        || IS_AFFECTED(ch, AFF_NON_CORPOREAL))
                return NULL;

        victim = ch->fighting;
        if (!victim || victim == ch || victim->deleted
        || victim->hit <= 0 || victim->position == POS_DEAD
        || victim->in_room != ch->in_room || is_safe(ch, victim))
                return NULL;
        return victim;
}

/* Keep the keep's criminal-only trigger without calling another city's guards. */
bool spec_executioner_local(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        if (!native_power_ready(ch) || ch->hit <= 0 || ch->fighting
        || is_in_combat(ch) || IS_SET(ch->act, ACT_NO_FIGHT))
                return FALSE;
        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim == ch || victim->deleted || IS_NPC(victim)
                || victim->hit <= 0 || victim->position == POS_DEAD
                || !(victim->status & (PLR_KILLER | PLR_THIEF))
                || !can_see(ch, victim) || is_safe(ch, victim))
                        continue;
                multi_hit(ch, victim, TYPE_UNDEFINED);
                return TRUE;
        }
        return FALSE;
}

/* The tentacles deliver a short paralytic touch, not another damage stream. */
bool spec_grell(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        AFFECT_DATA af;
        if (!victim || !(ch->body_form & PART_TENTACLES) || !HAS_ARMS(ch)
        || IS_AFFECTED(ch, AFF_ARM_TRAUMA) || !can_see(ch, victim)
        || !can_be_poisoned(victim) || IS_AFFECTED(victim, AFF_HOLD)
        || is_affected(victim, gsn_paralysis)
        || get_contact_resistance_result(ch, victim,
            RES_NONMAGIC | RES_POISON | RES_PARALYSIS) == RES_RESULT_IMMUNE
        || number_percent() > 25)
                return FALSE;
        act("$n lashes $N with paralysing tentacles!", ch, NULL, victim, TO_NOTVICT);
        act("$n lashes you with paralysing tentacles!", ch, NULL, victim, TO_VICT);
        if (saves_resistance_effect(ch, ch->level, victim, RES_POISON | RES_PARALYSIS))
                return TRUE;
        memset(&af, 0, sizeof(af));
        af.type = gsn_paralysis;
        af.duration = 0;
        af.location = APPLY_NONE;
        af.bitvector = AFF_HOLD;
        affect_to_char(victim, &af);
        return TRUE;
}

/* Glowing shards replace this opportunity's breath, not the whole room. */
bool spec_breath_crystal(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        ROOM_INDEX_DATA *room;
        AFFECT_DATA af;
        int source_deaths, target_deaths, before_hit, hpch, dam;
        unsigned long int types = RES_MAGIC | RES_PIERCE;

        if (!victim || !usable_breath_head(ch) || !can_see(ch, victim)
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE))
        || get_contact_resistance_result(ch, victim, types) == RES_RESULT_IMMUNE)
                return FALSE;

        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        before_hit = victim->hit;
        hpch = UMAX(10, ch->hit);
        dam = number_range(hpch / 8 + 1, hpch / 4);
        if (saves_resistance_effect(ch, ch->level, victim, types))
                dam /= 2;
        if (is_affected(victim, gsn_dragon_shield)
        || is_affected(victim, gsn_bonus_exotic))
                dam /= 2;

        act("You breathe a glittering stream of crystal shards at $N!",
            ch, NULL, victim, TO_CHAR);
        act("$n breathes a glittering stream of crystal shards at you!",
            ch, NULL, victim, TO_VICT);
        act("$n breathes glittering crystal shards at $N!",
            ch, NULL, victim, TO_NOTVICT);
        damage_with_resistance_types(ch, victim, dam, TYPE_HIT + 11, FALSE, types);

        /* A blocked hit or a death/move cannot leave a fresh blindness affect. */
        if (!action_character_in_room(ch, room, source_deaths)
        || !action_character_in_room(victim, room, target_deaths)
        || ch->fighting != victim || victim->hit >= before_hit
        || !HAS_EYES(victim) || IS_AFFECTED(victim, AFF_BLIND)
        || is_affected(victim, gsn_blindness)
        || saves_resistance_effect(ch, ch->level, victim, types))
                return TRUE;

        memset(&af, 0, sizeof(af));
        af.type = gsn_blindness;
        af.duration = 0; /* Clears at the next affect update. */
        af.location = APPLY_HITROLL;
        af.modifier = -4;
        af.bitvector = AFF_BLIND;
        affect_to_char(victim, &af);
        act("The dazzling shards blind you!", ch, NULL, victim, TO_VICT);
        act("$N is blinded by the dazzling shards!", ch, NULL, victim, TO_NOTVICT);
        return TRUE;
}

/* These innate spells still respect action, safety and ordered-player rules. */
static bool innate_spell_ready(CHAR_DATA *ch)
{
        CHAR_DATA *issuer;
        return native_power_ready(ch) && ch->hit > 0
            && !IS_AFFECTED(ch, AFF_NON_CORPOREAL)
            && ch->ghost_phase == GHOST_PHASE_NONE
            && !get_ordered_player(ch, &issuer)
            && !(ch->in_room->area
                && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_NO_MAGIC));
}

/* Messages, sounds and antimagic responses can change either combatant. */
static bool elemental_release_unchanged(CHAR_DATA *ch, CHAR_DATA *opponent,
    CHAR_DATA *victim, ROOM_INDEX_DATA *room, int source_deaths,
    int opponent_deaths, int target_deaths)
{
        if (!action_character_in_room(ch, room, source_deaths)
        || !action_character_in_room(opponent, room, opponent_deaths)
        || !innate_spell_ready(ch) || native_combat_opponent(ch) != opponent
        || ch->position != POS_FIGHTING
        || IS_SET(room->room_flags, ROOM_SAFE)
        || (room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE)))
                return FALSE;

        /* Gas keeps its original room-wide spell rather than a sampled victim. */
        return !victim || (action_character_in_room(victim, room, target_deaths)
            && victim->hit > 0 && victim->fighting == ch && !is_safe(ch, victim));
}

/* Keep the old elemental mix and target sampling without inventing a mouth. */
bool spec_elemental_burst(CHAR_DATA *ch)
{
        static const char *spells[] =
        {
                "fire breath", "lightning breath", "lightning breath",
                "gas breath", "acid breath", "steam breath", "steam breath",
                "frost breath"
        };
        static const char *messages[] =
        {
                "Flames erupt from $n!", "Lightning arcs from $n!",
                "Lightning arcs from $n!", "Poisonous gas billows from $n!",
                "Acid sprays from $n!", "Scalding steam erupts from $n!",
                "Scalding steam erupts from $n!", "A freezing blast erupts from $n!"
        };
        CHAR_DATA *opponent = native_combat_opponent(ch), *victim = NULL;
        ROOM_INDEX_DATA *room;
        int choice, sn, source_deaths, opponent_deaths, target_deaths = 0;

        if (!opponent)
                return FALSE;
        room = ch->in_room;
        source_deaths = action_deaths(ch);
        opponent_deaths = action_deaths(opponent);
        if (!elemental_release_unchanged(ch, opponent, NULL, room,
                source_deaths, opponent_deaths, 0))
                return FALSE;

        choice = number_bits(3);
        sn = skill_lookup((char *)spells[choice]);
        if (sn < 0)
                return FALSE;
        if (choice != 3)
        {
                for (victim = room->people; victim; victim = victim->next_in_room)
                {
                        if (victim == ch || victim->deleted || victim->hit <= 0
                        || victim->position == POS_DEAD || victim->fighting != ch
                        || is_safe(ch, victim))
                                continue;
                        if (!number_bits(2))
                                break;
                }
                if (!victim)
                        return FALSE;
                target_deaths = action_deaths(victim);
        }
        /* One activation decision also covers payloads with no RES_MAGIC bit. */
        if (antimagic_blocks_activation(ch, RES_MAGIC))
                return FALSE;
        if (!elemental_release_unchanged(ch, opponent, victim, room,
                source_deaths, opponent_deaths, target_deaths))
                return TRUE;
        act((char *)messages[choice], ch, NULL, NULL, TO_ROOM);
        if (!elemental_release_unchanged(ch, opponent, victim, room,
                source_deaths, opponent_deaths, target_deaths))
                return TRUE;
        if (choice == 5 || choice == 6)
        {
                sound_emit_room(room, "sfx.spell.cast.steam_breath", -1, NULL);
                if (!elemental_release_unchanged(ch, opponent, victim, room,
                        source_deaths, opponent_deaths, target_deaths))
                        return TRUE;
        }
        return cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, victim);
}

/* Keep the old lightning payload and attacker sampling, without idle fading. */
bool spec_lightning_discharge(CHAR_DATA *ch)
{
        CHAR_DATA *opponent = native_combat_opponent(ch), *victim;
        ROOM_INDEX_DATA *room;
        int sn, source_deaths, opponent_deaths, target_deaths;

        if (!opponent)
                return FALSE;
        room = ch->in_room;
        source_deaths = action_deaths(ch);
        opponent_deaths = action_deaths(opponent);
        if (!elemental_release_unchanged(ch, opponent, NULL, room,
                source_deaths, opponent_deaths, 0))
                return FALSE;

        /* Head, eyes and speech are not required for a material discharge. */
        for (victim = room->people; victim; victim = victim->next_in_room)
        {
                if (victim == ch || victim->deleted || victim->hit <= 0
                || victim->position == POS_DEAD || victim->fighting != ch
                || is_safe(ch, victim))
                        continue;
                if (!number_bits(2))
                        break;
        }
        if (!victim)
                return FALSE;
        target_deaths = action_deaths(victim);
        sn = skill_lookup("lightning breath");
        if (sn < 0 || antimagic_blocks_activation(ch, RES_MAGIC))
                return FALSE;
        if (!elemental_release_unchanged(ch, opponent, victim, room,
                source_deaths, opponent_deaths, target_deaths))
                return TRUE;
        act("Lightning arcs from $n towards $N!", ch, NULL, victim, TO_ROOM);
        if (!elemental_release_unchanged(ch, opponent, victim, room,
                source_deaths, opponent_deaths, target_deaths))
                return TRUE;
        return cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, victim);
}

/* A woodland sprite hides with its own magic while things are quiet. */
bool spec_sprite(CHAR_DATA *ch)
{
        int sn;
        if (!innate_spell_ready(ch) || ch->position == POS_FIGHTING
        || ch->fighting || is_in_combat(ch) || !HAS_HEAD(ch)
        || !(ch->body_form & PART_BRAINS) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA)
        || IS_AFFECTED(ch, AFF_INVISIBLE) || number_percent() > 25)
                return FALSE;
        sn = skill_lookup("invis");
        if (sn < 0 || is_affected(ch, sn))
                return FALSE;
        return cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, ch);
}

/* A short fade shares the ordinary invisibility effect and combat stripping. */
static void spell_innate_fade(int sn, int level, CHAR_DATA *ch, void *vo)
{
        ROOM_INDEX_DATA *room = ch->in_room;
        int deaths = action_deaths(ch);
        AFFECT_DATA af;

        /* Set the short lifetime before messages can trigger another action. */
        memset(&af, 0, sizeof(af));
        af.type = sn;
        af.duration = 0;
        af.location = APPLY_NONE;
        af.bitvector = AFF_INVISIBLE;
        affect_to_char(ch, &af);
        send_to_char("Your glow dims until you vanish from sight.\n\r", ch);
        if (action_character_in_room(ch, room, deaths))
                act("$n dims and fades from sight.", ch, NULL, NULL, TO_ROOM);
}

/* A creature can dim its own glow without needing a mouth or a brain organ. */
bool spec_innate_fade(CHAR_DATA *ch)
{
        int sn;
        if (!innate_spell_ready(ch) || ch->position == POS_FIGHTING
        || ch->fighting || is_in_combat(ch) || IS_AFFECTED(ch, AFF_INVISIBLE))
                return FALSE;
        sn = skill_lookup("invis");
        if (sn < 0 || is_affected(ch, sn) || number_percent() > 25)
                return FALSE;
        return cast_native_spell(spell_innate_fade, sn, ch->level, ch, ch);
}

/* This wisp keeps its old lightning attack and fades when things are quiet. */
bool spec_wisp_lightning(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        ROOM_INDEX_DATA *room;
        int sn, source_deaths, target_deaths;

        if (!innate_spell_ready(ch))
                return FALSE;
        if (!ch->fighting && ch->position != POS_FIGHTING && !is_in_combat(ch))
                return spec_innate_fade(ch);
        if (!native_combat_opponent(ch) || ch->position != POS_FIGHTING
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE)))
                return FALSE;

        /* Keep the old one-in-four sampling among attackers in this room. */
        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim == ch || victim->deleted || victim->hit <= 0
                || victim->position == POS_DEAD || victim->fighting != ch
                || !can_see(ch, victim) || is_safe(ch, victim))
                        continue;
                if (!number_bits(2))
                        break;
        }
        if (!victim)
                return FALSE;
        sn = skill_lookup("lightning breath");
        if (sn < 0 || antimagic_blocks_activation(ch, RES_MAGIC))
                return FALSE;

        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        act("Lightning arcs from $n towards $N!", ch, NULL, victim, TO_ROOM);

        /* An act program may have moved someone or ended the fight. */
        if (!action_character_in_room(ch, room, source_deaths)
        || !action_character_in_room(victim, room, target_deaths)
        || !innate_spell_ready(ch) || !native_combat_opponent(ch)
        || ch->position != POS_FIGHTING || victim->fighting != ch
        || !can_see(ch, victim) || is_safe(ch, victim)
        || IS_SET(room->room_flags, ROOM_SAFE)
        || (room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE)))
                return TRUE;
        return cast_native_spell(skill_table[sn].spell_fun, sn,
                                 ch->level, ch, victim);
}

/* A mouthless creature can keep its old acid spell and corrosion. */
bool spec_acid_spray(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        ROOM_INDEX_DATA *room;
        int sn, source_deaths, target_deaths;

        if (!innate_spell_ready(ch))
                return FALSE;
        if (!native_combat_opponent(ch) || ch->position != POS_FIGHTING
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE)))
                return FALSE;

        /* Keep the old one-in-four sampling among attackers in this room. */
        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim == ch || victim->deleted || victim->hit <= 0
                || victim->position == POS_DEAD || victim->fighting != ch
                || !can_see(ch, victim) || is_safe(ch, victim))
                        continue;
                if (!number_bits(2))
                        break;
        }
        if (!victim)
                return FALSE;
        sn = skill_lookup("acid breath");
        if (sn < 0 || antimagic_blocks_activation(ch, RES_MAGIC))
                return FALSE;

        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        act("Acid sprays from $n towards $N!", ch, NULL, victim, TO_ROOM);

        /* An act program may have moved someone or ended the fight. */
        if (!action_character_in_room(ch, room, source_deaths)
        || !action_character_in_room(victim, room, target_deaths)
        || !innate_spell_ready(ch) || !native_combat_opponent(ch)
        || ch->position != POS_FIGHTING || victim->fighting != ch
        || !can_see(ch, victim) || is_safe(ch, victim)
        || IS_SET(room->room_flags, ROOM_SAFE)
        || (room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE)))
                return TRUE;
        return cast_native_spell(skill_table[sn].spell_fun, sn,
                                 ch->level, ch, victim);
}

/* Gas can spread from a whole cloud without a mouth, eyes or speech. */
static bool gas_cloud_combat_unchanged(CHAR_DATA *ch, CHAR_DATA *victim,
    ROOM_INDEX_DATA *room, int source_deaths, int target_deaths)
{
        return action_character_in_room(ch, room, source_deaths)
            && action_character_in_room(victim, room, target_deaths)
            && innate_spell_ready(ch) && native_combat_opponent(ch) == victim
            && ch->position == POS_FIGHTING && !is_safe(ch, victim)
            && !IS_SET(room->room_flags, ROOM_SAFE)
            && !(room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE));
}

/* Keep the original room-wide gas payload and selected-opportunity timing. */
bool spec_gas_cloud(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        ROOM_INDEX_DATA *room;
        int sn, source_deaths, target_deaths;

        if (!victim)
                return FALSE;
        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        if (!gas_cloud_combat_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return FALSE;
        sn = skill_lookup("gas breath");
        if (sn < 0 || antimagic_blocks_activation(ch, RES_MAGIC))
                return FALSE;
        if (!gas_cloud_combat_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return TRUE;
        act("A vile cloud of poisonous gas billows out from $n!",
            ch, NULL, NULL, TO_ROOM);
        if (gas_cloud_combat_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, NULL);
        return TRUE;
}

/* Recheck the actors after a message, save or antimagic response can move them. */
static bool fire_surge_unchanged(CHAR_DATA *ch, CHAR_DATA *opponent,
    CHAR_DATA *victim, ROOM_INDEX_DATA *room, int source_deaths,
    int opponent_deaths, int target_deaths)
{
        return action_character_in_room(ch, room, source_deaths)
            && action_character_in_room(opponent, room, opponent_deaths)
            && action_character_in_room(victim, room, target_deaths)
            && innate_spell_ready(ch) && native_combat_opponent(ch) == opponent
            && ch->position == POS_FIGHTING && victim->hit > 0 && victim->fighting == ch
            && !is_safe(ch, victim) && !IS_SET(room->room_flags, ROOM_SAFE)
            && !(room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE));
}

/* The same fire spell and attacker sampling do not require a mouth. */
bool spec_fire_surge(CHAR_DATA *ch)
{
        CHAR_DATA *opponent = native_combat_opponent(ch), *victim;
        ROOM_INDEX_DATA *room;
        int sn, source_deaths, opponent_deaths, target_deaths;

        if (!opponent || !innate_spell_ready(ch)
        || ch->position != POS_FIGHTING)
                return FALSE;
        room = ch->in_room;
        for (victim = room->people; victim; victim = victim->next_in_room)
                if (!victim->deleted && victim != ch && victim->hit > 0
                && victim->position != POS_DEAD && victim->fighting == ch
                && !number_bits(2))
                        break;
        if (!victim)
                return FALSE;
        source_deaths = action_deaths(ch);
        opponent_deaths = action_deaths(opponent);
        target_deaths = action_deaths(victim);
        if (!fire_surge_unchanged(ch, opponent, victim, room,
                source_deaths, opponent_deaths, target_deaths))
                return FALSE;
        sn = skill_lookup("fire breath");
        if (sn < 0 || antimagic_blocks_activation(ch, RES_MAGIC))
                return FALSE;
        if (!fire_surge_unchanged(ch, opponent, victim, room,
                source_deaths, opponent_deaths, target_deaths))
                return TRUE;
        act("A surge of flame lashes out from $n!", ch, NULL, NULL, TO_ROOM);
        if (fire_surge_unchanged(ch, opponent, victim, room,
                source_deaths, opponent_deaths, target_deaths))
                cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, victim);
        return TRUE;
}

/* Keep the usual Haste condition short before messages can trigger an action. */
static void spell_golem_haste(int sn, int level, CHAR_DATA *ch, void *vo)
{
        AFFECT_DATA af;
        ROOM_INDEX_DATA *room = ch->in_room;
        int deaths = action_deaths(ch);
        memset(&af, 0, sizeof(af));
        af.type = sn;
        af.duration = 0;
        af.location = APPLY_NONE;
        affect_to_char(ch, &af);
        send_to_char("Your movements suddenly quicken.\n\r", ch);
        if (action_character_in_room(ch, room, deaths))
                act("$n's movements suddenly quicken.", ch, NULL, NULL, TO_ROOM);
}

/* A daily burst of speed belongs to this power, not to every construct. */
bool spec_golem_haste(CHAR_DATA *ch)
{
        int sn;
        if (!innate_spell_ready(ch) || !native_combat_opponent(ch)
        || IS_SET(ch->act, ACT_OBJECT)
        || ch->position != POS_FIGHTING
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE))
        || is_affected(ch, gsn_haste) || is_affected(ch, gsn_quicken)
        || is_affected(ch, gsn_slow) || IS_AFFECTED(ch, AFF_SLOW))
                return FALSE;
        if (ch->golem_haste_used && ch->golem_haste_day == time_info.day
        && ch->golem_haste_month == time_info.month
        && ch->golem_haste_year == time_info.year)
                return FALSE;
        sn = skill_lookup("haste");
        if (sn < 0 || number_percent() > 20
        || antimagic_blocks_activation(ch, RES_MAGIC))
                return FALSE;

        /* Reserve the use before a message can re-enter the creature's power. */
        ch->golem_haste_used = TRUE;
        ch->golem_haste_day = time_info.day;
        ch->golem_haste_month = time_info.month;
        ch->golem_haste_year = time_info.year;
        if (cast_native_spell(spell_golem_haste, sn, ch->level, ch, ch))
                return TRUE;
        ch->golem_haste_used = FALSE;
        return FALSE;
}

/* Living vines use the same short, source-tracked grip as other grasping limbs. */
/* A save or a room message can change which limbs and actors are available. */
static bool grasping_limb_unchanged(CHAR_DATA *ch, CHAR_DATA *victim,
    ROOM_INDEX_DATA *room, int source_deaths, int target_deaths, bool vines)
{
        CHAR_DATA *issuer;
        return action_character_in_room(ch, room, source_deaths)
            && action_character_in_room(victim, room, target_deaths)
            && native_combat_opponent(ch) == victim && ch->target_id
            && HAS_ARMS(ch) && !IS_AFFECTED(ch, AFF_ARM_TRAUMA)
            && (vines || (ch->body_form & PART_TENTACLES))
            && ch->ghost_phase == GHOST_PHASE_NONE
            && !get_ordered_player(ch, &issuer) && can_see(ch, victim)
            && !IS_HUGE(victim) && !IS_SET(room->room_flags, ROOM_SAFE)
            && !(room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE))
            && get_contact_resistance_result(ch, victim, RES_NONMAGIC | RES_HOLD)
                != RES_RESULT_IMMUNE;
}

static bool grasping_limb_grip(CHAR_DATA *ch, bool vines)
{
        CHAR_DATA *victim = native_combat_opponent(ch), *issuer;
        ROOM_INDEX_DATA *room;
        AFFECT_DATA af;
        int source_deaths, target_deaths;

        if (!victim || !ch->target_id || !HAS_ARMS(ch)
        || IS_AFFECTED(ch, AFF_ARM_TRAUMA)
        || ch->ghost_phase != GHOST_PHASE_NONE
        || get_ordered_player(ch, &issuer)
        || !can_see(ch, victim) || IS_HUGE(victim)
        || IS_AFFECTED(victim, AFF_HOLD) || is_affected(victim, gsn_tentacle_grip)
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE))
        || get_contact_resistance_result(ch, victim, RES_NONMAGIC | RES_HOLD)
            == RES_RESULT_IMMUNE || number_percent() > 25)
                return FALSE;
        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        if (saves_resistance_effect(ch, ch->level, victim, RES_NONMAGIC | RES_HOLD))
                return TRUE;
        if (!grasping_limb_unchanged(ch, victim, room,
                source_deaths, target_deaths, vines)
        || IS_AFFECTED(victim, AFF_HOLD) || is_affected(victim, gsn_tentacle_grip))
                return TRUE;

        memset(&af, 0, sizeof(af));
        af.type = gsn_tentacle_grip;
        af.duration = 0;
        af.location = APPLY_NONE;
        af.bitvector = AFF_HOLD;
        affect_to_char_source(victim, &af, AFFECT_SOURCE_CREATURE, ch->target_id);
        act(vines ? "$n's vines close around you!" : "$n grips you tightly!",
            ch, NULL, victim, TO_VICT);
        if (!grasping_limb_unchanged(ch, victim, room,
                source_deaths, target_deaths, vines))
                return TRUE;
        act(vines ? "Your vines close around $N!" : "You grip $N tightly!",
            ch, NULL, victim, TO_CHAR);
        if (!grasping_limb_unchanged(ch, victim, room,
                source_deaths, target_deaths, vines))
                return TRUE;
        act(vines ? "$n's vines close around $N!" : "$n grips $N tightly!",
            ch, NULL, victim, TO_NOTVICT);
        return TRUE;
}

/* Vines keep their existing grip and wording. */
bool spec_vine_grip(CHAR_DATA *ch)
{
        return grasping_limb_grip(ch, TRUE);
}

/* A tentacle uses arm trauma, without needing a head, eyes or a snake's tail. */
bool spec_tentacle_grip(CHAR_DATA *ch)
{
        if (!ch || !(ch->body_form & PART_TENTACLES))
                return FALSE;
        return grasping_limb_grip(ch, FALSE);
}

/* Keep corpse feeding while idle and grasping while fighting. */
bool spec_squid(CHAR_DATA *ch)
{
        CHAR_DATA *issuer;

        if (!native_power_ready(ch) || ch->hit <= 0
        || ch->ghost_phase != GHOST_PHASE_NONE
        || IS_AFFECTED(ch, AFF_NON_CORPOREAL)
        || get_ordered_player(ch, &issuer))
                return FALSE;
        if (ch->fighting || is_in_combat(ch))
                return spec_tentacle_grip(ch);
        return spec_fido(ch);
}

/* The viewer needs to see the source; the viewer need not be visible. */
static bool confusing_visual_opponent_unchanged(CHAR_DATA *ch, CHAR_DATA *victim,
    ROOM_INDEX_DATA *room, int source_deaths, int target_deaths, bool needs_eyes)
{
        return action_character_in_room(ch, room, source_deaths)
            && action_character_in_room(victim, room, target_deaths)
            && innate_spell_ready(ch) && native_combat_opponent(ch) == victim
            && (!needs_eyes || (HAS_HEAD(ch) && HAS_EYES(ch)
                && !IS_AFFECTED(ch, AFF_BLIND | AFF_EYE_TRAUMA | AFF_HEAD_TRAUMA)))
            && IS_AWAKE(victim) && HAS_EYES(victim)
            && !IS_AFFECTED(victim, AFF_BLIND | AFF_EYE_TRAUMA)
            && can_see(victim, ch) && !is_mindless(victim)
            && !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
            && !is_affected(victim, gsn_confusion)
            && !IS_AFFECTED(victim, AFF_CONFUSION)
            && !IS_SET(room->room_flags, ROOM_SAFE)
            && !(room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE));
}

static bool confusing_gaze_opponent_unchanged(CHAR_DATA *ch, CHAR_DATA *victim,
    ROOM_INDEX_DATA *room, int source_deaths, int target_deaths)
{
        return confusing_visual_opponent_unchanged(ch, victim, room,
            source_deaths, target_deaths, TRUE);
}

/* Both visual powers use the same short Confusion penalties. */
static void apply_short_confusion(int sn, int level, CHAR_DATA *victim)
{
        AFFECT_DATA af;

        memset(&af, 0, sizeof(af));
        af.type = sn;
        af.duration = URANGE(1, level / 30, 3);
        af.bitvector = AFF_CONFUSION;
        af.location = APPLY_HITROLL;
        af.modifier = -((level / 5) + 1);
        affect_to_char(victim, &af);
        af.location = APPLY_INT;
        af.modifier = -((level / 15) + 1);
        affect_to_char(victim, &af);
        af.location = APPLY_WIS;
        affect_to_char(victim, &af);
}

/* Keep ordinary Confusion's save and penalties, with a short gaze duration. */
static void spell_confusing_gaze(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        ROOM_INDEX_DATA *room = ch->in_room;
        int source_deaths = action_deaths(ch), target_deaths = action_deaths(victim);
        bool saved;

        if (!confusing_gaze_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return;
        saved = saves_resistance_effect(ch, level, victim, skill_table[sn].res_type);
        if (!confusing_gaze_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return;
        if (saved)
        {
                act("You tear your eyes away from $n's confusing gaze.",
                    ch, NULL, victim, TO_VICT);
                return;
        }
        apply_short_confusion(sn, level, victim);
        act("$n's gaze leaves you utterly confused!", ch, NULL, victim, TO_VICT);
}

/* This silent power affects one opponent, never everyone in the room. */
bool spec_confusing_gaze(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        ROOM_INDEX_DATA *room;
        int source_deaths, target_deaths;

        if (!victim || gsn_confusion <= 0)
                return FALSE;
        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        if (!confusing_gaze_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths) || number_percent() > 20)
                return FALSE;
        if (!confusing_gaze_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return TRUE;
        act("You fix $N with your confusing gaze.", ch, NULL, victim, TO_CHAR);
        if (!confusing_gaze_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return TRUE;
        act("$n's strange eyes fix on you.", ch, NULL, victim, TO_VICT);
        if (!confusing_gaze_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return TRUE;
        act("$n fixes $N with a confusing gaze.", ch, NULL, victim, TO_NOTVICT);
        if (confusing_gaze_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                cast_native_spell(spell_confusing_gaze, gsn_confusion,
                    ch->level, ch, victim);
        return TRUE;
}

/* An unsettling shape needs a sighted viewer, rather than eyes of its own. */
static void spell_confusing_presence(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        ROOM_INDEX_DATA *room = ch->in_room;
        int source_deaths = action_deaths(ch), target_deaths = action_deaths(victim);
        bool saved;

        if (!confusing_visual_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths, FALSE))
                return;
        saved = saves_resistance_effect(ch, level, victim, skill_table[sn].res_type);
        if (!confusing_visual_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths, FALSE))
                return;
        if (saved)
        {
                act("You look away before $n's shifting shape can confuse you.",
                    ch, NULL, victim, TO_VICT);
                return;
        }
        apply_short_confusion(sn, level, victim);
        act("$n's shifting shape leaves you utterly confused!", ch, NULL, victim, TO_VICT);
}

bool spec_confusing_presence(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        ROOM_INDEX_DATA *room;
        int source_deaths, target_deaths;

        if (!victim || gsn_confusion <= 0)
                return FALSE;
        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        if (!confusing_visual_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths, FALSE) || number_percent() > 20)
                return FALSE;
        if (!confusing_visual_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths, FALSE))
                return TRUE;
        act("Your shifting shape threatens to confuse $N.", ch, NULL, victim, TO_CHAR);
        if (!confusing_visual_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths, FALSE))
                return TRUE;
        act("$n's shape shifts strangely before your eyes.", ch, NULL, victim, TO_VICT);
        if (!confusing_visual_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths, FALSE))
                return TRUE;
        act("$n's shape shifts strangely before $N.", ch, NULL, victim, TO_NOTVICT);
        if (confusing_visual_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths, FALSE))
                cast_native_spell(spell_confusing_presence, gsn_confusion,
                    ch->level, ch, victim);
        return TRUE;
}

static bool draining_breath_opponent_unchanged(CHAR_DATA *ch, CHAR_DATA *victim,
    ROOM_INDEX_DATA *room, int source_deaths, int target_deaths)
{
        return action_character_in_room(ch, room, source_deaths)
            && action_character_in_room(victim, room, target_deaths)
            && innate_spell_ready(ch) && native_combat_opponent(ch) == victim
            && HAS_HEAD(ch) && !IS_AFFECTED(ch, AFF_HEAD_TRAUMA)
            && !IS_UNDEAD(victim)
            && !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
            && !IS_SET(room->room_flags, ROOM_SAFE)
            && !(room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE));
}

/* Use the existing drain spell so its saves, stacking and cures stay together. */
bool spec_draining_breath(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        ROOM_INDEX_DATA *room;
        int source_deaths, target_deaths;

        if (!victim || gsn_energy_drain <= 0)
                return FALSE;
        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        if (!draining_breath_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths) || number_percent() > 25)
                return FALSE;
        if (!draining_breath_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return TRUE;
        act("You breathe a stream of draining shadow at $N.", ch, NULL, victim, TO_CHAR);
        if (!draining_breath_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return TRUE;
        act("$n breathes a stream of draining shadow at you!", ch, NULL, victim, TO_VICT);
        if (!draining_breath_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                return TRUE;
        act("$n breathes a stream of draining shadow at $N.", ch, NULL, victim, TO_NOTVICT);
        if (draining_breath_opponent_unchanged(ch, victim, room,
                source_deaths, target_deaths))
                cast_native_spell(skill_table[gsn_energy_drain].spell_fun,
                    gsn_energy_drain, ch->level, ch, victim);
        return TRUE;
}

/* Recheck after messages and saves, which may move or change either actor. */
static bool roar_opponent_unchanged(CHAR_DATA *ch, CHAR_DATA *victim,
    ROOM_INDEX_DATA *room, int source_deaths, int target_deaths)
{
        return action_character_in_room(ch, room, source_deaths)
            && action_character_in_room(victim, room, target_deaths)
            && native_combat_opponent(ch) == victim
            && HAS_HEAD(ch) && !IS_AFFECTED(ch, AFF_HEAD_TRAUMA)
            && !is_silenced(ch)
            && !IS_SET(room->room_flags, ROOM_CONE_OF_SILENCE)
            && !IS_SET(room->room_flags, ROOM_SAFE)
            && !(room->area && IS_SET(room->area->area_flags, AREA_FLAG_SAFE))
            && can_hear(victim) && !is_mindless(victim)
            && !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT));
}

/* A roar needs a usable head, not human speech or a visible opponent. */
bool spec_terrifying_roar(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        ROOM_INDEX_DATA *room;
        int source_deaths, target_deaths;
        bool saved;

        if (!victim)
                return FALSE;
        room = ch->in_room;
        source_deaths = action_deaths(ch);
        target_deaths = action_deaths(victim);
        if (!roar_opponent_unchanged(ch, victim, room, source_deaths, target_deaths)
        || number_percent() > 20)
                return FALSE;

        act("You unleash a terrifying roar at $N!", ch, NULL, victim, TO_CHAR);
        if (!roar_opponent_unchanged(ch, victim, room, source_deaths, target_deaths))
                return TRUE;
        act("$n unleashes a terrifying roar at you!", ch, NULL, victim, TO_VICT);
        if (!roar_opponent_unchanged(ch, victim, room, source_deaths, target_deaths))
                return TRUE;
        act("$n unleashes a terrifying roar at $N!", ch, NULL, victim, TO_NOTVICT);
        if (!roar_opponent_unchanged(ch, victim, room, source_deaths, target_deaths))
                return TRUE;

        saved = saves_supernatural_effect(ch, ch->level, victim,
            RES_SONIC | RES_PSYCHIC, SUPERNATURAL_FEAR);
        if (!roar_opponent_unchanged(ch, victim, room, source_deaths, target_deaths))
                return TRUE;
        if (saved)
        {
                act("You withstand $n's roar.", ch, NULL, victim, TO_VICT);
                return TRUE;
        }

        act("Terror grips you at the sound of $n's roar!", ch, NULL, victim, TO_VICT);
        if (roar_opponent_unchanged(ch, victim, room, source_deaths, target_deaths))
        {
                deafen_briefly(victim);
                do_flee(victim, "Fear");
        }
        return TRUE;
}

/* Any horned creature can use this short, physical gore. */
bool spec_horn_gore(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        int sides;
        if (!victim || !HAS_HEAD(ch) || !(ch->body_form & PART_HORNS)
        || IS_AFFECTED(ch, AFF_HEAD_TRAUMA) || !can_see(ch, victim)
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE))
        || get_contact_resistance_result(ch, victim, RES_NONMAGIC | RES_PIERCE)
            == RES_RESULT_IMMUNE || number_percent() > 15)
                return FALSE;
        sides = UMAX(4, (ch->level + 1) / 2);
        WAIT_STATE(ch, PULSE_VIOLENCE);
        act("You drive your horns into $N!", ch, NULL, victim, TO_CHAR);
        act("$n drives $s horns into you!", ch, NULL, victim, TO_VICT);
        act("$n drives $s horns into $N!", ch, NULL, victim, TO_NOTVICT);
        damage_from_object(ch, victim, dice(2, sides), TYPE_HIT + 11, FALSE, NULL);
        return TRUE;
}

/* An armed flind uses the ordinary disarm command and all its protections. */
bool spec_flind(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        OBJ_DATA *weapon = ch ? get_attack_weapon(ch, WEAR_WIELD) : NULL;
        if (!victim || !HAS_ARMS(ch) || IS_AFFECTED(ch, AFF_ARM_TRAUMA)
        || !weapon || weapon->item_type != ITEM_WEAPON || !can_see(ch, victim)
        || IS_SET(ch->in_room->room_flags, ROOM_NO_DROP)
        || get_contact_resistance_result(ch, victim, RES_NONMAGIC) == RES_RESULT_IMMUNE
        || number_percent() > 15)
                return FALSE;
        do_disarm(ch, "");
        return TRUE;
}

/* Feeding stays idle behaviour; a fighting otyugh can briefly seize its prey. */
bool spec_otyugh(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        AFFECT_DATA af;
        if (!native_power_ready(ch) || ch->hit <= 0)
                return FALSE;
        if (!ch->fighting && !is_in_combat(ch))
                return spec_fido(ch);
        victim = native_combat_opponent(ch);
        if (!victim || !ch->target_id || !HAS_ARMS(ch)
        || !(ch->body_form & PART_TENTACLES) || IS_AFFECTED(ch, AFF_ARM_TRAUMA)
        || !can_see(ch, victim) || IS_HUGE(victim)
        || IS_AFFECTED(victim, AFF_HOLD) || is_affected(victim, gsn_tentacle_grip)
        || get_contact_resistance_result(ch, victim, RES_NONMAGIC | RES_HOLD)
            == RES_RESULT_IMMUNE || number_percent() > 25)
                return FALSE;
        if (saves_resistance_effect(ch, ch->level, victim, RES_NONMAGIC | RES_HOLD))
                return TRUE;
        memset(&af, 0, sizeof(af));
        af.type = gsn_tentacle_grip;
        af.duration = 0;
        af.location = APPLY_NONE;
        af.bitvector = AFF_HOLD;
        affect_to_char_source(victim, &af, AFFECT_SOURCE_CREATURE, ch->target_id);
        act("$n's tentacles close around you!", ch, NULL, victim, TO_VICT);
        act("Your tentacles close around $N!", ch, NULL, victim, TO_CHAR);
        return TRUE;
}

/* This innate slowing power needs an opponent, not a voice or spellbook. */
bool spec_cast_slow(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);

        if (!victim || gsn_slow < 0 || gsn_slow >= MAX_SKILL
        ||  !can_see(ch, victim)
        ||  is_affected(victim, gsn_slow) || IS_AFFECTED(victim, AFF_SLOW)
        ||  get_contact_resistance_result(ch, victim, RES_MAGIC) == RES_RESULT_IMMUNE
        ||  number_percent() > 50)
                return FALSE;

        cast_native_spell(spell_slow, gsn_slow, ch->level, ch, victim);
        return TRUE;
}

/* These eyes need a usable head and sight, but neither hands nor a voice. */
static bool native_eye_ready(CHAR_DATA *ch, CHAR_DATA *victim)
{
        return victim && HAS_HEAD(ch) && HAS_EYES(ch) && can_see(ch, victim)
            && !IS_AFFECTED(ch, AFF_BLIND | AFF_EYE_TRAUMA | AFF_HEAD_TRAUMA)
            && get_contact_resistance_result(ch, victim, RES_MAGIC) != RES_RESULT_IMMUNE;
}

static bool native_charm_target(CHAR_DATA *ch, CHAR_DATA *victim)
{
        return victim && IS_NPC(victim) && !is_mindless(victim)
            && !IS_SET(victim->act, ACT_OBJECT | ACT_NOCHARM | ACT_BANKER | ACT_CLAN_GUARD)
            && !IS_AFFECTED(victim, AFF_CHARM) && ch->level >= victim->level
            && ch->mount != victim && !victim->rider
            && mob_interacts_players(victim) && !mob_is_quest_target(victim);
}

bool spec_beholder(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        int rays[6], count = 0, sn;
        if (!native_eye_ready(ch, victim) || number_percent() > 50)
                return FALSE;
        if (!is_affected(victim, gsn_slow) && !IS_AFFECTED(victim, AFF_SLOW))
                rays[count++] = gsn_slow;
        if (!is_mindless(victim) && !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT)))
                rays[count++] = gsn_fear;
        if (!IS_AFFECTED(victim, AFF_SLEEP)
        && get_resistance_result(victim, RES_MAGIC | RES_SLEEP) != RES_RESULT_IMMUNE)
                rays[count++] = gsn_sleep;
        rays[count++] = gsn_cause_serious;
        if (native_charm_target(ch, victim))
                rays[count++] = gsn_charm_person;
        rays[count++] = gsn_unmaking_ray;
        sn = rays[number_range(0, count - 1)];
        act("One of $n's eyestalks flashes towards $N!", ch, NULL, victim, TO_NOTVICT);
        act("One of $n's eyestalks flashes towards you!", ch, NULL, victim, TO_VICT);
        cast_native_spell(sn == gsn_unmaking_ray ? spell_unmaking_ray : skill_table[sn].spell_fun,
            sn, ch->level, ch, victim);
        return TRUE;
}

static bool lamia_touch_target(CHAR_DATA *ch, CHAR_DATA *victim)
{
        return HAS_ARMS(ch) && !IS_AFFECTED(ch, AFF_ARM_TRAUMA)
            && !is_mindless(victim) && !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
            && get_curr_wis(victim) > 3
            && get_contact_resistance_result(ch, victim, RES_MAGIC) != RES_RESULT_IMMUNE
            && get_contact_resistance_result(ch, victim, RES_NONMAGIC | RES_CHARM)
                != RES_RESULT_IMMUNE;
}

static void lamia_wisdom_touch(int sn, int level, CHAR_DATA *ch, void *vo)
{
        CHAR_DATA *victim = (CHAR_DATA *)vo;
        AFFECT_DATA *old = NULL, af;
        int drain = 0;
        if (!lamia_touch_target(ch, victim))
                return;
        for (old = victim->affected; old; old = old->next)
                if (!old->deleted && old->type == sn && old->location == APPLY_WIS)
                {
                        drain = UMAX(drain, -old->modifier);
                        break;
                }
        if (drain >= 3 || saves_supernatural_effect(ch, level, victim,
            RES_MAGIC | RES_CHARM, SUPERNATURAL_CONTROL))
                return;
        memset(&af, 0, sizeof(af));
        af.type = sn;
        af.duration = 4;
        af.location = APPLY_WIS;
        af.modifier = -(drain + 1);
        if (old)
                affect_remove(victim, old);
        affect_to_char(victim, &af);
        act("$n's touch clouds your judgement.", ch, NULL, victim, TO_VICT);
        act("Your touch clouds $N's judgement.", ch, NULL, victim, TO_CHAR);
}

bool spec_lamia(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        AFFECT_DATA *af;
        int choices[3], count = 0, sn, drain = 0;
        if (!victim || !HAS_HEAD(ch) || !CAN_SPEAK(ch)
        || IS_AFFECTED(ch, AFF_HEAD_TRAUMA)
        || !can_see(ch, victim))
                return FALSE;
        for (af = victim->affected; af; af = af->next)
                if (!af->deleted && af->type == gsn_lamia_touch)
                        drain = UMAX(drain, -af->modifier);
        if (drain < 3 && lamia_touch_target(ch, victim))
                choices[count++] = gsn_lamia_touch;
        if (!is_affected(ch, gsn_displacement))
                choices[count++] = gsn_displacement;
        if (native_charm_target(ch, victim)
        && get_contact_resistance_result(ch, victim, RES_MAGIC) != RES_RESULT_IMMUNE)
                choices[count++] = gsn_charm_person;
        if (!count || number_percent() > 25)
                return FALSE;
        sn = choices[number_range(0, count - 1)];
        cast_native_spell(sn == gsn_lamia_touch ? lamia_wisdom_touch : skill_table[sn].spell_fun,
            sn, ch->level, ch, sn == gsn_displacement ? ch : victim);
        return TRUE;
}

bool spec_mimic(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        AFFECT_DATA af;
        if (!victim || !ch->target_id || IS_AFFECTED(victim, AFF_HOLD)
        || is_affected(victim, gsn_mimic_glue)
        || get_contact_resistance_result(ch, victim, RES_NONMAGIC | RES_HOLD)
            == RES_RESULT_IMMUNE || number_percent() > 25)
                return FALSE;
        if (saves_resistance_effect(ch, ch->level, victim, RES_NONMAGIC | RES_HOLD))
                return TRUE;
        memset(&af, 0, sizeof(af));
        af.type = gsn_mimic_glue;
        af.duration = 1;
        af.location = APPLY_NONE;
        af.bitvector = AFF_HOLD;
        affect_to_char_source(victim, &af, AFFECT_SOURCE_CREATURE, ch->target_id);
        act("$n's adhesive pseudopod holds you fast!", ch, NULL, victim, TO_VICT);
        act("Your adhesive pseudopod holds $N fast!", ch, NULL, victim, TO_CHAR);
        return TRUE;
}

/* Brass dragons breathe dry heat or sleep, rather than lightning or poison. */
bool spec_breath_brass(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        int sn;

        if (!victim || !usable_breath_head(ch))
                return FALSE;

        if (number_bits(1))
        {
                sn = skill_lookup("fire breath");
                if (sn < 0)
                        return FALSE;
                act("$n breathes a cloud of scorching desert heat at $N!",
                    ch, NULL, victim, TO_NOTVICT);
                act("$n breathes a cloud of scorching desert heat at you!",
                    ch, NULL, victim, TO_VICT);
                act("You breathe scorching desert heat at $N!",
                    ch, NULL, victim, TO_CHAR);
        }
        else
        {
                if (IS_AFFECTED(victim, AFF_SLEEP))
                        return FALSE;
                sn = gsn_sleep;
                act("$n breathes a drowsy haze over $N!",
                    ch, NULL, victim, TO_NOTVICT);
                act("$n breathes a drowsy haze over you!",
                    ch, NULL, victim, TO_VICT);
                act("You breathe a drowsy haze over $N!",
                    ch, NULL, victim, TO_CHAR);
        }

        if (sn < 0 || sn >= MAX_SKILL || !skill_table[sn].spell_fun)
                return FALSE;
        cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, victim);
        return TRUE;
}

/* A venomous bite can briefly paralyse, without a second physical hit. */
bool spec_paralysing_bite(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        AFFECT_DATA af;

        if (!victim || !can_be_poisoned(victim) || !usable_breath_head(ch)
        || !(ch->body_form & PART_FANGS)
        || !(mob_usable_attack_parts(ch) & PART_FANGS)
        || IS_AFFECTED(victim, AFF_NON_CORPOREAL | AFF_HOLD)
        || is_affected(victim, gsn_paralysis))
                return FALSE;

        act("$n sinks $s venomous fangs into $N!", ch, NULL, victim, TO_NOTVICT);
        act("$n sinks $s venomous fangs into you!", ch, NULL, victim, TO_VICT);
        act("You sink your venomous fangs into $N!", ch, NULL, victim, TO_CHAR);
        if (saves_resistance_effect(ch, ch->level, victim,
                                   RES_POISON | RES_PARALYSIS))
                return TRUE;

        memset(&af, 0, sizeof(af));
        af.type = gsn_paralysis;
        af.duration = 1;
        af.location = APPLY_NONE;
        af.bitvector = AFF_HOLD;
        affect_to_char(victim, &af);
        act("$N goes rigid as the venom takes hold.", ch, NULL, victim, TO_NOTVICT);
        send_to_char("Your muscles lock as the venom takes hold!\n\r", victim);
        return TRUE;
}

/* These spores cause the ordinary confusion penalties, after a poison save. */
bool spec_myconid_spores(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        AFFECT_DATA af;

        if (!victim || !can_be_poisoned(victim) || !usable_breath_head(ch)
        || IS_AFFECTED(victim, AFF_NON_CORPOREAL | AFF_CONFUSION)
        || is_affected(victim, gsn_confusion) || is_mindless(victim)
        || (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        || number_bits(2))
                return FALSE;

        act("$n releases a cloud of shimmering spores around $N!",
            ch, NULL, victim, TO_NOTVICT);
        act("$n releases a cloud of shimmering spores around you!",
            ch, NULL, victim, TO_VICT);
        act("You release shimmering spores around $N!", ch, NULL, victim, TO_CHAR);
        if (saves_resistance_effect(ch, ch->level, victim, RES_POISON))
                return TRUE;

        memset(&af, 0, sizeof(af));
        af.type = gsn_confusion;
        af.duration = 1;
        af.bitvector = AFF_CONFUSION;
        af.location = APPLY_HITROLL;
        af.modifier = -((ch->level / 5) + 1);
        affect_to_char(victim, &af);
        af.location = APPLY_INT;
        af.modifier = -((ch->level / 15) + 1);
        affect_to_char(victim, &af);
        af.location = APPLY_WIS;
        affect_to_char(victim, &af);
        send_to_char("The world twists into strange shapes around you.\n\r", victim);
        return TRUE;
}

/* A central maw can engulf prey without pretending it has a head. */
bool spec_engulf(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        CHAR_DATA *inside;

        if (!victim || !HAS_ARMS(ch) || !(ch->body_form & PART_GUTS)
        || IS_AFFECTED(ch, AFF_ARM_TRAUMA | AFF_TORSO_TRAUMA)
        || IS_AFFECTED(victim, AFF_NON_CORPOREAL | AFF_SWALLOWED)
        || IS_HUGE(victim) || victim->inside)
                return FALSE;

        for (inside = char_list; inside; inside = inside->next)
                if (!inside->deleted && inside->inside == ch)
                        return FALSE;

        if (number_percent() > 15)
                return FALSE;
        do_swallow(ch, "");
        return TRUE;
}

/* Spit irritates the eyes; it does not deal the Blindness spell's damage. */
bool spec_camel_spit(CHAR_DATA *ch)
{
        CHAR_DATA *victim = native_combat_opponent(ch);
        AFFECT_DATA af;

        if (!victim || !usable_breath_head(ch)
        || IS_AFFECTED(victim, AFF_NON_CORPOREAL | AFF_BLIND)
        || (IS_NPC(victim) && !HAS_EYES(victim)) || number_bits(2))
                return FALSE;

        act("$n spits into $N's face!", ch, NULL, victim, TO_NOTVICT);
        act("$n spits into your face!", ch, NULL, victim, TO_VICT);
        act("You spit into $N's face!", ch, NULL, victim, TO_CHAR);
        if (saves_spell(ch, ch->level, victim))
                return TRUE;

        memset(&af, 0, sizeof(af));
        af.type = gsn_blindness;
        af.duration = 1;
        af.location = APPLY_HITROLL;
        af.modifier = -4;
        af.bitvector = AFF_BLIND;
        affect_to_char(victim, &af);
        send_to_char("You blink helplessly as the spit stings your eyes!\n\r", victim);
        return TRUE;
}


/* Keep the authored lightning attack, but discharge it from a usable tail. */
bool spec_electric_eel(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int sn;

        if (!native_power_ready(ch) || ch->hit <= 0
        || !HAS_TAIL(ch) || IS_AFFECTED(ch, AFF_TAIL_TRAUMA)
        || IS_SET(ch->act, ACT_NO_FIGHT)
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE)))
                return FALSE;

        /* Match the old breath's one-in-four choice among its attackers. */
        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
                if (!victim->deleted && victim != ch && victim->hit > 0
                && victim->position != POS_DEAD && victim->fighting == ch
                && !number_bits(2))
                        break;
        if (!victim || is_safe(ch, victim))
                return FALSE;
        sn = skill_lookup("lightning breath");
        if (sn < 0)
                return FALSE;
        act("Electricity crackles along $n's body and leaps towards $N!",
            ch, NULL, victim, TO_ROOM);
        cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, victim);
        return TRUE;
}

/* A helpful priest fights as a cleric, then returns to helping visitors. */
bool spec_cleric_adept(CHAR_DATA *ch)
{
        if (!native_power_ready(ch) || ch->hit <= 0)
                return FALSE;

        if (is_in_combat(ch))
        {
                if (IS_SET(ch->act, ACT_NO_FIGHT)
                ||  IS_SET(ch->in_room->room_flags, ROOM_SAFE))
                        return FALSE;
                return spec_cast_cleric(ch);
        }

        return spec_cast_adept(ch);
}

/* A psionic thief answers a fight before tending to tricks or purses. */
bool spec_psionic_thief(CHAR_DATA *ch)
{
        int sn;

        if (!native_power_ready(ch) || ch->hit <= 0)
                return FALSE;

        if (is_in_combat(ch))
                return spec_cast_psionicist(ch);

        if (!IS_AFFECTED(ch, AFF_INVISIBLE))
        {
                sn = skill_lookup("invis");
                if (sn < 0)
                        return FALSE;
                /* Some attacks reveal an NPC without clearing its raw provider. */
                affect_strip_raw_bit(ch, AFF_INVISIBLE);
                cast_native_spell(spell_invis, sn, ch->level, ch, ch);
                return IS_AFFECTED(ch, AFF_INVISIBLE) != 0;
        }

        return spec_thief(ch);
}

/* A hug is a crushing attack, not a hold or a stun. */
bool spec_bear(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int hug_dice;

        if (!native_power_ready(ch) || ch->hit <= 0
        || !HAS_LEGS(ch) || !(ch->body_form & PART_FORELEGS)
        || IS_AFFECTED(ch, AFF_LEG_TRAUMA))
                return FALSE;

        victim = ch->fighting;
        if (!victim || victim->deleted || victim->in_room != ch->in_room
        || victim->hit <= 0 || victim->position == POS_DEAD
        || is_safe(ch, victim) || number_percent() > 15)
                return FALSE;

        WAIT_STATE(ch, PULSE_VIOLENCE);
        act("You catch $N in a crushing hug!", ch, NULL, victim, TO_CHAR);
        act("$n catches you in a crushing hug!", ch, NULL, victim, TO_VICT);
        act("$n catches $N in a crushing hug!", ch, NULL, victim, TO_NOTVICT);
        /* Unclassified users keep the original two dice. */
        hug_dice = creature_trait_value(ch, CREATURE_TRAIT_BEAR_HUG_DICE);
        if (hug_dice <= 0)
                hug_dice = 2;
        damage_with_resistance_types(ch, victim, dice(URANGE(1, hug_dice, 100), 6),
                                     TYPE_HIT + 8, FALSE, RES_BLUNT | RES_NONMAGIC);
        return TRUE;
}

/* A trunk blow is physical contact, without a hold, stun or throw. */
bool spec_elephant(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!native_power_ready(ch) || ch->hit <= 0
        || IS_SET(ch->act, ACT_NO_FIGHT)
        || !(ch->body_form & PART_TRUNK) || !usable_breath_head(ch))
                return FALSE;

        /* Scripted NPC fights use the same safety decision as normal combat. */
        victim = ch->fighting;
        if (!victim || victim == ch || victim->deleted || victim->hit <= 0
        || victim->position == POS_DEAD || victim->in_room != ch->in_room
        || victim->size < CHAR_SIZE_SMALL || victim->size > CHAR_SIZE_MEDIUM
        || IS_HUGE(victim) || is_safe(ch, victim) || number_percent() > 15)
                return FALSE;

        WAIT_STATE(ch, PULSE_VIOLENCE);
        act("You strike $N with your trunk!", ch, NULL, victim, TO_CHAR);
        act("$n strikes you with $s trunk!", ch, NULL, victim, TO_VICT);
        act("$n strikes $N with $s trunk!", ch, NULL, victim, TO_NOTVICT);
        /* NULL means no weapon: keep normal blunt/nonmagic contact and phasing. */
        damage_from_object(ch, victim, dice(2, 6), TYPE_HIT + 8, FALSE, NULL);
        return TRUE;
}

/* A short crushing action, without changing the player Coil system. */
bool spec_constrictor(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        int sides;

        if (!native_power_ready(ch) || ch->hit <= 0
        || IS_SET(ch->act, ACT_NO_FIGHT)
        || IS_SET(ch->in_room->room_flags, ROOM_SAFE)
        || (ch->in_room->area
            && IS_SET(ch->in_room->area->area_flags, AREA_FLAG_SAFE))
        || !usable_breath_head(ch) || !HAS_TAIL(ch)
        || IS_AFFECTED(ch, AFF_TAIL_TRAUMA))
                return FALSE;

        victim = ch->fighting;
        if (!victim || victim == ch || victim->deleted || victim->hit <= 0
        || victim->position == POS_DEAD || victim->in_room != ch->in_room
        || victim->size < CHAR_SIZE_SMALL || victim->size > CHAR_SIZE_MEDIUM
        || IS_HUGE(victim) || is_safe(ch, victim) || number_percent() > 15)
                return FALSE;

        WAIT_STATE(ch, PULSE_VIOLENCE);
        act("You briefly tighten your coils around $N!", ch, NULL, victim, TO_CHAR);
        act("$n briefly tightens $s coils around you!", ch, NULL, victim, TO_VICT);
        act("$n briefly tightens $s coils around $N!", ch, NULL, victim, TO_NOTVICT);
        /* Two dice grow with this creature's level: 2d6 at levels 11 and 12. */
        sides = UMAX(1, (ch->level + 1) / 2);
        damage_from_object(ch, victim, dice(2, sides), TYPE_HIT + 8, FALSE, NULL);
        return TRUE;
}

/* An elven dog can bowl over a grounded opponent with its forepaws. */
bool spec_cooshee(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!native_power_ready(ch) || ch->hit <= 0
        || !HAS_LEGS(ch) || !(ch->body_form & PART_FORELEGS)
        || !(ch->body_form & PART_PAWS)
        || IS_AFFECTED(ch, AFF_LEG_TRAUMA)
        || IS_AFFECTED(ch, AFF_BLIND)
        || IS_AFFECTED(ch, AFF_FLYING)
        || IS_AFFECTED(ch, AFF_NON_CORPOREAL)
        || ch->mount)
                return FALSE;

        victim = ch->fighting;
        if (!victim || victim == ch || victim->deleted
        || victim->in_room != ch->in_room || victim->hit <= 0
        || victim->position < POS_FIGHTING
        || !HAS_LEGS(victim)
        || (victim->body_form & (PART_3_LEGS | PART_4_LEGS | PART_MANY_LEGS))
        || victim->size < CHAR_SIZE_SMALL || victim->size > CHAR_SIZE_MEDIUM
        || IS_HUGE(victim) || victim->mount
        || IS_AFFECTED(victim, AFF_FLYING)
        || IS_AFFECTED(victim, AFF_PRONE)
        || IS_AFFECTED(victim, AFF_NON_CORPOREAL)
        || (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        || (IS_NPC(victim) && IS_SET(victim->act, ACT_INVULNERABLE))
        || ch->in_room->sector_type == SECT_UNDERWATER
        || ch->in_room->sector_type == SECT_WATER_SWIM
        || ch->in_room->sector_type == SECT_WATER_NOSWIM
        || !can_see(ch, victim) || is_safe(ch, victim)
        || get_contact_resistance_result(ch, victim, RES_NONMAGIC | RES_BLUNT)
                == RES_RESULT_IMMUNE
        || number_percent() > 10)
                return FALSE;

        /* Trip supplies the usual prone effect and recovery time. */
        do_trip(ch, "");
        return IS_AFFECTED(victim, AFF_PRONE) != 0;
}

/* A brownie uses a few woodland tricks, rather than a mage's whole spell list. */
bool spec_brownie(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!native_power_ready(ch) || ch->hit <= 0 || !HAS_HEAD(ch)
        ||  !(ch->body_form & PART_BRAINS)
        ||  IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                return FALSE;

        victim = ch->fighting;
        if (!victim)
        {
                /* Respond to an attacker before tending to a missing defence. */
                if (is_in_combat(ch)
                ||  (IS_AFFECTED(ch, AFF_INVISIBLE)
                     && IS_AFFECTED(ch, AFF_PROTECT))
                ||  number_bits(3) != 0)
                        return FALSE;

                if (!IS_AFFECTED(ch, AFF_INVISIBLE))
                {
                        cast_native_spell(spell_invis, gsn_invis, ch->level, ch, ch);
                        return IS_AFFECTED(ch, AFF_INVISIBLE) != 0;
                }

                cast_native_spell(spell_protection, gsn_protection, ch->level, ch, ch);
                return IS_AFFECTED(ch, AFF_PROTECT) != 0;
        }

        if (victim == ch || victim->deleted || victim->in_room != ch->in_room
        ||  victim->hit <= 0 || victim->position == POS_DEAD
        ||  !can_see(ch, victim) || is_safe(ch, victim)
        ||  is_mindless(victim)
        ||  (IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
        ||  is_affected(victim, gsn_confusion)
        ||  IS_AFFECTED(victim, AFF_CONFUSION)
        ||  number_percent() > 15)
                return FALSE;

        /* Confusion supplies its own save, duration and ordinary restrictions. */
        cast_native_spell(spell_confusion, gsn_confusion, ch->level, ch, victim);
        return TRUE;
}

/* Faerie tricks use ordinary DD4 invisibility and confusion rules. */
bool spec_faerie_dragon(CHAR_DATA *ch)
{
        CHAR_DATA *victim;

        if (!native_power_ready(ch) || ch->hit <= 0 || !HAS_HEAD(ch)
        ||  !(ch->body_form & PART_BRAINS)
        ||  IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                return FALSE;

        victim = ch->fighting;
        if (!victim)
        {
                /* Do not hide instead of responding to an existing attacker. */
                if (is_in_combat(ch) || IS_AFFECTED(ch, AFF_INVISIBLE)
                ||  number_bits(3) != 0)
                        return FALSE;

                cast_native_spell(spell_invis, gsn_invis, ch->level, ch, ch);
                return IS_AFFECTED(ch, AFF_INVISIBLE) != 0;
        }

        if (victim == ch || victim->deleted || victim->in_room != ch->in_room
        ||  victim->hit <= 0 || victim->position == POS_DEAD
        ||  !can_see(ch, victim) || is_safe(ch, victim))
                return FALSE;

        if (number_percent() > 15)
                return spec_cast_mage(ch);

        if (!can_be_poisoned(victim) || is_mindless(victim)
        ||  is_affected(victim, gsn_confusion)
        ||  IS_AFFECTED(victim, AFF_CONFUSION))
                return FALSE;

        act("$n breathes a tiny puff of shimmering gas at $N.",
            ch, NULL, victim, TO_NOTVICT);
        act("$n breathes a tiny puff of shimmering gas at you.",
            ch, NULL, victim, TO_VICT);

        /* Confusion makes its own single save and handles duration and cures. */
        cast_native_spell(spell_confusion, gsn_confusion, ch->level, ch, victim);
        return TRUE;
}

bool spec_duergar(CHAR_DATA *ch)
{
        int sn;

        if (!native_power_ready(ch) || ch->fighting
        ||  IS_AFFECTED(ch, AFF_INVISIBLE) || number_bits(3) != 0)
                return FALSE;

        sn = gsn_invis;
        if (sn < 0 || sn >= MAX_SKILL || !skill_table[sn].spell_fun)
                return FALSE;

        cast_native_spell(skill_table[sn].spell_fun, sn, ch->level, ch, ch);
        return IS_AFFECTED(ch, AFF_INVISIBLE) != 0;
}

/* Any suitable creature can use this without inheriting a whale's attacks. */
bool spec_swallow(CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        CHAR_DATA *inside;

        if (!native_power_ready(ch) || !HAS_HEAD(ch)
        ||  IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                return FALSE;

        victim = ch->fighting;
        if (!victim || victim->deleted || victim->in_room != ch->in_room
        ||  victim->hit <= 0 || victim->position == POS_DEAD
        ||  IS_HUGE(victim) || victim->inside
        ||  IS_AFFECTED(victim, AFF_SWALLOWED))
                return FALSE;

        /* Let the current meal go before trying to swallow someone else. */
        for (inside = char_list; inside; inside = inside->next)
                if (!inside->deleted && inside->inside == ch)
                        return FALSE;

        if (number_percent() > 15)
                return FALSE;

        /* An empty argument keeps the skill on this exact fighting target. */
        do_swallow(ch, "");
        return TRUE;
}

bool spec_large_whale( CHAR_DATA *ch )
{
        /* A large whale big enough to swallow players */
        CHAR_DATA *victim;

        int random;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        random = number_range(0,3);

        switch( random )
        {
            case 0:
                if ( CAN_SPEAK(ch) ) { do_say(ch,"It's slappin' time!"); }
                do_flukeslap(ch, victim->name);
                return TRUE;
            case 1:
                if ( CAN_SPEAK(ch) ) { do_say(ch,"Oh you DO look delicious!"); }
                do_swallow(ch, victim->name);
                return TRUE;
            case 2:
                break;
            default:
                if ( CAN_SPEAK(ch) ) { do_say(ch,"It's slappin' time!"); }
                do_flukeslap(ch, victim->name);
                return TRUE;
        }

        return FALSE;
}

bool spec_kappa( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "fury of nature";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Mmmmm, how's the water?"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = FALSE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                    case  1:

                    case  2:

                    case  3:

                    case  4:
                        min_level = 11;
                        if (is_affected(ch, gsn_inertial_barrier))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"Time to harden up!"); }
                                spell = "inertial barrier";
                                target_self = TRUE;
                                break;
                        }

                    case  5:
                        min_level = 5;
                        if (is_affected(ch, gsn_armor))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"You think the only protection I have is this SHELL?"); }
                                spell = "armor";
                                target_self = TRUE;
                                break;
                        }

                    case  6:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Meet my melon!"); }
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  7:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Like to play a little footsie?"); }
                        do_kick( ch, "");
                        return TRUE;

                    case  8:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Let's take it down to pound town!"); }
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  9:
                        if (helpful_spell_harms_target(gsn_power_heal, ch, ch))
                                return FALSE;

                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"You think you can hurt ME?"); }
                        spell = "power heal";
                        target_self = TRUE;
                        break;

                    case  10:

                    default:
                        min_level = 35;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Great weather we're having, no?"); }
                        spell = "fury of nature";
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (target_self)
                act ("$c clutches at $s chest with $s claws.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c waves $s claws at $N.", ch, NULL, victim, TO_NOTVICT);
                act ("$c waves $s claws at you.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

bool spec_laghathti( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;

        spell = "energy drain";

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = FALSE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                        if (is_affected(victim, gsn_coil))
                        {
                                do_strangle( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  1:
                        if (is_affected(victim, gsn_coil))
                        {
                                do_constrict( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  2:
                        min_level = 11;
                        if (is_affected(victim, gsn_psychic_drain))
                        {
                                break;
                        }
                        else {
                                spell = "psychic drain";
                                break;
                        }

                    case  3:
                        if (is_affected(victim, gsn_coil))
                        {
                                do_constrict( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  4:
                        min_level = 11;
                        if (is_affected(victim, gsn_ego_whip))
                        {
                                break;
                        }
                        else {
                                spell = "ego whip";
                                break;
                        }

                    case  5:
                        if (is_affected(victim, gsn_coil))
                        {
                                do_strangle( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  6:
                        if (!is_affected(victim, gsn_coil))
                        {
                                do_coil( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  7:
                        if (!is_affected(victim, gsn_coil))
                        {
                                do_coil( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  8:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  9:
                        min_level = 25;
                        if (is_affected(victim, gsn_feeblemind))
                        {
                                break;
                        }
                        else {
                                spell = "feeblemind";
                                break;
                        }

                    case  10:

                    default:
                        min_level = 35;
                        spell = "energy drain";
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (!target_self && spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        if (target_self)
                act ("$c strokes $mself with $s hideous tentacles.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c waves $s hideous tentacles at $N.", ch, NULL, victim, TO_NOTVICT);
                act ("$c waves $s hideous tentacles at you.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

bool spec_superwimpy( CHAR_DATA *ch )
{
        /* For cowardly magic-using mobs that just want to be left ALONE */

        CHAR_DATA *victim;
        EXIT_DATA *pexit;
        char       *spell;
        int        sn;
        bool       target_self;
        char       buf[MAX_STRING_LENGTH];
        int        door;
        int        i;
        bool       stopped_fight;

        door    = 0;
        spell   = "fear";
        stopped_fight = FALSE;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = FALSE;

                switch ( number_range (1, 6) )
                {
                    case  1:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Just go HOME, you bully!"); }
                        do_recall(victim, "");
                        return TRUE;

                    case  2:
                        min_level = 1;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Get out of here!  Shoo!"); }
                        spell = "fear";
                        break;

                    case  3:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Just STOP!"); }
                        stop_fighting( ch, TRUE );
                        stopped_fight = TRUE;
                        for (i = 0;i <=3; i++)
                        {
                                door = number_door();
                                if ( (door <= 5)
                                && (pexit = ch->in_room->exit[door])
                                && pexit->to_room
                                && !IS_SET(pexit->exit_info, EX_CLOSED)
                                && !IS_SET(pexit->to_room->room_flags, ROOM_NO_MOB)
                                && (stopped_fight == TRUE))
                                {
                                        move_char(ch, door);
                                        stopped_fight = FALSE;
                                }
                        }

                        stopped_fight = FALSE;
                        return TRUE;

                    case  4:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "You can't hurt what you can't see!"); }
                        do_bomb( ch, victim->name);
                        return TRUE;

                    case  5:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Leave me alone!  I didn't do anything!"); }
                        do_flee( ch, "");
                        return TRUE;

                    default:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Leave me alone!  Stop hurting me!"); }
                        do_flee( ch, "");
                        return TRUE;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

bool spec_uzollru( CHAR_DATA *ch )
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;

        spell = "poison";

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = FALSE;

                switch ( number_range (0, 9) )
                {
                    case  0:
                        if (is_affected(victim, gsn_coil))
                        {
                                act( "You attempt to pull your tentacles tight about the neck of $N!",  ch, NULL, victim, TO_CHAR  );
                                act( "$n attempts to pull $s tentacles tight about your neck!", ch, NULL, victim, TO_VICT  );
                                act( "$n attempts to pull $s tentacles tight about the neck of $N!",  ch, NULL, victim, TO_NOTVICT );
                                do_strangle( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  1:
                        if (is_affected(victim, gsn_coil))
                        {
                                act( "You tighten your tentacles around $N!",  ch, NULL, victim, TO_CHAR  );
                                act( "$n tightens the grip of $s tentacles on you!", ch, NULL, victim, TO_VICT  );
                                act( "$n tightens the grip of $s tentacles on $N!",  ch, NULL, victim, TO_NOTVICT );
                                do_constrict( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  2:
                        min_level = 1;
                        act( "Your tentacles burrow into $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n's tentacles burrow into you...", ch, NULL, victim, TO_VICT  );
                        act( "$n's tentacles burrow into $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        one_hit(ch, victim, gsn_suck, FALSE);
                        one_hit(ch, victim, gsn_suck, FALSE);
                        return TRUE;

                    case  3:
                        if (is_affected(victim, gsn_coil))
                        {
                                act( "You tighten your tentacles around $N!",  ch, NULL, victim, TO_CHAR  );
                                act( "$n tightens the grip of $s tentacles on you!", ch, NULL, victim, TO_VICT  );
                                act( "$n tightens the grip of $s tentacles on $N!",  ch, NULL, victim, TO_NOTVICT );
                                do_constrict( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  4:
                        min_level = 1;
                        act( "Your tentacles burrow into $N' flesh!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n's tentacles burrow into your flesh!", ch, NULL, victim, TO_VICT    );
                        act( "$n's tentacles burrow into $N's flesh!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        one_hit(ch, victim, gsn_suck, FALSE);
                        one_hit(ch, victim, gsn_suck, FALSE);
                        return TRUE;

                    case  5:
                        if (is_affected(victim, gsn_coil))
                        {
                                act( "You attempt to pull your tentacles tight about the neck of $N!",  ch, NULL, victim, TO_CHAR  );
                                act( "$n attempts to pull $s tentacles tight about your neck!", ch, NULL, victim, TO_VICT  );
                                act( "$n attempts to pull $s tentacles tight about the neck of $N!",  ch, NULL, victim, TO_NOTVICT );
                                do_strangle( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  6:
                        if (!is_affected(victim, gsn_coil))
                        {
                                act( "You wrap your hideous tentacles around $N!",  ch, NULL, victim, TO_CHAR  );
                                act( "$n wraps $s hideous tentacles around you!", ch, NULL, victim, TO_VICT  );
                                act( "$n wraps $s hideous tentacles around $N!",  ch, NULL, victim, TO_NOTVICT );
                                do_coil( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  7:
                        if (!is_affected(victim, gsn_coil))
                        {
                                act( "You wrap your hideous tentacles around $N!",  ch, NULL, victim, TO_CHAR  );
                                act( "$n wraps $s hideous tentacles around you!", ch, NULL, victim, TO_VICT  );
                                act( "$n wraps $s hideous tentacles around $N!",  ch, NULL, victim, TO_NOTVICT );
                                do_coil( ch, victim->name);
                                return TRUE;
                        }
                        else {
                                return TRUE;
                        }

                    case  8:
                        min_level = 25;
                        if (is_affected(victim, gsn_feeblemind))
                        {
                                break;
                        }
                        else {
                                spell = "feeblemind";
                                break;
                        }

                    default:
                        min_level = 1;
                        spell = "poison";
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (target_self)
                act ("$c strokes $mself with $s hideous tentacles.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c caresses $N with $s hideous tentacles.", ch, NULL, victim, TO_NOTVICT);
                act ("$c caresses you with $s hideous tentacles.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}
/*
 * Owl 1/2/23, for Ota'ar Dar
 */
bool spec_sahuagin_baron (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "haste";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"You cannot defeat me!"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = TRUE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                    case  1:
                        if (!is_affected(ch, gsn_warcry))
                        {
                            if ( CAN_SPEAK(ch) ) { sprintf(buf,"Give me strength!"); }
                            do_warcry( ch, "");
                            return TRUE;
                        }

                    case  2:
                        do_whirlwind( ch, victim->name);
                        return TRUE;

                    case  3:
                        if (is_affected(ch, gsn_berserk))
                                return FALSE;
                        do_berserk(ch, "");
                        return TRUE;

                    case  4:
                        min_level = 11;
                        if (is_affected(ch, gsn_inertial_barrier))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"Your blows shall not harm me!"); }
                                spell = "inertial barrier";
                                target_self = TRUE;
                                break;
                        }

                    case  5:
                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_nausea,  gsn_nausea, ch->level, ch, victim );
                        return TRUE;

                    case  6:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  7:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  8:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  9:
                        if (helpful_spell_harms_target(gsn_power_heal, ch, ch))
                                return FALSE;

                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Fool! I cannot be hurt!"); }
                        spell = "power heal";
                        target_self = TRUE;
                        break;

                    case  10:
                        if (helpful_spell_harms_target(gsn_power_heal, ch, ch))
                                return FALSE;

                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Fool! I cannot be hurt!"); }
                        spell = "power heal";
                        target_self = TRUE;
                        break;

                    default:
                        min_level = 35;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"You cannot compete with me!"); }
                        spell = "haste";
                        target_self = TRUE;
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (target_self)
                act ("$c beats $s chest with $s clawed hands.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c waves $s hideous clawed hands at $N.", ch, NULL, victim, TO_NOTVICT);
                act ("$c waves $s hideous clawed hands at you.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

/*
 * Owl 1/2/23, for Ota'ar Dar
 */
bool spec_sahuagin_prince (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "haste";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"You cannot defeat me!"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = TRUE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                        if (helpful_spell_harms_target(gsn_power_heal, ch, ch))
                                return FALSE;

                        min_level = 25;
                        spell = "power heal";
                        target_self = TRUE;
                        break;

                    case  1:
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Arrrrrrrrrgh!"); }
                        multi_hit(ch, victim, gsn_lunge);
                        return TRUE;

                    case  2:
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"You DARE look upon me?"); }
                        do_dirt_kick(ch, victim->name);
                        return TRUE;

                    case  3:
                        if (is_affected(ch, gsn_berserk))
                                return FALSE;
                        do_berserk(ch, "");
                        return TRUE;

                    case  4:
                        min_level = 11;
                        if (is_affected(ch, gsn_inertial_barrier))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"I laugh at your feeble blowssss!"); }
                                spell = "inertial barrier";
                                target_self = TRUE;
                                break;
                        }

                    case  5:
                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        return TRUE;

                    case  6:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  7:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  8:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  9:
                        if (helpful_spell_harms_target(gsn_power_heal, ch, ch))
                                return FALSE;

                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Fool! I am invulnerable!"); }
                        spell = "power heal";
                        target_self = TRUE;
                        break;

                    case  10:
                        if (helpful_spell_harms_target(gsn_power_heal, ch, ch))
                                return FALSE;

                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"You cannot harm me!"); }
                        spell = "power heal";
                        target_self = TRUE;
                        break;

                    default:
                        min_level = 35;
                        if (is_affected(ch, gsn_haste))
                        {
                                break;
                        }
                        else {
                            if ( CAN_SPEAK(ch) ) { sprintf(buf,"Too slow, fleshling!"); }
                            spell = "haste";
                            target_self = TRUE;
                            break;
                        }
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (target_self)
                act ("$c beats $s massive chest with $s clawed hands.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c waves $s huge clawed hands at $N.", ch, NULL, victim, TO_NOTVICT);
                act ("$c waves $s huge clawed hands at you.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

/* Added all 6 specials below at same time for Ota'ar Dar -- Owl 30/9/23 */

bool spec_sahuagin_infantry (CHAR_DATA *ch)
{
    CHAR_DATA *victim;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        switch( number_bits(3) )
        {
            case 0:
                if ( CAN_SPEAK(ch) ) { do_say(ch,"Down with ssssurface dwellers!"); }
                do_headbutt(ch, victim->name);
                return TRUE;

            case 1:
                if ( CAN_SPEAK(ch) ) { do_say(ch,"ArrrrrrRrr!"); }
                do_headbutt(ch, victim->name);
                return TRUE;

            case  2:
                if ( CAN_SPEAK(ch) ) { do_say(ch, "Headsss up!"); }
                do_flying_headbutt( ch, victim->name);
                return TRUE;

            case  3:
                if ( CAN_SPEAK(ch) ) { do_say(ch, "Foul land dog!"); }
                do_kick( ch, "");
                return TRUE;

            case  4:
                if ( CAN_SPEAK(ch) ) { do_say(ch, "Time to visit the sea bed!"); }
                do_grapple( ch, victim->name);
                return TRUE;

            default:
                if ( CAN_SPEAK(ch) ) { do_say(ch, "Death to all meatlings!"); }
                do_kick( ch, "");
                return TRUE;

        }

        return FALSE;
}

bool spec_sahuagin_cavalry (CHAR_DATA *ch)
{
        /* warriorlike with some knight stuff */
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "flamestrike";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"You dare enter our city?"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = FALSE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                    case  1:

                    case  2:

                    case  3:
                        min_level = 10;
                        if ( CAN_SPEAK(ch) ) { do_say(ch,"Down with ssssurface dwellers!"); }
                        do_headbutt(ch, victim->name);
                        return TRUE;

                    case  4:
                        min_level = 11;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Let's even up the oddsss..."); }
                        spell = "faerie fire";
                        break;

                    case  5:
                        min_level = 15;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"By Sekolah's strength!"); }
                        spell = "flamestrike";
                        break;

                    case  6:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Headsss up!"); }
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  7:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Foul land dog!"); }
                        do_kick( ch, "");
                        return TRUE;

                    case  8:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Time to visit the sea bed!"); }
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  9:
                        min_level = 25;
                        if (is_affected(ch, gsn_inertial_barrier))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"Your blowsss are feeble!"); }
                                spell = "inertial barrier";
                                target_self = TRUE;
                                break;
                        }

                    case  10:

                    default:
                        min_level = 35;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"By Sekolah's strength!"); }
                        spell = "flamestrike";
                        target_self = FALSE;
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (target_self)
                act ("$c punches repeatedly at $s chest.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c clatters $s spear at $N.", ch, NULL, victim, TO_NOTVICT);
                act ("$c clatters $s spear at you.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;
}

bool spec_sahuagin_guard (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        CHAR_DATA *ech;
        char      *crime;
        char       buf [ MAX_STRING_LENGTH ];
        int        max_evil;

        if (!IS_AWAKE(ch))
                return FALSE;

        max_evil = 300;
        ech      = NULL;
        crime    = "";

        if (!ch->fighting)
        {

                for ( victim = ch->in_room->people; victim; victim = victim->next_in_room )
                {
                        if ( victim->deleted )
                                continue;

                        if ( !IS_NPC( victim ) && IS_SET( victim->status, PLR_KILLER ) )
                        {
                                crime = "KILLER";
                                break;
                        }

                        if ( !IS_NPC( victim ) && IS_SET( victim->status, PLR_THIEF))
                        {
                                crime = "THIEF";
                                break;
                        }

                        if ( victim->fighting
                        && victim->fighting != ch
                        && IS_NPC(victim->fighting)
                        && victim->alignment < max_evil
                        && (!IS_NPC(victim) ||
                                (IS_NPC(victim) && victim->pIndexData->vnum != ch->pIndexData->vnum)))
                        {
                                max_evil = victim->alignment;
                                ech      = victim;
                        }
                }

                if ( victim )
                {
                        sprintf( buf, "%s is a %s!  %s must be put to DEATH!",
                                victim->name, crime, victim->name );
                        do_shout( ch, buf );
                        multi_hit( ch, victim, TYPE_UNDEFINED );
                        return TRUE;
                }

                if ( ech )
                {
                        if( CAN_SPEAK(ch))
                        {
                                act( "{Y$c screams, '$C must DIE!'{x", ch, NULL, ech, TO_NOTVICT | TO_HEARING );
                                act( "{Y$c screams, 'You must DIE!'{x", ch, NULL, ech, TO_VICT | TO_HEARING );
                        }
                        else
                        {
                                act( "{Y$c suddenly attacks $C!{x", ch, NULL, ech, TO_NOTVICT );
                                act( "{Y$c suddenly attacks you!{x", ch, NULL, ech, TO_VICT );
                        }

                        multi_hit( ch, ech, TYPE_UNDEFINED );
                        return TRUE;
                }
        }
        else
        {
                victim = ch->fighting;

                if (!victim || number_bits(1))
                        return FALSE;

                switch( number_bits(2) )
                {
                    case 0:
                        if ( CAN_SPEAK(ch) ) { do_say(ch,"Down with ssssurface dwellers!"); }
                        do_headbutt(ch, victim->name);
                        return TRUE;

                    case 1:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "I will end you, landwalker!!"); }
                        do_smash( ch, victim->name);
                        return TRUE;

                    default:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Death to all meatlings!"); }
                        do_kick( ch, "");
                        return TRUE;

                }

        }

        return FALSE;
}

bool spec_sahuagin_cleric (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;

                switch ( number_bits( 4 ) )
                {
                    case  0: min_level =  0; spell = "blindness";      break;
                    case  1: min_level = 10; spell = "cause serious";  break;
                    case  2: min_level = 20; spell = "earthquake";     break;
                    case  3: min_level = 25; spell = "cause critical"; break;
                    case  4: min_level = 26; spell = "poison";         break;
                    case  5: min_level = 28; spell = "faerie fire";    break;
                    case  6: min_level = 30; spell = "curse";          break;
                    case  7: min_level = 32; spell = "flamestrike";    break;
                    case  8: min_level = 34; spell = "unholy word";    break;
                    case  9: min_level = 36; spell = "wrath of god";   break;
                    case 10: min_level = 38; spell = "harm";           break;
                    default: min_level = 40; spell = "dispel magic";   break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}

bool spec_sahuagin_high_cleric (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char *spell;
        int sn;
        int min_level;
        int random;
        char buf[MAX_STRING_LENGTH];

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                random = number_range(0,7);

                switch (random)
                {
                    case 0:
                        min_level = 1;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Ssssuffer!"); }
                        spell = "curse";
                        break;

                    case 1:
                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "May Sekolah take your eyesss!"); }
                        spell = "blindness";
                        break;

                    case 2:
                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Give me your ssstrength!"); }
                        spell = "dispel magic";
                        break;

                    case 3:
                    case 4:
                        min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Sekolah! RAIN DOWN!"); }
                        spell = "unholy word";
                        break;

                    case 5:
                        min_level = 60;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "I ssssentence you to damnation!"); }
                        spell = "hex";
                        break;

                    default: min_level = 20;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Die, surfacer!"); }
                        spell = "meteor storm";
                }

                if (ch->level >= min_level)
                        break;
        }

        if ((sn = skill_lookup(spell)) < 0)
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        do_say(ch,buf);
        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );

        return TRUE;
}

bool spec_sahuagin_lieutenant (CHAR_DATA *ch)
{
    CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "haste";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Dare you threaten me?"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = TRUE;

                switch ( number_range (0, 8) )
                {
                    case  0:
                    case  1:
                    case  2:
                        min_level = 15;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Feel Sekolah's fire!"); }
                        spell = "flamestrike";
                        target_self = FALSE;
                        break;

                    case  3:
                        if (is_affected(ch, gsn_berserk))
                                return FALSE;
                        do_berserk(ch, "");
                        return TRUE;

                    case  4:
                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        return TRUE;

                    case  5:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  6:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  7:

                    default:
                        min_level = 35;
                        if (is_affected(ch, gsn_haste))
                        {
                                break;
                        }
                        else {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"You will bow to me!"); }
                                spell = "haste";
                                target_self = TRUE;
                                break;
                        }
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (!target_self)
        {
                act ("$c waves $s hideous clawed hands at $N.", ch, NULL, victim, TO_NOTVICT);
                act ("$c waves $s hideous clawed hands at you.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;
}

/*
 * Owl 6/3/23, for Ota'ar Dar / Omu
 */
bool spec_green_grung (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "haste";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Ghi iviah! tshiss iss nnash dlike!"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = TRUE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                    case  1:
                        if (!is_affected(ch, gsn_warcry))
                        {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"I inn sstrrhang!"); }
                                do_warcry( ch, "");
                                return TRUE;
                        }

                    case  2:
                    case  3:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Nnash fhahat vill sharrt ihhai titlah!"); }
                        do_kick( ch, "");
                        return TRUE;

                    case  4:
                    case  5:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        cast_native_spell(spell_paralysis,  gsn_paralysis, ch->level, ch, victim );
                        return TRUE;

                    case  6:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  7:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  8:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  9:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        cast_native_spell(spell_paralysis,  gsn_paralysis, ch->level, ch, victim );
                        return TRUE;

                    case  10:
                        min_level = 35;
                        if (is_affected(ch, gsn_haste))
                                return FALSE;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Grrang irrh fisst!"); }
                        spell = "haste";
                        target_self = TRUE;
                        break;

                    default:
                        min_level = 1;
                        spell = "paralysis";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Sshai vill feel niasseitet!"); }
                        target_self = FALSE;
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (target_self)
                act ("$c slaps at $s chest with $s webbed hands.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c claws at $N with $s green, webbed hands.", ch, NULL, victim, TO_NOTVICT);
                act ("$c claws at you with $s green, webbed hands.", ch, NULL, victim, TO_VICT);
        }

        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

bool spec_red_grung (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char *spell;
        int sn;
        char buf[MAX_STRING_LENGTH];

        if (ch->level < 26)
                return FALSE;

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
                int min_level;
                int random = number_range(0,9);

                switch (random)
                {
                    case 0:
                    case 1:
                        min_level = 25;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Smyth shafaer nomeno..."); }
                        spell = "fireball";
                        break;

                    case 2:
                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Virednith!"); }
                        spell = "firestorm";
                        break;

                    case 3:
                        min_level = 35;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Nomeno geou ti ouith sva shio..."); }
                        spell = "dispel magic";
                        break;

                    case 4:
                        min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Kiwieg dout tobor jedark aurach mojka!"); }
                        spell = "energy drain";
                        break;

                    case 5: min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Si mi keltahk!!"); }
                        spell = "blindness";
                        break;

                    case 6:
                        min_level = 45;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Confn kagh itrewic creol..."); }
                        spell = "acid blast";
                        break;

                    case 7:
                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Origato sia weyog banri wux pazien mrith nugri!"); }
                        spell = "poison";
                        if (!IS_NPC(victim)) {
                            if ( ( victim->pcdata->condition[COND_FULL] > 0 )
                            &&   ( victim->level < LEVEL_HERO ) ) {
                                /* Red grung poison inflicts hunger on opponent*/
                                act ("<173>You feel a sudden pang of hunger...<0>", ch, NULL, victim, TO_VICT);
                                victim->pcdata->condition[COND_FULL] = 0;
                            }
                        }

                        break;

                    default:
                        min_level = 15;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Xsio, wux re vorkin..."); }
                        spell = "prismatic spray";
                }

                if (ch->level >= min_level)
                        break;
        }

        sn = skill_lookup(spell);

        if (!sn)
                return FALSE;

        if (spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        do_say(ch,buf);

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, victim );



        return TRUE;
}

/*
 * Owl 10/8/24, for  Omu
 */
bool spec_blue_grung (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "haste";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Ghi iviah! tshiss iss nnash dlike!"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = TRUE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                    case  1:
                        if (!is_affected(ch, gsn_warcry))
                        {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"Wux tepoha xurwka vi phlita baclax..."); }
                                do_warcry( ch, "");
                                return TRUE;
                        }

                    case  2:
                    case  3:
                        if ( CAN_SPEAK(ch) ) { do_say(ch, "Ahfven nomeno wux vekikar!"); }
                        do_kick( ch, "");
                        return TRUE;

                    case  4:
                    case  5:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        if ( CAN_SPEAK(victim) ) { do_shout(victim, "ArrRrRRrrRRgh!!!"); }
                        cast_native_spell(spell_confusion,  gsn_confusion, ch->level, ch, victim );
                        return TRUE;

                    case  6:
                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Itrewic mojka de ve! Jaka!"); }
                        spell = "nausea";
                        target_self = FALSE;
                        break;

                    case  7:
                        if (helpful_spell_harms_target(gsn_power_heal, ch, ch))
                                return FALSE;

                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Wux geou ti levnim ve!"); }
                        spell = "power heal";
                        target_self = TRUE;
                        break;

                    case  8:
                        if (helpful_spell_harms_target(gsn_power_heal, ch, ch))
                                return FALSE;

                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Wux geou ti levnim ve!"); }
                        spell = "power heal";
                        target_self = TRUE;
                        break;

                    case  9:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        if ( CAN_SPEAK(victim) ) { do_shout(victim, "oOooOooOOoOoOOOo!!!"); }
                        return TRUE;

                    case  10:
                        min_level = 30;
                        if (is_affected(ch, gsn_haste))
                                return FALSE;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Grrang irrh fisst!"); }
                        spell = "haste";
                        target_self = TRUE;
                        break;

                    default:
                        min_level = 30;
                        spell = "confusion";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Sshai vill feel niasseitet!"); }
                        target_self = FALSE;
                        break;
                }

                if ( ch->level >= min_level )
                        break;

        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (target_self)
                act ("$c slaps at $s chest with $s webbed hands.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c claws at $N with $s blue, webbed hands.", ch, NULL, victim, TO_NOTVICT);
                act ("$c claws at you with $s blue, webbed hands.", ch, NULL, victim, TO_VICT);
        }

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

/* For Omu --Owl 9/9/24 */

bool spec_purple_grung (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "haste";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Ghi iviah! tshiss iss nnash dlike!"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = TRUE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                        min_level = 30;
                        spell = "inebriate";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Vulsh bekiw di sia mior!"); }
                        act ("$c rubs $s skin on $N.", ch, NULL, victim, TO_NOTVICT);
                        act ("<129>$c rubs $s foul purple skin on you.<0>", ch, NULL, victim, TO_VICT);
                        target_self = FALSE;
                        break;

                    case  1:
                        if (!is_affected(ch, gsn_warcry))
                        {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"Ekess ve, sia arytiss dastudr!"); }
                                do_warcry( ch, "");
                                return TRUE;
                        }

                    case  2:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  3:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  4:
                        min_level = 30;
                        spell = "nausea";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Kiwieg wer waruira di wer nurilt hakreic..."); }
                        act ("$c rubs $s skin on $N.", ch, NULL, victim, TO_NOTVICT);
                        act ("<129>$c rubs $s foul purple skin on you.<0>", ch, NULL, victim, TO_VICT);
                        target_self = FALSE;
                        break;

                    case  5:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        cast_native_spell(spell_paralysis,  gsn_paralysis, ch->level, ch, victim );
                        if (!IS_NPC(victim)) {
                            if ( ( victim->pcdata->condition[COND_THIRST] > 0 )
                            &&   ( victim->level < LEVEL_HERO ) ) {
                                /* Purple grung poison inflicts thirst on opponent*/
                                act ("<147>You suddenly feel terribly thirsty.<0>", ch, NULL, victim, TO_VICT);
                                victim->pcdata->condition[COND_THIRST] = 0;
                            }
                        }
                        return TRUE;

                    case  6:
                        min_level = 35;
                        if (is_affected(ch, gsn_haste))
                                return FALSE;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Ekess ve, sia arytiss serth!"); }
                        spell = "haste";
                        target_self = TRUE;
                        break;

                    case  7:
                        min_level = 30;
                        spell = "starve";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Thric ewoig for wux!"); }
                        act ("$c rubs $s skin on $N.", ch, NULL, victim, TO_NOTVICT);
                        act ("<129>$c rubs $s foul purple skin on you.<0>", ch, NULL, victim, TO_VICT);
                        target_self = FALSE;
                        break;

                    case  8:
                        min_level = 30;
                        spell = "parch";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Wer okraz aurachic de wux..."); }
                        act ("$c rubs $s skin on $N.", ch, NULL, victim, TO_NOTVICT);
                        act ("<129>$c rubs $s foul purple skin on you.<0>", ch, NULL, victim, TO_VICT);
                        target_self = FALSE;
                        break;

                    case  9:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        cast_native_spell(spell_paralysis,  gsn_paralysis, ch->level, ch, victim );
                        if (!IS_NPC(victim)) {
                            if ( ( victim->pcdata->condition[COND_THIRST] > 0 )
                            &&   ( victim->level < LEVEL_HERO ) ) {
                                /* Purple grung poison inflicts thirst on opponent*/
                                act ("<147>You suddenly feel terribly thirsty.<0>", ch, NULL, victim, TO_VICT);
                                victim->pcdata->condition[COND_THIRST] = 0;
                            }
                        }
                        return TRUE;

                    case  10:
                        min_level = 30;
                        if (is_affected(ch, gsn_haste))
                                return FALSE;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Ekess ve, sia arytiss serth!"); }
                        spell = "haste";
                        target_self = TRUE;
                        break;

                    default:
                        min_level = 30;
                        spell = "confusion";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Tir ti vucot svaklar wux re? Coi ui sia geou."); }
                        act ("$c rubs $s skin on $N.", ch, NULL, victim, TO_NOTVICT);
                        act ("<129>$c rubs $s foul purple skin on you.<0>", ch, NULL, victim, TO_VICT);
                        target_self = FALSE;
                        break;
                }

                if ( ch->level >= min_level )
                        break;

        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (target_self)
                act ("$c slaps at $s chest with $s webbed hands.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c claws at $N with $s purple webbed hands.", ch, NULL, victim, TO_NOTVICT);
                act ("$c claws at you with $s purple, webbed hands.", ch, NULL, victim, TO_VICT);
        }

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

bool spec_orange_grung (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "haste";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Si mi kiri temep for wer likes di wux!"); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = TRUE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  1:
                        if (!is_affected(ch, gsn_warcry))
                        {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"Si mi versel!"); }
                                do_warcry( ch, "");
                                return TRUE;
                        }

                    case  2:
                        do_whirlwind( ch, victim->name);
                        return TRUE;

                    case  3:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  4:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;

                    case  5:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        cast_native_spell(spell_fear,  gsn_fear, ch->level, ch, victim );
                        return TRUE;

                    case  6:
                        if (is_affected(ch, gsn_berserk))
                                return FALSE;
                        do_berserk(ch, "");
                        return TRUE;

                    case  7:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  8:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  9:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        cast_native_spell(spell_fear,  gsn_fear, ch->level, ch, victim );
                        return TRUE;

                    case  10:
                        min_level = 35;
                        if (is_affected(ch, gsn_haste))
                                return FALSE;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Kiri temep for wux!"); }
                        spell = "haste";
                        target_self = TRUE;
                        break;

                    default:
                        min_level = 1;
                        spell = "fear";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"L'gra ve lae wux jalla!"); }
                        target_self = FALSE;
                        break;
                }

                if ( ch->level >= min_level )
                        break;
        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        do_say(ch,buf);

        if (target_self)
                act ("$c slaps at $s chest with $s webbed hands.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c claws at $N with $s orange, webbed hands.", ch, NULL, victim, TO_NOTVICT);
                act ("$c claws at you with $s orange, webbed hands.", ch, NULL, victim, TO_VICT);
        }

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}

bool spec_gold_grung (CHAR_DATA *ch)
{
        CHAR_DATA *victim;
        char      *spell;
        int        sn;
        bool       target_self;
        char buf[MAX_STRING_LENGTH];

        spell = "haste";
        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Wux tepoha xurwka vi phlita baclax..."); }

        for (victim = ch->in_room->people; victim; victim = victim->next_in_room)
        {
                if (victim->deleted)
                        continue;

                if (victim->fighting == ch && !number_bits(1))
                        break;
        }

        if (!victim)
                return FALSE;

        while (1)
        {
            int min_level;
            target_self = TRUE;

                switch ( number_range (0, 11) )
                {
                    case  0:
                        min_level = 35;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Ekik aegra arcanik!"); }
                        spell = "dispel magic";
                        target_self = FALSE;
                        break;

                    case 1:
                        min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf, "Si geou ahfven dout bekiri..."); }
                        spell = "energy drain";
                        target_self = FALSE;
                        break;

                    case 2: min_level = 40;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Dout sidric re sini!"); }
                        spell = "blindness";
                        target_self = FALSE;
                        break;

                    case  3:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  4:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        act ("<220>$c's powerful will overrides your own, forcing you to stop fighting!<0>", ch, NULL, victim, TO_VICT);
                        do_peace(victim, "");
                        return TRUE;

                    case  5:
                        do_grapple( ch, victim->name);
                        return TRUE;

                    case  6:
                        min_level = 30;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Qe jimva..."); }
                        spell = "nausea";
                        target_self = FALSE;
                        break;

                    case  7:
                        min_level = 1;
                        spell = "paralysis";
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Qe mahhn!"); }
                        target_self = FALSE;
                        break;

                    case  8:
                        if (!is_affected(ch, gsn_warcry))
                        {
                                if ( CAN_SPEAK(ch) ) { sprintf(buf,"Ekess ve, sia bafotruhki!"); }
                                do_warcry( ch, "");
                                return TRUE;
                        }

                    case  9:
                        if (!HAS_HEAD(ch) || IS_AFFECTED(ch, AFF_HEAD_TRAUMA))
                                return FALSE;

                        act( "You bite $N!",  ch, NULL, victim, TO_CHAR    );
                        act( "$n bites you!", ch, NULL, victim, TO_VICT    );
                        act( "$n bites $N!",  ch, NULL, victim, TO_NOTVICT );
                        cast_native_spell(spell_poison, gsn_venom, ch->level, ch, victim);
                        act ("<220>$c's powerful will overrides your own, forcing you to stop fighting!<0>", ch, NULL, victim, TO_VICT);
                        do_peace(victim, "");
                        return TRUE;

                    case  10:
                        min_level = 30;
                        if (is_affected(ch, gsn_haste))
                                return FALSE;
                        if ( CAN_SPEAK(ch) ) { sprintf(buf,"Serth!"); }
                        spell = "haste";
                        target_self = TRUE;
                        break;

                    default:
                        do_flying_headbutt( ch, victim->name);
                        return TRUE;
                }

                if ( ch->level >= min_level )
                        break;

        }

        if ( ( sn = skill_lookup( spell ) ) < 0 )
                return FALSE;

        if (!target_self && spell_benefits_undead(sn, victim))
                return try_undead_support_spell(sn, ch);


        do_say(ch,buf);

        if (target_self)
                act ("$c rubs at $s chest with $s webbed hands.", ch, NULL, NULL, TO_ROOM);
        else
        {
                act ("$c rubs $N with $s gold, webbed hands.", ch, NULL, victim, TO_NOTVICT);
                act ("$c rubs you with $s gold, webbed hands.", ch, NULL, victim, TO_VICT);
        }

        if (mispronounced_spell(ch, sn))
                return TRUE;
        cast_native_spell(skill_table[sn].spell_fun,  sn, ch->level, ch, target_self ? ch : victim );

        return TRUE;

}


/* These actions share identity guards, not a new area field or creature flag. */
enum bounded_power_kind
{
        BOUNDED_LURKER_WRAP, BOUNDED_WATER_WRAP,
        BOUNDED_FASCINATION, BOUNDED_SIREN_SONG, BOUNDED_POISON_SPIT, BOUNDED_RETRIEVER_RAY,
        BOUNDED_SLEEP_BITE, BOUNDED_STIFFENING_GAZE, BOUNDED_PARALYSING_GAS,
        BOUNDED_HOLY_TRUMPET, BOUNDED_LULLING_DRONE, BOUNDED_SILVER_BREATH,
        BOUNDED_RUST_ANTENNAE, BOUNDED_RUST_CONTACT, BOUNDED_IRON_GAS,
        BOUNDED_HAND_SQUEEZE, BOUNDED_COPPER_BREATH,
        BOUNDED_BEHIR, BOUNDED_BODAK, BOUNDED_MOUTHER, BOUNDED_CLOAKER,
        BOUNDED_FEAR_FLAME, BOUNDED_EYE_KILLER
};
typedef struct bounded_power_context
{
        CHAR_DATA *source, *victim;
        ROOM_INDEX_DATA *room;
        uint64_t source_id, victim_id;
        unsigned int source_generation, victim_generation;
        int source_deaths, victim_deaths, kind;
} BOUNDED_POWER_CONTEXT;

static bool bounded_power_unchanged(const BOUNDED_POWER_CONTEXT *c)
{
        CHAR_DATA *ch = c->source, *victim = c->victim, *issuer;
        if (!action_character_in_room(ch, c->room, c->source_deaths)
        || !action_character_in_room(victim, c->room, c->victim_deaths)
        || ch->target_id != c->source_id || victim->target_id != c->victim_id
        || ch->bounded_power_generation != c->source_generation
        || victim->bounded_power_generation != c->victim_generation
        || ch->hit <= 0 || victim->hit <= 0 || !native_power_ready(ch)
        || (c->kind == BOUNDED_RUST_CONTACT ? victim->fighting != ch : ch->fighting != victim)
        || ch->position != POS_FIGHTING
        || IS_SET(ch->act, ACT_NO_FIGHT)
        || IS_AFFECTED(ch, AFF_NON_CORPOREAL)
        || ch->ghost_phase != GHOST_PHASE_NONE
        || get_ordered_player(ch, &issuer)
        || IS_SET(c->room->room_flags, ROOM_SAFE)
        || (c->room->area && IS_SET(c->room->area->area_flags, AREA_FLAG_SAFE))
        || is_safe(ch, victim))
                return FALSE;
        if (c->kind != BOUNDED_LURKER_WRAP && c->kind != BOUNDED_SLEEP_BITE
        && c->kind != BOUNDED_PARALYSING_GAS
        && c->kind != BOUNDED_RUST_ANTENNAE && c->kind != BOUNDED_RUST_CONTACT
        && c->kind != BOUNDED_HAND_SQUEEZE && c->kind != BOUNDED_BEHIR
        && !innate_spell_ready(ch))
                return FALSE;
        if (c->kind == BOUNDED_BEHIR)
                return usable_breath_head(ch) && HAS_TAIL(ch);
        if (c->kind == BOUNDED_MOUTHER || c->kind == BOUNDED_CLOAKER)
                return HAS_MOUTH(ch) && !IS_AFFECTED(ch, AFF_HEAD_TRAUMA)
                    && !is_silenced(ch) && !is_affected(ch, gsn_silence)
                    && !IS_SET(c->room->room_flags, ROOM_CONE_OF_SILENCE);
        if (c->kind == BOUNDED_LURKER_WRAP || c->kind == BOUNDED_WATER_WRAP)
        {
                unsigned long types = RES_HOLD
                    | (c->kind == BOUNDED_WATER_WRAP ? RES_MAGIC : RES_NONMAGIC);
                return !IS_HUGE(victim)
                    && get_contact_resistance_result(ch, victim, types) != RES_RESULT_IMMUNE;
        }
        if (c->kind == BOUNDED_POISON_SPIT)
                /* A mimic shapes its mouth from a pseudopod. */
                return (ch->body_form & PART_TENTACLES)
                    && !IS_AFFECTED(ch, AFF_ARM_TRAUMA)
                    && can_be_poisoned(victim)
                    && victim->ghost_phase == GHOST_PHASE_NONE
                    && !IS_AFFECTED(victim, AFF_NON_CORPOREAL | AFF_POISON)
                    && can_see(ch, victim)
                    && get_resistance_result(victim, RES_POISON) != RES_RESULT_IMMUNE;
        if (c->kind == BOUNDED_PARALYSING_GAS)
                /* Body emitters keep working headless; breath users opt in. */
                return (creature_trait_value(ch,
                        CREATURE_TRAIT_PARALYSING_GAS_REQUIRES_HEAD) <= 0
                        || usable_breath_head(ch))
                    && gsn_paralysis > 0 && can_be_poisoned(victim)
                    && !IS_AFFECTED(victim, AFF_NON_CORPOREAL | AFF_HOLD)
                    && victim->ghost_phase == GHOST_PHASE_NONE
                    && !is_affected(victim, gsn_paralysis)
                    && get_resistance_result(victim,
                        RES_POISON | RES_PARALYSIS | RES_HOLD) != RES_RESULT_IMMUNE;
        if (c->kind == BOUNDED_HAND_SQUEEZE)
        {
                unsigned long types = RES_BLUNT | RES_NONMAGIC;
                return (ch->body_form & PART_HANDS) && (ch->body_form & PART_FINGERS)
                    && !IS_AFFECTED(ch, AFF_ARM_TRAUMA)
                    && victim->size >= CHAR_SIZE_SMALL && victim->size <= CHAR_SIZE_MEDIUM
                    && HAS_HEAD(victim) && !IS_HUGE(victim)
                    && victim->ghost_phase == GHOST_PHASE_NONE
                    && !IS_AFFECTED(victim, AFF_NON_CORPOREAL)
                    && get_contact_resistance_result(ch, victim, types) != RES_RESULT_IMMUNE;
        }
        if (c->kind == BOUNDED_RUST_CONTACT)
                return TRUE;
        if (c->kind == BOUNDED_RUST_ANTENNAE)
                return usable_breath_head(ch);
        if (c->kind == BOUNDED_IRON_GAS)
                return usable_breath_head(ch) && can_be_poisoned(victim)
                    && get_resistance_result(victim, RES_MAGIC | RES_POISON) != RES_RESULT_IMMUNE;
        if (c->kind == BOUNDED_SILVER_BREATH
        || c->kind == BOUNDED_COPPER_BREATH)
                return usable_breath_head(ch);
        if (c->kind == BOUNDED_HOLY_TRUMPET
        || c->kind == BOUNDED_SIREN_SONG || c->kind == BOUNDED_LULLING_DRONE)
        {
                if (!usable_breath_head(ch) || is_affected(ch, gsn_silence)
                || is_silenced(ch)
                || IS_SET(c->room->room_flags, ROOM_CONE_OF_SILENCE))
                        return FALSE;
                if (c->kind == BOUNDED_SIREN_SONG)
                        return CAN_SPEAK(ch) && IS_AWAKE(victim)
                            && (victim->body_form & PART_EAR) && can_hear(victim)
                            && !is_mindless(victim)
                            && !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
                            && get_resistance_result(victim, RES_CHARM | RES_PSYCHIC) != RES_RESULT_IMMUNE;
                if (c->kind == BOUNDED_HOLY_TRUMPET)
                        return (ch->body_form & PART_TRUNK)
                            && get_resistance_result(victim,
                                RES_MAGIC | RES_HOLY) != RES_RESULT_IMMUNE;
                return gsn_sleep > 0 && can_hear(victim) && (ch->body_form & PART_WINGS)
                    && IS_AWAKE(victim) && !is_mindless(victim)
                    && !IS_AFFECTED(victim, AFF_SLEEP)
                    && !is_affected(victim, gsn_sleep)
                    && get_resistance_result(victim,
                        RES_MAGIC | RES_SLEEP) != RES_RESULT_IMMUNE;
        }
        if (c->kind == BOUNDED_SLEEP_BITE)
                /* Physical venom needs a reachable body, not speech or sight. */
                return gsn_sleep > 0 && HAS_HEAD(ch)
                    && !IS_AFFECTED(ch, AFF_HEAD_TRAUMA)
                    && IS_SET(ch->body_form, PART_FANGS)
                    && (mob_usable_attack_parts(ch) & PART_FANGS)
                    && can_be_poisoned(victim) && !is_mindless(victim)
                    && victim->ghost_phase == GHOST_PHASE_NONE
                    && !IS_AFFECTED(victim, AFF_SLEEP)
                    && !is_affected(victim, gsn_sleep)
                    && get_contact_resistance_result(ch, victim,
                        RES_NONMAGIC | RES_POISON | RES_SLEEP) != RES_RESULT_IMMUNE;
        if (!HAS_HEAD(ch) || !HAS_EYES(ch)
        || IS_AFFECTED(ch, AFF_BLIND | AFF_EYE_TRAUMA | AFF_HEAD_TRAUMA))
                return FALSE;
        if (c->kind == BOUNDED_FEAR_FLAME || c->kind == BOUNDED_EYE_KILLER)
                return can_see(ch, victim);
        if (c->kind == BOUNDED_BODAK)
                return IS_AWAKE(victim) && HAS_EYES(victim)
                    && !IS_AFFECTED(victim, AFF_BLIND | AFF_EYE_TRAUMA)
                    && can_see(victim, ch);
        if (c->kind == BOUNDED_STIFFENING_GAZE)
                /* A viewer can be invisible and still see the creature's eyes. */
                return gsn_slow > 0 && IS_AWAKE(victim) && HAS_EYES(victim)
                    && !IS_AFFECTED(victim, AFF_BLIND | AFF_EYE_TRAUMA | AFF_NON_CORPOREAL)
                    && victim->ghost_phase == GHOST_PHASE_NONE
                    && has_organic_body(victim) && can_see(victim, ch)
                    && !IS_AFFECTED(victim, AFF_SLOW)
                    && !is_affected(victim, gsn_slow)
                    && get_resistance_result(victim, RES_MAGIC | RES_HOLD) != RES_RESULT_IMMUNE;
        if (c->kind == BOUNDED_FASCINATION)
                /* The viewer must see these eyes; the viewer may be invisible. */
                return IS_AWAKE(victim) && HAS_EYES(victim)
                    && !IS_AFFECTED(victim, AFF_BLIND | AFF_EYE_TRAUMA)
                    && !is_mindless(victim)
                    && !(IS_NPC(victim) && IS_SET(victim->act, ACT_OBJECT))
                    && can_see(victim, ch)
                    && get_resistance_result(victim, RES_CHARM | RES_PSYCHIC) != RES_RESULT_IMMUNE;
        return can_see(ch, victim);
}

static bool begin_bounded_power_for(CHAR_DATA *ch, CHAR_DATA *victim,
                                    int kind, BOUNDED_POWER_CONTEXT *c)
{
        if (!ch || !IS_NPC(ch) || ch->bounded_power_running || !ch->target_id
        || !victim || victim == ch)
                return FALSE;
        memset(c, 0, sizeof(*c));
        c->source = ch;
        c->victim = victim;
        c->room = ch->in_room;
        c->source_id = ch->target_id;
        c->victim_id = victim->target_id;
        c->source_generation = ch->bounded_power_generation;
        c->victim_generation = victim->bounded_power_generation;
        c->source_deaths = action_deaths(ch);
        c->victim_deaths = action_deaths(victim);
        c->kind = kind;
        ch->bounded_power_running = TRUE;
        if (bounded_power_unchanged(c))
                return TRUE;
        ch->bounded_power_running = FALSE;
        return FALSE;
}

static bool begin_bounded_power(CHAR_DATA *ch, int kind, BOUNDED_POWER_CONTEXT *c)
{
        return begin_bounded_power_for(ch, ch ? ch->fighting : NULL, kind, c);
}

static void end_bounded_power(const BOUNDED_POWER_CONTEXT *c)
{
        if (c->source->target_id == c->source_id)
                c->source->bounded_power_running = FALSE;
}

static bool bounded_power_message(const BOUNDED_POWER_CONTEXT *c,
                                 const char *text, int audience)
{
        if (!bounded_power_unchanged(c))
                return FALSE;
        act(text, c->source, NULL, c->victim, audience);
        return bounded_power_unchanged(c);
}

/* Called once per combat pulse, including characters who cannot act. */
void update_bounded_creature_powers(void)
{
        CHAR_DATA *ch;
        for (ch = char_list; ch; ch = ch->next)
        {
                if (ch->behir_breath_cooldown > 0)
                        --ch->behir_breath_cooldown;
                if (ch->fear_flame_cooldown > 0)
                        --ch->fear_flame_cooldown;
                if (ch->eye_killer_cooldown > 0)
                        --ch->eye_killer_cooldown;
                if (ch->rust_corrosion_cooldown > 0)
                        --ch->rust_corrosion_cooldown;
                if (ch->iron_gas_cooldown > 0)
                        --ch->iron_gas_cooldown;
                if (ch->holy_trumpet_cooldown > 0)
                        --ch->holy_trumpet_cooldown;
                if (ch->lulling_drone_cooldown > 0)
                        --ch->lulling_drone_cooldown;
                if (ch->paralysing_gas_cooldown > 0)
                        --ch->paralysing_gas_cooldown;
                if (ch->retriever_ray_cooldown > 0)
                        --ch->retriever_ray_cooldown;
                if (ch->body_wrap_affect && --ch->body_wrap_pulses <= 0)
                        clear_body_wrap(ch);
        }
}

static bool body_wrap_available(const BOUNDED_POWER_CONTEXT *c)
{
        return bounded_power_unchanged(c) && !c->source->body_wrap_target
            && !c->victim->body_wrap_affect
            && !IS_AFFECTED(c->victim, AFF_HOLD)
            && !is_affected(c->victim, gsn_tentacle_grip);
}

static bool body_wrap_still_owned(const BOUNDED_POWER_CONTEXT *c)
{
        AFFECT_DATA *af = c->victim->body_wrap_affect;
        return bounded_power_unchanged(c) && af && !af->deleted
            && c->victim->body_wrap_source == c->source
            && c->source->body_wrap_target == c->victim
            && af->source_type == AFFECT_SOURCE_CREATURE
            && af->source_id == c->source_id && IS_AFFECTED(c->victim, AFF_HOLD);
}

static bool bounded_body_wrap(CHAR_DATA *ch, bool water)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        AFFECT_DATA af;
        bool attempted = FALSE, magic_started = FALSE, saved;
        unsigned long types = RES_HOLD | (water ? RES_MAGIC : RES_NONMAGIC);

        if (gsn_tentacle_grip <= 0
        || !begin_bounded_power(ch, water ? BOUNDED_WATER_WRAP : BOUNDED_LURKER_WRAP, &c))
                return FALSE;
        if (!body_wrap_available(&c) || number_percent() > 25)
                goto done;
        attempted = TRUE;
        if (water)
        {
                begin_magic_activation(&activation, ch);
                magic_started = TRUE;
                if (antimagic_blocks_activation(ch, RES_MAGIC))
                        goto done;
        }
        if (!body_wrap_available(&c))
                goto done;
        saved = saves_resistance_effect(ch, ch->level, c.victim, types);
        if (!body_wrap_available(&c) || saved)
                goto done;

        memset(&af, 0, sizeof(af));
        af.type = gsn_tentacle_grip;
        af.duration = 0; /* The runtime pulse owner, rather than char_update, expires it. */
        af.location = APPLY_NONE;
        af.bitvector = AFF_HOLD;
        affect_to_char_source(c.victim, &af, AFFECT_SOURCE_CREATURE, c.source_id);
        c.victim->body_wrap_affect = c.victim->affected;
        c.victim->body_wrap_source = ch;
        c.victim->body_wrap_source_id = c.source_id;
        c.victim->body_wrap_pulses = 1;
        ch->body_wrap_target = c.victim;

        if (!bounded_power_message(&c, water
                ? "$n's liquid body wraps around you!" : "$n enfolds you in $s broad body!", TO_VICT)
        || !body_wrap_still_owned(&c)
        || !bounded_power_message(&c, water
                ? "Your liquid body wraps around $N!" : "You enfold $N in your broad body!", TO_CHAR)
        || !body_wrap_still_owned(&c)
        || !bounded_power_message(&c, water
                ? "$n's liquid body wraps around $N!" : "$n enfolds $N in $s broad body!", TO_NOTVICT)
        || !body_wrap_still_owned(&c))
                /* A message may cure the hold or change an actor's immunity. */
                if (c.victim->body_wrap_source == ch
                && c.victim->body_wrap_source_id == c.source_id)
                        clear_body_wrap(c.victim);
done:
        if (magic_started)
                end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}

bool spec_lurker_wrap(CHAR_DATA *ch)
{
        return bounded_body_wrap(ch, FALSE);
}

bool spec_water_weird_wrap(CHAR_DATA *ch)
{
        return bounded_body_wrap(ch, TRUE);
}

bool spec_succubus_fascination(CHAR_DATA *ch)
{
        return spec_fascinating_gaze(ch);
}

static bool fascinate_opponent(CHAR_DATA *ch, int kind)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        bool attempted = FALSE, magic_started = FALSE, saved;
        if (!begin_bounded_power(ch, kind, &c))
                return FALSE;
        if (c.victim->wait >= PULSE_VIOLENCE || number_percent() > 25)
                goto done;
        attempted = TRUE;
        begin_magic_activation(&activation, ch);
        magic_started = TRUE;
        if (antimagic_blocks_activation(ch, RES_MAGIC) || !bounded_power_unchanged(&c))
                goto done;
        saved = saves_resistance_effect(ch, ch->level, c.victim, RES_CHARM | RES_PSYCHIC);
        if (!bounded_power_unchanged(&c) || saved)
                goto done;
        if (kind == BOUNDED_SIREN_SONG)
        {
                if (!bounded_power_message(&c, "$n's song fills your mind for a moment.", TO_VICT)
                || !bounded_power_message(&c, "Your song distracts $N.", TO_CHAR)
                || !bounded_power_message(&c, "$N pauses to listen to $n's song.", TO_NOTVICT))
                        goto done;
        }
        else if (!bounded_power_message(&c, "$n fixes you with a fascinating gaze.", TO_VICT)
        || !bounded_power_message(&c, "You fix $N with a fascinating gaze.", TO_CHAR)
        || !bounded_power_message(&c, "$n fixes $N with a fascinating gaze.", TO_NOTVICT))
                goto done;
        WAIT_STATE(c.victim, PULSE_VIOLENCE);
done:
        if (magic_started)
                end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}

bool spec_fascinating_gaze(CHAR_DATA *ch)
{
        return fascinate_opponent(ch, BOUNDED_FASCINATION);
}

bool spec_poison_spit(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;

        if (!begin_bounded_power(ch, BOUNDED_POISON_SPIT, &c))
                return FALSE;
        if (number_percent() > 25)
        {
                end_bounded_power(&c);
                return FALSE;
        }
        begin_magic_activation(&activation, ch);
        if (!antimagic_blocks_activation(ch, RES_POISON)
        && bounded_power_unchanged(&c)
        && bounded_power_message(&c, "$n spits a glob of poison at you!", TO_VICT)
        && bounded_power_message(&c, "You spit a glob of poison at $N.", TO_CHAR)
        && bounded_power_message(&c, "$n spits a glob of poison at $N.", TO_NOTVICT))
                spell_poison(gsn_poison, ch->level, ch, c.victim);
        end_magic_activation(&activation);
        end_bounded_power(&c);
        return TRUE;
}

bool spec_siren_song(CHAR_DATA *ch)
{
        return fascinate_opponent(ch, BOUNDED_SIREN_SONG);
}

bool spec_retriever_rays(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        AFFECT_DATA af;
        bool attempted = FALSE, magic_started = FALSE, saved;
        int ray, sn, dam;
        unsigned long types;
        static const char *const spells[] = {"fireball", "chill touch", "lightning bolt", "slow"};
        static const unsigned long elements[] = {RES_FIRE, RES_COLD, RES_ELECTRICITY, 0};
        if (!ch || ch->retriever_ray_cooldown > 0
        || !begin_bounded_power(ch, BOUNDED_RETRIEVER_RAY, &c))
                return FALSE;
        if (number_percent() > 25)
                goto done;
        attempted = TRUE;
        /* Reserve before any save, antimagic message or nested action. */
        ch->retriever_ray_cooldown = 3;
        ray = number_range(0, 3);
        sn = skill_lookup(spells[ray]);
        if (sn < 0 || sn >= MAX_SKILL || !bounded_power_unchanged(&c))
                goto done;
        types = RES_MAGIC | elements[ray];
        if (ray == 3)
                types |= skill_table[sn].res_type;
        begin_magic_activation(&activation, ch);
        magic_started = TRUE;
        if (antimagic_blocks_activation(ch, RES_MAGIC) || !bounded_power_unchanged(&c))
                goto done;
        if (ray == 3 && (is_affected(c.victim, sn) || IS_AFFECTED(c.victim, AFF_SLOW)))
                goto done;
        saved = saves_resistance_effect(ch, ch->level, c.victim, types);
        if (!bounded_power_unchanged(&c))
                goto done;
        if (!bounded_power_message(&c, "$n's gem eye sends a ray towards you!", TO_VICT)
        || !bounded_power_message(&c, "Your gem eye sends a ray towards $N!", TO_CHAR)
        || !bounded_power_message(&c, "$n's gem eye sends a ray towards $N!", TO_NOTVICT))
                goto done;
        if (ray == 3)
        {
                if (saved || is_affected(c.victim, sn) || IS_AFFECTED(c.victim, AFF_SLOW)
                || get_resistance_result(c.victim, types) == RES_RESULT_IMMUNE)
                        goto done;
                memset(&af, 0, sizeof(af));
                af.type = sn;
                af.duration = 0; /* Ordinary affect expiry at the next long tick. */
                af.location = APPLY_DEX;
                af.modifier = -1;
                af.bitvector = AFF_SLOW;
                affect_to_char(c.victim, &af);
        }
        else
        {
                dam = UMAX(1, ch->level / 2);
                if (saved)
                        dam /= 2;
                /* This is typed ray damage, not the spell's other side effects. */
                damage_with_resistance_types(ch, c.victim, dam, sn, FALSE, types);
        }
done:
        if (magic_started)
                end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}


/* Sleeping venom uses the ordinary Sleep condition, without an extra hit. */
bool spec_homunculus_sleep_bite(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        AFFECT_DATA af;
        bool attempted = FALSE, saved;

        if (!begin_bounded_power(ch, BOUNDED_SLEEP_BITE, &c))
                return FALSE;
        if (number_percent() > 25)
                goto done;
        attempted = TRUE;
        if (!bounded_power_unchanged(&c))
                goto done;
        saved = saves_resistance_effect(ch, ch->level, c.victim,
            RES_POISON | RES_SLEEP);
        if (!bounded_power_unchanged(&c) || saved)
                goto done;
        if (!bounded_power_message(&c, "$n's tiny fangs deliver a sleeping venom!", TO_VICT)
        || !bounded_power_message(&c, "Your bite delivers sleeping venom to $N!", TO_CHAR)
        || !bounded_power_message(&c, "$n bites $N with venomous fangs.", TO_NOTVICT))
                goto done;
        memset(&af, 0, sizeof(af));
        af.type = gsn_sleep;
        af.duration = 0; /* The venom's Sleep restriction ends at the next tick. */
        af.bitvector = AFF_SLEEP;
        affect_to_char(c.victim, &af);
        /* Last: sleeping can dismount, stop combat or cause a fall. */
        force_sleep(c.victim, ch);

done:
        end_bounded_power(&c);
        return attempted;
}

/* This briefly stiffens flesh; it does not turn anyone into a stone object. */
bool spec_basilisk_stiffening_gaze(CHAR_DATA *ch)
{
        return spec_stiffening_gaze(ch);
}

bool spec_stiffening_gaze(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        AFFECT_DATA af;
        bool attempted = FALSE, magic_started = FALSE, saved;

        if (!begin_bounded_power(ch, BOUNDED_STIFFENING_GAZE, &c))
                return FALSE;
        if (number_percent() > 25)
                goto done;
        attempted = TRUE;
        begin_magic_activation(&activation, ch);
        magic_started = TRUE;
        if (antimagic_blocks_activation(ch, RES_MAGIC) || !bounded_power_unchanged(&c))
                goto done;
        saved = saves_resistance_effect(ch, ch->level, c.victim, RES_MAGIC | RES_HOLD);
        if (!bounded_power_unchanged(&c) || saved)
                goto done;
        if (!bounded_power_message(&c, "$n's gaze makes your flesh stiffen!", TO_VICT)
        || !bounded_power_message(&c, "Your gaze makes $N's flesh stiffen!", TO_CHAR)
        || !bounded_power_message(&c, "$n fixes $N with a stiffening gaze.", TO_NOTVICT))
                goto done;
        memset(&af, 0, sizeof(af));
        af.type = gsn_slow;
        af.duration = 0; /* Ordinary Slow expiry and cures still apply. */
        af.location = APPLY_DEX;
        af.modifier = -1;
        af.bitvector = AFF_SLOW;
        affect_to_char(c.victim, &af);

done:
        if (magic_started)
                end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}


/* Silver dragons breathe cold or a brief cloud of paralysis at their foe. */
bool spec_breath_silver(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        AFFECT_DATA af;
        unsigned long types = RES_MAGIC | RES_PARALYSIS | RES_HOLD;
        bool attempted = FALSE, saved;
        int sn;

        if (!begin_bounded_power(ch, BOUNDED_SILVER_BREATH, &c))
                return FALSE;
        begin_magic_activation(&activation, ch);
        if (number_bits(1))
        {
                sn = skill_lookup("frost breath");
                if (sn >= 0 && sn < MAX_SKILL && bounded_power_unchanged(&c))
                {
                        attempted = TRUE;
                        /* The old Frost Breath payload has only an elemental type. */
                        if (!antimagic_blocks_activation(ch, RES_MAGIC)
                        && bounded_power_unchanged(&c))
                                cast_native_spell(spell_frost_breath, sn, ch->level, ch, c.victim);
                }
                goto done;
        }

        if (gsn_paralysis <= 0 || !bounded_power_unchanged(&c)
        || IS_AFFECTED(c.victim, AFF_HOLD)
        || is_affected(c.victim, gsn_paralysis)
        || get_resistance_result(c.victim, types) == RES_RESULT_IMMUNE)
                goto done;
        attempted = TRUE;
        if (antimagic_blocks_activation(ch, types) || !bounded_power_unchanged(&c))
                goto done;
        saved = saves_resistance_effect(ch, ch->level, c.victim, types);
        if (!bounded_power_unchanged(&c)
        || !bounded_power_message(&c, "$n breathes a cloud of paralysing vapour at you!", TO_VICT)
        || !bounded_power_message(&c, "You breathe paralysing vapour at $N!", TO_CHAR)
        || !bounded_power_message(&c, "$n breathes paralysing vapour at $N!", TO_NOTVICT)
        || saved || IS_AFFECTED(c.victim, AFF_HOLD)
        || is_affected(c.victim, gsn_paralysis)
        || get_resistance_result(c.victim, types) == RES_RESULT_IMMUNE)
                goto done;

        memset(&af, 0, sizeof(af));
        af.type = gsn_paralysis;
        af.duration = 0; /* It clears at the next ordinary affect tick. */
        af.location = APPLY_NONE;
        af.bitvector = AFF_HOLD;
        affect_to_char_source(c.victim, &af, AFFECT_SOURCE_CREATURE, c.source_id);
done:
        end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}

/* Copper dragons alternate acid with a short, non-damaging slowing cloud. */
bool spec_breath_copper(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        AFFECT_DATA af;
        unsigned long types = RES_MAGIC | RES_HOLD;
        bool attempted = FALSE, saved;
        int sn;

        if (!begin_bounded_power(ch, BOUNDED_COPPER_BREATH, &c))
                return FALSE;
        begin_magic_activation(&activation, ch);
        if (number_bits(1))
        {
                sn = skill_lookup("acid breath");
                if (sn >= 0 && sn < MAX_SKILL && bounded_power_unchanged(&c))
                {
                        attempted = TRUE;
                        if (!antimagic_blocks_activation(ch, RES_MAGIC)
                        && bounded_power_unchanged(&c))
                                cast_native_spell(spell_acid_breath, sn, ch->level, ch, c.victim);
                }
                goto done;
        }

        if (gsn_slow <= 0 || !bounded_power_unchanged(&c)
        || IS_AFFECTED(c.victim, AFF_SLOW)
        || is_affected(c.victim, gsn_slow)
        || get_resistance_result(c.victim, types) == RES_RESULT_IMMUNE)
                goto done;
        attempted = TRUE;
        if (antimagic_blocks_activation(ch, types) || !bounded_power_unchanged(&c))
                goto done;
        saved = saves_resistance_effect(ch, ch->level, c.victim, types);
        if (!bounded_power_unchanged(&c)
        || !bounded_power_message(&c, "$n breathes a cloud of slowing vapour at you!", TO_VICT)
        || !bounded_power_message(&c, "You breathe slowing vapour at $N!", TO_CHAR)
        || !bounded_power_message(&c, "$n breathes slowing vapour at $N!", TO_NOTVICT)
        || saved || IS_AFFECTED(c.victim, AFF_SLOW)
        || is_affected(c.victim, gsn_slow)
        || get_resistance_result(c.victim, types) == RES_RESULT_IMMUNE)
                goto done;

        /* As with Slow, an existing speed spell is removed first. No damage. */
        if (is_affected(c.victim, gsn_haste))
        {
                affect_strip(c.victim, gsn_haste);
                goto done;
        }
        if (is_affected(c.victim, gsn_quicken))
        {
                affect_strip(c.victim, gsn_quicken);
                goto done;
        }
        memset(&af, 0, sizeof(af));
        af.type = gsn_slow;
        af.duration = 0; /* It clears at the next ordinary affect tick. */
        af.location = APPLY_NONE;
        af.bitvector = AFF_SLOW;
        /* Ordinary Slow ownership keeps its existing cures available. */
        affect_to_char(c.victim, &af);
done:
        end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}

/* Unknown composition stays unknown; a weapon shape alone does not mean metal. */
static bool rustable_equipment(CHAR_DATA *owner, OBJ_DATA *obj)
{
        const char *material;
        if (!owner || !obj || obj->deleted || obj->carried_by != owner
        || obj->wear_loc == WEAR_NONE || obj->owner[0]
        || IS_OBJ_STAT(obj, ITEM_BODY_PART | ITEM_NODROP | ITEM_NOREMOVE
            | ITEM_INVENTORY | ITEM_CURSED)
        || (!IS_NPC(owner) && owner->pcdata
            && owner->pcdata->quest_target_id == obj->target_id))
                return FALSE;
        if (obj->item_type == ITEM_ARMOR)
        {
                if (obj->value[0] <= 0)
                        return FALSE;
        }
        else if (obj->item_type != ITEM_WEAPON
        || (obj->wear_loc != WEAR_WIELD && obj->wear_loc != WEAR_DUAL)
        || obj->value[1] < 1 || obj->value[2] < obj->value[1]
        || obj->value[2] <= 1)
                return FALSE;
        if (IS_OBJ_STAT(obj, ITEM_COLD_IRON))
                return TRUE;
        material = obj->material;
        while (material && *material)
        {
                static const char *ferrous[] = {"iron", "steel", "cold iron", "cold_iron", "stainless steel"};
                const char *separator = strchr(material, '/');
                const char *end = separator ? separator : material + strlen(material);
                size_t i, j, length;
                while (material < end && (*material == ' ' || *material == '\t'))
                        material++;
                while (end > material && (end[-1] == ' ' || end[-1] == '\t'))
                        end--;
                length = (size_t)(end - material);
                for (i = 0; i < sizeof(ferrous) / sizeof(ferrous[0]); i++)
                {
                        if (length != strlen(ferrous[i]))
                                continue;
                        for (j = 0; j < length && LOWER((unsigned char)material[j]) == ferrous[i][j]; j++)
                                ;
                        if (j == length)
                                return TRUE;
                }
                if (!separator)
                        break;
                material = separator + 1;
        }
        return FALSE;
}

static bool rust_object_unchanged(const BOUNDED_POWER_CONTEXT *c,
                                 OBJ_DATA *obj, uint64_t id)
{
        return bounded_power_unchanged(c) && obj && obj->target_id == id
            && rustable_equipment(c->victim, obj);
}

/* Antennae and defensive weapon contact share one round's corrosion budget. */
static bool rust_equipment(const BOUNDED_POWER_CONTEXT *c, OBJ_DATA *obj)
{
        CHAR_DATA *ch = c->source, *owner = c->victim;
        uint64_t id;
        int chance, wear;
        bool saved;
        if (!rust_object_unchanged(c, obj, obj ? obj->target_id : 0)
        || ch->rust_corrosion_cooldown > 0)
                return FALSE;
        id = obj->target_id;
        chance = URANGE(0, creature_trait_value(ch,
            CREATURE_TRAIT_RUST_CONTACT_PERCENT), 100);
        if (chance == 0 || number_percent() > chance
        || !rust_object_unchanged(c, obj, id))
                return FALSE;
        /* Reserve before a save or message can re-enter combat. */
        ch->rust_corrosion_cooldown = 1;
        saved = object_is_magical(obj) && saves_spell(ch, ch->level, owner);
        if (!rust_object_unchanged(c, obj, id))
                return TRUE;
        if (saved)
        {
                ch->rust_corrosion_cooldown = 0;
                return TRUE;
        }
        act("$p corrodes where it touches $n!", ch, obj, owner, TO_VICT);
        if (!rust_object_unchanged(c, obj, id))
                return TRUE;
        act("$p corrodes where it touches $n!", ch, obj, owner, TO_NOTVICT);
        if (!rust_object_unchanged(c, obj, id))
                return TRUE;
        if (obj->item_type == ITEM_ARMOR)
        {
                wear = obj->wear_loc;
                owner->armor += apply_ac(obj, wear);
                --obj->value[0];
                owner->armor -= apply_ac(obj, wear);
        }
        else
        {
                obj->value[1] = UMAX(1, obj->value[1] - 1);
                obj->value[2] = UMAX(1, obj->value[2] - 1);
        }
        obj->cost = 0;
        return TRUE;
}

/* Floating hands briefly squeeze their current opponent's throat. */
bool spec_strangling_hands(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        bool attempted = FALSE;
        int sides;

        if (!begin_bounded_power(ch, BOUNDED_HAND_SQUEEZE, &c))
                return FALSE;
        if (number_percent() > 15 || !bounded_power_unchanged(&c))
                goto done;
        attempted = TRUE;
        if (!bounded_power_message(&c, "You briefly squeeze $N's throat!", TO_CHAR)
        || !bounded_power_message(&c, "$n briefly squeezes your throat!", TO_VICT)
        || !bounded_power_message(&c, "$n briefly squeezes $N's throat!", TO_NOTVICT))
                goto done;

        WAIT_STATE(ch, PULSE_VIOLENCE);
        sides = UMAX(1, (URANGE(1, ch->level, MAX_LEVEL) + 1) / 2);
        damage_from_object(ch, c.victim, dice(2, sides), TYPE_HIT + 8, FALSE, NULL);
done:
        end_bounded_power(&c);
        return attempted;
}

bool spec_rust_monster(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        OBJ_DATA *obj, *chosen = NULL;
        bool attempted = FALSE, saved;
        int count = 0, chance, level, sn, dam;
        if (!ch || ch->rust_corrosion_cooldown > 0
        || !begin_bounded_power(ch, BOUNDED_RUST_ANTENNAE, &c))
                return FALSE;
        if (creature_trait_value(c.victim, CREATURE_TRAIT_RUST_SUSCEPTIBLE) > 0)
        {
                chance = URANGE(0, creature_trait_value(ch,
                    CREATURE_TRAIT_RUST_CONTACT_PERCENT), 100);
                if (chance == 0 || number_percent() > chance || !bounded_power_unchanged(&c))
                        goto done;
                sn = skill_lookup("acid blast");
                if (sn < 0 || sn >= MAX_SKILL)
                        goto done;
                attempted = TRUE;
                ch->rust_corrosion_cooldown = 1;
                level = URANGE(1, ch->level, MAX_LEVEL);
                saved = saves_resistance_effect(ch, level, c.victim, RES_ACID);
                if (!bounded_power_unchanged(&c)
                || !bounded_power_message(&c, "$n's antennae corrode your metal body!", TO_VICT)
                || !bounded_power_message(&c, "$n's antennae corrode $N's metal body!", TO_NOTVICT))
                        goto done;
                dam = number_range(level, 2 * level);
                if (saved)
                        dam /= 2;
                if (bounded_power_unchanged(&c)
                && creature_trait_value(c.victim, CREATURE_TRAIT_RUST_SUSCEPTIBLE) > 0)
                        damage_with_resistance_types(ch, c.victim, dam, sn, FALSE, RES_ACID);
                goto done;
        }
        for (obj = c.victim->carrying; obj; obj = obj->next_content)
                if (rustable_equipment(c.victim, obj) && number_range(1, ++count) == 1)
                        chosen = obj;
        if (chosen)
                attempted = rust_equipment(&c, chosen);
done:
        end_bounded_power(&c);
        return attempted;
}

/* Only an actual damaging contact supplies this particular attacking weapon. */
void creature_rust_contact(CHAR_DATA *attacker, CHAR_DATA *rust, OBJ_DATA *weapon)
{
        BOUNDED_POWER_CONTEXT c;
        if (!rust || !IS_NPC(rust) || rust->rust_corrosion_cooldown > 0
        || creature_trait_value(rust, CREATURE_TRAIT_RUST_CONTACT_PERCENT) <= 0
        || !weapon || weapon->item_type != ITEM_WEAPON
        || !rustable_equipment(attacker, weapon)
        || !begin_bounded_power_for(rust, attacker, BOUNDED_RUST_CONTACT, &c))
                return;
        rust_equipment(&c, weapon);
        end_bounded_power(&c);
}

/* Use ordinary Poison's condition and cap after this breath's single save. */
static void iron_gas_poison(const BOUNDED_POWER_CONTEXT *c, int level)
{
        CHAR_DATA *victim = c->victim;
        AFFECT_DATA af, *paf;
        if (!bounded_power_unchanged(c) || !can_be_poisoned(victim)
        || is_affected(victim, gsn_prayer_plague))
                return;
        if (!IS_NPC(victim)
        && (number_percent() < victim->pcdata->learned[gsn_resist_toxin]
            || is_affected(victim, gsn_bonus_exotic)))
        {
                if (bounded_power_unchanged(c) && victim->gag < 2)
                        send_to_char("You resist the poison surging through your veins.\n\r", victim);
                return;
        }
        if (!bounded_power_unchanged(c) || !can_be_poisoned(victim)
        || is_affected(victim, gsn_prayer_plague))
                return;
        memset(&af, 0, sizeof(af));
        af.type = gsn_poison;
        af.duration = 2 + level / 5;
        af.location = APPLY_STR;
        af.modifier = -2;
        af.bitvector = AFF_POISON;
        for (paf = victim->affected; paf; paf = paf->next)
                if (!paf->deleted && paf->type == gsn_poison
                && paf->source_type == AFFECT_SOURCE_NONE)
                {
                        af.duration = level / 10;
                        if (paf->modifier <= -20)
                        {
                                af.modifier = 0;
                                af.duration = 0;
                        }
                        break;
                }
        affect_join(victim, &af);
        if (bounded_power_unchanged(c))
                send_to_char("You feel very sick.\n\r", victim);
}

bool spec_iron_golem_gas(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        bool attempted = FALSE, saved;
        int level, dam;
        unsigned long types = RES_MAGIC | RES_POISON;
        if (!ch || ch->iron_gas_cooldown > 0 || gsn_poison <= 0
        || !begin_bounded_power(ch, BOUNDED_IRON_GAS, &c))
                return FALSE;
        begin_magic_activation(&activation, ch);
        attempted = TRUE;
        ch->iron_gas_cooldown = 7;
        if (antimagic_blocks_activation(ch, types) || !bounded_power_unchanged(&c))
                goto done;
        level = URANGE(1, ch->level, MAX_LEVEL);
        saved = saves_resistance_effect(ch, level, c.victim, types);
        if (!bounded_power_unchanged(&c)
        || !bounded_power_message(&c, "$n breathes poisonous gas at you!", TO_VICT)
        || !bounded_power_message(&c, "$n breathes poisonous gas at $N!", TO_NOTVICT))
                goto done;
        dam = number_range(level, 2 * level);
        if (saved)
                dam /= 2;
        if (!bounded_power_unchanged(&c))
                goto done;
        damage_with_resistance_types(ch, c.victim, dam, gsn_poison, FALSE, types);
        if (!saved && bounded_power_unchanged(&c))
                iron_gas_poison(&c, level);
done:
        end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}

/* A short physical paralysis, with a daily supply and room to recover. */
bool spec_paralysing_gas(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        AFFECT_DATA af;
        bool attempted = FALSE, saved;
        int chance, uses, cooldown;

        if (!ch || !IS_NPC(ch) || ch->paralysing_gas_cooldown > 0)
                return FALSE;
        chance = URANGE(0, creature_trait_value(ch,
            CREATURE_TRAIT_PARALYSING_GAS_CHANCE), 100);
        uses = URANGE(0, creature_trait_value(ch,
            CREATURE_TRAIT_PARALYSING_GAS_DAILY_USES), 100);
        cooldown = URANGE(1, creature_trait_value(ch,
            CREATURE_TRAIT_PARALYSING_GAS_COOLDOWN), 100);
        if (chance == 0 || uses == 0)
                return FALSE;
        if (ch->paralysing_gas_day != time_info.day
        || ch->paralysing_gas_month != time_info.month
        || ch->paralysing_gas_year != time_info.year)
        {
                ch->paralysing_gas_day = time_info.day;
                ch->paralysing_gas_month = time_info.month;
                ch->paralysing_gas_year = time_info.year;
                ch->paralysing_gas_used = 0;
        }
        if (ch->paralysing_gas_used >= uses
        || !begin_bounded_power(ch, BOUNDED_PARALYSING_GAS, &c))
                return FALSE;
        if (number_percent() > chance || !bounded_power_unchanged(&c))
                goto done;
        /* Reserve both limits before saves or messages can trigger another action. */
        attempted = TRUE;
        ++ch->paralysing_gas_used;
        ch->paralysing_gas_cooldown = cooldown;
        saved = saves_resistance_effect(ch, ch->level, c.victim,
            RES_POISON | RES_PARALYSIS | RES_HOLD);
        if (!bounded_power_unchanged(&c))
                goto done;
        if (!bounded_power_message(&c, "$n releases paralysing gas towards you!", TO_VICT)
        || !bounded_power_message(&c, "You release paralysing gas towards $N!", TO_CHAR)
        || !bounded_power_message(&c, "$n releases paralysing gas towards $N!", TO_NOTVICT)
        || saved)
                goto done;
        memset(&af, 0, sizeof(af));
        af.type = gsn_paralysis;
        af.duration = 0; /* Ordinary affect expiry and paralysis cures apply. */
        af.location = APPLY_NONE;
        af.bitvector = AFF_HOLD;
        affect_to_char_source(c.victim, &af, AFFECT_SOURCE_CREATURE, c.source_id);
done:
        end_bounded_power(&c);
        return attempted;
}


/* One short burst of holy sparks, rather than every sourcebook trumpet mode. */
bool spec_holy_trumpet(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        bool attempted = FALSE, magic_started = FALSE, saved;
        int chance, uses, cooldown, dam;

        if (!ch || !IS_NPC(ch) || ch->holy_trumpet_cooldown > 0)
                return FALSE;
        chance = URANGE(0, creature_trait_value(ch,
            CREATURE_TRAIT_HOLY_TRUMPET_CHANCE), 100);
        uses = URANGE(0, creature_trait_value(ch,
            CREATURE_TRAIT_HOLY_TRUMPET_DAILY_USES), 100);
        cooldown = URANGE(1, creature_trait_value(ch,
            CREATURE_TRAIT_HOLY_TRUMPET_COOLDOWN), 100);
        if (chance == 0 || uses == 0)
                return FALSE;
        if (ch->holy_trumpet_day != time_info.day
        || ch->holy_trumpet_month != time_info.month
        || ch->holy_trumpet_year != time_info.year)
        {
                ch->holy_trumpet_day = time_info.day;
                ch->holy_trumpet_month = time_info.month;
                ch->holy_trumpet_year = time_info.year;
                ch->holy_trumpet_used = 0;
        }
        if (ch->holy_trumpet_used >= uses
        || !begin_bounded_power(ch, BOUNDED_HOLY_TRUMPET, &c))
                return FALSE;
        if (number_percent() > chance || !bounded_power_unchanged(&c))
                goto done;
        attempted = TRUE;
        begin_magic_activation(&activation, ch);
        magic_started = TRUE;
        if (antimagic_blocks_activation(ch, RES_MAGIC | RES_HOLY)
        || !bounded_power_unchanged(&c))
                goto done;
        /* Reserve before saves or sound messages can cause another action. */
        ++ch->holy_trumpet_used;
        ch->holy_trumpet_cooldown = cooldown;
        saved = saves_resistance_effect(ch, ch->level, c.victim,
            RES_MAGIC | RES_HOLY);
        if (!bounded_power_unchanged(&c))
                goto done;
        if (!bounded_power_message(&c, "$n trumpets a burst of holy sparks towards you!", TO_VICT)
        || !bounded_power_message(&c, "You trumpet holy sparks towards $N!", TO_CHAR)
        || !bounded_power_message(&c, "$n trumpets holy sparks towards $N!", TO_NOTVICT))
                goto done;
        dam = UMAX(1, ch->level / 2);
        if (saved)
                dam /= 2;
        int before = c.victim->hit;
        damage_with_resistance_types(ch, c.victim, dam, TYPE_UNDEFINED,
            FALSE, RES_MAGIC | RES_HOLY);
        if (!saved && bounded_power_unchanged(&c) && c.victim->hit < before
            && number_percent() <= 20)
                deafen_briefly(c.victim);
done:
        if (magic_started)
                end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}

/* This magical drone briefly sleeps one opponent, without poison or a bite. */
bool spec_lulling_drone(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        AFFECT_DATA af;
        bool attempted = FALSE, magic_started = FALSE, saved;
        int chance, cooldown;

        if (!ch || !IS_NPC(ch) || ch->lulling_drone_cooldown > 0)
                return FALSE;
        chance = URANGE(0, creature_trait_value(ch,
            CREATURE_TRAIT_LULLING_DRONE_CHANCE), 100);
        cooldown = URANGE(1, creature_trait_value(ch,
            CREATURE_TRAIT_LULLING_DRONE_COOLDOWN), 100);
        if (chance == 0
        || !begin_bounded_power(ch, BOUNDED_LULLING_DRONE, &c))
                return FALSE;
        if (number_percent() > chance || !bounded_power_unchanged(&c))
                goto done;
        attempted = TRUE;
        begin_magic_activation(&activation, ch);
        magic_started = TRUE;
        if (antimagic_blocks_activation(ch, RES_MAGIC | RES_SLEEP)
        || !bounded_power_unchanged(&c))
                goto done;
        ch->lulling_drone_cooldown = cooldown;
        saved = saves_resistance_effect(ch, ch->level, c.victim,
            RES_MAGIC | RES_SLEEP);
        if (!bounded_power_unchanged(&c) || saved)
                goto done;
        if (!bounded_power_message(&c, "$n's lulling drone makes you drowsy!", TO_VICT)
        || !bounded_power_message(&c, "Your lulling drone settles over $N!", TO_CHAR)
        || !bounded_power_message(&c, "$n directs a lulling drone towards $N!", TO_NOTVICT))
                goto done;
        memset(&af, 0, sizeof(af));
        af.type = gsn_sleep;
        af.duration = 0; /* Normal Sleep expiry, cures and damage wake-up apply. */
        af.bitvector = AFF_SLEEP;
        affect_to_char(c.victim, &af);
        /* Last: sleep can stop combat, dismount or move the target. */
        force_sleep(c.victim, ch);
done:
        if (magic_started)
                end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}


/* These powers stay on the current opponent and share the usual action guards. */
bool spec_behir(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        int choice;
        bool attempted = FALSE;

        if (!begin_bounded_power(ch, BOUNDED_BEHIR, &c))
                return FALSE;
        choice = number_range(0, 2);
        if (choice == 0 && ch->behir_breath_cooldown <= 0
        && innate_spell_ready(ch) && number_percent() <= 25)
        {
                attempted = TRUE;
                ch->behir_breath_cooldown = 10;
                begin_magic_activation(&activation, ch);
                if (!antimagic_blocks_activation(ch, RES_MAGIC | RES_ELECTRICITY)
                && bounded_power_unchanged(&c)
                && bounded_power_message(&c, "$n breathes a bolt of lightning at you!", TO_VICT)
                && bounded_power_message(&c, "You breathe lightning at $N!", TO_CHAR)
                && bounded_power_unchanged(&c))
                        spell_lightning_breath(gsn_lightning_breath, ch->level, ch, c.victim);
                end_magic_activation(&activation);
        }
        else if (choice == 1 && bounded_power_unchanged(&c))
                attempted = spec_constrictor(ch);
        else if (choice == 2 && bounded_power_unchanged(&c))
                attempted = spec_swallow(ch);
        end_bounded_power(&c);
        return attempted;
}

bool spec_bodak_gaze(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        bool attempted = FALSE;

        if (gsn_energy_drain <= 0 || !begin_bounded_power(ch, BOUNDED_BODAK, &c))
                return FALSE;
        if (number_percent() <= 20)
        {
                attempted = TRUE;
                begin_magic_activation(&activation, ch);
                if (!antimagic_blocks_activation(ch, skill_table[gsn_energy_drain].res_type)
                && bounded_power_unchanged(&c)
                && bounded_power_message(&c, "$n's empty gaze draws at your life!", TO_VICT)
                && bounded_power_message(&c, "Your gaze draws at $N's life!", TO_CHAR)
                && bounded_power_unchanged(&c))
                        spell_energy_drain(gsn_energy_drain, ch->level, ch, c.victim);
                end_magic_activation(&activation);
        }
        end_bounded_power(&c);
        return attempted;
}

/* The flash is brief blindness, rather than the ordinary spell's extra damage. */
static void mouther_flash(const BOUNDED_POWER_CONTEXT *c)
{
        AFFECT_DATA af;
        bool saved;
        if (!bounded_power_unchanged(c) || !HAS_EYES(c->victim)
        || IS_AFFECTED(c->victim, AFF_BLIND) || !can_see(c->victim, c->source)
        || get_resistance_result(c->victim, RES_MAGIC) == RES_RESULT_IMMUNE)
                return;
        saved = saves_resistance_effect(c->source, c->source->level, c->victim, RES_MAGIC);
        if (saved || !bounded_power_unchanged(c))
                return;
        if (!bounded_power_message(c, "$n's mouths spit a dazzling flash!", TO_VICT))
                return;
        memset(&af, 0, sizeof(af));
        af.type = gsn_blindness;
        af.duration = 0;
        af.location = APPLY_HITROLL;
        af.modifier = -4;
        af.bitvector = AFF_BLIND;
        affect_to_char(c->victim, &af);
}

static bool unnerving_mouths(CHAR_DATA *ch, bool cloaker)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        bool saved, attempted = FALSE;
        int choice, sn;
        if (gsn_confusion <= 0 || gsn_blindness <= 0 || gsn_fear <= 0
        || !begin_bounded_power(ch, cloaker ? BOUNDED_CLOAKER : BOUNDED_MOUTHER, &c))
                return FALSE;
        if (number_percent() > 25)
                goto done;
        choice = number_range(0, 1);
        attempted = TRUE;
        sn = cloaker && choice ? gsn_fear : gsn_confusion;
        begin_magic_activation(&activation, ch);
        if (antimagic_blocks_activation(ch, RES_MAGIC) || !bounded_power_unchanged(&c))
                goto magic_done;
        if (!cloaker && choice)
        {
                mouther_flash(&c);
                goto magic_done;
        }
        if (!can_hear(c.victim) || is_mindless(c.victim) || (IS_NPC(c.victim) && IS_SET(c.victim->act, ACT_OBJECT)))
                goto magic_done;
        if (cloaker && choice)
        {
                if (bounded_power_message(&c, "$n's low moan fills you with dread!", TO_VICT))
                        spell_fear(sn, ch->level, ch, c.victim);
                goto magic_done;
        }
        if (is_affected(c.victim, sn) || IS_AFFECTED(c.victim, AFF_CONFUSION)
        || get_resistance_result(c.victim, skill_table[sn].res_type) == RES_RESULT_IMMUNE)
                goto magic_done;
        saved = saves_resistance_effect(ch, ch->level, c.victim, skill_table[sn].res_type);
        if (!saved && bounded_power_unchanged(&c)
        && bounded_power_message(&c, "$n's unsettling sounds leave you confused!", TO_VICT))
                apply_short_confusion(sn, ch->level, c.victim);
magic_done:
        end_magic_activation(&activation);
done:
        end_bounded_power(&c);
        return attempted;
}

bool spec_gibbering_mouther(CHAR_DATA *ch)
{
        return unnerving_mouths(ch, FALSE);
}

bool spec_cloaker(CHAR_DATA *ch)
{
        return unnerving_mouths(ch, TRUE);
}

bool spec_eye_of_fear_and_flame(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        bool fire, attempted = FALSE;
        int sn;
        if (gsn_fireball <= 0 || gsn_fear <= 0
        || !begin_bounded_power(ch, BOUNDED_FEAR_FLAME, &c))
                return FALSE;
        if (number_percent() > 25)
                goto done;
        fire = number_range(0, 1) != 0;
        if (fire && ch->fear_flame_cooldown > 0)
                goto done;
        if (!fire && (!HAS_EYES(c.victim) || !IS_AWAKE(c.victim)
            || IS_AFFECTED(c.victim, AFF_BLIND | AFF_EYE_TRAUMA)
            || !can_see(c.victim, ch) || is_mindless(c.victim)
            || (IS_NPC(c.victim) && IS_SET(c.victim->act, ACT_OBJECT))))
                goto done;
        attempted = TRUE;
        if (fire)
                ch->fear_flame_cooldown = 3;
        sn = fire ? gsn_fireball : gsn_fear;
        begin_magic_activation(&activation, ch);
        if (!antimagic_blocks_activation(ch, skill_table[sn].res_type)
        && bounded_power_unchanged(&c)
        && bounded_power_message(&c, fire ? "$n's eye flares with fire!" : "$n's eye fixes you with terror!", TO_VICT)
        && bounded_power_unchanged(&c))
                (fire ? spell_fireball : spell_fear)(sn, ch->level, ch, c.victim);
        end_magic_activation(&activation);
done:
        end_bounded_power(&c);
        return attempted;
}

bool spec_eye_killer(CHAR_DATA *ch)
{
        BOUNDED_POWER_CONTEXT c;
        MAGIC_ACTIVATION_DATA activation;
        bool attempted = FALSE, saved;
        CHAR_DATA *issuer;
        int dam;
        if (!ch || ch->bounded_power_running || !native_combat_opponent(ch)
        || get_ordered_player(ch, &issuer))
                return FALSE;
        /* A disabled gaze does not remove this animal's ordinary constriction. */
        if (ch->eye_killer_cooldown > 0 || !innate_spell_ready(ch)
        || !HAS_HEAD(ch) || !HAS_EYES(ch)
        || IS_AFFECTED(ch, AFF_BLIND | AFF_EYE_TRAUMA | AFF_HEAD_TRAUMA)
        || !can_see(ch, ch->fighting) || room_is_dark(ch->in_room) || number_percent() > 20)
                return spec_constrictor(ch);
        if (!begin_bounded_power(ch, BOUNDED_EYE_KILLER, &c))
                return FALSE;
        attempted = TRUE;
        ch->eye_killer_cooldown = 6;
        begin_magic_activation(&activation, ch);
        if (antimagic_blocks_activation(ch, RES_MAGIC | RES_ENERGY)
        || !bounded_power_unchanged(&c))
                goto magic_done;
        saved = saves_resistance_effect(ch, ch->level, c.victim, RES_MAGIC | RES_ENERGY);
        if (!bounded_power_unchanged(&c)
        || !bounded_power_message(&c, "$n's eyes release a brilliant ray at you!", TO_VICT))
                goto magic_done;
        dam = dice(2, UMAX(1, ch->level));
        if (saved)
                dam /= 2;
        damage_with_resistance_types(ch, c.victim, dam, TYPE_UNDEFINED, FALSE, RES_MAGIC | RES_ENERGY);
magic_done:
        end_magic_activation(&activation);
        end_bounded_power(&c);
        return attempted;
}
