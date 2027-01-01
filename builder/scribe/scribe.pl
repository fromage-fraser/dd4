#! /usr/bin/perl -w

#############################################################################
#
#  scribe.pl
#  DD4 Area File Scribe
#
#  Format area files for DD4 Envy-style Mud from simplified text source.
#  Refer to 'scribe.adoc' for information about how to use this tool to
#  create area files for DD4.

use strict;
use warnings;
use Math::BigInt;
print "DD4 Area File Scribe version 0.9\n";


#############################################################################
#
#  Get source and destination files
#

my ($source_file, $destination_file) = @ARGV;

if (!$source_file || !$destination_file) {
    print "Usage: scribe.pl <source file> <destination file>\n";
    exit 1;
}

if ($source_file eq $destination_file) {
    print "Destination file is the same as source file.\n";
    exit 1;
}


#############################################################################
#
#  Flag, keyword and label definitions
#

# Creature archetype names from mob_table in server/src/mob.c.
# Keep this companion name list current when adding or renaming archetypes.
# Trait definitions remain exclusively in the server's template tables.
my %mob_archetype = map { $_ => 1 } qw/
        reserved
        goat
        fire_elemental
        skeleton
        zombie
        ghoul
        ghast
        ghost
        wight
        wraith
        spectre
        mummy
        banshee
        death_knight
        vampire
        lich
        dracolich
        dwarf
        dwarf_untrained
        orc
        half_orc
        goblin
        hobgoblin
        ogre
        troll
        ogre_mage
        giant
        titan
        human
        giant_lizard
        giant_pit_viper
        bat animated_mist mysterious_being shadow vampire_bat_form prism_dragon darkenbeast
        animated_soft_toy animated_toy_soldier
        wyvern giant_zombie dog
        elf preserved_head
        lizard lizardman
        duergar rock_worm
        manifested_double wooden_automaton animated_relic
        black_dragon_hatchling
        young_lightning_dragon animated_vase animated_blade animated_mirror cave_beast
        human_goblin
        centaur domestic_cat script_controller
        manticore winged_human
        talking_bat magical_spirit
        alhoon drow
        giant_worm rabbit dragon_hatchling
        faerie_dragon griffin
        cattle hill_giant stone_giant
        troll_infant den_beast carrion_worm
        gnome gnome_untrained mouse rat fire_bat giant_hermit_crab
        kobold gnoll bugbear
        snake wererat firedrake green_ooze yochlol deer stag eel guardian_daemon frog
        seagull dolphin blue_whale hammerhead_shark small_fish
        brown_bear mosquito_swarm wasp_swarm badger robin lynx
        fox wolf warg brownie adult_green_dragon
        web_spider hunting_spider giant_spider venomous_spider phase_spider
        giant_wasp spider_empress quasit ki_rin wormkin
        harpy air_elemental efreeti roc green_hag
        black_bear hydra imp
        valley_elf cooshee antelope
        bee enchanted_oak leprechaun horse
        polar_bear adult_white_dragon adult_blue_dragon frost_giant
        baaz_draconian barracuda dragon_turtle
        lair_gremlin mogwai animated_toy_head
        puma cobra wild_boar
        halfling halfling_untrained pig chicken
        gold_dragon_kin ancient_gold_dragon
        pigeon fire_hazard smoke_hazard
        lion elephant
        constrictor_snake centipede lightning_bat fire_breathing_bat gas_bat frost_bat acid_bat
        giant_electric_eel giant_rat animated_armour shadow_fiend
        macaw raven hawk giant_falcon
        lemming_folk bear_wolf
        jakyra bile_demon mastodon
        small_scorpion purple_worm adult_brass_dragon drider myconid dustdigger camel
        rolling_boulder carnivorous_grass
        giant_frog sheep plesiosaur giant_leech
        ancient_fire_dragon fiery_demon hell_hound acid_hell_hound
        baby_beholder tame_lamia stone_golem
        beholder lamia mimic awakened_golem
        four_armed_demon flesh_golem grell crocodile flind otyugh
        treant beaked_cave_beast mistling yeti ice_worm minotaur
        mist_hazard rock_hazard enchanted_chamber adult_crystal_dragon
        forest_giant tiger decaying_demon morepork
        giant_land_crab sasquatch boulder_beast sprite
        swamp_thing small_beast will_o_wisp death_slaad_humanoid
        shambling_mound marsh_giant gargoyle
        killer_frog giant_flytrap black_pudding clay_golem displacer_beast
        apocalyptic_avatar apocalyptic_steed
        water_drake water_spirit animated_vine pixie
        mi_go nightgaunt hunting_horror infernal_servitor rock_slug djinni
        blood_reaper ratfolk neo_otyugh ethereal_servitor
        asp mongoose animated_carpet sandman caryatid_column
        hieracosphinx gynosphinx criosphinx androsphinx
        undead_riding_beetle green_slime crystal_spider umber_hulk ochre_jelly
        draconian undead_draconian adult_black_dragon ancient_green_dragon
        phase_dragon tiamat_avatar
        rhinoceros_beetle bulette jaguar humanoid_gargantua rakshasa
        black_phasebeast great_ape
        pteranodon psi_beast fire_giant shark water_elemental earth_elemental
        humanoid_avatar giant_squid_tentacle giant_squid soul_gem
        cyclops mixed_elemental lightning_elemental element_bound_humanoid
        water_mote fire_mote ice_mote stone_mote
        lightning_mote acid_elemental lava_elemental mud_elemental
        mist_elemental energy_mote dust_elemental air_eddy
        chimera_goat_head chimera_lion_head chimera_dragon_head modron_secundus
        golden_handmaid chimera pegasus
        demon revenant_spirit haunt crypt_thing lurker_above succubus gray_ooze nightmare retriever cambion orcus_avatar water_weird kampflut animated_evil_tree tree_spirit
        astral_manifestation githyanki githzerai night_hag invisible_stalker mind_flayer small_red_dragon
        giant_ground_beetle giant_maggot homunculus chreffn sea_hag guardian_naga basilisk lemure ettin
        modron_tridrone modron_quadrone modron_pentadrone modron_decaton modron_nonaton modron_octon modron_septon modron_hexton modron_quinton modron_tertian primus_manifestation
        hollyphant planetar lesser_shedu dretch chasme babau yagnoloth kostchtchie_avatar nabassu cloud_dragon solar wemic gorgimera giant_squirrel
        megalodon vampire_squid spider_crab sea_anemone anglerfish sea_lion sea_snake cuttlefish jellyfish goblin_shark porcupinefish giant_lobster giant_octopus sahuagin
        photophore mesopelag malacost pycnogonid anthozoa scyph siph erenna copepod abralia veranyi calimedusae cyclothone
        sawfish cownose_ray frilled_shark lemon_shark fiddler_ray sahuagin_baron
        sheepshead_wrasse giant_blobfish moonfish goliath_grouper stargazer
        blue_shark stingray skate great_white_shark training_dummy triton green_grung
        vodyanoi aboleth laghathti giant_alligator_gar sea_elf
        rolling_calf three_legged_spirit_horse higue_fire_form tokoloshe
        water_spirit_avatar selkie_seal_form selkie_human_form
        sailing_ship ghost_ship sperm_whale merfolk typhoon
        kraken shore_crab forged_lava_worm lava_lizard fire_avatar tiger_shark mako_shark giant_clam terra_kan orca cave_bear
        penguin arctic_wolf ice_fish leopard_seal young_white_dragon frost_spirit_avatar arctic_fox
        venomous_vampire gas_vampire vampire_mage vampire_leech great_wolf giant_bat bat_humanoid
        dreadguard poison_floor gordaron grottobeast giant_millipede ahrganite bleeder
        three_headed_dragon medusa acid_worm
        infernal_wyrm
        giant_sea_python kuo_toa bullywug kopru vampiric_ixzan water_naga uchuulon
        orange_grung red_grung gold_grung sharptooth_catfish conger_eel
        octopus headless_training_dummy
        blue_grung purple_grung giant_isopod boxfish blacktip_shark emperor_shrimp
        dunkleosteus kappa nixie dryad sea_zombie merrow
        manta_ray giant_manta_ray bull_shark devil_ray spotted_eagle_ray giant_sea_worm
        bay carnivorous_bush giant_centipede
        mammoth rhinoceros werepanther_beast_form weretiger fury
        enchanted_guardian snakeman crocodileman enchanted_warrior steam_jet
        brass_automaton serpent_avatar
        blood_worm mist_wolf nighthunter dream_shadow skeletal_hound
        winged_demon mist_horror shadow_dragon
        soul_collector angel spectral_minion giant_raven
        giant_sea_slug marple ingkludd deepsea_harpy water_giant lorwyn_merrow deinosuchus mosasaur wretchglow deep_scion anguillian ocean_strider pearl_dragon stone_urchin scrag ashiera ocean_sprite giant_seahorse newborn_giant_seahorse hippocampus vapour_imp sea_wyrm myrmyxicus
        adult_silver_dragon
        rust_monster enchanted_portrait werewolf_wolf_form iron_golem
        diamond_golem wooden_golem bronze_golem cloth_golem adamantite_golem
        animated_broom animated_hands animated_eyes
    swan duck sparrow
    songbird animated_statue
    wamphyri_flyer akshashi_devil mist_dragon enchanted_orb
    vampire_natural_fangs animated_metal_sculpture wamphyri_warrior
    wamphyri_siphoneer half_dragon small_humanoid
    animated_marble_arm animated_marble_torso animated_marble_leg
    demon_steed
    winged_dragon incubus erinyes bone_golem cockatrice hrulgin
    ancient_black_dragon winged_monkey medium_humanoid horned_owl
    flying_insect_swarm information_wisp ultima_gremlin headless_humanoid gazer sandtrap reaper ultima_gargoyle undead_winged_demon guardian_manifestation seahorse
    stellar_being nebula_being comet_being draco_head baby_draco nemean_lion giant_scorpion ram large_fish
    animated_blood animated_blood_bowl animated_food animated_severed_arm animated_severed_foot animated_severed_nose animated_treasure bone_heap damned_soul hell_weed horse_carcass ice_devil killer_penguin living_wall manes meat_carcass proton_hazard radiation_hazard
    ant cockatoo eagle eaglet giant_ant gorilla monkey mountain_lion silver_dragon_wyrmling small_crab
    acid_burrower air_demon air_dragon_elemental animated_refuse animated_stone_giant beastman demi_dragon earth_demon earth_dragon_elemental elemental_golem fire_dragon_elemental fire_orb greater_demon half_giant ice_giant_elemental lotus_elf riddle_imp slimer spider_centaur stone_dragon_statue storm_giant water_demon water_dragon_elemental winged_mutant
    adult_red_dragon cloud_giant shedu mutant_humanoid naga
    animated_stuffed_bird maggot_swarm giant_fly mirror_demon bloodbeast troglodyte giant_spore_ball tyrannosaur
    metal_guardian half_elf alaghi living_whirlpool platinum_dragon vorc
    sentinel_beast radiant_light crystal_orb edimmu
    giant_green_plant painted_knight painted_dragon dust_dweller unicorn mousefolk electric_eel humanoid_projection featureless_servitor living_darkness
    kangaroo copper_dragon astral_rabbit horned_jungle_beast jungle_spawn frozen_mist werewolf_hybrid squirrel blood_minion living_remnants planar_avatar shadow_serpent
    marsh_glider gethgul putrid_filth ooze_beast swamp_serpent smoke_demon clay_giant boiling_water mormogol beetle_larva mud_beetle_queen fire_wyrm
    vampire_canine_form vampire_rat_form vampire_dragon_form vampire_deer_form shadowbeast bog_monster twitching_troll_corpse
    scarren moogle gerbil stork anteater budong adult_gold_dragon ice_wibble giant_caterpillar
    phoenix_form banking_terminal
    giant_starfish baleen_whale froghemoth locathah seal zin elemental_water_drake yurian chuul reekmurk uzollru marid giant_limpet coral_colony sea_cucumber
    enchanted_fabric_blob skeletal_unicorn crawling_insect_swarm moose
    floating_flesh_disk metal_deer dire_hyena aardwolf rat_swarm animated_ropes fungal_spore fungusaur tentacled_leviathan morris_worm mould_demon drake_goat_chimera quartz_demon gilded_icon warp_hound
    scaled_demon stomach_dragon stone_devil
    cavewight sandgorgon absorbing_protoplasm wind_vortex cleansing_flame sacred_tree dead_tree jaguar_body_weapon mummy_body_weapon
    shelled_eye svirfneblin behir jermlaine bodak gibbering_mouther platinum_golem skyzorrn xaren cloaker hezron eye_of_fear_and_flame corporeal_revenant eye_killer underdark_darkenbeast
/;

my %mob_act = (
        none               => 0,
        zero               => 0,
        sentinel           => 2,
        scavenger          => 4,
        questmaster        => 8,
        aggressive         => 32,
        aggro              => 32,
        stay_area          => 64,
        wimpy              => 128,
        pet                => 256,
        no_quest           => 512,
        practice           => 1024,
        regenerator        => 2048,
        regenerate         => 2048,
        no_charm           => 4096,
        healer             => 8192,
        famous             => 16384,
        lose_fame          => 32768,
        wizinvis           => 65536,
        mount              => 131072,
        tinker             => 262144,
        tinker             => 262144,
        banker             => 524288,
        identify           => 1048576,
        die_if_master_gone => 2097152,
        clan_guard         => 4194304,
        no_summon          => 8388608,
        no_experience      => 16777216,
        no_xp              => 16777216,
        no_exp             => 16777216,
        no_heal            => 33554432,
        cannot_fight       => 67108864,
        cant_fight         => 67108864,
        no_fight           => 67108864,
        objectlike         => 134217728,
        invulnerable       => 268435456,
        blink              => 536870912,
        undead             => 1073741824,
        fear_aura          => 2147483648,
        priest_services    => '4294967296',
        undead_healer      => '8589934592',
        undead_healing     => '8589934592',
        aquatic            => '137438953472',
        unkillable         => 9223372036854775808,
);

my %mob_aff = (
        none            => 0,
        zero            => 0,
        blind           => 1,
        invisible       => 2,
        invis           => 2,
        detect_evil     => 4,
        det_evil        => 4,
        detect_invis    => 8,
        det_invis       => 8,
        detect_magic    => 16,
        det_magic       => 16,
        detect_hidden   => 32,
        det_hidden      => 32,
        hold            => 64,
        sanctuary       => 128,
        sanc            => 128,
        faerie_fire     => 256,
        infrared        => 512,
        cursed          => 1024,
        fireshield      => 2048,
        flaming         => 2048,
        poisoned        => 4096,
        poison          => 4096,
        protection      => 8192,
        meditating      => 16384,
        meditate        => 16384,
        sneak           => 32768,
        hide            => 65536,
        hidden          => 65536,
        sleep           => 131072,
        charmed         => 262144,
        fly             => 524288,
        flying          => 524288,
        pass_door       => 1048576,
        passdoor        => 1048576,
        detect_traps    => 2097152,
        det_traps       => 2097152,
        battle_aura     => 4194304,
        detect_sneak    => 8388608,
        det_sneak       => 8388608,
        globed          => 16777216,
        globe           => 16777216,
        deter           => 33554432,
        swim            => 67108864,
        plague          => 134217728,
        non_corporeal   => 268435456,
        detect_curse    => 536870912,
        det_curse       => 536870912,
        detect_good     => 1073741824,
        det_good        => 1073741824,
        swallowed       => 2147483648,
        no_recall       => 4294967296,
        DOT             => 8589934592,
        prone           => 17179869184,
        dazed           => 34359738368,
        confusion       => 68719476736,
        mindless        => 562949953421312,
        stench          => 1125899906842624,
        deaf            => 2251799813685248,
        slow            => 9223372036854775808,
);

my %mob_bf = (
        none      => 0,
        zero      => 0,
        no_head   => 1,
        no_eyes   => 2,
        no_arms   => 4,
        no_legs   => 8,
        no_heart  => 16,
        no_speech => 32,
        no_corpse => 64,
        huge      => 128,
        inorganic => 256,
        has_tail  => 512,
        bloodless => '70368744177664',
        analgic   => '140737488355328',
        soulless  => '281474976710656',

        head          => '1024',
        many_heads    => '2048',
        arms          => '4096',
        many_arms     => '8192',
        two_legs      => '32768',
        four_legs     => '65536',
        three_legs    => '1125899906842624',
        many_legs     => '131072',
        heart         => '262144',
        brains        => '524288',
        guts          => '1048576',
        hands         => '2097152',
        feet          => '4194304',
        fingers       => '8388608',
        ear           => '16777216',
        eye           => '33554432',
        long_tongue   => '67108864',
        eyestalks     => '134217728',
        tentacles     => '268435456',
        fins          => '536870912',
        wings         => '1073741824',
        tail          => '2147483648',
        scales        => '4294967296',
        claws         => '8589934592',
        fangs         => '17179869184',
        horns         => '34359738368',
        tusks         => '68719476736',
        tail_attack   => '137438953472',
        sharp_scales  => '274877906944',
        beak          => '549755813888',
        haunch        => '1099511627776',
        hooves        => '2199023255552',
        paws          => '4398046511104',
        forelegs      => '8796093022208',
        feathers      => '17592186044416',
        husk_shell    => '35184372088832',
        trunk         => '562949953421312',
        mouth         => '2251799813685248',
);

my %mob_resistance = (
        none        => 0,
        zero        => 0,
        fire        => 1,
        cold        => 2,
        electricity => 4,
        energy      => 8,
        blunt       => 16,
        pierce      => 32,
        piercing    => 32,
        slash       => 64,
        slashing    => 64,
        acid        => 128,
        poison      => 256,
        drain       => 512,
        sleep       => 1024,
        charm       => 2048,
        hold        => 4096,
        nonmagic    => 8192,
        non_magic   => 8192,
        magic       => 16384,
        paralysis   => 32768,
        psychic     => 65536,
        holy        => 131072,
        dark        => 262144,
        curse       => 524288,
        sonic       => 1048576,
        water       => 2097152,
        cold_iron   => 4194304,
        silver      => 8388608,
);

my $mob_resistance_valid_mask = 0;

foreach my $bit (values %mob_resistance) {
    $mob_resistance_valid_mask |= $bit;
}

my %mob_attack_parts = (
        none         => '0',
        zero         => '0',
        claws        => '8589934592',
        fangs        => '17179869184',
        horns        => '34359738368',
        tusks        => '68719476736',
        tail         => '137438953472',
        sharp_scales => '274877906944',
        beak         => '549755813888',
        haunch       => '1099511627776',
        hooves       => '2199023255552',
        paws         => '4398046511104',
        forelegs     => '8796093022208',
        feathers     => '17592186044416',
        husk_shell   => '35184372088832',
        tentacles    => '268435456',
);

my $mob_attack_parts_valid_mask = Math::BigInt->new(0);

foreach my $bit (values %mob_attack_parts) {
    $mob_attack_parts_valid_mask->bior($bit);
}

my @mob_spec = qw/

    spec_breath_any	        spec_prism_flash spec_cast_druid	        spec_warrior	          spec_aboleth
    spec_breath_acid	    spec_cast_water_sprite	spec_vampire	          spec_laghathti
    spec_breath_fire	    spec_cast_psionicist	spec_cast_archmage	      spec_superwimpy
    spec_breath_frost	    spec_cast_undead	    spec_cast_priestess	      spec_uzollru
    spec_breath_gas	        spec_executioner	    spec_mast_vampire	      spec_sahuagin_baron
    spec_breath_lightning	spec_fido	            spec_bloodsucker	      spec_sahuagin_prince
    spec_triton_guard spec_triton_conch spec_triton_champion spec_triton_gatewarden spec_triton_architect
    spec_breath_steam	    spec_guard	            spec_spectral_minion	  spec_green_grung
    spec_cast_adept	        spec_janitor	        spec_celestial_repairman  spec_sahuagin_infantry
    spec_cast_hooker	    spec_poison	            spec_sahuagin	          spec_sahuagin_cavalry
    spec_buddha	            spec_repairman	        spec_evil_evil_gezhp	  spec_sahuagin_guard
    spec_kungfu_poison	    spec_thief	            spec_demon	              spec_sahuagin_lieutenant
    spec_clan_guard	        spec_bounty	            spec_cast_electric	      spec_sahuagin_cleric
    spec_cast_cleric	    spec_grail	            spec_small_whale	      spec_sahuagin_high_cleric
    spec_cast_judge	        spec_cast_orb	        spec_large_whale	      spec_red_grung
    spec_cast_mage	        spec_assassin	        spec_kappa                spec_blue_grung
    spec_purple_grung	    spec_orange_grung	    spec_gold_grung           spec_ghoul
    spec_ghast              spec_wight              spec_wraith               spec_spectre
    spec_mummy              spec_banshee            spec_death_knight         spec_lich
    spec_giant             spec_cast_cleric_helper
    spec_firedrake spec_guardian_daemon
    spec_electric_eel spec_bear spec_elephant spec_constrictor spec_breath_gas_anatomical spec_cooshee spec_brownie spec_poison_bite spec_poison_tail spec_breath_acid_anatomical spec_breath_fire_anatomical
    spec_breath_gold_anatomical spec_breath_any_anatomical spec_breath_frost_anatomical spec_breath_lightning_anatomical spec_breath_steam_anatomical spec_psionic_thief spec_cleric_adept
    spec_faerie_dragon      spec_duergar            spec_swallow            spec_poison_palm spec_poison_claw spec_breath_brass spec_breath_silver spec_breath_copper spec_rust_monster spec_iron_golem_gas spec_strangling_hands spec_paralysing_bite spec_myconid_spores spec_engulf spec_camel_spit spec_manticore spec_alhoon
    spec_cast_slow
    spec_beholder spec_lamia spec_mimic spec_cast_construct_adept
    spec_executioner_local spec_grell spec_flind spec_otyugh spec_horn_gore spec_terrifying_roar spec_confusing_gaze spec_confusing_presence spec_draining_breath spec_breath_crystal spec_elemental_burst spec_sprite spec_innate_fade spec_vine_grip spec_wisp_lightning spec_acid_spray spec_gas_cloud spec_lightning_discharge spec_fire_surge spec_tentacle_grip spec_squid spec_golem_haste
    spec_lurker_wrap spec_water_weird_wrap spec_succubus_fascination spec_siren_song spec_poison_spit spec_retriever_rays
    spec_homunculus_sleep_bite spec_basilisk_stiffening_gaze
    spec_paralysing_gas spec_holy_trumpet spec_lulling_drone spec_bloodsucker_bite
    spec_poison_contact
    spec_stiffening_gaze spec_medusa_snake_bite
    spec_fascinating_gaze spec_draining_bite
    spec_vampire_thief spec_vampire_hooker spec_vampire_adept
    spec_behir spec_bodak_gaze spec_gibbering_mouther spec_cloaker spec_eye_of_fear_and_flame spec_eye_killer
/;

my %obj_ex = (
        none         => 0,
        zero         => 0,
        glow         => 1,
        hum          => 2,
        ego          => 4,
        anti_ranger  => 8,
        evil         => 16,
        invis        => 32,
        magic        => 64,
        no_drop      => 128,
        'bless'      => 256,
        blessed      => 256,
        anti_good    => 512,
        anti_evil    => 1024,
        anti_neutral => 2048,
        no_remove    => 4096,
        inventory    => 8192,
        poisoned     => 16384,
        poison       => 16384,
        anti_mage    => 32768,
        anti_cleric  => 65536,
        anti_thief   => 131072,
        anti_warrior => 262144,
        anti_psionic => 524288,
        vorpal       => 1048576,
        trap         => 2097152,
        trapped      => 2097152,
        donated      => 4194304,
        blade_thirst => 8388608,
        bladethirst  => 8388608,
        sharp        => 16777216,
        forged       => 33554432,
        body_part    => 67108864,
        lance        => 134217728,
        anti_brawler => 268435456,
        anti_shifter => 536870912,
        bow          => 1073741824,
        undead       => 2147483648,
        cold_iron    => 4294967296,
        silver       => 8589934592,
        anti_smithy  => 17179869184,
        deployed     => 34359738368,
        rune         => 68719476736,
        pure         => 137438953472,
        steady       => 274877906944,
        fickle       => 549755813888,
        bloodless    => '1099511627776',
        soulless     => '2199023255552',
        holy_focus   => '4398046511104',
        cursed       => 2305843009213693952,
);

my %obj_we = (
        none       => 0,
        zero       => 0,
        take       => 1,
        finger     => 2,
        neck       => 4,
        body       => 8,
        head       => 16,
        legs       => 32,
        feet       => 64,
        hands      => 128,
        arms       => 256,
        shield     => 512,
        about_body => 1024,
        waist      => 2048,
        wrist      => 4096,
        wield      => 8192,
        hold       => 16384,
        float      => 32768,
        pouch      => 65536,
        ranged     => 131072,
);

my %obj_container = (
        none      => 0,
        closeable => 1,
        pickproof => 2,
        closed    => 4,
        locked    => 8,
);

my @obj_app = qw/
        none            str             dex                 int
        wis             con             sex                 class
        level           age             height              weight
        mana            hp              move                gold
        exp             ac              hitroll             damroll
        save_para       save_rod        save_petri          save_breath
        save_spell      sanc            sneak               fly
        invis           det_invis       det_hidden          flaming
        protect         pass_door       globe               dragon_aura
        resist_heat     resist_cold     resist_lightning    resist_acid
        breathe_water   balance         set_uncommon        set_rare
        set_epic        set_legendary   strengthen          engraved
        serrated        inscribed       crit                swift
/;

my @obj_ty = qw/
        ?               light                   scroll              wand
        staff           weapon                  digging_implement   hoard
        treasure        armour                  potion              ?
        furniture       trash                   ?                   container
        ?               drink_container         key                 food
        money           ?                       boat                npc_corpse
        pc_corpse       fountain                pill                climbing_eq
        paint           ?                       anvil               auction_ticket
        clan            portal                  poison_powder       lockpick
        instrument      armourers_hammer        mithril             whetstone
        craft           spellcraft              turret_module       forge
        arrestor_unit   driver_unit             reflector_unit      shield_unit
        defensive_turret_module turret          combat_pulse        defensive_pulse
        pipe            pipe_cleaner            smokeable           remains
/;

my @obj_weapon = qw/
        hit         slice       stab        slash
        whip        claw        blast       pound
        crush       grep        bite        pierce
        suction     chop        rake        swipe
        sting       scoop       mash        hack
/;

my @bp_location = qw/
        default     head        eye         arm
        leg         heart       tail        torso
/;

my @mob_sx = qw/
        neuter      male        female
/;

my @mob_rank = qw/
        common      rare        elite       boss        world
/;

my @obj_liquids = qw/
        water       beer           wine          ale
        dark_ale    whisky         lemonade      firebreather
        local       slime_mould    milk          tea
        coffee      blood          salt_water    cola
        holy_water
/;

my @room_st = qw/
        inside              city        field       forest
        hills               mountain    water_swim  water_no_swim
        underwater          air         desert      swamp
        underwater_ground
/;

my %mob_footstep = (
        inside              => [ "FStepInside", "inside" ],
        city                => [ "FStepCity", "city" ],
        field               => [ "FStepField", "field" ],
        forest              => [ "FStepForest", "forest" ],
        hills               => [ "FStepHills", "hills" ],
        mountain            => [ "FStepMountain", "mountain" ],
        water               => [ "FStepWater", "water" ],
        water_swim          => [ "FStepWater", "water" ],
        noswim              => [ "FStepNoSwim", "noswim" ],
        no_swim             => [ "FStepNoSwim", "noswim" ],
        water_no_swim       => [ "FStepNoSwim", "noswim" ],
        underwater          => [ "FStepUnderwater", "underwater" ],
        air                 => [ "FStepAir", "air" ],
        desert              => [ "FStepDesert", "desert" ],
        swamp               => [ "FStepSwamp", "swamp" ],
        underwater_ground   => [ "FStepUnderwaterGround", "underwater_ground" ],
);

my @exit_ds = qw/
        open        close       lock
/;

my @exit_lo = qw/
        none                door        pick            bash
        pick_bash           pass        pick_pass       bash_pass
        pick_bash_pass      wall        door_secret     door_secret_pbp
        secret              secret_wall
/;

my %exit_lookup = (
        n => 0, e => 1, s => 2, w => 3, u => 4, d => 5
);

my %room_rf = (
        none            => 0,
        zero            => 0,
        dark            => 1,
        no_mob          => 4,
        indoors         => 8,
        inside          => 8,
        vault           => 16,
        craft           => 128,
        crafting        => 128,
        spellcraft      => 256,
        spellcrafting   => 256,
        private         => 512,
        safe            => 1024,
        solitary        => 2048,
        pet_shop        => 4096,
        no_recall       => 8192,
        norecall        => 8192,
        silence         => 16384,
        arena           => 32768,
        healing         => 65536,
        freezing        => 131072,
        burning         => 262144,
        no_mount        => 524288,
        toxic           => 1048576,
        no_weather      => 2097152,
        no_undead       => 4194304,
        no_gateway      => 8388608,
        no_drop         => 9223372036854775808,
        nodrop          => 9223372036854775808,

);

my @wear_loc = qw/
        light       finger1     finger2     neck1
        neck2       body        head        legs
        feet        hands       arms        shield
        about       waist       wrist1      wrist2
        wield       hold        dual        float
        pouch       ranged
/;

my %obj_ego = (
    bloodlust => 1,
    soul_stealer => 2,
    firebrand => 4,
    battle_terror => 8,
    imbued => 16,
    balanced => 32,
    turret => 64,
    turret_module => 128,
    chained => 256,
    strengthen => 512,
    constructed => 1024,
    empowered => 2048,
    engraved => 4096,
    serrated => 8192,
    inscribed => 16384,
);

my @trap_dam = qw/
        sleep       teleport    fire        cold
        acid        energy      blunt       pierce
        slash       poison      snare       curse
        hex         spirit
/;

my %trap_trig = (
        move   => 1,
        object => 2,
        room   => 4,
        north  => 8,
        south  => 32,
        east   => 16,
        west   => 64,
        up     => 128,
        down   => 256,
        'open' => 512,
);

# Scribe game names map to the registered functions in server/src/gamble.c.
my %game_str = (
        ult         => 'game_u_l_t',
        highdice    => 'game_high_dice',
        seven       => 'game_seven',
);

my @area_specials = qw /
        school      no_quest    hidden      safe
        no_teleport no_magic    exp_mod     reset_msg
        ambient     ambient_vol music       music_vol
/;



#############################################################################
#
#  Process source file
#
#  Slurp up the source file and read in area header, mobile, object, room
#  and reset data.
#

# Read either checkout convention. Git for Windows runs Perl as msys,
# where writing newlines otherwise mixes LF headers with CRLF source text.
my $area_mode = $^O =~ /^(?:MSWin32|msys|cygwin)$/ ? '>:crlf' : '>:raw';
open(my $fh, '<:crlf', $source_file) or die "Couldn't open the source file `$source_file': $!\n";
my @source = <$fh>;
close $fh;

print "Reading source...\n";

my @native_sections;
my ($fatal, $line, $msg, %area, @recall, @special, @mobs, @objs, @objsets, @rooms, @room_media, @addmobs, @helps, @addobjs, @shops, @games);

while (1) {
    my $next = shift @source;
    last unless $next;
    $line++;
    next unless $next =~ /^\$(\w+)/;
    my $header = $1;
    chomp $header;


    #  Area information

    if ($header eq 'native') {
        my ($section, $end) = $next =~ /^\$native[ \t]+([A-Z_]+)[ \t]+([A-Za-z_][A-Za-z_0-9]*)\s*$/;
        my %allowed = map { $_ => 1 } qw/
            FILE RECALL AREA_SPECIAL HELPS MOBILES MOBPROGS OBJECTS OBJECT_SETS
            ROOMS ROOMS_AMBIENT EXITS_SFX RESETS GAMES SHOPS SPECIALS
        /;
        die "Invalid native section at line $line\n"
                unless $section && $allowed{$section};
        my $body = '';
        my $closed = 0;
        while (@source) {
            my $raw = shift @source;
            $line++;
            if ($raw =~ /^\Q$end\E\r?\n?$/) {
                $closed = 1;
                last;
            }
            $body .= $raw;
        }
        die "Unterminated native $section section\n" unless $closed;
        push @native_sections, [$section, $body];
    }
    elsif ($header eq 'area') {
        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: area: $data\n" if $data;
                next;
            }

            next if &add_field_data(\%area, $field, $data, 'bv au ti ls us le ue');
            print "    line $line: area: unknown field '$field'\n";
        }
    }


    #  Recall information

    elsif ($header eq 'recall') {
        my %recall;
        $recall{'line'} = $line;

        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: recall: $data\n" if $data;
                next;
            }

            next if &add_field_data(\%recall, $field, $data, 'rl');
            print "    line $line: recall: unknown field '$field'\n";
        }

        push @recall, [ %recall ];
    }


    # Area special information

    elsif ($header eq 'special') {
        my %special;
        $special{'line'} = $line;

        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: special: $data\n" if $data;
                next;
            }

            next if &add_field_data(\%special, $field, $data, 'af xp rm rs rv am av mu mv');
            print "    line $line: special: unknown field '$field'\n";
        }

        push @special, [ %special ];
    }

    #  One help entry

    elsif ($header eq 'help') {
        my %help;
        $help{'line'} = $line;

        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if ($field eq 'he') {
                my $start = $line;
                my ($msg, $error) = &get_text_block(\@source);

                if (!$msg) {
                    print "    line $start: help: $error\n";
                    $fatal = 1;
                    last;
                }

                if (!$data) {
                    print "    line $start: help: keywords undefined\n";
                    $fatal = 1;
                }

                $data = "\U$data";
                $help{'he'} = "$data~\n$msg~\n";
                next;
            }

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: help: $data\n" if $data;
                next;
            }

            next if &add_field_data(\%help, $field, $data, 'lv');
            print "    line $line: help: unknown field '$field'\n";
        }

        push @helps, [ %help ];
    }


    #  One mobile

    elsif ($header eq 'mob' || $header eq 'mobile') {
        my %mob;
        $mob{'line'} = $line;

        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if ($field eq 'de') {
                my $start = $line;
                my ($msg, $error) = &get_text_block(\@source);

                if (!$msg) {
                    print "    line $start: mob: $error\n";
                    $fatal = 1;
                    last;
                }
                else {
                    $mob{'de'} = $msg;
                }
                next;
            }

            if ($field eq 'mp') {
                my $start = $line;
                my ($msg, $error) = &get_text_block(\@source);

                if (!$msg) {
                    print "    line $start: mob: $error\n";
                    $fatal = 1;
                    last;
                }
                else {
                    push @{$mob{'mp'}}, "$data~\n$msg~\n";
                }
                next;
            }

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: mob: $data\n" if $data;
                next;
            }

            if ($field eq 'te') {
                if (!$data) {
                    print "    line $line: mob: field 'te' empty\n";
                }
                else {
                    push @{$mob{'te'}}, $data;
                }
                next;
            }

            if ($field eq 'ff') {
                if (!$data) {
                    print "    line $line: mob: field 'ff' empty\n";
                }
                else {
                    push @{$mob{'ff'}}, $data;
                }
                next;
            }
            next if &add_field_data(
                    \%mob, $field, $data,
                    'sp sp2 sp3 spchance vn nm sh lo lv act aff bf sx al rnk archetype res vuln imm atk '
                    . 'hpmod dammod critmod swiftmod '
                    . 'height length weight size language ghostphase');
            print "    line $line: mob: unknown field '$field'\n";
        }

        push @mobs, [ %mob ];
    }


    #  One mobile reset

    elsif ($header eq 'addmob' || $header eq 'addmobile') {
        my %mob;
        $mob{'line'} = $line;

        ADDMOB:
        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: mob: $data\n" if $data;
                next;
            }

            foreach (qw/inv rm/) {
                if ($field eq $_) {
                    if (!$data && $data ne '0') {
                        print "    line $line: addmob: field '$_' empty\n";
                    }
                    else {
                        push @{$mob{$_}}, $data;
                    }
                    next ADDMOB;
                }
            }

            next if &add_field_data(\%mob, $field, $data,
                    'mb num light finger1 finger2 neck1 neck2 body head legs feet hands arms shield about waist wrist1
                     wrist2 wield hold dual float pouch ranged');
            print "    line $line: addmob: unknown field '$field'\n";
        }

        push @addmobs, [ %mob ];
    }


    #  One object

    elsif ($header eq 'obj' || $header eq 'object') {
        my %obj;
        $obj{'line'} = $line;

        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if ($field eq 'ed') {
                my $start = $line;
                my ($msg, $error) = &get_text_block(\@source);

                if (!$msg) {
                    print "    line $start: obj: $error\n";
                    $fatal = 1;
                    last;
                }
                else {
                    push @{$obj{'ed'}}, "$data~\n$msg~\n";
                }
                next;
            }

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: obj: $data\n" if $data;
                next;
            }

            if ($field eq 'ap') {
                if (!$data) {
                    print "    line $line: obj: field 'ap' empty\n";
                }
                else {
                    push @{$obj{'ap'}}, $data;
                }
                next;
            }

            next if &add_field_data(\%obj, $field, $data, 'vn nm sh lo ty ex we wg cost osl v0 v1 v2 v3 trd trt trc eg mi mt');
            print "    line $line: obj: unknown field '$field'\n";
        }

        push @objs, [ %obj ];
    }

    elsif ($header eq 'objset' || $header eq 'objectset') {
        my %set;
        $set{'line'} = $line;

        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if ($field eq 'de') {
                my $start = $line;
                my ($msg, $error) = &get_text_block(\@source);

                if (!$msg) {
                    print "    line $start: objset: $error\n";
                    $fatal = 1;
                    last;
                }
                else {
                    $set{'de'} = $msg;
                }
                next;
            }

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: objset: $data\n" if $data;
                next;
            }

            if ($field eq 'ob' || $field eq 'bt' || $field eq 'ap') {
                push @{$set{$field}}, $data;
                next;
            }

            next if &add_field_data(\%set, $field, $data, 'vn nm');
            print "    line $line: objset: unknown field '$field'\n";
        }

        push @objsets, [ %set ];
    }


    #  One object reset

    elsif ($header eq 'addobj' || $header eq 'addobject') {
        my %obj;
        $obj{'line'} = $line;

        ADDOBJ:
        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: obj: $data\n" if $data;
                next;
            }

            foreach (qw/con rm/) {
                if ($field eq $_) {
                    if (!defined $data || $data eq '') {
                        print "    line $line: addobj: field '$_' empty\n";
                    }
                    else {
                        push @{$obj{$_}}, $data;
                    }
                    next ADDOBJ;
                }
            }

            next if &add_field_data(\%obj, $field, $data, 'ob num lv rm');
            print "    line $line: addobj: unknown field '$field'\n";
        }

        push @addobjs, [ %obj ];
    }


    #  One room

    elsif ($header eq 'room') {
        my %room;
        $room{'line'} = $line;

        ROOM:
        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            foreach my $next (qw/de nde sde wde ede ude dde/) {
                if ($field eq $next) {
                    my $start = $line;
                    my ($msg, $error) = &get_text_block(\@source);

                    if (!$msg) {
                        print "    line $start: room: $error\n";
                        $fatal = 1;
                        next ROOM;
                    }
                    else {
                        $room{$next} = $msg;
                    }
                    next ROOM;
                }
            }

            if ($field eq 'ed') {
                my $start = $line;
                my ($msg, $error) = &get_text_block(\@source);

                if (!$msg) {
                    print "    line $start: room: $error\n";
                    $fatal = 1;
                    last;
                }
                else {
                    push @{$room{'ed'}}, "$data~\n$msg~\n";
                }
                next;
            }

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: room: $data\n" if $data;
                next;
            }

            next if &add_field_data(\%room, $field, $data,
                    'vn rf st an nm n s e w u d rnd nnm snm enm wnm unm dnm ulo dlo wlo elo nlo slo nke ske wke eke uke dke
                     nds sds eds wds uds dds am av mu mv');
            print "    line $line: room: unknown field '$field'\n";
        }

        push @rooms, [ %room ];
    }


    #  One shop

    elsif ($header eq 'shop') {
        my %shop;
        $shop{'line'} = $line;

        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: shop: $data\n" if $data;
                next;
            }

            next if &add_field_data(\%shop, $field, $data, 'vn t1 t2 t3 t4 t5 ps pb oh ch');
            print "    line $line: shop: unknown field '$field'\n";
        }

        push @shops, [ %shop ];
    }

    #  One game

    elsif ($header eq 'game') {
        my %game;
        $game{'line'} = $line;

        while (@source) {
            my ($field, $data) = &get_field_data(\@source);

            if (!$field) {
                last if $data eq 'BREAK';
                print "    line $line: game: $data\n" if $data;
                next;
            }

            $game{'duplicate_gm'} = 1 if $field eq 'gm' && exists $game{'gm'};
            next if &add_field_data(\%game, $field, $data, 'mb gm br mw ch');
            print "    line $line: game: unknown field '$field'\n";
        }

        push @games, [ %game ];
    }


    #  Unknown header

    else {
        print "    line $line: unknown header '$header'\n";
    }
}

my @native_files = grep { $_->[0] eq 'FILE' } @native_sections;
if (@native_files) {
    die "A native FILE must be the only source block\n"
            if @native_files != 1 || @native_sections != 1 || %area
            || @recall || @special || @mobs || @objs || @objsets
            || @rooms || @room_media || @addmobs || @helps
            || @addobjs || @shops || @games || $fatal;
    open(my $native_output, $area_mode, $destination_file)
            or die "Could not write $destination_file: $!\n";
    print {$native_output} $native_files[0]->[1];
    close($native_output) or die "Could not close $destination_file: $!\n";
    print "Retained the native file without changing its records.\n";
    exit 0;
}

if ($fatal) {
    print "\nAborted\n";
    exit 1;
}


#############################################################################
#
#  Subroutine:  Get field and data keys from source file
#

sub get_field_data(\@\$) {
    my $source = shift;
    my ($key, $value);

    while (1) {
        my $next = shift @$source;
        return (0, 'BREAK') if !$next;

        if ($next =~ /(^\$\w+)/) {
            unshift @source, $next;
            return (0, 'BREAK');
        }

        $line++;
        next if $next =~ /^\s*$/;
        chomp $next;
        return ($1, '') if $next =~ /^(\w+)\s*$/;
        next unless $next =~ /^(\w+)\s+(.*\S)/;
        ($key, $value) = ($1, $2);
        $value =~ s/\~//g;
        return ($key, $value);
    }
}


#############################################################################
#
#  Subroutine:  Add a field/data pair during first pass through source file
#

sub add_field_data(\%$$$) {
    my ($var, $field, $data, $list) = @_;

    foreach (split /\s+/, $list) {
        if ($_ eq $field) {
            $$var{$field} = $data;
            return 1;
        }
    }

    return 0;
}


#############################################################################
#
#  Subroutine:  Get a block of text for long and extra descriptions
#

sub get_text_block(\@) {
    my $source = shift;
    my $text = '';

    while (1) {
        my $next = shift @$source;
        return (0, 'unterminated text block') unless $next;

        if ($next =~ /(^\$\w+)/) {
            unshift @source, $next;
            return (0, 'header found in text block');
        }

        $line++;

        if ($next =~ /^~/) {
            return ($text, 0) unless $text eq '';
            return (0, 'text block empty');
        }

        $next =~ s/\~/\^/g;
        $text .= $next;
    }
}


#############################################################################
#
#  Verify data read from source
#
#  Check for missing fields; convert flag and variable keywords to numerical
#  values; check validity of some variables; format data for write to area
#  file.
#

print "Verifying data...\n";

my ($area_errors, %recall_errors, %special_errors, %mob_errors, %mob_vnums, %obj_errors, %obj_vnums, @specials,
        %objset_errors, %objset_vnums, %room_errors, %room_vnums, @resets, %addmob_errors, %room_names,
        %mob_names, %obj_names, %help_errors, %addobj_errors, %game_errors, %shop_errors);


#  Area header

{
    foreach (qw/ti au/) {
        if ($msg = &check_field_defined(\%area, $_)) {
            print "    area: $msg\n";
            $area_errors++;
        }
    }

    foreach (qw/ue le bv/) {
        if ($msg = &check_field_number_range(\%area, $_, 0, 'none')) {
            print "    area: $msg\n";
            $area_errors++;
        }
    }

    foreach (qw/us ls/) {
        if ($msg = &check_field_number_range(\%area, $_, -100, 'none')) {
            print "    area: $msg\n";
            $area_errors++;
        }
    }

    $area{'bv'} = 0 unless exists $area{'bv'};
}


#  Recall header

foreach (0 .. $#recall) {
    my %recall = @{$recall[$_]};
    my $err = "    recall, line $recall{'line'}:";

    foreach (qw/rl/) {
        if ($msg = &check_field_number_range(\%recall, $_, 0, 'none')) {
            print "$err $msg\n";
            $recall_errors{$recall{'line'}}++;
        }
    }
    $recall[$_] = [ %recall ];
}



#  Area special header

foreach (0 .. $#special) {
    my %special = @{$special[$_]};
    my $err = "    special, line $special{'line'}:";

    if (exists($special{'af'})) {
        if ($msg = &check_keyword_list(\%special, 'af', \@area_specials)) {
            print "$err $msg\n";
            $special_errors{$special{'line'}}++;
        }
    }

    if (exists($special{'xp'})) {
        if ($msg = &check_field_number_range(\%special, 'xp', 0, 'none')) {
            print "$err $msg\n";
            $special_errors{$special{'line'}}++;
        }
    }


    # Area reset notification sound file.

    if (exists($special{'rs'})) {
        if ($msg = &check_field_defined(\%special, 'rs')) {
            print "$err $msg\n";
            $special_errors{$special{'line'}}++;
        }
        elsif ($special{'rs'} =~ /\s/) {
            print "$err field 'rs' must not contain spaces: $special{'rs'}\n";
            $special_errors{$special{'line'}}++;
        }
    }


    # Area reset notification sound volume.

    if (exists($special{'rv'})) {
        if ($msg = &check_field_number_range(\%special, 'rv', 0, 100)) {
            print "$err $msg\n";
            $special_errors{$special{'line'}}++;
        }
    }


    # Area ambient file.

    if (exists($special{'am'})) {
        if ($msg = &check_field_defined(\%special, 'am')) {
            print "$err $msg\n";
            $special_errors{$special{'line'}}++;
        }
        elsif ($special{'am'} =~ /\s/) {
            print "$err field 'am' must not contain spaces: $special{'am'}\n";
            $special_errors{$special{'line'}}++;
        }
    }


    # Area ambient volume.

    if (exists($special{'av'})) {
        if ($msg = &check_field_number_range(\%special, 'av', 0, 100)) {
            print "$err $msg\n";
            $special_errors{$special{'line'}}++;
        }
    }


    # Area music file.

    if (exists($special{'mu'})) {
        if ($msg = &check_field_defined(\%special, 'mu')) {
            print "$err $msg\n";
            $special_errors{$special{'line'}}++;
        }
        elsif ($special{'mu'} =~ /\s/) {
            print "$err field 'mu' must not contain spaces: $special{'mu'}\n";
            $special_errors{$special{'line'}}++;
        }
    }


    # Area music volume.

    if (exists($special{'mv'})) {
        if ($msg = &check_field_number_range(\%special, 'mv', 0, 100)) {
            print "$err $msg\n";
            $special_errors{$special{'line'}}++;
        }
    }

    $special[$_] = [ %special ];
}

#  Helps

foreach (0 .. $#helps) {
    my %help = @{$helps[$_]};
    my $err = "    help, line $help{'line'}:";

    $help{'lv'} = 0 if (!exists $help{'lv'} || $help{'lv'} eq '');

    if ($msg = &check_field_number_range(\%help, 'lv', -1, 'none')) {
        print "$err $msg\n";
        $help_errors{$help{'line'}}++;
    }

    if ($msg = &check_field_defined(\%help, 'he')) {
        print "$err $msg\n";
        $help_errors{$help{'line'}}++;
    }

    $helps[$_] = [ %help ];
}


#  Mobiles

foreach (0 .. $#mobs) {
    my %mob = @{$mobs[$_]};
    my $err = "    mob, line $mob{'line'}:";

    foreach (qw/act aff bf sx al rnk/) {
        $mob{$_} = 0 if (!exists $mob{$_} || $mob{$_} eq '');
    }

    foreach (qw/nm sh lo de/) {
        if ($msg = &check_field_defined(\%mob, $_)) {
            print "$err $msg\n";
            $mob_errors{$mob{'line'}}++;
        }
    }

    if ($msg = &check_field_number_range(\%mob, 'vn', 0, 'none')) {
        print "$err $msg\n";
        $mob_errors{$mob{'line'}}++;
    }
    elsif (++$mob_vnums{$mob{'vn'}} > 1) {
        print "$err vnum '$mob{'vn'}' already in use\n";
        $mob_errors{$mob{'line'}}++;
    }

    if ($msg = &check_field_number_range(\%mob, 'lv', 1, 'none')) {
        print "$err $msg\n";
        $mob_errors{$mob{'line'}}++;
    }

    if ($msg = &check_field_number_range(\%mob, 'al', -1000, 1000)) {
        print "$err $msg\n";
        $mob_errors{$mob{'line'}}++;
    }

        if ($msg = &get_single_flag(\%mob, 'sx', \@mob_sx)) {
        print "$err $msg\n";
        $mob_errors{$mob{'line'}}++;
    }

    if ($msg = &get_single_flag(\%mob, 'rnk', \@mob_rank)) {
        print "$err $msg\n";
        $mob_errors{$mob{'line'}}++;
    }

    # Optional creature archetype, independent of rank and special functions.
    # Keep the selected name as text; do not convert it to a table index.

    if (exists $mob{'archetype'}) {
        my $archetype = defined $mob{'archetype'}
                ? lc $mob{'archetype'} : '';

        if (!exists $mob_archetype{$archetype}) {
            print "$err invalid archetype '$archetype'; use one of: "
                    . join(', ', sort keys %mob_archetype) . "\n";
            $mob_errors{$mob{'line'}}++;
        }
        else {
            $mob{'archetype'} = $archetype;
        }
    }

    if ($msg = &get_multiple_flags(\%mob, 'bf', \%mob_bf, '')) {
        print "$err $msg\n";
        $mob_errors{$mob{'line'}}++;
    }

    # Mobile act/aff/bf values remain raw individual masks.
    # The server applies template XOR inheritance when loading the mobile.
    # Do not pre-expand inherited defaults into these exported fields.

    if ($msg = &get_multiple_flags(\%mob, 'act', \%mob_act, '')) {
        print "$err $msg\n";
        $mob_errors{$mob{'line'}}++;
    }

    if ($msg = &get_multiple_flags(\%mob, 'aff', \%mob_aff, '')) {
        print "$err $msg\n";
        $mob_errors{$mob{'line'}}++;
    }

    # Optional percentage scalars. Omission means inherit, not zero.

    foreach my $field (qw/hpmod dammod/) {
        next unless exists $mob{$field};

        if ($msg = &get_mob_percent_modifier(\%mob, $field)) {
            print "$err $msg\n";
            $mob_errors{$mob{'line'}}++;
        }
    }

    # Optional critical/swiftness score adjustments.

    foreach my $field (qw/critmod swiftmod/) {
        next unless exists $mob{$field};

        if ($msg = &get_mob_combat_modifier(\%mob, $field)) {
            print "$err $msg\n";
            $mob_errors{$mob{'line'}}++;
        }
    }

    # Optional absolute metadata. Omission means inherit, not zero.

    foreach my $field (qw/height length weight size language/) {
        next unless exists $mob{$field};

        if ($msg = &get_mob_nonnegative_scalar(\%mob, $field)) {
            print "$err $msg\n";
            $mob_errors{$mob{'line'}}++;
        }
    }

    # Optional initial phase. Inherit is not the same as explicit none.
    if (exists $mob{'ghostphase'}) {
        my $phase = defined $mob{'ghostphase'}
                ? lc $mob{'ghostphase'} : '';

        if ($phase !~ /\A(?:inherit|none|ethereal|semi_material)\z/) {
            print "$err invalid ghostphase '$phase'; use inherit, none, "
                    . "ethereal or semi_material\n";
            $mob_errors{$mob{'line'}}++;
        }
        elsif ($phase eq 'inherit') {
            delete $mob{'ghostphase'};
        }
        else {
            $mob{'ghostphase'} = $phase;
        }
    }

    # Optional individual natural attack-part XOR mask.

    if (exists $mob{'atk'}) {
        if ($msg = &get_attack_part_flags(\%mob, 'atk')) {
            print "$err $msg\n";
            $mob_errors{$mob{'line'}}++;
        }
    }

    # Optional individual resistance XOR masks.
    # Raw masks may overlap because they modify inherited categories.

    foreach my $field (qw/res vuln imm/) {
        next unless exists $mob{$field};

        if (&is_number($mob{$field})
        && ($mob{$field} < 0
        ||  $mob{$field} > $mob_resistance_valid_mask
        || (int($mob{$field}) & ~$mob_resistance_valid_mask))) {
            print "$err field '$field' contains invalid resistance bits: "
                    . "$mob{$field}\n";
            $mob_errors{$mob{'line'}}++;
            next;
        }

        if ($msg = &get_multiple_flags(
                \%mob, $field, \%mob_resistance, '')) {
            print "$err $msg\n";
            $mob_errors{$mob{'line'}}++;
        }
    }

    # Standalone sp retains singleton compatibility.
    # Explicit slots or probabilities use N/P records.
    if (grep { exists $mob{$_} } qw/sp sp2 sp3 spchance/) {
        my ($special_error, $records) =
                format_mob_specials(\%mob, $mob{'vn'} + $area{'bv'});

        if ($special_error) {
            print "$err $special_error\n";
            $mob_errors{$mob{'line'}}++;
        }
        else {
            push @specials, @$records;
        }
    }

    if (exists $mob{'te'}) {
        my @tmp;

        foreach my $next (@{$mob{'te'}}) {
            if ($next =~ /(\S+)\s+(.*)/) {
                my ($percent, $skill) = ($1, $2);

                if (!&is_number($percent)) {
                    print "$err field 'te': percentage value not a number: $percent\n";
                    $mob_errors{$mob{'line'}}++;
                    next;
                }

                if ($percent < 0) {
                    print "$err field 'te': percentage out of range: $percent\n";
                    $mob_errors{$mob{'line'}}++;
                    next;
                }

                $skill =~ s/\'//g;
                push @tmp, "& $percent '$skill'\n";
            }
            else {
                print "$err field 'te': invalid or incomplete\n";
                $mob_errors{$mob{'line'}}++;
            }
        }
        $mob{'te'} = [ @tmp ];
    }

    if (exists $mob{'ff'}) {
        my @tmp;

        foreach my $next (@{$mob{'ff'}}) {
            if (!exists $mob_footstep{$next}) {
                print "$err field 'ff': invalid footstep terrain: $next\n";
                $mob_errors{$mob{'line'}}++;
                next;
            }

            push @tmp, $next;
        }

        $mob{'ff'} = [ @tmp ];
    }

    $mob_names{$mob{'vn'}} = $mob{'sh'}
            unless $mob_errors{$mob{'line'}};

    $mobs[$_] = [ %mob ];
}


#  Objects

foreach (0 .. $#objs) {
    my %obj = @{$objs[$_]};
    my $err = "    obj, line $obj{'line'}:";

    $obj{'cost'} = 0 unless exists $obj{'cost'};
    if ($msg = &check_field_number(\%obj, 'cost')) {
        print "$err $msg\n";
        $obj_errors{$obj{'line'}}++;
    }

    foreach (qw/we ex osl mi/) {
        $obj{$_} = 0 if (!exists $obj{$_} || $obj{$_} eq '');
    }

    foreach (qw/v0 v1 v2 v3/) {
        $obj{$_} = '' unless exists $obj{$_};
    }

    foreach (qw/nm sh lo/) {
        if ($msg = &check_field_defined(\%obj, $_)) {
            print "$err $msg\n";
            $obj_errors{$obj{'line'}}++;
        }
    }

    if ($msg = &check_field_number_range(\%obj, 'vn', 0, 'none')) {
        print "$err $msg\n";
        $obj_errors{$obj{'line'}}++;
    }
    elsif (++$obj_vnums{$obj{'vn'}} > 1) {
        print "$err vnum '$obj{'vn'}' already in use\n";
        $obj_errors{$obj{'line'}}++;
    }

    if ($msg = &check_field_number_range(\%obj, 'wg', 0, 'none')) {
        print "$err $msg\n";
        $obj_errors{$obj{'line'}}++;
    }

    if ($msg = &get_single_flag(\%obj, 'ty', \@obj_ty)) {
        print "$err $msg\n";
        $obj_errors{$obj{'line'}}++;
    }

    if ($msg = &get_multiple_flags(\%obj, 'ex', \%obj_ex, '')) {
        print "$err $msg\n";
        $obj_errors{$obj{'line'}}++;
    }
    elsif (&add_bits($obj{'ex'}) & $obj_ex{'trap'}) {
        if ($msg = &get_single_flag(\%obj, 'trd', \@trap_dam)) {
            print "$err $msg\n";
            $obj_errors{$obj{'line'}}++;
        }
        else {
            $obj{'trd'}--;
        }

        if ($msg = &get_multiple_flags(\%obj, 'trt', \%trap_trig)) {
            print "$err $msg\n";
            $obj_errors{$obj{'line'}}++;
        }

        if ($msg = &check_field_number_range(\%obj, 'trc', 0, 'none')) {
            print "$err $msg\n";
            $obj_errors{$obj{'line'}}++;
        }
    }

    # Ego powers are separate from ordinary extra and wear flags.
    if (&add_bits($obj{'ex'}) & $obj_ex{'ego'}) {
        $obj{'eg'} = 0 unless exists $obj{'eg'};
        if ($msg = &get_multiple_flags(\%obj, 'eg', \%obj_ego, '')) {
            print "$err $msg\n";
            $obj_errors{$obj{'line'}}++;
        }
    }
    elsif (exists $obj{'eg'}) {
        print "$err field 'eg' requires the 'ego' extra flag\n";
        $obj_errors{$obj{'line'}}++;
    }

    if ($msg = &get_multiple_flags(\%obj, 'we', \%obj_we, '')) {
        print "$err $msg\n";
        $obj_errors{$obj{'line'}}++;
    }

    if (exists $obj{'mt'} && ($obj{'mt'} !~ /\S/ || $obj{'mt'} =~ /[~\r\n]/)) {
        print "$err field 'mt': use a nonempty material name without a tilde\n";
        $obj_errors{$obj{'line'}}++;
    }

    if ($obj{'ty'} && ($msg = &check_object_values(\%obj))) {
        $obj_errors{$obj{'line'}} += $msg;
    }

    if ($msg = &check_object_applies(\%obj)) {
        $obj_errors{$obj{'line'}} += $msg;
    }

    $obj_names{$obj{'vn'}} = $obj{'sh'}
            unless $obj_errors{$obj{'line'}};

    $objs[$_] = [ %obj ];
}

#  Objsets

foreach (0 .. $#objsets) {
    my %set = @{$objsets[$_]};
    my $err = "    objset, line $set{'line'}:";

    foreach (qw/vn nm de/) {
        if ($msg = &check_field_defined(\%set, $_)) {
            print "$err $msg\n";
            $objset_errors{$set{'line'}}++;
        }
    }

    if ($msg = &check_field_number_range(\%set, 'vn', 0, 'none')) {
        print "$err $msg\n";
        $objset_errors{$set{'line'}}++;
    }
    elsif (++$objset_vnums{$set{'vn'}} > 1) {
        print "$err vnum '$set{'vn'}' already in use\n";
        $objset_errors{$set{'line'}}++;
    }

    foreach my $field (qw/ob bt/) {
        my @tmp;

        while ($set{$field} && @{$set{$field}}) {
            my $next = shift @{$set{$field}};

            if (!&is_number($next) || $next < 0) {
                print "$err field '$field' invalid: $next\n";
                $objset_errors{$set{'line'}}++;
                next;
            }

            push @tmp, $next;
        }

        push @tmp, 0 while @tmp < 5;
        @tmp = @tmp[0 .. 4];
        $set{$field} = [ @tmp ];
    }

    if ($msg = &check_object_applies(\%set)) {
        $objset_errors{$set{'line'}} += $msg;
    }

    $objsets[$_] = [ %set ];
}

#  Rooms

foreach (0 .. $#rooms) {
    my %room = @{$rooms[$_]};
    my $err = "    room, line $room{'line'}:";

    $room{'an'} = 0 unless exists $room{'an'};
    if ($msg = &check_field_number(\%room, 'an')) {
        print "$err $msg\n";
        $room_errors{$room{'line'}}++;
    }

    foreach (qw/rf st/) {
        $room{$_} = 0 if (!exists $room{$_} || $room{$_} eq '');
    }

    foreach (qw/nm de/) {
        if ($msg = &check_field_defined(\%room, $_)) {
            print "$err $msg\n";
            $room_errors{$room{'line'}}++;
        }
    }

    if ($msg = &check_field_number_range(\%room, 'vn', 0, 'none')) {
        print "$err $msg\n";
        $room_errors{$room{'line'}}++;
    }
    elsif (++$room_vnums{$room{'vn'}} > 1) {
        print "$err vnum '$room{'vn'}' already in use\n";
        $room_errors{$room{'line'}}++;
    }

    if ($msg = &get_single_flag(\%room, 'st', \@room_st)) {
        print "$err $msg\n";
        $room_errors{$room{'line'}}++;
    }

    if ($msg = &get_multiple_flags(\%room, 'rf', \%room_rf, '')) {
        print "$err $msg\n";
        $room_errors{$room{'line'}}++;
    }

    if (exists $room{'rnd'}) {
        $room{'rnd'} = 4 if $room{'rnd'} eq '2d';
        $room{'rnd'} = 6 if $room{'rnd'} eq '3d';

        if ($msg = &check_field_number_range(\%room, 'rnd', -6, 6)) {
            print "$err $msg\n";
            $room_errors{$room{'line'}}++;
        }
        else {
            push @resets, "R 0 " . ($room{'vn'} + $area{'bv'})
                    . " $room{'rnd'}\trandomise exits in $room{'nm'}\n";
        }
    }


    #  Exits

    foreach my $exit (qw/n s e w u d/) {
        if (exists $room{$exit}) {
            $room{$exit . 'lo'} = 0
                    unless exists $room{$exit . 'lo'};

            $room{$exit . 'ke'} = -1
                    unless exists $room{$exit . 'ke'};

            foreach (qw/nm de/) {
                $room{"$exit$_"} = '' unless (exists $room{"$exit$_"});
            }

            if ($msg = &check_field_number_range(\%room, $exit, 0, 'none')) {
                print "$err $msg\n";
                $room_errors{$room{'line'}}++;
            }

            if ($msg = &get_single_flag(\%room, $exit . 'lo', \@exit_lo)) {
                print "$err $msg\n";
                $room_errors{$room{'line'}}++;
            }

            if ($msg = &check_field_number_range(\%room, $exit . 'ke', -1, 'none')) {
                print "$err $msg\n";
                $room_errors{$room{'line'}}++;
            }
            elsif ($room{$exit . 'ke'} >= 0) {
                $room{$exit . 'ke'} += $area{'bv'};
            }

            if (exists $room{$exit . 'ds'}) {
                if ($msg = &get_single_flag(\%room, $exit . 'ds', \@exit_ds)) {
                    print "$err $msg\n";
                    $room_errors{$room{'line'}}++;
                    next;
                }
                else {
                    if ($room{$exit . 'lo'} eq 0
                            || $room{$exit . 'lo'} eq 9
                            || $room{$exit . 'lo'} eq 12
                            || $room{$exit . 'lo'} eq 13) {
                        print "$err field '", $exit, "ds' ignored: exit '$exit' is not a door\n";
                        next;
                    }

                    my %dir = (
                            n => 'north', 's' => 'south', e => 'east',
                            w => 'west', u => 'up', d => 'down'
                    );

                    $room{'nm'} = &strip_colour_tags($room{'nm'});

                    push @resets, "D 0 " . ($room{'vn'} + $area{'bv'})
                            . " $exit_lookup{$exit} $room{$exit . 'ds'}\t"
                            . "$exit_ds[$room{$exit . 'ds'}] "
                            . "$dir{$exit} in $room{'nm'}\n";
                }
            }
        }
        else {
            if (exists $room{$exit . 'ds'}) {
                print "$err field '", $exit, "ds' ignored: no '$exit' exit defined\n";
            }
        }
    }

    #  Room ambient media.

    if (exists $room{'am'} && $room{'am'} ne '') {
        $room{'av'} = 25 unless exists $room{'av'} && $room{'av'} ne '';

        if ($room{'am'} =~ /\s/) {
            print "$err field 'am' must not contain spaces: $room{'am'}\n";
            $room_errors{$room{'line'}}++;
        }
        elsif ($room{'am'} !~ m{^ambient/}) {
            print "$err field 'am' must begin with 'ambient/': $room{'am'}\n";
            $room_errors{$room{'line'}}++;
        }

        if ($msg = &check_field_number_range(\%room, 'av', 0, 100)) {
            print "$err $msg\n";
            $room_errors{$room{'line'}}++;
        }

        push @room_media, ($room{'vn'} + $area{'bv'})
                . " $room{'am'} $room{'av'}\n"
                unless $room_errors{$room{'line'}};
    }


    #  Room music media.

    if (exists $room{'mu'} && $room{'mu'} ne '') {
        $room{'mv'} = 25 unless exists $room{'mv'} && $room{'mv'} ne '';

        if ($room{'mu'} =~ /\s/) {
            print "$err field 'mu' must not contain spaces: $room{'mu'}\n";
            $room_errors{$room{'line'}}++;
        }
        elsif ($room{'mu'} !~ m{^music/}) {
            print "$err field 'mu' must begin with 'music/': $room{'mu'}\n";
            $room_errors{$room{'line'}}++;
        }

        if ($msg = &check_field_number_range(\%room, 'mv', 0, 100)) {
            print "$err $msg\n";
            $room_errors{$room{'line'}}++;
        }

        push @room_media, ($room{'vn'} + $area{'bv'})
                . " $room{'mu'} $room{'mv'}\n"
                unless $room_errors{$room{'line'}};
    }


    $room_names{$room{'vn'}} = $room{'nm'}
            unless $room_errors{$room{'line'}};

    $rooms[$_] = [ %room ];
}


#  Room exit destinations

foreach (0 .. $#rooms) {
    my %room = @{$rooms[$_]};

#    foreach my $exit (qw/n s e w u d/) {
#        if (exists $room{$exit} && &is_number($room{$exit})
#                && !$room_vnums{$room{$exit}}) {
#            print "    room, line $room{'line'}: exit '$exit': "
#                    . "destination undefined: $room{$exit}\n";
#            $room_errors{$room{'line'}}++;
#        }
#    }
}


#  Mobile resets

foreach (0 .. $#addmobs) {
    my %mob = @{$addmobs[$_]};
    my $err = "    addmob, line $mob{'line'}:";
    my @eq = ();

    $mob{'num'} = 1 unless exists $mob{'num'};

    if ($msg = &check_field_number_range(\%mob, 'num', 1, 'none')) {
        print "$err $msg\n";
        $addmob_errors{$mob{'line'}}++;
    }

    if ($msg = &check_field_number_range(\%mob, 'mb', 0, 'none')) {
        print "$err $msg\n";
        $addmob_errors{$mob{'line'}}++;
    }
    elsif (!exists $mob_vnums{$mob{'mb'}}) {
        print "$err field 'mb': mob with vnum '$mob{'mb'}' not defined\n";
        $addmob_errors{$mob{'line'}}++;
    }

    foreach my $pos (0 .. $#wear_loc) {
        next unless exists($mob{$wear_loc[$pos]});

        if ($msg = &check_field_number_range(\%mob, $wear_loc[$pos], 0, 'none')) {
            print "$err $msg\n";
            $addmob_errors{$mob{'line'}}++;
        }

        #if (!exists $obj_vnums{$mob{$wear_loc[$pos]}}) {
        #    print "$err field '$wear_loc[$pos]': object with vnum "
        #            . "'$mob{$wear_loc[$pos]}' not defined\n";
        #    $addmob_errors{$mob{'line'}}++;
        #}

        # So equipping objects from other loaded areas is tolerated
        if (!$obj_names{$mob{$wear_loc[$pos]}})
        {
            $obj_names{$mob{$wear_loc[$pos]}} = "[out-of-area item]";
        }

        push @eq, "E 0 " . ($mob{$wear_loc[$pos]} + $area{'bv'})
                . " 0 $pos\t    equip $obj_names{$mob{$wear_loc[$pos]}}"
                . " ($wear_loc[$pos])\n"
                unless ($addmob_errors{$mob{'line'}}
                        || !$obj_names{$mob{$wear_loc[$pos]}});
    }

    while ($mob{'inv'} && @{$mob{'inv'}}) {
        my $next = shift @{$mob{'inv'}};

        if (!&is_number($next)) {
            print "$err field 'inv' not a number: $next\n";
            $addmob_errors{$mob{'line'}}++;
            next;
        }

        if ($next < 0) {
            print "$err field 'inv' out of range: $next\n";
            $addmob_errors{$mob{'line'}}++;
            next;
        }

        #if (!exists $obj_vnums{$next}) {
        #    print "$err field 'inv': object with vnum '$next' not defined\n";
        #    $addmob_errors{$mob{'line'}}++;
        #}

        # So adding objects from other loaded areas is tolerated
        if (!$obj_names{$next})
        {
            $obj_names{$next} = "[out-of-area item]";
        }

        push @eq, "G 0 " . ($next + $area{'bv'}) . " 0\t    carry $obj_names{$next}\n"
                unless $addmob_errors{$mob{'line'}};
    }

    unless (exists $mob{'rm'}) {
        print "$err field 'rm' not defined\n";
        $addmob_errors{$mob{'line'}}++;
    }
    else {
        while ($mob{'rm'} && @{$mob{'rm'}}) {
            my $next = shift @{$mob{'rm'}};
            next unless exists $mob{'mb'};

            if (!&is_number($next)) {
                print "$err field 'rm' not a number: $next\n";
                $addmob_errors{$mob{'line'}}++;
                next;
            }

            if ($next < 0) {
                print "$err field 'rm' out of range: $next\n";
                $addmob_errors{$mob{'line'}}++;
                next;
            }

            if (!exists $room_vnums{$next}) {
                print "$err field 'rm': room with vnum '$next' not defined\n";
                $addmob_errors{$mob{'line'}}++;
                next;
            }

            $room_names{$next} = &strip_colour_tags($room_names{$next});

            push @resets, ("M 0 " . ($mob{'mb'} + $area{'bv'}) . ' '
                    . $mob{'num'} . ' ' . ($next + $area{'bv'}) . "\tadd "
                    . $mob_names{$mob{'mb'}} . " to "
                    . $room_names{$next} . "\n", @eq);
        }
    }
}


#  Object resets

foreach (0 .. $#addobjs) {
    my %obj = @{$addobjs[$_]};
    my $err = "    addobj, line $obj{'line'}:";

    if ($msg = &check_field_number_range(\%obj, 'ob', 0, 'none')) {
        print "$err $msg\n";
        $addobj_errors{$obj{'line'}}++;
    }
    elsif (!exists $obj_vnums{$obj{'ob'}}) {
        print "$err field 'ob': obj with vnum '$obj{'ob'}' not defined\n";
        $addobj_errors{$obj{'line'}}++;
    }

    if (!exists $obj{'rm'} && !exists $obj{'con'}) {
        print "$err no 'rm' or 'con' fields defined\n";
        $addobj_errors{$obj{'line'}}++;
    }
    else {
        while ($obj{'rm'} && @{$obj{'rm'}}) {
            my $next = shift @{$obj{'rm'}};

            if (!&is_number($next)) {
                print "$err field 'rm' not a number: $next\n";
                $addobj_errors{$obj{'line'}}++;
                next;
            }

            if ($next < 0) {
                print "$err field 'rm' out of range: $next\n";
                $addobj_errors{$obj{'line'}}++;
                next;
            }

            if (!exists $room_vnums{$next}) {
                print "$err field 'rm': room with vnum '$next' not defined\n";
                $addobj_errors{$obj{'line'}}++;
                next;
            }

            $obj{'num'} = 1 unless exists $obj{'num'};

            if ($msg = &check_field_number_range(\%obj, 'num', 1, 'none')) {
                print "$err $msg\n";
                $addobj_errors{$obj{'line'}}++;
                next;
            }

            if ($msg = &check_field_number_range(\%obj, 'lv', 0, 'none')) {
                print "$err $msg\n";
                $addobj_errors{$obj{'line'}}++;
                next;
            }

            #
            # Old 'O' style item-to-room reset
            #
            # push @resets, "O 0 " . ($obj{'ob'} + $area{'bv'}) . " 0 "
            #	. ($next + $area{'bv'}) . "\t$obj_names{$obj{'ob'}} "
            #	. "to $room_names{$next}\n"
            #		unless ($addobj_errors{$obj{'line'}}
            #			|| !$obj_names{$obj{'ob'}});
            #

            push @resets, "I " . ($obj{'ob'} + $area{'bv'})
                    . " $obj{'lv'} " . ($next + $area{'bv'})
                    . " $obj{'num'}\t$obj_names{$obj{'ob'}} to $room_names{$next}\n";
        }

        while ($obj{'con'} && @{$obj{'con'}}) {
            my $next = shift @{$obj{'con'}};

            if (!&is_number($next)) {
                print "$err field 'con' not a number: $next\n";
                $addobj_errors{$obj{'line'}}++;
                next;
            }

            if ($next < 0) {
                print "$err field 'con' out of range: $next\n";
                $addobj_errors{$obj{'line'}}++;
                next;
            }

            unless (exists $obj_vnums{$next}) {
                print "$err field 'con': obj with vnum '$next' not defined\n";
                $addobj_errors{$obj{'line'}}++;
                next;
            }

            if (!$addobj_errors{$obj{'line'}} && $obj_names{$next}
                    && $obj_names{$obj{'ob'}}) {
                push @resets, "P 0 " . ($obj{'ob'} + $area{'bv'}) . " 0 "
                        . ($next + $area{'bv'}) . "\tput $obj_names{$obj{'ob'}} "
                        . "inside $obj_names{$next}\n";
            }
        }
    }
}

#  Games

foreach (0 .. $#games) {
    my %game = @{$games[$_]};
    my $err = "    game, line $game{'line'}:";

    if ($msg = &check_field_number_range(\%game, 'mb', 0, 'none')) {
        print "$err $msg\n";
        $game_errors{$game{'line'}}++;
    }
    elsif (!$mob_vnums{$game{'mb'}}) {
        print "$err mob with vnum '$game{'mb'}' is undefined\n";
        $game_errors{$game{'line'}}++;
    }

    foreach (qw/br mw ch/) {
        if ($msg = &check_field_number_range(\%game, $_, 0, 'none')) {
            print "$err $msg\n";
            $game_errors{$game{'line'}}++;
        }
    }

    if ($game{'duplicate_gm'}) {
        print "$err field 'gm' may only be set once\n";
        $game_errors{$game{'line'}}++;
    }
    elsif ($msg = &check_field_defined(\%game, 'gm')) {
        print "$err $msg\n";
        $game_errors{$game{'line'}}++;
    }
    elsif (!exists $game_str{$game{'gm'}}) {
        my $names = join(', ', sort keys %game_str);
        print "$err field 'gm' must name one game ($names): '$game{'gm'}'\n";
        $game_errors{$game{'line'}}++;
    }

    $games[$_] = "M $game{'mb'} $game_str{$game{'gm'}} \t\t $game{'br'}\t$game{'mw'} $game{'ch'}\n"
            unless $game_errors{$game{'line'}};
}

#  Shops

foreach (0 .. $#shops) {
    my %shop = @{$shops[$_]};
    my $err = "    shop, line $shop{'line'}:";

    foreach (qw/t1 t2 t3 t4 t5/) {
        $shop{$_} = 0 if (!exists $shop{$_} || $shop{$_} eq '');
    }

    if ($msg = &check_field_number_range(\%shop, 'vn', 0, 'none')) {
        print "$err $msg\n";
        $shop_errors{$shop{'line'}}++;
    }
    elsif (!$mob_vnums{$shop{'vn'}}) {
        print "$err mob with vnum '$shop{'vn'}' is undefined\n";
        $shop_errors{$shop{'line'}}++;
    }

    foreach (qw/pb ps/) {
        if ($msg = &check_field_number_range(\%shop, $_, 0, 'none')) {
            print "$err $msg\n";
            $shop_errors{$shop{'line'}}++;
        }
    }

    foreach (qw/oh ch/) {
        if ($msg = &check_field_number_range(\%shop, $_, 0, 23)) {
            print "$err $msg\n";
            $shop_errors{$shop{'line'}}++;
        }
    }

    foreach (qw/t1 t2 t3 t4 t5/) {
        if ($msg = &get_single_flag(\%shop, $_, \@obj_ty)) {
            print "$err $msg\n";
            $shop_errors{$shop{'line'}}++;
        }
    }

    $shops[$_] = $shop{'vn'} + $area{'bv'} . " $shop{'t1'} $shop{'t2'} "
            . "$shop{'t3'} $shop{'t4'} $shop{'t5'} $shop{'pb'} $shop{'ps'} $shop{'oh'} "
            . "$shop{'ch'}\tshop run by $mob_names{$shop{'vn'}}\n"
            unless $shop_errors{$shop{'line'}};
}

#############################################################################
#
#  Subroutine:  Condense extended number format
#

sub strip_colour_tags {
    my ($input_str) = @_;

    $input_str =~ s/<\d{1,3}>//g;

    return $input_str;
}

sub add_bits($) {
    my @bits = split /\|/, shift;
    my $num = 0;

    foreach (@bits) {
        $num += $_;
    }

    return $num;
}


#############################################################################
#
#  Subroutine:  Check object applies are valid
#

sub check_object_applies(\%) {
    my $obj = shift;
    my $errors = 0;
    my $err = "    obj, line $$obj{'line'}:";
    my @applies = ();

    return 0 unless $$obj{'ap'};

    APPLY:
    while (my $next = shift @{$$obj{'ap'}}) {
        if ($next =~ /(\w+)\s+(.+)/) {
            my ($app, $adj) = ($1, $2);

            foreach my $i (0 .. $#obj_app) {
                if ($app eq $obj_app[$i] || $app eq $i) {
                    if (!&is_number($adj)) {
                        print "$err apply '$app': invalid modifier: '$adj'\n";
                        $errors++;
                    }
                    else {
                        push @applies, "$i $adj\n";
                    }
                    next APPLY;
                }
            }

            print "$err apply '$app': invalid apply type\n";
            $errors++;
            next;
        }

        print "$err field 'ap' invalid or incomplete: $next\n";
        $errors++;
    }

    $$obj{'ap'} = [ @applies ];
    return $errors;
}


#############################################################################
#
#  Subroutine:  Check object values are correct
#

sub check_object_values(\%) {
    my $obj = shift;
    my $errors = 0;
    my $err = "    obj, line $$obj{'line'}:";
    my $msg;

    #  Don't expect to have these two errors; better safe than sorry

    if (!exists $$obj{'ty'}) {
        print "$err check_object_values: 'ty' undefined\n";
        return 1;
    }

    my $type = $$obj{'ty'};

    if (!&is_number($type)) {
        print "$err check_object_values: 'ty' is not a number\n";
        return 1;
    }

    $err .= " type '$obj_ty[$type]':";


    # These two spells require a player, an argument and a warp stone.
    my @slots = ($type == 2 || $type == 10 || $type == 28 || $type == 26 || $type == 54)
              ? qw/v1 v2 v3/
              : ($type == 3 || $type == 4 || $type == 50 || $type == 51) ? ('v3') : ();
    for my $slot (@slots) {
        my $spell = $$obj{$slot} || '';
        $spell =~ s/'//g;
        if ($spell =~ /^\s*(create\s+portkey|nexus)\s*$/i) {
            print "$err $slot '$spell' must be cast directly by a player\n";
            $errors++;
        }
    }

    #  Light sources

    if ($type == 1) {

        foreach (qw/v0 v1 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }

        if ($msg = &get_single_flag($obj, 'v0', \@bp_location)) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &check_field_number($obj, 'v2')) {
            print "$err $msg\n";
            $errors++;
        }
    }


    #  Scrolls, potions, paints, pills, smokeables

    elsif ($type == 2 || $type == 10 || $type == 28 || $type == 26 || $type == 54) {
        print "$err warning: values 'v1', 'v2' and 'v3' all undefined\n"
                if (!$$obj{'v1'} && !$$obj{'v2'} && !$$obj{'v3'});

        foreach (qw/v1 v2 v3/) {
            $$obj{$_} =~ s/\'//g;
        }

        if ($msg = &check_field_number_range($obj, 'v0', 1, 'none')) {
            print "$err $msg\n";
            $errors++;
        }
    }


    #  Wands, staves

    elsif ($type == 3 || $type == 4) {
        print "$err warning: value 'v3' undefined\n"
                unless $$obj{'v3'};

        $$obj{'v3'} =~ s/\'//g;

        if ($msg = &check_field_number_range($obj, 'v0', 1, 'none')) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &check_field_number_range($obj, 'v1', 0, 'none')) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &check_field_number_range($obj, 'v2', 0, 'none')) {
            print "$err $msg\n";
            $errors++;
        }
    }


    #  Weapons

    elsif ($type == 5) {

        foreach (qw/v0 v1 v2/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }

        if ($msg = &get_single_flag($obj, 'v0', \@bp_location)) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &get_single_flag($obj, 'v3', \@obj_weapon)) {
            print "$err $msg\n";
            $errors++;
        }
    }

    # Digging implement

    elsif ($type == 6) {
        foreach (qw/v0 v1 v2 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }

        if (!$$obj{'v0'} && !$$obj{'v1'} && !$$obj{'v2'} && !$$obj{'v3'}) {
            print "$err warning: values 'v0' through 'v3' all zero\n";
        }

        foreach (qw/v0 v1 v2 v3/) {
            if ($msg = &check_field_number_range($obj, $_, 0, 'none')) {
                print "$err $msg\n";
                $errors++;
            }
        }
    }

    # Hoards

    elsif ($type == 7) {
        foreach (qw/v0 v1 v2 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }

        if (!$$obj{'v0'} && !$$obj{'v1'} && !$$obj{'v2'} && !$$obj{'v3'}) {
            print "$err warning: values 'v0' through 'v3' all zero\n";
        }

        foreach (qw/v0 v1 v2 v3/) {
            if ($msg = &check_field_number_range($obj, $_, 0, 'none')) {
                print "$err $msg\n";
                $errors++;
            }
        }
    }

    # Armour

    elsif ($type == 9) {

        foreach (qw/v0 v1 v2 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }

        if ($msg = &get_single_flag($obj, 'v1', \@bp_location)) {
            print "$err $msg\n";
            $errors++;
        }
    }


    #  Containers

    elsif ($type == 15) {
        clear_field($obj, 'v3');

        if ($msg = &check_field_number_range($obj, 'v0', 0, 'none')) {
            print "$err $msg\n";
            $errors++;
        }

        if (&is_number($$obj{'v1'})) {
            if ($msg = &check_field_number_range($obj, 'v1', 0, 15)) {
                print "$err $msg\n";
                $errors++;
            }
        }
        else {
            if ($msg = &get_multiple_flags($obj, 'v1', \%obj_container, 'sum')) {
                print "$err $msg\n";
                $errors++;
            }
        }

        $$obj{'v2'} = -1 if $$obj{'v2'} eq '';

        if (&is_number($$obj{'v2'})) {
            if ($msg = &check_field_number_range($obj, 'v2', -1, 'none')) {
                print "$err $msg\n";
                $errors++;
            }
            else {
                $$obj{'v2'} += $area{'bv'} unless $$obj{'v2'} < 0;
            }
        }
    }


    #  Drink containers

    elsif ($type == 17) {
        if ($msg = &check_field_number_range($obj, 'v0', 0, 'none')) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &check_field_number_range($obj, 'v1', 0, 'none')) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &get_single_flag($obj, 'v2', \@obj_liquids)) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &check_field_number($obj, 'v3')) {
            print "$err $msg\n";
            $errors++;
        }
    }


    #  Food

    elsif ($type == 19) {
        clear_field($obj, 'v1 v2');

        if ($msg = &check_field_number_range($obj, 'v0', 0, 'none')) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &check_field_number($obj, 'v3')) {
            print "$err $msg\n";
            $errors++;
        }
    }


    #  Money

    elsif ($type == 20) {
        foreach (qw/v0 v1 v2 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }

        if (!$$obj{'v0'} && !$$obj{'v1'} && !$$obj{'v2'} && !$$obj{'v3'}) {
            print "$err warning: values 'v0' through 'v3' all zero\n";
        }

        foreach (qw/v0 v1 v2 v3/) {
            if ($msg = &check_field_number_range($obj, $_, 0, 'none')) {
                print "$err $msg\n";
                $errors++;
            }
        }
    }

    #  Fountains

    elsif ($type == 25) {

        foreach (qw/v0 v1 v2 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }

        # Which liquid?

        if ($msg = &get_single_flag($obj, 'v2', \@obj_liquids)) {
            print "$err $msg\n";
            $errors++;
        }
        # Is it poisoned?

        if ($msg = &check_field_number($obj, 'v3')) {
            print "$err $msg\n";
            $errors++;
        }
    }

    #  Portals

    elsif ($type == 33) {
        if ($msg = &check_field_number_range($obj, 'v0', -1, 'none')) {
            print "$err $msg\n";
            $errors++;
        }
        else {
            $$obj{'v0'} += $area{'bv'};
        }

        if ($msg = &check_field_number_range($obj, 'v1', -1, 'none')) {
            print "$err $msg\n";
            $errors++;
        }
        else {
            $$obj{'v1'} += $area{'bv'};
        }

        if ($msg = &check_field_number_range($obj, 'v2', 0, 'none')) {
            print "$err $msg\n";
            $errors++;
        }

        if ($msg = &check_field_number_range($obj, 'v3', 0, 'none')) {
            print "$err $msg\n";
            $errors++;
        }
    }

    # Key

    elsif ($type == 18) {

        foreach (qw/v0 v1 v2 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }
    }

    # Crafting item

    elsif ($type == 40) {

        foreach (qw/v0 v1 v2 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }
    }

    # Spellcrafting item

    elsif ($type == 41) {

        foreach (qw/v0 v1 v2 v3/) {
            if (!$$obj{$_}) {
                $$obj{$_} = 0;
            }
        }
    }


    #  The rest

    else {
        clear_field($obj, 'v0 v1 v2 v3');
    }

    return $errors;
}


#############################################################################
#
#  Subroutine:  Clear field
#

sub clear_field(\%$) {
    my ($var, $list) = @_;

    foreach (split /\s+/, $list) {
        $$var{$_} = '' if exists $$var{$_};
    }
}


#############################################################################
#
#  Subroutine:  Find multiple values for a field
#

# Normalise an individual HP or attack-damage percentage adjustment.
sub get_mob_percent_modifier(\%$) {
    my ($var, $field) = @_;

    return "field '$field' is missing" unless exists $$var{$field};

    my $text = $$var{$field};
    return "field '$field' is empty"
            if !defined($text) || $text eq '';

    if ($text =~ /\Ainherit\z/i) {
        $$var{$field} = 'inherit';
        return 0;
    }

    return "field '$field' requires a signed decimal integer or inherit"
            unless $text =~ /\A[+-]?[0-9]+\z/;

    my $value = Math::BigInt->new($text);

    if ($value->bcmp('-99') < 0 || $value->bcmp('2147483647') > 0) {
        return "field '$field' must be between -99 and 2147483647, "
                . "or inherit";
    }

    $$var{$field} = $value->bstr();
    return 0;
}

# Critical/swiftness adjustments are score points, not HP/damage percentages.
sub get_mob_combat_modifier(\%$) {
    my ($var, $field) = @_;

    return "field '$field' is missing" unless exists $$var{$field};

    my $text = $$var{$field};
    return "field '$field' is empty"
            if !defined($text) || $text eq '';

    if ($text =~ /\Ainherit\z/i) {
        $$var{$field} = 'inherit';
        return 0;
    }

    return "field '$field' requires a signed decimal integer or inherit"
            unless $text =~ /\A[+-]?[0-9]+\z/;

    my $value = Math::BigInt->new($text);

    if ($value->bcmp('-100') < 0 || $value->bcmp('100') > 0) {
        return "field '$field' must be between -100 and 100, or inherit";
    }

    $$var{$field} = $value->bstr();
    return 0;
}

# Build legacy singleton or explicit slot/percentage records.
# The server, not Scribe, expands template inheritance.
sub format_mob_specials {
    my ($mob, $vnum) = @_;
    my @records;
    my %registered = map { $_ => 1 } @mob_spec;
    my @fields = qw/sp sp2 sp3/;

    foreach my $field (@fields) {
        next unless exists $mob->{$field};

        my $name = $mob->{$field};

        return (
                "field '$field' requires a special name, none or inherit",
                [])
                if !defined($name) || $name eq '';

        return ("invalid special in '$field': $name", [])
                unless $name eq 'none'
                    || $name eq 'inherit'
                    || $registered{$name};
    }

    my $extended = exists($mob->{'sp2'})
                || exists($mob->{'sp3'})
                || exists($mob->{'spchance'});

    if (!$extended) {
        push @records, "M $vnum $mob->{'sp'}\t$mob->{'sh'}\n"
                if exists $mob->{'sp'};

        return (undef, \@records);
    }

    for my $slot (0 .. 2) {
        my $field = $fields[$slot];

        push @records,
                'N ' . $vnum . ' ' . ($slot + 1)
                . " $mob->{$field}\n"
                if exists $mob->{$field};
    }

    if (exists $mob->{'spchance'}) {
        my $text = $mob->{'spchance'};

        if (defined($text)
        && ($text eq 'inherit' || $text eq 'auto')) {
            push @records, "P $vnum $text\n";
        }
        elsif (defined($text)
        && $text =~ /\A([0-9]+)\s+([0-9]+)\s+([0-9]+)\z/) {
            my @p = map { Math::BigInt->new($_) } ($1, $2, $3);

            foreach my $p (@p) {
                return (
                        "spchance entries must be integers from 0 to 100",
                        [])
                        if $p->bcmp('100') > 0;
            }

            my $total = 0;
            $total += $_->numify() foreach @p;

            return (
                    "spchance must total 100 "
                    . "(0/0/0 only for an empty set)",
                    [])
                    if $total != 100 && $total != 0;

            push @records,
                    "P $vnum "
                    . join(' ', map { $_->bstr() } @p)
                    . "\n";
        }
        else {
            return (
                    "spchance requires three integer percentages, "
                    . "auto or inherit",
                    []);
        }
    }

    # Final compatibility with inherited names/weights is checked by DD4.
    return (undef, \@records);
}

# Normalise absolute dimension values and raw language codes.
sub get_mob_nonnegative_scalar(\%$) {
    my ($var, $field) = @_;

    return "field '$field' is missing" unless exists $$var{$field};

    my $text = $$var{$field};
    return "field '$field' is empty"
            if !defined($text) || $text eq '';

    if ($text =~ /\Ainherit\z/i) {
        $$var{$field} = 'inherit';
        return 0;
    }

    return "field '$field' requires a non-negative integer or inherit"
            unless $text =~ /\A[+-]?[0-9]+\z/;

    my $value = Math::BigInt->new($text);

    if ($value->bcmp('0') < 0 || $value->bcmp('2147483647') > 0) {
        return "field '$field' must be between 0 and 2147483647, or inherit";
    }

    $$var{$field} = $value->bstr();
    return 0;
}

# Parse attack-part keywords or one combined decimal mask exactly.
sub get_attack_part_flags(\%$) {
    my ($var, $field) = @_;

    return "field '$field' is missing" unless exists $$var{$field};

    my $text = $$var{$field};
    return "field '$field' is empty"
            if !defined($text) || $text =~ /\A\s*\z/;

    my $mask = Math::BigInt->new(0);

    if ($text =~ /\A[0-9]+\z/) {
        $mask = Math::BigInt->new($text);
    }
    else {
        foreach my $name (split /\s+/, $text) {
            next if $name eq '';

            return "field '$field' has invalid attack part: $name"
                    unless exists $mob_attack_parts{$name};

            $mask->bior($mob_attack_parts{$name});
        }
    }

    if ($mask->copy()->band($mob_attack_parts_valid_mask)->bcmp($mask) != 0) {
        return "field '$field' contains undefined attack-part bits: $text";
    }

    $$var{$field} = $mask->bstr();
    return 0;
}

sub get_multiple_flags(\%$\%$) {
    my ($var, $field, $list, $sum) = @_;
    my %flags = ();

    return $msg if ($msg = &check_field_defined($var, $field));

    if (&is_number($$var{$field})) {
        return "field '$field' out of range: $$var{$field}"
                if ($$var{$field} < 0);
        return 0;
    }

    CHECK:
    foreach my $next (split /\s+/, $$var{$field}) {
        foreach (keys %$list) {
            if ($next eq $_) {
                $flags{$_}++;
                next CHECK;
            }
        }
        return "field '$field' has invalid flag: $next";
    }

    $$var{$field} = '';
    $$var{$field} = 0 if $sum;

    my @sorted = sort {$$list{$a} <=> $$list{$b}} keys %flags;

    my %seen = ();

    foreach (@sorted) {
        next if $seen{$$list{$_}}++;
        if ($sum) {
            $$var{$field} += $$list{$_};
        }
        else {
            $$var{$field} .= '|' if $$var{$field};
            $$var{$field} .= $$list{$_};
        }
    }
}


#############################################################################
#
#  Subroutine:  Find a single value for a field
#

sub get_single_flag(\%$\@) {
    my ($var, $field, $list) = @_;
    return $msg if ($msg = &check_field_defined($var, $field));

    foreach my $i (0 .. $#$list) {
        if ($$var{$field} eq $i || $$var{$field} eq $$list[$i]) {
            $$var{$field} = $i;
            return 0;
        }
    }

    return "field '$field' has invalid value: $$var{$field}";
}

#############################################################################
#
#   Subroutine:   Validate a list of text keywords against an array
#

sub check_keyword_list(\%$) {
    my ($var, $field, $checklist) = @_;
    my $msg;

     # Check if the key exists in the hash.
    if (exists $var->{$field}) {
        # Split the string into an array of words.
        my @words = split(' ', $var->{$field});
        my $word_len = @words;

        if ($word_len < 1) {
            $msg = "Error: key '$field' exists, but has no value";
            return $msg;
        }

        foreach my $word (@words) {
            unless (grep { $_ eq $word } @$checklist) {
                # If the word is not found in the checklist, set the error message.
                $msg = "Error: '$word' is not a valid flag";
                last; # Exit the loop after finding the first unmatched word.
            }
        }
    } else {
        $msg = "Error: The field '$field' does not exist in the hash.";
    }

    return $msg;
}


#############################################################################
#
#  Subroutine:  Check if a field is missing or empty
#

sub check_field_defined(\%$) {
    my ($var, $field) = @_;
    return "field '$field' is missing" unless exists $$var{$field};
    return "field '$field' is empty" if $$var{$field} eq '';
    return 0;
}


#############################################################################
#
#  Check if a field is a number
#

sub check_field_number(\%$) {
    return &check_field_number_range(shift, shift, 'none', 'none');
}



sub check_field_number_range {
    my ($var, $field, $lower, $upper) = @_;
    my $msg;

    return $msg if ($msg = &check_field_defined($var, $field));

    return "field '$field' not a number: $$var{$field}"
            unless (&is_number($$var{$field}));

    return "field '$field' out of range: $$var{$field}"
            if (&is_number($lower) && $lower > $$var{$field}
                    || &is_number($upper) && $upper < $$var{$field});
    return 0;
}

sub is_number($) {
    my $var = shift;
    chomp $var;
    return 1 if ($var =~ /^[-\d]\d*$/ && $var ne '-');
    return 0;
}


#############################################################################
#
#  Report any errors
#

# A section has one source of data, either native records or friendly fields.
my %ordinary_sections = (
    RECALL => scalar @recall, AREA_SPECIAL => scalar @special,
    HELPS => scalar @helps, MOBILES => scalar @mobs,
    OBJECTS => scalar @objs, OBJECT_SETS => scalar @objsets,
    ROOMS => scalar @rooms, ROOMS_AMBIENT => scalar @room_media,
    RESETS => scalar @resets, GAMES => scalar @games,
    SHOPS => scalar @shops, SPECIALS => scalar @specials
);
foreach my $native (@native_sections) {
    die "Native $native->[0] conflicts with ordinary source fields\n"
            if $ordinary_sections{$native->[0]};
}


if ($area_errors || keys %recall_errors || keys %special_errors || keys %mob_errors
        || keys %obj_errors || keys %objset_errors || keys %room_errors || keys %addmob_errors
        || keys %addobj_errors || keys %help_errors || keys %shop_errors
        || keys %game_errors) {
    sub errors($) {
        my $num = shift;
        my $text = "$num error";
        $text .= 's' unless $num == 1;
        return $text . "\n";
    }

    print "\nErrors:\n";

    if ($area_errors) {
        print "    area: ", errors($area_errors);
    }
    foreach (keys %recall_errors) {
        print "    recall, line $_: ", errors($recall_errors{$_});
    }
    foreach (keys %special_errors) {
        print "    special, line $_: ", errors($special_errors{$_});
    }
    foreach (keys %recall_errors) {
        print "    recall, line $_: ", errors($recall_errors{$_});
    }
    foreach (keys %special_errors) {
        print "    special, line $_: ", errors($special_errors{$_});
    }
    foreach (keys %help_errors) {
        print "    help, line $_: ", errors($help_errors{$_});
    }
    foreach (keys %mob_errors) {
        print "    mob, line $_: ", errors($mob_errors{$_});
    }
    foreach (keys %obj_errors) {
        print "    obj, line $_: ", errors($obj_errors{$_});
    }
    foreach (keys %objset_errors) {
        print "    objset, line $_: ", errors($objset_errors{$_});
    }
    foreach (keys %room_errors) {
        print "    room, line $_: ", errors($room_errors{$_});
    }
    foreach (keys %addmob_errors) {
        print "    addmob, line $_: ", errors($addmob_errors{$_});
    }
    foreach (keys %addobj_errors) {
        print "    addobj, line $_: ", errors($addobj_errors{$_});
    }
    foreach (keys %shop_errors) {
        print "    shop, line $_: ", errors($shop_errors{$_});
    }

    foreach (keys %game_errors) {
        print "    game, line $_: ", errors($game_errors{$_});
    }

    exit 1;
}


#############################################################################
#
#  Move existing destination file
#

if (-e "$destination_file") {
    $| = 1;
    print "Moving file `$destination_file' to `$destination_file.old'... ";
    if (!rename("$destination_file", "$destination_file.old")) {
        print "error: $!\n";
    }
    else {
        print "\n";
    }
}


#############################################################################
#
#  Format area file
#

print "Writing file...\n";

open(AREA, $area_mode, $destination_file)
        || die "Couldn't create destination file: $!\n";


# DD4 applies area rules when it reads rooms. A native section belongs
# in the same place as one generated from ordinary Scribe fields.
sub print_native {
    my ($name, $sections) = @_;
    for my $section (@$sections) {
        next unless $section->[0] eq $name;
        print AREA "#$name\n$section->[1]";
        print AREA "\n" unless $section->[1] =~ /\n\z/;
        print AREA "\n";
    }
}

#  Print area header

print AREA "#AREA $area{'au'}~ $area{'ti'}~\n"
        . "$area{'ls'} $area{'us'} $area{'le'} $area{'ue'}\n\n";


#  Print recall

print_native('RECALL', \@native_sections);
if (@recall) {
    print AREA "#RECALL\n";

    foreach (@recall) {
        my %recall= @{$_};
        print AREA "$recall{'rl'}\n\n";
    }
}


#  Print area special

print_native('AREA_SPECIAL', \@native_sections);
if (@special) {
    print AREA "#AREA_SPECIAL\n";

    foreach (@special) {
        my %special= @{$_};
        if ($special{'af'})
        {
            foreach (split / /, $special{'af'}) {
                print AREA "$_\n";
            }
        }

        if ($special{'xp'})
        {
            print AREA "exp_mod $special{'xp'}\n";
        }

        if ($special{'rm'})
        {
            print AREA "reset_msg $special{'rm'}\n~\n";
        }

        if (exists $special{'rs'} && $special{'rs'} ne '')
        {
            print AREA "reset_sound $special{'rs'}\n";
        }

        if (exists $special{'rv'} && $special{'rv'} ne '')
        {
            print AREA "reset_sound_vol $special{'rv'}\n";
        }

        if (exists $special{'am'} && $special{'am'} ne '')
        {
            print AREA "ambient $special{'am'}\n";
        }

        if (exists $special{'av'} && $special{'av'} ne '')
        {
            print AREA "ambient_vol $special{'av'}\n";
        }

        if (exists $special{'mu'} && $special{'mu'} ne '')
        {
            print AREA "music $special{'mu'}\n";
        }

        if (exists $special{'mv'} && $special{'mv'} ne '')
        {
            print AREA "music_vol $special{'mv'}\n";
        }
    }

    print AREA "\$\n\n";
}

#  Print helps

print_native('HELPS', \@native_sections);
if (@helps) {
    print AREA "#HELPS";

    foreach (@helps) {
        my %help = @{$_};
        print AREA "\n$help{'lv'} $help{'he'}";
    }

    print AREA "0 \$\~\n\n";
}


#  Print mobs

print_native('MOBILES', \@native_sections);
if (@mobs) {
    print AREA "#MOBILES";

    foreach (@mobs) {
        my %mob = @{$_};

        print AREA "\n#" . ($mob{'vn'} + $area{'bv'}) . "\n$mob{'nm'}~\n$mob{'sh'}~\n"
                . "$mob{'lo'}\n~\n$mob{'de'}~\n$mob{'act'} $mob{'aff'} $mob{'al'} S\n"
                . "$mob{'lv'} 0 0 0d0+0 0d0+0\n$mob{'bf'} 0\n0 0 $mob{'sx'}\n";

        if ($mob{'mp'}) {
            while ($mob{'mp'} && @{$mob{'mp'}}) {
                print AREA '>', shift @{$mob{'mp'}};
            }
            print AREA "|\n";
        }

        # Emit a selection when an archetype was supplied, even at common rank.
        # Without an archetype, preserve the previous rank-only output.

        if (exists $mob{'archetype'} || $mob{'rnk'} >= 1) {
            my $archetype = exists $mob{'archetype'}
                    ? $mob{'archetype'} : 'reserved';
            my $rank = $mob_rank[$mob{'rnk'}];

            print AREA "< $archetype~ $rank~\n";
        }

        while ($mob{'te'} && @{$mob{'te'}}) {
            print AREA shift @{$mob{'te'}};
        }

        while ($mob{'ff'} && @{$mob{'ff'}}) {
            my $terrain = shift @{$mob{'ff'}};
            my ($field, $suffix) = @{$mob_footstep{$terrain}};
            my $full_vnum = $mob{'vn'} + $area{'bv'};

            print AREA "$field sfx.foley.mob.$full_vnum.$suffix~\n";
        }

        print AREA "MobResists $mob{'res'}\n"
                if exists $mob{'res'};

        print AREA "MobVulnerabilities $mob{'vuln'}\n"
                if exists $mob{'vuln'};

        print AREA "MobImmunes $mob{'imm'}\n"
                if exists $mob{'imm'};

        print AREA "MobAttackParts $mob{'atk'}\n"
                if exists $mob{'atk'};

        print AREA "MobHPMod $mob{'hpmod'}\n"
                if exists $mob{'hpmod'};

        print AREA "MobDamMod $mob{'dammod'}\n"
                if exists $mob{'dammod'};

        print AREA "MobCritMod $mob{'critmod'}\n"
                if exists $mob{'critmod'};

        print AREA "MobSwiftMod $mob{'swiftmod'}\n"
                if exists $mob{'swiftmod'};

        print AREA "MobHeight $mob{'height'}\n"
                if exists $mob{'height'};

        print AREA "MobLength $mob{'length'}\n"
                if exists $mob{'length'};

        print AREA "MobWeight $mob{'weight'}\n"
                if exists $mob{'weight'};

        print AREA "MobSize $mob{'size'}\n"
                if exists $mob{'size'};

        print AREA "MobLanguage $mob{'language'}\n"
                if exists $mob{'language'};

        print AREA "MobGhostPhase $mob{'ghostphase'}\n"
                if exists $mob{'ghostphase'};
    }

    print AREA "#0\n\n";
}


print_native('MOBPROGS', \@native_sections);
#  Print objects

print_native('OBJECTS', \@native_sections);
if (@objs) {
    print AREA "#OBJECTS";

    foreach (@objs) {
        my %obj = @{$_};

        print AREA "\n#" . ($obj{'vn'} + $area{'bv'}) . "\n$obj{'nm'}~\n"
                . "$obj{'sh'}~\n$obj{'lo'}~\n~\n$obj{'ty'} $obj{'ex'} ";

        if (&add_bits($obj{'ex'}) & $obj_ex{'trap'}) {
            print AREA "$obj{'trt'} $obj{'trd'} $obj{'trc'} ";
        }

        if (&add_bits($obj{'ex'}) & $obj_ex{'ego'}) {
            print AREA "$obj{'eg'} ";
        }

        print AREA "$obj{'we'}\n$obj{'v0'}~ $obj{'v1'}~ $obj{'v2'}~ "
                . "$obj{'v3'}~\n$obj{'wg'} $obj{'cost'} $obj{'osl'}\n";

        while ($obj{'ed'} && @{$obj{'ed'}}) {
            print AREA "E\n", shift @{$obj{'ed'}};
        }

        while ($obj{'ap'} && @{$obj{'ap'}}) {
            print AREA "A\n", shift @{$obj{'ap'}};
        }

        if ($obj{'mi'}) {
            print AREA "M $obj{'mi'}\n";
        }
        if (exists $obj{'mt'}) {
            print AREA "T $obj{'mt'}~\n";
        }
    }

    print AREA "#0\n\n";
}

#  Print objsets

print_native('OBJECT_SETS', \@native_sections);
if (@objsets) {
    print AREA "#OBJECT_SETS";

    foreach (@objsets) {
        my %set = @{$_};

        print AREA "\n#" . ($set{'vn'} + $area{'bv'}) . "\n$set{'nm'}~\n$set{'de'}~\n";

        print AREA join(" ", map { $_ ? $_ + $area{'bv'} : 0 } @{$set{'ob'}}) . "\n";
        print AREA join(" ", @{$set{'bt'}}) . "\n";

        while ($set{'ap'} && @{$set{'ap'}}) {
            print AREA "A ", shift @{$set{'ap'}};
        }
    }

    print AREA "#0\n\n";
}

#  Print rooms

print_native('ROOMS', \@native_sections);
if (@rooms) {
    print AREA "#ROOMS";

    foreach (@rooms) {
        my %room = @{$_};

        print AREA "\n#" . ($room{'vn'} + $area{'bv'})
                . "\n$room{'nm'}~\n$room{'de'}~\n$room{'an'} $room{'rf'} $room{'st'}\n";

        foreach my $exit (qw/n e s w u d/) {
            if (exists $room{$exit}) {
                print AREA "D $exit_lookup{$exit}\n$room{$exit . 'de'}~\n"
                        . "$room{$exit . 'nm'}~\n$room{$exit . 'lo'} "
                        . "$room{$exit . 'ke'} " . ($room{$exit}
                        + $area{'bv'}) . "\n";
            }
        }

        while ($room{'ed'} && @{$room{'ed'}}) {
            print AREA "E\n", shift @{$room{'ed'}};
        }
        print AREA "S\n";
    }
    print AREA "#0\n\n";
}

print_native('ROOMS_AMBIENT', \@native_sections);
if (@room_media) {
    print AREA "#ROOMS_AMBIENT\n";

    foreach (@room_media) {
        print AREA;
    }

    print AREA "\$\n\n";
}

print_native('EXITS_SFX', \@native_sections);
#  Print resets

print_native('RESETS', \@native_sections);
if (@resets) {
    print AREA "#RESETS\n";

    foreach (@resets) {
        &nice_tab(\$_);
        print AREA;
    }
    print AREA "S\n\n";
}

#  Print games

print_native('GAMES', \@native_sections);
if (@games) {
    print AREA "#GAMES\n";
    foreach (@games) {
        &nice_tab(\$_);
        print AREA;
    }
    print AREA "S\n\n";
}


#  Print shops

print_native('SHOPS', \@native_sections);
if (@shops) {
    print AREA "#SHOPS\n";
    foreach (@shops) {
        &nice_tab(\$_);
        print AREA;
    }
    print AREA "0\n\n";
}


#  Print specials

print_native('SPECIALS', \@native_sections);
if (@specials) {
    print AREA "#SPECIALS\n";
    foreach (@specials) {
        &nice_tab(\$_);
        print AREA;
    }
    print AREA "S\n\n";
}

print AREA "#\$\n";


#  All done!

if (close AREA) {
    print STDOUT "\nFinished\n";
}
else {
    die "Could not close $destination_file: $!\n";
}


#############################################################################
#
#  Align comments nicely
#

sub nice_tab(\$) {
    my $text = shift;
    $$text = $1 . (' ' x (32 - length $1)) . "$2\n"
            if ($$text =~ (/(.+)\t(.+)/) && length $1 < 32);
}
