#include "activity_actor.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <list>
#include <map>
#include <optional>
#include <ostream>
#include <queue>
#include <set>
#include <string>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

#include "action.h"
#include "activity_actor_definitions.h"
#include "activity_handlers.h"
#include "activity_item_handling.h"
#include "advanced_inv.h"
#include "avatar.h"
#include "avatar_action.h"
#include "basecamp.h"
#include "bionics.h"
#include "bodypart.h"
#include "butchery.h"
#include "butchery_requirements.h"
#include "cached_options.h"
#include "calendar.h"
#include "cata_assert.h"
#include "cata_utility.h"
#include "character.h"
#include "character_id.h"
#include "character_martial_arts.h"
#include "clzones.h"
#include "construction.h"
#include "contents_change_handler.h"
#include "coordinates.h"
#include "craft_command.h"
#include "craft_reservation.h"
#include "crafting.h"
#include "crafting_enums.h"
#include "creature.h"
#include "creature_tracker.h"
#include "debug.h"
#include "dialogue.h"
#include "effect_on_condition.h"
#include "enum_conversions.h"
#include "enums.h"
#include "event.h"
#include "event_bus.h"
#include "faction.h"
#include "fault.h"
#include "field_type.h"
#include "flag.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "game_constants.h"
#include "game_inventory.h"
#include "gates.h"
#include "gun_mode.h"
#include "handle_liquid.h"
#include "harvest.h"
#include "iexamine.h"
#include "input_popup.h"
#include "inventory_ui.h"
#include "item.h"
#include "item_components.h"
#include "item_contents.h"
#include "item_group.h"
#include "item_location.h"
#include "item_pocket.h"
#include "item_uid.h"
#include "item_wakeup.h"
#include "itype.h"
#include "iuse.h"
#include "iuse_actor.h"
#include "json.h"
#include "lightmap.h"
#include "magic.h"
#include "magic_enchantment.h"
#include "map.h"
#include "map_iterator.h"
#include "map_scale_constants.h"
#include "map_selector.h"
#include "mapdata.h"
#include "martialarts.h"
#include "math_parser_diag_value.h"
#include "memory_fast.h"
#include "messages.h"
#include "mongroup.h"
#include "monster.h"
#include "mtype.h"
#include "npc.h"
#include "npc_opinion.h"
#include "npctalk.h"
#include "omdata.h"
#include "options.h"
#include "output.h"
#include "overmap.h"
#include "overmap_ui.h"
#include "overmapbuffer.h"
#include "pickup.h"
#include "pimpl.h"
#include "player_activity.h"
#include "pocket_type.h"
#include "point.h"
#include "proficiency.h"
#include "ranged.h"
#include "recipe.h"
#include "requirements.h"
#include "ret_val.h"
#include "rng.h"
#include "safe_reference.h"
#include "shearing.h"
#include "skill.h"
#include "sounds.h"
#include "stomach.h"
#include "string_formatter.h"
#include "talker.h"
#include "temp_crafting_inventory.h"
#include "text_snippets.h"
#include "translation.h"
#include "translations.h"
#include "trap.h"
#include "type_id.h"
#include "uilist.h"
#include "uistate.h"
#include "units.h"
#include "value_ptr.h"
#include "veh_interact.h"
#include "veh_shape.h"
#include "veh_type.h"
#include "veh_utils.h"
#include "vehicle.h"
#include "vehicle_selector.h"
#include "visitable.h"
#include "vpart_position.h"
#include "vpart_range.h"
#include "weather.h"
#include "weather_type.h"
#include "wound.h"

static const activity_id ACT_AIM( "ACT_AIM" );
static const activity_id ACT_ATM( "ACT_ATM" );
static const activity_id ACT_AUTODRIVE( "ACT_AUTODRIVE" );
static const activity_id ACT_BASH( "ACT_BASH" );
static const activity_id ACT_BIKERACK_RACKING( "ACT_BIKERACK_RACKING" );
static const activity_id ACT_BIKERACK_UNRACKING( "ACT_BIKERACK_UNRACKING" );
static const activity_id ACT_BINDER_COPY_RECIPE( "ACT_BINDER_COPY_RECIPE" );
static const activity_id ACT_BLEED( "ACT_BLEED" );
static const activity_id ACT_BOLTCUTTING( "ACT_BOLTCUTTING" );
static const activity_id ACT_BUILD( "ACT_BUILD" );
static const activity_id ACT_BUTCHER( "ACT_BUTCHER" );
static const activity_id ACT_BUTCHER_FULL( "ACT_BUTCHER_FULL" );
static const activity_id ACT_CAMP_MEAL( "ACT_CAMP_MEAL" );
static const activity_id ACT_CHOP_LOGS( "ACT_CHOP_LOGS" );
static const activity_id ACT_CHOP_PLANKS( "ACT_CHOP_PLANKS" );
static const activity_id ACT_CHOP_TREE( "ACT_CHOP_TREE" );
static const activity_id ACT_CHURN( "ACT_CHURN" );
static const activity_id ACT_CLEAR_RUBBLE( "ACT_CLEAR_RUBBLE" );
static const activity_id ACT_CLOSE_TILE( "ACT_CLOSE_TILE" );
static const activity_id ACT_CONSUME( "ACT_CONSUME" );
static const activity_id ACT_CRACKING( "ACT_CRACKING" );
static const activity_id ACT_CRAFT( "ACT_CRAFT" );
static const activity_id ACT_CRAFT_WAIT( "ACT_CRAFT_WAIT" );
static const activity_id ACT_DISABLE( "ACT_DISABLE" );
static const activity_id ACT_DISASSEMBLE( "ACT_DISASSEMBLE" );
static const activity_id ACT_DISMEMBER( "ACT_DISMEMBER" );
static const activity_id ACT_DISSECT( "ACT_DISSECT" );
static const activity_id ACT_DROP( "ACT_DROP" );
static const activity_id ACT_EBOOKSAVE( "ACT_EBOOKSAVE" );
static const activity_id ACT_E_FILE( "ACT_E_FILE" );
static const activity_id ACT_FERTILIZE_PLANT( "ACT_FERTILIZE_PLANT" );
static const activity_id ACT_FETCH_REQUIRED( "ACT_FETCH_REQUIRED" );
static const activity_id ACT_FIELD_DRESS( "ACT_FIELD_DRESS" );
static const activity_id ACT_FILL_LIQUID( "ACT_FILL_LIQUID" );
static const activity_id ACT_FIND_MOUNT( "ACT_FIND_MOUNT" );
static const activity_id ACT_FIRSTAID( "ACT_FIRSTAID" );
static const activity_id ACT_FISH( "ACT_FISH" );
static const activity_id ACT_FORAGE( "ACT_FORAGE" );
static const activity_id ACT_FURNITURE_MOVE( "ACT_FURNITURE_MOVE" );
static const activity_id ACT_GAME( "ACT_GAME" );
static const activity_id ACT_GENERIC_GAME( "ACT_GENERIC_GAME" );
static const activity_id ACT_GLIDE( "ACT_GLIDE" );
static const activity_id ACT_GUNMOD_ADD( "ACT_GUNMOD_ADD" );
static const activity_id ACT_GUNMOD_REMOVE( "ACT_GUNMOD_REMOVE" );
static const activity_id ACT_HACKING( "ACT_HACKING" );
static const activity_id ACT_HACKSAW( "ACT_HACKSAW" );
static const activity_id ACT_HAIRCUT( "ACT_HAIRCUT" );
static const activity_id ACT_HAND_CRANK( "ACT_HAND_CRANK" );
static const activity_id ACT_HARVEST( "ACT_HARVEST" );
static const activity_id ACT_HEATING( "ACT_HEATING" );
static const activity_id ACT_HOTWIRE_CAR( "ACT_HOTWIRE_CAR" );
static const activity_id ACT_INSERT_ITEM( "ACT_INSERT_ITEM" );
static const activity_id ACT_INVOKE_ITEM( "ACT_INVOKE_ITEM" );
static const activity_id ACT_JACKHAMMER( "ACT_JACKHAMMER" );
static const activity_id ACT_LOCKPICK( "ACT_LOCKPICK" );
static const activity_id ACT_LONGSALVAGE( "ACT_LONGSALVAGE" );
static const activity_id ACT_MEDITATE( "ACT_MEDITATE" );
static const activity_id ACT_MEND_ITEM( "ACT_MEND_ITEM" );
static const activity_id ACT_MIGRATION_CANCEL( "ACT_MIGRATION_CANCEL" );
static const activity_id ACT_MILK( "ACT_MILK" );
static const activity_id ACT_MOP( "ACT_MOP" );
static const activity_id ACT_MOVE_ITEMS( "ACT_MOVE_ITEMS" );
static const activity_id ACT_MOVE_LOOT( "ACT_MOVE_LOOT" );
static const activity_id ACT_MULTIPLE_BUTCHER( "ACT_MULTIPLE_BUTCHER" );
static const activity_id ACT_MULTIPLE_CHOP_PLANKS( "ACT_MULTIPLE_CHOP_PLANKS" );
static const activity_id ACT_MULTIPLE_CHOP_TREES( "ACT_MULTIPLE_CHOP_TREES" );
static const activity_id ACT_MULTIPLE_CONSTRUCTION( "ACT_MULTIPLE_CONSTRUCTION" );
static const activity_id ACT_MULTIPLE_CRAFT( "ACT_MULTIPLE_CRAFT" );
static const activity_id ACT_MULTIPLE_DIS( "ACT_MULTIPLE_DIS" );
static const activity_id ACT_MULTIPLE_DISSECT( "ACT_MULTIPLE_DISSECT" );
static const activity_id ACT_MULTIPLE_FARM( "ACT_MULTIPLE_FARM" );
static const activity_id ACT_MULTIPLE_FISH( "ACT_MULTIPLE_FISH" );
static const activity_id ACT_MULTIPLE_MINE( "ACT_MULTIPLE_MINE" );
static const activity_id ACT_MULTIPLE_MOP( "ACT_MULTIPLE_MOP" );
static const activity_id ACT_MULTIPLE_READ( "ACT_MULTIPLE_READ" );
static const activity_id ACT_MULTIPLE_STUDY( "ACT_MULTIPLE_STUDY" );
static const activity_id ACT_OPEN_GATE( "ACT_OPEN_GATE" );
static const activity_id ACT_OPEN_TILE( "ACT_OPEN_TILE" );
static const activity_id ACT_OPERATION( "ACT_OPERATION" );
static const activity_id ACT_OXYTORCH( "ACT_OXYTORCH" );
static const activity_id ACT_PICKAXE( "ACT_PICKAXE" );
static const activity_id ACT_PICKUP( "ACT_PICKUP" );
static const activity_id ACT_PLANT_SEED( "ACT_PLANT_SEED" );
static const activity_id ACT_PLAY_WITH_PET( "ACT_PLAY_WITH_PET" );
static const activity_id ACT_PRYING( "ACT_PRYING" );
static const activity_id ACT_PULL_CREATURE( "ACT_PULL_CREATURE" );
static const activity_id ACT_PULP( "ACT_PULP" );
static const activity_id ACT_QUARTER( "ACT_QUARTER" );
static const activity_id ACT_READ( "ACT_READ" );
static const activity_id ACT_REEL_CABLE( "ACT_REEL_CABLE" );
static const activity_id ACT_RELOAD( "ACT_RELOAD" );
static const activity_id ACT_REPAIR_ITEM( "ACT_REPAIR_ITEM" );
static const activity_id ACT_ROBOT_CONTROL( "ACT_ROBOT_CONTROL" );
static const activity_id ACT_SHAVE( "ACT_SHAVE" );
static const activity_id ACT_SHEARING( "ACT_SHEARING" );
static const activity_id ACT_SKIN( "ACT_SKIN" );
static const activity_id ACT_SOCIALIZE( "ACT_SOCIALIZE" );
static const activity_id ACT_SPELLCASTING( "ACT_SPELLCASTING" );
static const activity_id ACT_START_ENGINES( "ACT_START_ENGINES" );
static const activity_id ACT_START_FIRE( "ACT_START_FIRE" );
static const activity_id ACT_STASH( "ACT_STASH" );
static const activity_id ACT_STUDY_SPELL( "ACT_STUDY_SPELL" );
static const activity_id ACT_TARGET_PRACTICE( "ACT_TARGET_PRACTICE" );
static const activity_id ACT_TENT_DECONSTRUCT( "ACT_TENT_DECONSTRUCT" );
static const activity_id ACT_TENT_PLACE( "ACT_TENT_PLACE" );
static const activity_id ACT_TOOLMOD_ADD( "ACT_TOOLMOD_ADD" );
static const activity_id ACT_TRAIN( "ACT_TRAIN" );
static const activity_id ACT_TREE_COMMUNION( "ACT_TREE_COMMUNION" );
static const activity_id ACT_TRY_SLEEP( "ACT_TRY_SLEEP" );
static const activity_id ACT_UNLOAD( "ACT_UNLOAD" );
static const activity_id ACT_UNLOAD_LOOT( "ACT_UNLOAD_LOOT" );
static const activity_id ACT_VEHICLE( "ACT_VEHICLE" );
static const activity_id ACT_VEHICLE_DECONSTRUCTION( "ACT_VEHICLE_DECONSTRUCTION" );
static const activity_id ACT_VEHICLE_FOLD( "ACT_VEHICLE_FOLD" );
static const activity_id ACT_VEHICLE_REPAIR( "ACT_VEHICLE_REPAIR" );
static const activity_id ACT_VEHICLE_UNFOLD( "ACT_VEHICLE_UNFOLD" );
static const activity_id ACT_VIBE( "ACT_VIBE" );
static const activity_id ACT_WAIT( "ACT_WAIT" );
static const activity_id ACT_WAIT_FOLLOWERS( "ACT_WAIT_FOLLOWERS" );
static const activity_id ACT_WAIT_NPC( "ACT_WAIT_NPC" );
static const activity_id ACT_WAIT_STAMINA( "ACT_WAIT_STAMINA" );
static const activity_id ACT_WAIT_WEATHER( "ACT_WAIT_WEATHER" );
static const activity_id ACT_WASH( "ACT_WASH" );
static const activity_id ACT_WEAR( "ACT_WEAR" );
static const activity_id ACT_WIELD( "ACT_WIELD" );
static const activity_id ACT_WORKOUT_ACTIVE( "ACT_WORKOUT_ACTIVE" );
static const activity_id ACT_WORKOUT_HARD( "ACT_WORKOUT_HARD" );
static const activity_id ACT_WORKOUT_LIGHT( "ACT_WORKOUT_LIGHT" );
static const activity_id ACT_WORKOUT_MODERATE( "ACT_WORKOUT_MODERATE" );

static const ammotype ammo_battery( "battery" );
static const ammotype ammo_money( "money" );
static const ammotype ammo_plutonium( "plutonium" );

static const bionic_id bio_painkiller( "bio_painkiller" );

static const efftype_id effect_asocial_dissatisfied( "asocial_dissatisfied" );
static const efftype_id effect_bleed( "bleed" );
static const efftype_id effect_blind( "blind" );
static const efftype_id effect_controlled( "controlled" );
static const efftype_id effect_docile( "docile" );
static const efftype_id effect_downed( "downed" );
static const efftype_id effect_gliding( "gliding" );
static const efftype_id effect_magic_channeling( "magic_channeling" );
static const efftype_id effect_narcosis( "narcosis" );
static const efftype_id effect_paid( "paid" );
static const efftype_id effect_pet( "pet" );
static const efftype_id effect_sensor_stun( "sensor_stun" );
static const efftype_id effect_sheared( "sheared" );
static const efftype_id effect_sleep( "sleep" );
static const efftype_id effect_social_dissatisfied( "social_dissatisfied" );
static const efftype_id effect_social_satisfied( "social_satisfied" );
static const efftype_id effect_socialized_recently( "socialized_recently" );
static const efftype_id effect_tied( "tied" );
static const efftype_id effect_under_operation( "under_operation" );
static const efftype_id effect_worked_on( "worked_on" );

static const faction_id faction_your_followers( "your_followers" );

static const fault_id fault_fail_to_feed( "fault_fail_to_feed" );

static const flag_id json_flag_ALWAYS_AIMED( "ALWAYS_AIMED" );
static const flag_id json_flag_NO_RELOAD( "NO_RELOAD" );

static const furn_str_id furn_f_compost_empty( "f_compost_empty" );
static const furn_str_id furn_f_compost_full( "f_compost_full" );
static const furn_str_id furn_f_crate_o( "f_crate_o" );
static const furn_str_id furn_f_fvat_empty( "f_fvat_empty" );
static const furn_str_id furn_f_fvat_wood_empty( "f_fvat_wood_empty" );
static const furn_str_id furn_f_fvat_wood_full( "f_fvat_wood_full" );
static const furn_str_id furn_f_gunsafe_mj( "f_gunsafe_mj" );
static const furn_str_id furn_f_gunsafe_ml( "f_gunsafe_ml" );
static const furn_str_id furn_f_kiln_empty( "f_kiln_empty" );
static const furn_str_id furn_f_kiln_metal_empty( "f_kiln_metal_empty" );
static const furn_str_id furn_f_kiln_portable_empty( "f_kiln_portable_empty" );
static const furn_str_id furn_f_metal_smoking_rack( "f_metal_smoking_rack" );
static const furn_str_id furn_f_plant_seed( "f_plant_seed" );
static const furn_str_id furn_f_safe_c( "f_safe_c" );
static const furn_str_id furn_f_safe_o( "f_safe_o" );
static const furn_str_id furn_f_smoking_rack( "f_smoking_rack" );

static const gun_mode_id gun_mode_DEFAULT( "DEFAULT" );

static const item_group_id
Item_spawn_data_SUS_trash_forest_no_manmade( "SUS_trash_forest_no_manmade" );
static const item_group_id Item_spawn_data_forage_autumn( "forage_autumn" );
static const item_group_id Item_spawn_data_forage_spring( "forage_spring" );
static const item_group_id Item_spawn_data_forage_summer( "forage_summer" );
static const item_group_id Item_spawn_data_forage_winter( "forage_winter" );

static const itype_id itype_2x4( "2x4" );
static const itype_id itype_animal( "animal" );
static const itype_id itype_attachable_ear_muffs( "attachable_ear_muffs" );
static const itype_id itype_attached_ear_plugs_off( "attached_ear_plugs_off" );
static const itype_id itype_battery( "battery" );
static const itype_id itype_cash_card( "cash_card" );
static const itype_id itype_detergent( "detergent" );
static const itype_id itype_disassembly( "disassembly" );
static const itype_id itype_efile_junk( "efile_junk" );
static const itype_id itype_efile_photos( "efile_photos" );
static const itype_id itype_flight_helmet( "flight_helmet" );
static const itype_id itype_liquid_soap( "liquid_soap" );
static const itype_id itype_log( "log" );
static const itype_id itype_makeshift_ear_plugs_off( "makeshift_ear_plugs_off" );
static const itype_id itype_muscle( "muscle" );
static const itype_id itype_paper( "paper" );
static const itype_id itype_powered_earmuffs( "powered_earmuffs" );
static const itype_id itype_powered_earplugs( "powered_earplugs" );
static const itype_id itype_pseudo_bio_picklock( "pseudo_bio_picklock" );
static const itype_id
itype_robofac_yrax_trifacet_deactivation_manual( "robofac_yrax_trifacet_deactivation_manual" );
static const itype_id itype_soap( "soap" );
static const itype_id itype_splinter( "splinter" );
static const itype_id itype_stick_long( "stick_long" );
static const itype_id itype_water( "water" );
static const itype_id itype_water_clean( "water_clean" );

static const json_character_flag json_flag_ASOCIAL1( "ASOCIAL1" );
static const json_character_flag json_flag_ASOCIAL2( "ASOCIAL2" );
static const json_character_flag json_flag_DEAF( "DEAF" );
static const json_character_flag json_flag_IMMUNE_HEARING_DAMAGE( "IMMUNE_HEARING_DAMAGE" );
static const json_character_flag json_flag_NUMB( "NUMB" );
static const json_character_flag json_flag_PAIN_IMMUNE( "PAIN_IMMUNE" );
static const json_character_flag json_flag_PARTIAL_DEAF( "PARTIAL_DEAF" );
static const json_character_flag json_flag_PSYCHOPATH( "PSYCHOPATH" );
static const json_character_flag json_flag_READ_IN_DARKNESS( "READ_IN_DARKNESS" );
static const json_character_flag json_flag_SAFECRACK_NO_TOOL( "SAFECRACK_NO_TOOL" );
static const json_character_flag json_flag_SILENT_SPELL( "SILENT_SPELL" );
static const json_character_flag json_flag_SOCIAL1( "SOCIAL1" );
static const json_character_flag json_flag_SOCIAL2( "SOCIAL2" );

static const mongroup_id GROUP_FISH( "GROUP_FISH" );

static const morale_type morale_book( "morale_book" );
static const morale_type morale_chat( "morale_chat" );
static const morale_type morale_feeling_good( "morale_feeling_good" );
static const morale_type morale_game( "morale_game" );
static const morale_type morale_haircut( "morale_haircut" );
static const morale_type morale_play_with_pet( "morale_play_with_pet" );
static const morale_type morale_shave( "morale_shave" );
static const morale_type morale_tree_communion( "morale_tree_communion" );

static const move_mode_id move_mode_prone( "prone" );
static const move_mode_id move_mode_walk( "walk" );

static const mtype_id mon_yrax_trifacet( "mon_yrax_trifacet" );

static const proficiency_id proficiency_prof_lockpicking( "prof_lockpicking" );
static const proficiency_id proficiency_prof_lockpicking_expert( "prof_lockpicking_expert" );
static const proficiency_id proficiency_prof_safecracking( "prof_safecracking" );

static const quality_id qual_CUT( "CUT" );
static const quality_id qual_FISHING_ROD( "FISHING_ROD" );
static const quality_id qual_HACK( "HACK" );
static const quality_id qual_LOCKPICK( "LOCKPICK" );
static const quality_id qual_PRY( "PRY" );
static const quality_id qual_PRYING_NAIL( "PRYING_NAIL" );
static const quality_id qual_SAW_M( "SAW_M" );
static const quality_id qual_SHEAR( "SHEAR" );

static const skill_id skill_computer( "computer" );
static const skill_id skill_electronics( "electronics" );
static const skill_id skill_fabrication( "fabrication" );
static const skill_id skill_gun( "gun" );
static const skill_id skill_mechanics( "mechanics" );
static const skill_id skill_survival( "survival" );
static const skill_id skill_swimming( "swimming" );
static const skill_id skill_traps( "traps" );

static const species_id species_ZOMBIE( "ZOMBIE" );

static const ter_str_id ter_t_card_reader_broken( "t_card_reader_broken" );
static const ter_str_id ter_t_dirt( "t_dirt" );
static const ter_str_id ter_t_dirtmound( "t_dirtmound" );
static const ter_str_id ter_t_door_c( "t_door_c" );
static const ter_str_id ter_t_door_locked_alarm( "t_door_locked_alarm" );
static const ter_str_id ter_t_door_metal_c( "t_door_metal_c" );
static const ter_str_id ter_t_door_metal_locked( "t_door_metal_locked" );
static const ter_str_id ter_t_greenhouse( "t_greenhouse" );
static const ter_str_id ter_t_greenhouse_tilled( "t_greenhouse_tilled" );
static const ter_str_id ter_t_stump( "t_stump" );
static const ter_str_id ter_t_tree( "t_tree" );
static const ter_str_id ter_t_trunk( "t_trunk" );

static const trait_id trait_DEBUG_HS( "DEBUG_HS" );
static const trait_id trait_SPIRITUAL( "SPIRITUAL" );
static const trait_id trait_STOCKY_TROGLO( "STOCKY_TROGLO" );

static const trap_str_id tr_target_spinner( "tr_target_spinner" );

static const vpart_id vpart_ap_wall_wiring( "ap_wall_wiring" );

static const vpart_location_id vpart_location_structure( "structure" );

static const vproto_id vehicle_prototype_none( "none" );

static const zone_type_id zone_type_LOOT_IGNORE( "LOOT_IGNORE" );
static const zone_type_id zone_type_LOOT_IGNORE_FAVORITES( "LOOT_IGNORE_FAVORITES" );
static const zone_type_id zone_type_LOOT_UNSORTED( "LOOT_UNSORTED" );
static const zone_type_id zone_type_STRIP_CORPSES( "STRIP_CORPSES" );
static const zone_type_id zone_type_UNLOAD_ALL( "UNLOAD_ALL" );

static const std::string gun_mechanical_simple( "gun_mechanical_simple" );

std::string activity_actor::get_progress_message( const player_activity &act ) const
{
    if( act.moves_total > 0 && act.moves_total != calendar::INDEFINITELY_LONG * 100 ) {
        const int pct = ( ( act.moves_total - act.moves_left ) * 100 ) / act.moves_total;
        return string_format( "%d%%", pct );
    } else {
        return std::string();
    }
}

aim_activity_actor::aim_activity_actor()
{
    initial_view_offset = get_avatar().view_offset;
}

aim_activity_actor aim_activity_actor::use_wielded()
{
    return aim_activity_actor();
}

aim_activity_actor aim_activity_actor::use_bionic( const item &fake_gun )
{
    aim_activity_actor act = aim_activity_actor();
    act.fake_weapon = fake_gun;
    return act;
}

aim_activity_actor aim_activity_actor::use_mutation( const item &fake_gun )
{
    aim_activity_actor act = aim_activity_actor();
    act.fake_weapon = fake_gun;
    return act;
}

void aim_activity_actor::start( player_activity &act, Character &who )
{
    item_location weapon = get_weapon();
    item &it = *weapon.get_item();

    if( !check_gun_ability_to_shoot( who, it ) ) {
        aborted = true;
        finish( act, who );
    }

    // Time spent on aiming is determined on the go by the player
    act.moves_total = 1;
    act.moves_left = 1;
}

bool aim_activity_actor::check_gun_ability_to_shoot( Character &who, item &it )
{

    if( it.has_fault_flag( "RUINED_GUN" ) ) {
        who.add_msg_if_player( m_bad, _( "Your %s is little more than an awkward club now." ), it.tname() );
        return false;
    }

    // if it's a simple fault, character can try to fix it on the fly
    if( faults::random_of_type_item_has( it, gun_mechanical_simple ) != fault_id::NULL_ID() ) {
        // fixing fault should cost more than 1 second
        // but until game running the next activity actor without ever verifying
        // was the previous one successful or not will be resolved,
        // it would be safer to limit it somewhat
        who.mod_moves( -who.get_speed() );
        who.recoil = MAX_RECOIL;
        if( it.has_fault( fault_fail_to_feed ) ) {
            who.add_msg_if_player( m_good,
                                   _( "You manually cycle your %s, and load a new round." ),
                                   it.tname() );
            it.remove_fault( fault_fail_to_feed );
            it.set_var( "u_know_round_in_chamber", true );
        } else if( one_in( std::max( 7.0f,
                                     ( 15.0f - ( 4.0f * who.get_skill_level( skill_gun ) ) ) ) ) ) {
            who.add_msg_if_player( m_good,
                                   _( "Your %s has some mechanical malfunction.  You tried to quickly fix it, and it works now!" ),
                                   it.tname() );
            it.remove_single_fault_of_type( gun_mechanical_simple );
            it.set_var( "u_know_round_in_chamber", true );
        } else {
            who.add_msg_if_player( m_bad,
                                   _( "Your %s has some mechanical malfunction.  You tried to quickly fix it, but failed!" ),
                                   it.tname() );
            return false;
        }
    }

    if( it.has_fault_flag( "OVERHEATED_GUN" ) ) {
        who.add_msg_if_player( m_warning,
                               _( "Your %s status screen indicates the gun is venting." ), it.tname() );
        return false;
    }

    return true;
}

void aim_activity_actor::do_turn( player_activity &act, Character &who )
{
    map &here = get_map();

    if( !who.is_avatar() ) {
        debugmsg( "ACT_AIM not implemented for NPCs" );
        aborted = true;
        act.moves_left = 0;
        return;
    }
    avatar &you = get_avatar();

    item_location weapon = get_weapon();
    if( !weapon || !avatar_action::can_fire_weapon( you, here, *weapon ) ) {
        aborted = true;
        act.moves_left = 0;
        return;
    }

    gun_mode gun = weapon->gun_current_mode();
    // We need to make sure RAS weapon is loaded/reloaded in case the aim activity was temp. suspended
    // therefore the order of evaluation matters here
    if( gun->has_flag( flag_RELOAD_AND_SHOOT ) && !gun->ammo_remaining( ) && !reload_loc ) {
        if( !load_RAS_weapon() ) {
            aborted = true;
            act.moves_left = 0;
            return;
        }
    }

    if( gun->has_flag( json_flag_ALWAYS_AIMED ) ) {
        you.recoil = 0;
    }

    g->temp_exit_fullscreen();
    target_handler::trajectory trajectory = target_handler::mode_fire( you, *this );
    g->reenter_fullscreen();

    if( aborted ) {
        act.moves_left = 0;
    } else {
        if( !trajectory.empty() ) {
            fin_trajectory = trajectory;
            act.moves_left = 0;
        }

        // Allow interrupting activity only during 'aim and fire'.
        // Prevents '.' key for 'aim for 10 turns' from conflicting with '.' key for 'interrupt activity'
        // in case of high input lag (curses, sdl sometimes...), but allows to interrupt aiming
        // if a bug happens / stars align to cause an endless aiming loop.
        act.interruptable_with_kb = action != "AIM";
    }
}

void aim_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();

    act.set_to_null();
    item_location weapon = get_weapon();
    if( !weapon ) {
        restore_view();
        return;
    }
    if( aborted ) {
        unload_RAS_weapon();
        if( reload_requested ) {
            // Reload the gun / select different arrows
            // May assign ACT_RELOAD
            g->reload_wielded( true );
        }
        restore_view();
        return;
    }

    gun_mode gun = weapon->gun_current_mode();
    who.fire_gun( here, fin_trajectory.back(), gun.qty, *gun, reload_loc );

    if( !get_option<bool>( "AIM_AFTER_FIRING" ) ||
        weapon.get_item()->has_fault_of_type( gun_mechanical_simple ) ) {
        restore_view();
        return;
    }

    // re-enter aiming UI with same parameters
    aim_activity_actor aim_actor;
    aim_actor.abort_if_no_targets = true;
    aim_actor.fake_weapon = this->fake_weapon;
    aim_actor.initial_view_offset = this->initial_view_offset;

    // if invalid target or it's dead - reset it so a new one is acquired
    shared_ptr_fast<Creature> last_target = who.last_target.lock();
    if( !last_target || last_target->is_dead_state() ) {
        who.last_target.reset();
    }
    who.assign_activity( aim_actor );
}

void aim_activity_actor::canceled( player_activity &/*act*/, Character &/*who*/ )
{
    unload_RAS_weapon();
    restore_view();
}

void aim_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "fake_weapon", fake_weapon );
    jsout.member( "fin_trajectory", fin_trajectory );
    jsout.member( "action", action );
    jsout.member( "aif_duration", aif_duration );
    jsout.member( "aiming_at_critter", aiming_at_critter );
    jsout.member( "snap_to_target", snap_to_target );
    jsout.member( "reload_loc", reload_loc );
    jsout.member( "shifting_view", shifting_view );
    jsout.member( "initial_view_offset", initial_view_offset );
    jsout.member( "aborted", aborted );
    jsout.member( "reload_requested", reload_requested );
    jsout.member( "abort_if_no_targets", abort_if_no_targets );
    jsout.member( "should_unload_RAS", should_unload_RAS );

    jsout.end_object();
}

std::unique_ptr<activity_actor> aim_activity_actor::deserialize( JsonValue &jsin )
{
    aim_activity_actor actor = aim_activity_actor();

    JsonObject data = jsin.get_object();

    data.read( "fake_weapon", actor.fake_weapon );
    data.read( "fin_trajectory", actor.fin_trajectory );
    data.read( "action", actor.action );
    data.read( "aif_duration", actor.aif_duration );
    data.read( "aiming_at_critter", actor.aiming_at_critter );
    data.read( "snap_to_target", actor.snap_to_target );
    data.read( "reload_loc", actor.reload_loc );
    data.read( "shifting_view", actor.shifting_view );
    data.read( "initial_view_offset", actor.initial_view_offset );
    data.read( "aborted", actor.aborted );
    data.read( "reload_requested", actor.reload_requested );
    data.read( "abort_if_no_targets", actor.abort_if_no_targets );
    data.read( "should_unload_RAS", actor.should_unload_RAS );

    return actor.clone();
}

item_location aim_activity_actor::get_weapon()
{
    if( fake_weapon.has_value() ) {
        // TODO: check if the player lost relevant bionic/mutation
        return item_location( get_player_character(), &fake_weapon.value() );
    } else {
        // Check for lost gun (e.g. yanked by zombie technician)
        // TODO: check that this is the same gun that was used to start aiming
        return get_player_character().get_wielded_item();

    }
}

void aim_activity_actor::restore_view() const
{
    avatar &player_character = get_avatar();
    bool changed_z = player_character.view_offset.z() != initial_view_offset.z();
    player_character.view_offset = initial_view_offset;
    if( changed_z ) {
        // reality_bubble to indicate need to adjust when/if remote operation is implemented.
        reality_bubble().invalidate_map_cache( player_character.view_offset.z() );
        g->invalidate_main_ui_adaptor();
    }
}

bool aim_activity_actor::load_RAS_weapon()
{
    // TODO: use activity for fetching ammo and loading weapon
    Character &you = get_avatar();
    item_location weapon = get_weapon();
    gun_mode gun = weapon->gun_current_mode();
    // selected gun_mode might come from a gunmod
    item_location used_gun = &*gun != &*weapon ? item_location( weapon, &*gun ) : weapon;
    const auto ammo_location_is_valid = [&]() -> bool {
        if( !you.ammo_location )
        {
            return false;
        }
        if( !gun->can_reload_with( *you.ammo_location.get_item(), false ) )
        {
            return false;
        }
        if( square_dist( you.pos_abs(), you.ammo_location.pos_abs() ) > 1 )
        {
            return false;
        }
        return true;
    };
    item::reload_option opt = ammo_location_is_valid() ? item::reload_option( &you, weapon,
                              you.ammo_location, item::reload_option::POCKET_FALLBACK ) : you.select_ammo( used_gun );
    if( !opt ) {
        // Menu canceled
        return false;
    }


    reload_loc = opt.ammo;
    return true;
}

void aim_activity_actor::unload_RAS_weapon()
{
    avatar &you = get_avatar();
    item_location weapon = get_weapon();
    if( !weapon || !should_unload_RAS ) {
        return;
    }

    gun_mode gun = weapon->gun_current_mode();
    if( gun->has_flag( flag_RELOAD_AND_SHOOT ) ) {
        if( gun->ammo_remaining( ) ) {
            item_location loc = item_location( you, gun.target );
            you.unload( loc, true );
        }
    }
}

void autodrive_activity_actor::update_player_vehicle( Character &who )
{
    const bool in_vehicle = who.in_vehicle && who.controlling_vehicle;
    const optional_vpart_position vp = get_map().veh_at( who.pos_bub() );
    if( !( vp && in_vehicle ) ) {
        player_vehicle = nullptr;
    } else {
        player_vehicle = &vp->vehicle();
    }
}

void autodrive_activity_actor::start( player_activity &, Character &who )
{
    update_player_vehicle( who );
    if( player_vehicle == nullptr ) {
        who.cancel_activity();
    } else {
        player_vehicle->is_autodriving = true;
    }
}

void autodrive_activity_actor::do_turn( player_activity &act, Character &who )
{
    map &here = get_map();

    if( who.in_vehicle && who.controlling_vehicle && player_vehicle ) {
        if( who.get_moves() <= 0 ) {
            // out of moves? the driver's not doing anything this turn
            // (but the vehicle will continue moving)
            return;
        }
        switch( player_vehicle->do_autodrive( here, who ) ) {
            case autodrive_result::ok:
                if( who.get_moves() > 0 ) {
                    // if do_autodrive() didn't eat up all our moves, end the turn
                    // equivalent to player pressing the "pause" button
                    who.set_moves( 0 );
                }
                sounds::reset_markers();
                break;
            case autodrive_result::abort:
                who.cancel_activity();
                break;
            case autodrive_result::finished:
                act.moves_left = 0;
                break;
        }
    } else {
        who.cancel_activity();
    }
}

void autodrive_activity_actor::canceled( player_activity &act, Character &who )
{
    // The activity might be canceled because the driver got unboarded, in which case we may not have a valid pointer anymore (e.g. summoned vehicle).
    update_player_vehicle( who );

    who.add_msg_if_player( m_info, _( "Auto drive canceled." ) );
    if( player_vehicle ) {
        player_vehicle->stop_autodriving( false );
    }
    ui::omap::force_quit();
    act.set_to_null();
}

void autodrive_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( m_info, _( "You have reached your destination." ) );
    player_vehicle->stop_autodriving( false );
    ui::omap::force_quit();
    act.set_to_null();
}

void autodrive_activity_actor::serialize( JsonOut &jsout ) const
{
    // Activity is not being saved but still provide some valid json if called.
    jsout.write_null();
}

std::unique_ptr<activity_actor> autodrive_activity_actor::deserialize( JsonValue & )
{
    return autodrive_activity_actor().clone();
}

void bash_activity_actor::do_turn( player_activity &, Character &who )
{
    avatar *player = who.as_avatar();
    if( player == nullptr ) {
        debugmsg( "An NPC (%s) has been assigned ACT_BASH", who.get_name() );
        who.cancel_activity();
        return;
    }
    while( who.get_moves() > 0 ) {
        avatar::smash_result res = player->smash( target );
        if( !res.did_smash ) {
            add_msg( m_info, _( "Something got in the way of smashing." ) );
            who.cancel_activity();
            return;
        }
        if( res.success ) {
            who.cancel_activity();
            return;
        }
        if( !res.can_smash ) {
            add_msg( m_info, _( "You're no longer able to make progress smashing here." ) );
            who.cancel_activity();
            return;
        }
    }
}

void bash_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "target", target );
    jsout.end_object();
}

std::unique_ptr<activity_actor> bash_activity_actor::deserialize( JsonValue &jsin )
{
    bash_activity_actor actor( tripoint_bub_ms::zero );

    JsonObject data = jsin.get_object();
    data.read( "target", actor.target );

    return actor.clone();
}

void gunmod_remove_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void gunmod_remove_activity_actor::finish( player_activity &act, Character &who )
{
    item *it_gun = gun.get_item();
    if( !it_gun ) {
        debugmsg( "ACT_GUNMOD_REMOVE lost target gun" );
        act.set_to_null();
        return;
    }
    item *it_mod = nullptr;
    std::vector<item *> mods = it_gun->gunmods();
    if( gunmod_idx >= 0 && mods.size() > static_cast<size_t>( gunmod_idx ) ) {
        it_mod = mods[gunmod_idx];
    } else {
        debugmsg( "ACT_GUNMOD_REMOVE lost target gunmod" );
        act.set_to_null();
        return;
    }
    act.set_to_null();
    gunmod_remove( who, gun, *it_mod );
    it_gun->on_contents_changed();
}

bool gunmod_remove_activity_actor::gunmod_unload( Character &who, item &gunmod )
{
    if( gunmod.has_flag( flag_BRASS_CATCHER ) ) {
        // Exclude brass catchers so that removing them wouldn't spill the casings
        return true;
    }
    // TODO: unloading gunmods happens instantaneously in some cases, but should take time
    // Also note, gunmod_unload is called twice, once in
    // gunmod_remove_activity_actor::gunmod_remove
    // and once in
    // Character::gunmod_remove
    // Remove one of them before making gunmod_unload take time
    item_location loc = item_location( who, &gunmod );
    return !( gunmod.ammo_remaining( ) && !who.unload( loc, true ) );
}

void gunmod_remove_activity_actor::gunmod_remove( Character &who, item_location gun, item &mod )
{
    if( !gunmod_unload( who, mod ) ) {
        return;
    }

    gun->gun_set_mode( gun_mode_DEFAULT );
    const itype *modtype = mod.type;

    who.i_add_or_drop( mod );
    gun.remove_item( mod );

    //~ %1$s - gunmod, %2$s - gun.
    who.add_msg_if_player( _( "You remove your %1$s from your %2$s." ), modtype->nname( 1 ),
                           gun->tname() );
}

void gunmod_remove_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves_total", moves_total );
    jsout.member( "gun", gun );
    jsout.member( "gunmod", gunmod_idx );

    jsout.end_object();
}

std::unique_ptr<activity_actor> gunmod_remove_activity_actor::deserialize( JsonValue &jsin )
{
    gunmod_remove_activity_actor actor( 0, item_location(), -1 );

    JsonObject data = jsin.get_object();

    data.read( "moves_total", actor.moves_total );
    data.read( "gun", actor.gun );
    data.read( "gunmod", actor.gunmod_idx );

    return actor.clone();
}

void hacking_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( 5_minutes );
    act.moves_left = to_moves<int>( 5_minutes );
}

namespace
{
enum class hack_result : int {
    UNABLE,
    FAIL,
    NOTHING,
    SUCCESS
};

enum class hack_type : int {
    SAFE,
    DOOR,
    GAS,
    NONE
};
} // namespace

static int hack_level( const Character &who, item_location &tool )
{
    // Quality of 2 is a base electrohack, which results in no modifier
    int tool_quality_modifier = tool->get_quality( qual_HACK ) - 2;
    ///\EFFECT_COMPUTER increases success chance of hacking
    // odds go up with int>8, down with int<8
    // 4 int stat is worth 1 computer skill here
    ///\EFFECT_INT increases success chance of hacking
    // tool_quality_modifier may increase or reduce the success chance of hacking
    return round( who.get_greater_skill_or_knowledge_level( skill_computer ) + tool_quality_modifier +
                  static_cast<float>
                  ( who.get_int() ) / 2.0f - 8 );
}

static hack_result hack_attempt( Character &who, item_location &tool )
{
    map &here = get_map();

    // TODO: Remove this once player -> Character migration is complete
    {
        who.practice( skill_computer, 20 );
    }

    // only skilled supergenius never cause short circuits, but the odds are low for people
    // with moderate skills
    const int hack_stddev = 5;
    int success = std::ceil( normal_roll( hack_level( who, tool ), hack_stddev ) );
    if( success < 0 ) {
        who.add_msg_if_player( _( "You cause a short circuit!" ) );
        tool->consume_tool_uses( 1, here, tool.pos_bub( here ), &who );

        if( success <= -5 ) {
            tool->consume_tool_uses( 2, here, tool.pos_bub( here ), &who );
        }
        return hack_result::FAIL;
    } else if( success < 6 ) {
        return hack_result::NOTHING;
    } else {
        return hack_result::SUCCESS;
    }
}

static hack_type get_hack_type( const tripoint_bub_ms &examp )
{
    hack_type type = hack_type::NONE;
    map &here = get_map();
    const furn_t &xfurn_t = here.furn( examp ).obj();
    const ter_t &xter_t = here.ter( examp ).obj();
    if( xter_t.has_examine( iexamine::pay_gas ) || xfurn_t.has_examine( iexamine::pay_gas ) ) {
        type = hack_type::GAS;
    } else if( xter_t.has_examine( "cardreader" ) ||
               xfurn_t.has_examine( "cardreader" ) ) {
        type = hack_type::DOOR;
    } else if( xter_t.has_examine( iexamine::gunsafe_el ) ||
               xfurn_t.has_examine( iexamine::gunsafe_el ) ) {
        type = hack_type::SAFE;
    }
    return type;
}

void hacking_activity_actor::finish( player_activity &act, Character &who )
{
    tripoint_bub_ms examp = get_map().get_bub( act.placement );
    hack_type type = get_hack_type( examp );
    switch( hack_attempt( who, tool ) ) {
        case hack_result::UNABLE:
            who.add_msg_if_player( _( "You cannot hack this." ) );
            break;
        case hack_result::FAIL:
            // currently all things that can be hacked have equivalent alarm failure states.
            // this may not always be the case with new hackable things.
            get_event_bus().send<event_type::triggers_alarm>( who.getID() );
            sounds::sound( who.pos_bub(), MAX_VIEW_DISTANCE, sounds::sound_t::music, _( "an alarm sound!" ),
                           true,
                           "environment", "alarm" );
            break;
        case hack_result::NOTHING:
            who.add_msg_if_player( _( "You fail the hack, but no alarms are triggered." ) );
            break;
        case hack_result::SUCCESS:
            map &here = get_map();
            if( type == hack_type::GAS ) {
                int tankUnits;
                fuel_station_fuel_type fuelType;
                const std::optional<tripoint_bub_ms> pTank_ = iexamine::getNearFilledGasTank( examp, tankUnits,
                        fuelType );
                if( !pTank_ ) {
                    break;
                }
                const tripoint_bub_ms pTank = *pTank_;
                const std::optional<tripoint_bub_ms> pGasPump = iexamine::getGasPumpByNumber( examp,
                        uistate.ags_pay_gas_selected_pump );
                if( pGasPump && iexamine::toPumpFuel( pTank, *pGasPump, tankUnits ) ) {
                    who.add_msg_if_player( _( "You hack the terminal and route all available fuel to your pump!" ) );
                    sounds::sound( examp, 6, sounds::sound_t::activity,
                                   _( "Glug Glug Glug Glug Glug Glug Glug Glug Glug" ), true, "tool", "gaspump" );
                } else {
                    who.add_msg_if_player( _( "Nothing happens." ) );
                }
            } else if( type == hack_type::SAFE ) {
                who.add_msg_if_player( m_good, _( "The door on the safe swings open." ) );
                here.furn_set( examp, furn_f_safe_o );
            } else if( type == hack_type::DOOR ) {
                who.add_msg_if_player( _( "You activate the panel!" ) );
                who.add_msg_if_player( m_good, _( "The nearby doors unlock." ) );
                here.ter_set( examp, ter_t_card_reader_broken );
                for( const tripoint_bub_ms &tmp : here.points_in_radius( examp, 3 ) ) {
                    if( here.ter( tmp ) == ter_t_door_metal_locked ) {
                        here.ter_set( tmp, ter_t_door_metal_c );
                    }
                }
            }
            break;
    }
    act.set_to_null();
}

void hacking_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.write_null();
}

std::unique_ptr<activity_actor> hacking_activity_actor::deserialize( JsonValue &jsin )
{
    hacking_activity_actor actor( {} );
    JsonObject data = jsin.get_object();
    data.read( "tool", actor.tool );
    return actor.clone();
}

void bookbinder_copy_activity_actor::start( player_activity &act, Character & )
{
    pages = bookbinder_copy_activity_actor::pages_for_recipe( *rec_id );
    act.moves_total = to_moves<int>( pages * 10_minutes );
    act.moves_left = to_moves<int>( pages * 10_minutes );
}

void bookbinder_copy_activity_actor::do_turn( player_activity &, Character &p )
{
    if( p.fine_detail_vision_mod() > 4.0f ) {
        p.cancel_activity();
        p.add_msg_if_player( m_info, _( "It's too dark to write!" ) );
        return;
    }
}

void bookbinder_copy_activity_actor::finish( player_activity &act, Character &p )
{
    if( !book_binder->can_contain( item( itype_paper, calendar::turn, pages ) ).success() ) {
        debugmsg( "Book binder can not contain '%s' recipe when it should.", rec_id.str() );
        act.set_to_null();
        return;
    }

    std::set<recipe_id> recipes = book_binder->get_saved_recipes();

    if( recipes.emplace( rec_id ).second ) { // if .second is true then recipe was inserted
        book_binder->set_saved_recipes( recipes );
        p.add_msg_if_player( m_good, _( "You copy the recipe for %1$s into your recipe book." ),
                             rec_id->result_name() );

        p.use_charges( itype_paper, pages );

        const std::vector<const item *> writing_tools_filter =
        p.crafting_inventory().items_with( [&]( const item & it ) {
            // Match the local-only crafting drain so the filter doesn't pick
            // a multimag tool that ammo_sufficient counts via UPS/bionic.
            const bool enough = it.uses_firing_requirements()
                                ? ( !it.needs_charges_to_use() || it.tool_uses_remaining_local() > 0 )
                                : it.ammo_sufficient( &p );
            return it.has_flag( flag_WRITE_MESSAGE ) && enough;
        } );

        std::vector<tool_comp> writing_tools;
        writing_tools.reserve( writing_tools_filter.size() );
        for( const item *tool : writing_tools_filter ) {
            writing_tools.emplace_back( tool->typeId(), 1 );
        }

        p.consume_tools( writing_tools, pages );
        book_binder->put_in( item( itype_paper, calendar::turn, pages ),
                             pocket_type::MAGAZINE );
    } else {
        debugmsg( "Recipe book already has '%s' recipe when it should not.", rec_id.str() );
    }

    act.set_to_null();
}

void bookbinder_copy_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "book_binder", book_binder );
    jsout.member( "rec_id", rec_id );
    jsout.member( "pages", pages );
    jsout.end_object();
}

std::unique_ptr<activity_actor> bookbinder_copy_activity_actor::deserialize( JsonValue &jsin )
{
    bookbinder_copy_activity_actor actor;

    JsonObject jsobj = jsin.get_object();
    jsobj.read( "book_binder", actor.book_binder );
    jsobj.read( "rec_id", actor.rec_id );
    jsobj.read( "pages", actor.pages );

    return actor.clone();
}

void hotwire_car_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void hotwire_car_activity_actor::do_turn( player_activity &act, Character &who )
{
    map &here = get_map();
    if( calendar::once_every( 1_minutes ) ) {
        bool lost = !here.veh_at( here.get_bub( target ) ).has_value();
        if( lost ) {
            act.set_to_null();
            debugmsg( "Lost ACT_HOTWIRE_CAR target vehicle" );
        }
        if( calendar::once_every( 5_minutes ) ) {
            who.practice( skill_mechanics, 1, 2, true );
        }
    }
}

void hotwire_car_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();

    map &here = get_map();
    const optional_vpart_position vp = here.veh_at( here.get_bub( target ) );
    if( !vp ) {
        debugmsg( "Lost ACT_HOTWIRE_CAR target vehicle" );
        return;
    }
    vehicle &veh = vp->vehicle();

    int skill = round( who.get_average_skill_level( skill_mechanics ) );
    if( skill > rng( 1, 6 ) ) {
        // Success
        who.add_msg_if_player( _( "You found the wire that starts the engine." ) );
        veh.is_locked = false;
    } else if( skill > rng( 0, 4 ) ) {
        // Soft fail
        who.add_msg_if_player( _( "You found a wire that looks like the right one." ) );
        veh.is_alarm_on = veh.has_security_working( here );
        veh.is_locked = false;
    } else if( !veh.is_alarm_on ) {
        // Hard fail
        who.add_msg_if_player( _( "The red wire always starts the engine, doesn't it?" ) );
        veh.is_alarm_on = veh.has_security_working( here );
    } else {
        // Already failed
        who.add_msg_if_player(
            _( "By process of elimination, you found the wire that starts the engine." ) );
        veh.is_locked = false;
    }
}

void hotwire_car_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "target", target );
    jsout.member( "moves_total", moves_total );

    jsout.end_object();
}

std::unique_ptr<activity_actor> hotwire_car_activity_actor::deserialize( JsonValue &jsin )
{
    hotwire_car_activity_actor actor( 0, tripoint_abs_ms::zero );

    JsonObject data = jsin.get_object();

    data.read( "target", actor.target );
    data.read( "moves_total", actor.moves_total );

    return actor.clone();
}

void hacksaw_activity_actor::start( player_activity &act, Character &/*who*/ )
{
    const map &here = get_map();
    int moves_before_quality;

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->hacksaw->valid() ) {
            if( !testing ) {
                debugmsg( "%s hacksaw is invalid", furn_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        moves_before_quality = to_moves<int>( furn_type->hacksaw->duration() );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->hacksaw->valid() ) {
            if( !testing ) {
                debugmsg( "%s hacksaw is invalid", ter_type.id().str() );
            }
            act.set_to_null();
            return;
        }
        moves_before_quality = to_moves<int>( ter_type->hacksaw->duration() );
    } else {
        if( !testing ) {
            debugmsg( "hacksaw activity called on invalid terrain" );
        }
        act.set_to_null();
        return;
    }

    int qual = get_tool_quality();
    if( qual < 2 ) {
        if( !testing ) {
            debugmsg( "Item %s with 'HACKSAW' use action requires SAW_M quality of at least 2.",
                      tool->typeId().c_str() );
        }
        act.set_to_null();
        return;
    }

    // Speed based on the SAW_M quality.  A hacksaw, at SAW_M 2, matches the duration in JSON data.
    // The reciprocating saw has SAW_M 3 and it cuts twice as fast as a hacksaw since it's an 800
    // watt power tool.  SAW_M 4 is thrice as fast as a hacksaw and so on.
    act.moves_total = moves_before_quality / ( qual - 1 );
    add_msg_debug( debugmode::DF_ACTIVITY, "%s moves_total: %d", act.id().str(), act.moves_total );
    act.moves_left = act.moves_total;
    moves_left = act.moves_left;
}

static void tool_out_of_charges( Character &who, const std::string &tool_name )
{
    if( who.is_avatar() ) {
        who.add_msg_if_player( m_bad, _( "Your %1$s ran out of charges." ), tool_name );
    } else { // who.is_npc()
        add_msg_if_player_sees( who.pos_bub(), _( "%1$s %2$s ran out of charges." ),
                                who.disp_name( true ), tool_name );
    }
    who.cancel_activity();
}

void hacksaw_activity_actor::do_turn( player_activity &act, Character &who )
{
    moves_left = act.moves_left;
    map &here = get_map();

    std::string method = "HACKSAW";

    if( !veh_pos.has_value() ) {
        if( tool->ammo_sufficient( &who, method ) ) {
            std::map<std::string, int>::const_iterator iter = tool->type->ammo_scale.find( method );
            const int uses = iter == tool->type->ammo_scale.end() ? 1 : iter->second;

            tool->consume_tool_uses( uses, here, tool.pos_bub( here ), &who );
            sfx::play_activity_sound( "tool", "hacksaw", sfx::get_heard_volume( target ) );
            if( calendar::once_every( 1_minutes ) ) {
                //~ Sound of a metal sawing tool at work!
                sounds::sound( target, 15, sounds::sound_t::destructive_activity, _( "grnd grnd grnd" ) );
            }
        } else {
            tool_out_of_charges( who, tool->tname() );
        }
    } else {
        map &here = get_map();
        const optional_vpart_position vp = here.veh_at( veh_pos.value() );
        if( !vp ) {
            debugmsg( "Lost ACT_HACKSAW vehicle tool" );
            return;
        }
        vehicle &veh = vp->vehicle();
        if( vehicle::use_vehicle_tool( veh, &here, veh_pos.value(), type.value(), true ) ) {
            sfx::play_activity_sound( "tool", "hacksaw", sfx::get_heard_volume( target ) );
            if( calendar::once_every( 1_minutes ) ) {
                //~ Sound of a metal sawing tool at work!
                sounds::sound( target, 15, sounds::sound_t::destructive_activity, _( "grnd grnd grnd" ) );
            }
        } else {
            tool_out_of_charges( who, type.value()->nname( 1 ) );
        }
    }
}

void hacksaw_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const activity_data_common *data;

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->hacksaw->valid() ) {
            if( !testing ) {
                debugmsg( "%s hacksaw is invalid", furn_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        const furn_str_id new_furn = furn_type->hacksaw->result();
        if( !new_furn.is_valid() ) {
            if( !testing ) {
                debugmsg( "hacksaw furniture: %s invalid furniture", new_furn.str() );
            }
            act.set_to_null();
            return;
        }

        data = static_cast<const activity_data_common *>( &*furn_type->hacksaw );
        here.furn_set( target, new_furn );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->hacksaw->valid() ) {
            if( !testing ) {
                debugmsg( "%s hacksaw is invalid", ter_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        const ter_str_id new_ter = ter_type->hacksaw->result();
        if( !new_ter.is_valid() ) {
            if( !testing ) {
                debugmsg( "hacksaw terrain: %s invalid terrain", new_ter.str() );
            }
            act.set_to_null();
            return;
        }

        data = static_cast<const activity_data_common *>( &*ter_type->hacksaw );
        here.ter_set( target, new_ter );
    } else {
        if( !testing ) {
            debugmsg( "hacksaw activity finished on invalid terrain" );
        }
        act.set_to_null();
        return;
    }

    for( const activity_byproduct &byproduct : data->byproducts() ) {
        const int amount = byproduct.roll();
        if( byproduct.item->count_by_charges() ) {
            item byproduct_item( byproduct.item, calendar::turn, amount );
            here.add_item_or_charges( target, byproduct_item );
        } else {
            item byproduct_item( byproduct.item, calendar::turn );
            for( int i = 0; i < amount; ++i ) {
                here.add_item_or_charges( target, byproduct_item );
            }
        }
    }

    if( !data->message().empty() ) {
        who.add_msg_if_player( m_info, data->message().translated() );
    }

    act.set_to_null();
}

float hacksaw_activity_actor::exertion_level() const
{
    if( tool->needs_charges_to_use() ) {
        return LIGHT_EXERCISE;
    } else {
        return get_type()->exertion_level();
    }
}

int hacksaw_activity_actor::get_tool_quality() const
{
    int qual = 0;
    if( type.has_value() ) {
        item veh_tool = item( type.value(), calendar::turn );
        for( const auto &quality : type.value()->qualities ) {
            if( quality.first == qual_SAW_M ) {
                qual = quality.second.level;
            }
        }
        for( const auto &quality : type.value()->charged_qualities ) {
            if( quality.first == qual_SAW_M ) {
                qual = std::max( qual, quality.second.level );
            }
        }
    } else {
        qual = tool->get_quality( qual_SAW_M );
    }

    return qual;
}

void hacksaw_activity_actor::set_resume_values_internal( const activity_actor &other,
        const Character &/*who*/ )
{
    // This method recalculates moves_left based on tool quality comparison but it doesn't have
    // access to update the moves_left on the corresponding player_activity.  You must set the
    // player_activity's moves_left separately after resuming the activity_actor.

    const hacksaw_activity_actor &actor = static_cast<const hacksaw_activity_actor &>( other );

    int actor_qual = actor.get_tool_quality();
    int qual = get_tool_quality();

    int new_moves_left = -1;
    if( actor_qual > 1 ) {
        new_moves_left = moves_left * ( qual - 1 ) / ( actor_qual - 1 );
    }
    add_msg_debug( debugmode::DF_ACTIVITY,
                   "Hacksaw resume.  Actor quality: %d, quality: %d, moves_left: %d, new_moves_left: %d.",
                   actor_qual, qual, moves_left, new_moves_left );
    moves_left = new_moves_left;
    tool = actor.tool;
}

void hacksaw_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "target", target );
    jsout.member( "tool", tool );
    jsout.member( "type", type );
    jsout.member( "veh_pos", veh_pos );
    jsout.member( "moves_left", moves_left );
    jsout.end_object();
}

std::unique_ptr<activity_actor> hacksaw_activity_actor::deserialize( JsonValue &jsin )
{
    hacksaw_activity_actor actor( {}, {} );
    JsonObject data = jsin.get_object();
    data.read( "target", actor.target );
    data.read( "tool", actor.tool );
    data.read( "type", actor.type );
    data.read( "veh_pos", actor.veh_pos );
    data.read( "moves_left", actor.moves_left );
    return std::make_unique<hacksaw_activity_actor>( actor );
}

static std::string enumerate_ints_to_string( const std::vector<int> &vec )
{
    return enumerate_as_string( vec, []( const int &it ) {
        return std::to_string( it );
    } );
}

bikerack_racking_activity_actor::bikerack_racking_activity_actor( const vehicle &parent_vehicle,
        const vehicle &racked_vehicle, const std::vector<int> &racks )
    : racks( racks )
{
    map &here = get_map();
    parent_vehicle_pos = parent_vehicle.bub_part_pos( here,  0 );
    racked_vehicle_pos = racked_vehicle.bub_part_pos( here, 0 );
}

void bikerack_racking_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void bikerack_racking_activity_actor::finish( player_activity &act, Character & )
{
    map &here = get_map();

    const optional_vpart_position ovp_parent = here.veh_at( parent_vehicle_pos );
    if( !ovp_parent ) {
        debugmsg( "racking actor lost parent vehicle at %s", parent_vehicle_pos.to_string() );
        act.set_to_null();
        return;
    }

    const optional_vpart_position ovp_racked = here.veh_at( racked_vehicle_pos );
    if( !ovp_racked ) {
        debugmsg( "racking actor lost racked vehicle at %s", racked_vehicle_pos.to_string() );
        act.set_to_null();
        return;
    }

    vehicle &parent_veh = ovp_parent->vehicle();
    vehicle &racked_veh = ovp_racked->vehicle();

    if( !parent_veh.merge_rackable_vehicle( &here, &racked_veh, racks ) ) {
        debugmsg( "racking actor failed: failed racking %s on %s, racks: [%s].",
                  racked_veh.name, parent_veh.name, enumerate_ints_to_string( racks ) );
    }
    act.set_to_null();
}

void bikerack_racking_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "moves_total", moves_total );
    jsout.member( "parent_vehicle_pos", parent_vehicle_pos );
    jsout.member( "racked_vehicle_pos", racked_vehicle_pos );
    jsout.member( "racks", racks );
    jsout.end_object();
}

std::unique_ptr<activity_actor> bikerack_racking_activity_actor::deserialize( JsonValue &jsin )
{
    bikerack_racking_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "moves_total", actor.moves_total );
    data.read( "parent_vehicle_pos", actor.parent_vehicle_pos );
    data.read( "racked_vehicle_pos", actor.racked_vehicle_pos );
    data.read( "racks", actor.racks );

    return actor.clone();
}

void bionic_operation_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( operation_difficulty * 20_minutes );
    act.moves_left = act.moves_total;
}

void bionic_operation_activity_actor::do_turn( player_activity &act, Character &who )
{
    const map &here = get_map();
    const bionic_id bid = installed_bionic;
    const bool autodoc = operation_autodoc;
    Character &player_character = get_player_character();
    const tripoint_bub_ms &actor_pos = who.pos_bub( here );
    const bool u_see = player_character.sees( here, actor_pos ) &&
                       ( !player_character.has_effect( effect_narcosis ) ||
                         player_character.has_bionic( bio_painkiller ) ||
                         player_character.has_flag( json_flag_PAIN_IMMUNE ) );

    const int difficulty = operation_difficulty;

    const std::vector<bodypart_id> bps = get_occupied_bodyparts( bid );

    const time_duration half_op_duration = difficulty * 10_minutes;
    const time_duration message_freq = difficulty * 2_minutes;
    time_duration time_left = time_duration::from_moves( act.moves_left );

    if( autodoc && here.inbounds( who.pos_bub( here ) ) ) {
        const std::list<tripoint_bub_ms> autodocs = here.find_furnitures_with_flag_in_radius(
                    actor_pos, 1,
                    ter_furn_flag::TFLAG_AUTODOC );

        if( !here.has_flag_furn( ter_furn_flag::TFLAG_AUTODOC_COUCH, actor_pos ) ||
            autodocs.empty() ) {
            who.remove_effect( effect_under_operation );
            act.set_to_null();

            if( u_see ) {
                add_msg( m_bad, _( "The Autodoc suffers a catastrophic failure." ) );

                who.add_msg_player_or_npc( m_bad,
                                           _( "The Autodoc's failure damages you greatly." ),
                                           _( "The Autodoc's failure damages <npcname> greatly." ) );
            }
            if( !bps.empty() ) {
                for( const bodypart_id &bp : bps ) {
                    who.add_effect( effect_bleed, 1_minutes * difficulty, bp, true, 1 );
                    who.apply_damage( nullptr, bp, 20 * difficulty );

                    if( u_see ) {
                        who.add_msg_player_or_npc( m_bad, _( "Your %s is ripped open." ),
                                                   _( "<npcname>'s %s is ripped open." ), body_part_name_accusative( bp ) );
                    }

                    if( bp == bodypart_id( "eyes" ) ) {
                        who.add_effect( effect_blind, 1_hours );
                    }
                }
            } else {
                who.add_effect( effect_bleed, 1_minutes * difficulty, bodypart_str_id::NULL_ID(), true, 1 );
                who.apply_damage( nullptr, bodypart_id( "torso" ), 20 * difficulty );
            }
        }
    }

    if( time_left > half_op_duration ) {
        if( !bps.empty() ) {
            for( const bodypart_id &bp : bps ) {
                if( calendar::once_every( message_freq ) && u_see && autodoc ) {
                    who.add_msg_player_or_npc( m_info,
                                               _( "The Autodoc is meticulously cutting your %s open." ),
                                               _( "The Autodoc is meticulously cutting <npcname>'s %s open." ),
                                               body_part_name_accusative( bp ) );
                }
            }
        } else {
            if( calendar::once_every( message_freq ) && u_see ) {
                who.add_msg_player_or_npc( m_info,
                                           _( "The Autodoc is meticulously cutting you open." ),
                                           _( "The Autodoc is meticulously cutting <npcname> open." ) );
            }
        }
    } else if( time_left == half_op_duration ) {
        if( !installing ) {
            if( u_see && autodoc ) {
                add_msg( m_info, _( "The Autodoc attempts to carefully extract the bionic." ) );
            }

            if( std::optional<bionic *> bio = who.find_bionic_by_uid( uninstalled_bionic ) ) {
                who.perform_uninstall( **bio, operation_difficulty, operation_success, operation_skill );
            } else {
                debugmsg( _( "Tried to uninstall bionic with UID %u, but you don't have this bionic installed." ),
                          uninstalled_bionic );
                who.remove_effect( effect_under_operation );
                act.set_to_null();
            }
        } else {
            if( u_see && autodoc ) {
                add_msg( m_info, _( "The Autodoc attempts to carefully insert the bionic." ) );
            }

            if( bid.is_valid() ) {
                const bionic_id upbid = bid->upgraded_bionic;
                // TODO: Let the user pick bionic to upgrade if multiple candidates exist
                bionic_uid upbio_uid = 0;
                if( std::optional<bionic *> bio = who.find_bionic_by_type( upbid ) ) {
                    upbio_uid = ( *bio )->get_uid();
                }

                who.perform_install( bid, upbio_uid, operation_difficulty, operation_success, operation_skill,
                                     installer_name, bid->canceled_mutations, actor_pos );
            } else {
                debugmsg( _( "%s is not a valid bionic_id" ), bid.c_str() );
                who.remove_effect( effect_under_operation );
                act.set_to_null();
            }
        }
    } else if( operation_success > 0 ) {
        if( !bps.empty() ) {
            for( const bodypart_id &bp : bps ) {
                if( calendar::once_every( message_freq ) && u_see && autodoc ) {
                    who.add_msg_player_or_npc( m_info,
                                               _( "The Autodoc is stitching your %s back up." ),
                                               _( "The Autodoc is stitching <npcname>'s %s back up." ),
                                               body_part_name_accusative( bp ) );
                }
            }
        } else {
            if( calendar::once_every( message_freq ) && u_see && autodoc ) {
                who.add_msg_player_or_npc( m_info,
                                           _( "The Autodoc is stitching you back up." ),
                                           _( "The Autodoc is stitching <npcname> back up." ) );
            }
        }
    } else {
        if( calendar::once_every( message_freq ) && u_see && autodoc ) {
            who.add_msg_player_or_npc( m_bad,
                                       _( "The Autodoc is moving erratically through the rest of its program, not actually stitching your wounds." ),
                                       _( "The Autodoc is moving erratically through the rest of its program, not actually stitching <npcname>'s wounds." ) );
        }
    }

    // Makes sure NPC is still under anesthesia
    if( who.has_effect( effect_narcosis ) ) {
        const time_duration remaining_time = who.get_effect_dur( effect_narcosis );
        if( remaining_time < time_left ) {
            const time_duration top_off_time = time_left - remaining_time;
            who.add_effect( effect_narcosis, top_off_time );
            who.add_effect( effect_sleep, top_off_time );
        }
    } else {
        who.add_effect( effect_narcosis, time_left );
        who.add_effect( effect_sleep, time_left );
    }
}

void bionic_operation_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms &actor_pos = who.pos_bub( here );
    if( operation_autodoc ) {
        if( operation_success > 0 ) {
            add_msg( m_good,
                     _( "The Autodoc returns to its resting position after successfully performing the operation." ) );
            const std::list<tripoint_bub_ms> autodocs = here.find_furnitures_with_flag_in_radius(
                        actor_pos, 1, ter_furn_flag::TFLAG_AUTODOC );
            sounds::sound( autodocs.front(), 10, sounds::sound_t::music,
                           _( "a short upbeat jingle: \"Operation successful\"" ), true,
                           "Autodoc",
                           "success" );
        } else {
            add_msg( m_bad,
                     _( "The Autodoc jerks back to its resting position after failing the operation." ) );
            const std::list<tripoint_bub_ms> autodocs = here.find_furnitures_with_flag_in_radius(
                        actor_pos, 1, ter_furn_flag::TFLAG_AUTODOC );
            sounds::sound( autodocs.front(), 10, sounds::sound_t::music,
                           _( "a sad beeping noise: \"Operation failed\"" ), true,
                           "Autodoc",
                           "failure" );
        }
    } else {
        if( operation_success > 0 ) {
            add_msg( m_good,
                     _( "The operation is a success." ) );
        } else {
            add_msg( m_bad,
                     _( "The operation is a failure." ) );
        }
    }
    who.remove_effect( effect_under_operation );
    act.set_to_null();
}

void bionic_operation_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "operation_success", operation_success );
    jsout.member( "operation_autodoc", operation_autodoc );
    jsout.member( "operation_skill", operation_skill );
    jsout.member( "operation_difficulty", operation_difficulty );
    jsout.member( "installing", installing );
    jsout.member( "installed_bionic", installed_bionic );
    jsout.member( "installer_name", installer_name );
    jsout.member( "uninstalled_bionic", uninstalled_bionic );

    jsout.end_object();
}

std::unique_ptr<activity_actor> bionic_operation_activity_actor::deserialize( JsonValue &jsin )
{
    bionic_operation_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "operation_success", actor.operation_success );
    data.read( "operation_autodoc", actor.operation_autodoc );
    data.read( "operation_skill", actor.operation_skill );
    data.read( "operation_difficulty", actor.operation_difficulty );
    data.read( "installing", actor.installing );
    data.read( "installed_bionic", actor.installed_bionic );
    data.read( "installer_name", actor.installer_name );
    data.read( "uninstalled_bionic", actor.uninstalled_bionic );
    return actor.clone();
}

static void finish_gliding( player_activity &act, Character &you )
{
    you.remove_effect( effect_gliding );
    you.gravity_check();
    act.set_to_null();
}

void glide_activity_actor::do_turn( player_activity &act, Character &you )
{
    map &here = get_map();

    tripoint_rel_ms heading;
    if( jump_direction == 0 ) {
        heading = tripoint_rel_ms::south;
    }
    if( jump_direction == 1 ) {
        heading = tripoint_rel_ms::south_west;
    }
    if( jump_direction == 2 ) {
        heading = tripoint_rel_ms::west;
    }
    if( jump_direction == 3 ) {
        heading = tripoint_rel_ms::north_west;
    }
    if( jump_direction == 4 ) {
        heading = tripoint_rel_ms::north;
    }
    if( jump_direction == 5 ) {
        heading = tripoint_rel_ms::north_east;
    }
    if( jump_direction == 6 ) {
        heading = tripoint_rel_ms::east;
    }
    if( jump_direction == 7 ) {
        heading = tripoint_rel_ms::south_east;
    }
    const tripoint_abs_ms newpos = you.pos_abs() + heading;
    const tripoint_bub_ms checknewpos = you.pos_bub( here ) + heading;
    if( !here.is_open_air( you.pos_bub( here ) ) || heading == tripoint_rel_ms::zero ) {
        you.add_msg_player_or_npc( m_good,
                                   _( "You come to a gentle landing." ),
                                   _( "<npcname> comes to a gentle landing." ) );
        finish_gliding( act, you );
        return;
    }   // Have we crashed into a wall?
    if( here.impassable( checknewpos ) ) {
        you.add_msg_player_or_npc( m_bad,
                                   _( "You collide with %s, bringing an abrupt halt to your glide." ),
                                   _( "<npcname> collides with %s, bringing an abrupt halt to their glide." ),
                                   here.tername( checknewpos ) );
        finish_gliding( act, you );
        return;
    }
    if( !you.can_fly() ) {
        finish_gliding( act, you );
        return;
    }
    Creature *creature_ahead = get_creature_tracker().creature_at( newpos );
    if( creature_ahead && creature_ahead->get_size() >= creature_size::medium &&
        you.get_size() >= creature_size::medium ) {
        // Zombies are too stupid to avoid midair collision
        if( !you.dodge_check( 15, true ) || ( !creature_ahead->in_species( species_ZOMBIE ) &&
                                              !creature_ahead->dodge_check( 15, true ) ) ) {
            you.add_msg_player_or_npc( m_bad,
                                       _( "You collide with %s, bringing an abrupt halt to your glide." ),
                                       _( "<npcname> collides with %s, bringing an abrupt halt to their glide." ),
                                       creature_ahead->disp_name() );
            if( creature_ahead->get_size() < creature_size::huge ) {
                creature_ahead->add_effect( effect_downed, 2_turns, false );
            }
            finish_gliding( act, you );
            return;
        }
        you.add_msg_player_or_npc( m_good,
                                   _( "You deftly maneuver around %s." ),
                                   _( "<npcname> deftly maneuvers around %s." ), creature_ahead->disp_name() );
    }
    you.move_to( newpos );
    moved_tiles ++;
    if( moved_tiles >= glide_distance ) {
        g->vertical_move( -1, false, false );
        moved_tiles = 0;
    }
    you.mod_moves( -you.get_speed() * 0.5 );
    here.update_visibility_cache( you.posz() );
    if( you.is_avatar() ) {
        g->update_map( you );
    }
}

glide_activity_actor::glide_activity_actor( Character *you, int jump_direction, int glide_distance )
    : jump_direction( jump_direction ), glide_distance( glide_distance )
{
    you->add_effect( effect_gliding, 1_turns, true );
    // What's the purpose of assigning a variable that isn't used? Is some code AWOL?
    tripoint_rel_ms heading;
    if( jump_direction == 0 ) {
        heading = tripoint_rel_ms::south;
    }
    if( jump_direction == 1 ) {
        heading = tripoint_rel_ms::south_west;
    }
    if( jump_direction == 2 ) {
        heading = tripoint_rel_ms::west;
    }
    if( jump_direction == 3 ) {
        heading = tripoint_rel_ms::north_west;
    }
    if( jump_direction == 4 ) {
        heading = tripoint_rel_ms::north;
    }
    if( jump_direction == 5 ) {
        heading = tripoint_rel_ms::north_east;
    }
    if( jump_direction == 6 ) {
        heading = tripoint_rel_ms::east;
    }
    if( jump_direction == 7 ) {
        heading = tripoint_rel_ms::south_west;
    }
}

void glide_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moved_tiles", moved_tiles );
    jsout.member( "moves_total", moves_total );
    jsout.member( "jump_direction", jump_direction );
    jsout.member( "glide_distance", glide_distance );

    jsout.end_object();
}

std::unique_ptr<activity_actor> glide_activity_actor::deserialize( JsonValue &jsin )
{
    glide_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "moved_tiles", actor.moved_tiles );
    data.read( "moves_total", actor.moves_total );
    data.read( "jump_direction", actor.jump_direction );
    data.read( "glide_distance", actor.glide_distance );
    return actor.clone();
}
void glide_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void glide_activity_actor::finish( player_activity &act, Character &you )
{
    g->update_map( you );
    you.add_msg_player_or_npc( m_good,
                               _( "You come to a gentle landing." ),
                               _( "<npcname> comes to a gentle landing." ) );
    finish_gliding( act, you );
}

void pull_creature_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void pull_creature_activity_actor::finish( player_activity &act, Character &who )
{
    if( who.is_avatar() ) {
        who.as_avatar()->longpull( who.mutation_name( mutation_pulling ) );
    } else {
        const std::optional<tripoint_abs_ms> &last_target = who.last_target_pos;
        if( !!last_target ) {
            who.longpull( who.mutation_name( mutation_pulling ), get_map().get_bub( *last_target ) );
        }
    }
    act.set_to_null();
}

void pull_creature_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "mutation_pulling", mutation_pulling );
    jsout.end_object();
}

std::unique_ptr<activity_actor> pull_creature_activity_actor::deserialize( JsonValue &jsin )
{
    pull_creature_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "mutation_pulling", actor.mutation_pulling );
    return actor.clone();
}

bikerack_unracking_activity_actor::bikerack_unracking_activity_actor( const vehicle &parent_vehicle,
        const std::vector<int> &parts, const std::vector<int> &racks )
    : parts( parts ), racks( racks )
{
    map &here = get_map();
    parent_vehicle_pos = parent_vehicle.bub_part_pos( here,  0 );
}

void bikerack_unracking_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void bikerack_unracking_activity_actor::finish( player_activity &act, Character & )
{
    map &here = get_map();

    const optional_vpart_position ovp = here.veh_at( parent_vehicle_pos );
    if( !ovp ) {
        debugmsg( "unracking actor lost vehicle." );
        act.set_to_null();
        return;
    }

    vehicle &parent_vehicle = ovp->vehicle();

    if( !parent_vehicle.remove_carried_vehicle( here, parts, racks ) ) {
        debugmsg( "unracking actor failed on %s, parts: [%s], racks: [%s]", parent_vehicle.name,
                  enumerate_ints_to_string( parts ), enumerate_ints_to_string( racks ) );
    }
    act.set_to_null();
}

void bikerack_unracking_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "moves_total", moves_total );
    jsout.member( "parent_vehicle_pos", parent_vehicle_pos );
    jsout.member( "parts", parts );
    jsout.member( "racks", racks );
    jsout.end_object();
}

std::unique_ptr<activity_actor> bikerack_unracking_activity_actor::deserialize( JsonValue &jsin )
{
    bikerack_unracking_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "moves_total", actor.moves_total );
    data.read( "parent_vehicle_pos", actor.parent_vehicle_pos );
    data.read( "parts", actor.parts );
    data.read( "racks", actor.racks );

    return actor.clone();
}

static bool is_valid_book( const item_location &book )
{
    // If book is invalid, perhaps we lost it during the activity
    // If book is valid but not a book, it's probably due to a bug where
    // `item_location` points to the wrong item after a save/load cycle.
    // In both cases cancel activity to avoid segfault.
    return book && book->is_book();
}

static bool cancel_if_book_invalid(
    player_activity &act, const item_location &book, const Character &who )
{
    if( !is_valid_book( book ) ) {
        who.add_msg_player_or_npc(
            _( "You no longer have the book!" ),
            _( "<npcname> no longer has the book!" ) );
        act.set_to_null();
        return true;
    }
    return false;
}

static bool handle_study_zone_resume( player_activity &act, Character &who )
{
    if( who.backlog.empty() || who.backlog.front().id() != ACT_MULTIPLE_STUDY ) {
        return false;
    }
    // Set auto_resume so the backlog will automatically restart
    who.backlog.front().auto_resume = true;
    // Set activity to null so the backlog will restart the multi-activity
    act.set_to_null();
    return true;
}

void read_activity_actor::start( player_activity &act, Character &who )
{
    if( cancel_if_book_invalid( act, book, who ) ) {
        return;
    }

    using_ereader = !!ereader;

    bktype = book->type->use_methods.count( "MA_MANUAL" ) ?
             book_type::martial_art : book_type::normal;

    // push copy of book for focus calculation
    // avatar::update_mental_focus and avatar::calc_focus_equilibrium
    act.targets.push_back( book );

    add_msg_debug( debugmode::DF_ACT_READ, "reading time = %s",
                   to_string_writable( time_duration::from_moves( moves_total ) ) );

    // starting the activity should cost a charge to boot up the ebook app
    if( using_ereader ) {
        ereader->consume_tool_uses( 1, get_map(), who.pos_bub(), &who );
    }

    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void read_activity_actor::do_turn( player_activity &act, Character &who )
{
    if( cancel_if_book_invalid( act, book, who ) ) {
        return;
    }

    if( !bktype.has_value() ) {
        bktype = book->type->use_methods.count( "MA_MANUAL" ) ?
                 book_type::martial_art : book_type::normal;
    }

    if( who.fine_detail_vision_mod() > 4 && !who.has_flag( json_flag_READ_IN_DARKNESS ) &&
        !book->has_flag( flag_CAN_USE_IN_DARK ) ) {
        // It got too dark during the process of reading, bail out.
        act.set_to_null();
        who.add_msg_if_player( m_bad, _( "It's too dark to read!" ) );
        return;
    }

    if( bktype.value() == book_type::martial_art && one_in( 3 ) ) {
        who.burn_energy_all( -1 );
    }

    // do not spam the message log
    if( calendar::once_every( 5_minutes ) ) {
        add_msg_debug( debugmode::DF_ACT_READ, "%s reading time = %s",
                       who.name, to_string_writable( time_duration::from_moves( act.moves_left ) ) );
    }

    if( using_ereader && !ereader ) {
        who.add_msg_player_or_npc(
            _( "You no longer have the e-book!" ),
            _( "<npcname> no longer has the e-book!" ) );
        who.cancel_activity();
        return;
    }

    if( using_ereader && !ereader->ammo_sufficient( &who ) ) {
        who.add_msg_player_or_npc(
            _( "Your %s ran out of batteries." ),
            _( "<npcname>'s %s ran out of batteries." ),
            item::nname( ereader->typeId() ) );
        who.cancel_activity();
        return;
    }

    if( using_ereader && calendar::once_every( 5_minutes ) ) {
        /** Expected battery life while reading with common ereaders:
                integrated_ar       - implant                                         = potentially infinite
                ar_glasses_advanced - max 300 charges from disposable light battery   = 25 hours of reading
                eink_tablet_pc      - max 300 charges from disposable light battery   = 25 hours of reading
                laptop              - max 1200 charges from disposable medium battery = 100 hours of reading
                smart_phone         - 120 UPS charges                                 = 10 hours of reading
        */
        ereader->consume_tool_uses( 1, get_map(), who.pos_bub(), &who );
    }
}

void read_activity_actor::read_book( Character &learner,
                                     const cata::value_ptr<islot_book> &islotbook,
                                     SkillLevel &skill_level, double penalty )
{
    const int originalSkillLevel = skill_level.knowledgeLevel();

    // Calculate experience gained
    /** @EFFECT_INT increases reading comprehension */
    // Enhanced Memory Banks modestly boosts experience
    int min_ex = std::max( 1, to_minutes<int>( islotbook->time ) / 10 + learner.get_int() / 4 );
    int max_ex = to_minutes<int>( islotbook->time ) / 5 + learner.get_int() / 2 - originalSkillLevel;

    min_ex = learner.enchantment_cache->modify_value( enchant_vals::mod::READING_EXP, min_ex );

    min_ex = std::lround( learner.adjust_for_focus( min_ex ) );
    max_ex = std::lround( learner.adjust_for_focus( max_ex ) );

    max_ex = clamp( max_ex, 2, 10 );
    max_ex = std::max( min_ex, max_ex );

    min_ex *= ( originalSkillLevel + 1 ) * penalty;
    min_ex = std::max( min_ex, 1 );

    max_ex *= ( originalSkillLevel + 1 ) * penalty;
    max_ex = std::max( min_ex, max_ex );

    add_msg_debug( debugmode::DF_ACT_READ, "%s read exp: min_ex %d; max_ex %d",
                   learner.disp_name(), min_ex, max_ex );
    skill_level.readBook( min_ex, max_ex, islotbook->level );
}

bool read_activity_actor::player_read( avatar &you )
{
    if( !you.has_identified( book->typeId() ) ) {
        you.identify( *book );
        return true;
    }

    std::vector<std::string> fail_messages;
    const Character *reader = you.get_book_reader( *book, fail_messages );
    if( reader == nullptr ) {
        // We can't read, and neither can our followers
        for( const std::string &reason : fail_messages ) {
            add_msg( m_bad, reason );
        }
        return true;
    }

    const cata::value_ptr<islot_book> &islotbook = book->type->book;
    const skill_id &skill = islotbook->skill;

    std::vector<std::string> little_learned;
    std::vector<std::string> cant_learn;

    std::vector<Character *> learners;
    for( Character *learner : you.get_crafting_helpers() ) {
        const book_mastery mastery = learner->get_book_mastery( *book );
        const bool morale_req = learner->fun_to_read( *book ) || learner->has_morale_to_read();

        if( learner->is_deaf() && learner != reader ) {
            continue;
        }

        if( // fun readers
            ( mastery == book_mastery::MASTERED && learner->fun_to_read( *book ) )
            // reading for experience
            || ( mastery == book_mastery::LEARNING && morale_req )
        ) {
            learners.push_back( learner );
        }
    }

    // caller should check if player
    // can understand the book
    learners.push_back( you.as_character() );

    // Characters can move while learning from a book
    // Check ID of all learners to avoid
    // getting stuck in an infinite loop
    bool learner_left = true;
    for( Character *learner : learners ) {

        double penalty = 1.0;

        const bool reading_for_skill =
            learner->get_book_mastery( *book ) == book_mastery::LEARNING;

        const int book_fun = learner->book_fun_for( *book, *learner );
        if( book_fun != 0 ) {
            // Fun bonus is no longer calculated here.
            learner->add_morale( morale_book,
                                 book_fun * 5, book_fun * 15,
                                 1_hours, 30_minutes, true,
                                 book->type );
        }

        book->mark_chapter_as_read( *learner );
        if( reading_for_skill ) {
            if( !learner->is_avatar() ) {
                const time_duration read_time = you.time_to_read( *book, *reader, learner );
                penalty = static_cast<double>( moves_total ) / to_moves<int>( read_time );
            }
        } else {
            continue;   // reading for fun
        }

        if( skill &&
            learner->get_knowledge_level( skill ) < islotbook->level &&
            learner->get_skill_level_object( skill ).can_train() ) {

            SkillLevel &skill_level = learner->get_skill_level_object( skill );
            std::string skill_name = skill.obj().name();
            const int originalSkillLevel = skill_level.knowledgeLevel();

            read_book( *learner, islotbook, skill_level, penalty );
            const int newSkillLevel = skill_level.knowledgeLevel();

            // levels up the skill
            if( newSkillLevel != originalSkillLevel ) {
                get_event_bus().send<event_type::gains_skill_level>(
                    learner->getID(), skill, skill_level.knowledgeLevel() );

                if( learner->is_avatar() ) {
                    add_msg( m_good, _( "Your theoretical knowledge of %s increases to level %d." ), skill.obj().name(),
                             originalSkillLevel + 1 );
                } else {
                    add_msg( m_good, _( "%s increases their %s knowledge." ), learner->disp_name(),
                             skill.obj().name() );
                }

                if( learner->getID().get_value() == learner_id ) {
                    continuous = false;
                }

            } else {
                if( learner->is_avatar() ) {
                    add_msg( m_info, _( "You learn a little about %s!  (%d%%)" ), skill_name,
                             skill_level.knowledgeExperience() );
                } else {
                    little_learned.push_back( learner->disp_name() );
                }
            }

            if( skill_level == islotbook->level || !skill_level.can_train() ||
                learner->schizo_symptoms( 25 ) ) {
                if( learner->is_avatar() ) {
                    add_msg( m_info, _( "You can no longer learn from %s." ), book->type_name() );
                } else {
                    cant_learn.push_back( learner->disp_name() );
                }
            }
        }

        if( learner_left && learner->getID().get_value() == learner_id ) {
            learner_left = false;
        }
    }   // end for all learners

    if( little_learned.size() == 1 ) {
        add_msg( m_info, _( "%s learns a little about %s!" ), little_learned.begin()->c_str(),
                 skill.obj().name() );

    } else if( !little_learned.empty() ) {
        const std::string little_learned_msg = enumerate_as_string( little_learned );
        add_msg( m_info, _( "%s learn a little about %s!" ), little_learned_msg, skill.obj().name() );
    }

    if( !cant_learn.empty() ) {
        const std::string names = enumerate_as_string( cant_learn );
        add_msg( m_info, _( "%s can no longer learn from %s." ), names, book->type_name() );
    }

    // read non-skill books only once
    if( learner_left || !skill ) {
        continuous = false;
    }

    return false;
}

bool read_activity_actor::player_readma( avatar &you )
{
    // NPCs can't learn martial arts from manuals (yet).

    if( !you.has_identified( book->typeId() ) ) {
        you.identify( *book );
        return true;
    }

    // std::map<std::string, use_function>::const_iterator
    auto mart_iter = book->type->use_methods.find( "MA_MANUAL" );
    if( mart_iter == book->type->use_methods.end() ) {
        debugmsg( "ACT_READ MARTIAL ARTS BOOK HAS NO MARTIAL ART" );
        return true;
    }

    const matype_id style_to_learn = martial_art_learned_from( *book->type );
    skill_id skill_used = style_to_learn->primary_skill;

    int difficulty = std::max( 1, style_to_learn->learn_difficulty );
    difficulty = std::max( 1, 20 + difficulty * 2 - you.get_knowledge_level( skill_used ) * 2 );
    add_msg_debug( debugmode::DF_ACT_READ, "Chance to learn one in: %d", difficulty );

    if( one_in( difficulty ) ) {
        // learn martial art
        mart_iter->second.call( &you, book, you.pos_bub() );
        return true;
    } else if( continuous ) {
        switch( rng( 1, 5 ) ) {
            case 1:
                add_msg( m_info,
                         _( "You train the moves according to the book, but can't get a grasp of the style, so you start from the beginning." ) );
                break;
            case 2:
                add_msg( m_info,
                         _( "This martial art is not easy to grasp.  You start training the moves from the beginning." ) );
                break;
            case 3:
                add_msg( m_info,
                         _( "You decide to read the manual and train even more.  In martial arts, patience leads to mastery." ) );
                break;
            case 4: // intentionally empty
            case 5:
                add_msg( m_info, _( "You try again.  This training will finally pay off." ) );
                break;
        }
    } else {
        add_msg( m_info, _( "You train for a while." ) );
    }
    return false;
}

bool read_activity_actor::npc_read( npc &learner )
{
    map &here = get_map();

    const cata::value_ptr<islot_book> &islotbook = book->type->book;
    const skill_id &skill = islotbook->skill;

    // NPCs don't need to identify the book or learn recipes yet.
    // NPCs don't read to other NPCs yet.
    const bool display_messages = learner.get_fac_id() == faction_your_followers &&
                                  get_player_character().sees( here, learner );

    const int book_fun = learner.book_fun_for( *book, learner );
    if( book_fun != 0 ) {
        // Fun bonus is no longer calculated here.
        learner.add_morale( morale_book,
                            book_fun * 5, book_fun * 15,
                            1_hours, 30_minutes, true,
                            book->type );
    }

    book->mark_chapter_as_read( learner );

    if( skill &&
        learner.get_knowledge_level( skill ) < islotbook->level &&
        learner.get_skill_level_object( skill ).can_train() ) {

        SkillLevel &skill_level = learner.get_skill_level_object( skill );
        std::string skill_name = skill.obj().name();
        const int originalSkillLevel = skill_level.knowledgeLevel();

        read_book( learner, islotbook, skill_level, 1.0 );

        const int newSkillLevel = skill_level.knowledgeLevel();
        if( newSkillLevel != originalSkillLevel ) {
            get_event_bus().send<event_type::gains_skill_level>(
                learner.getID(), skill, skill_level.knowledgeLevel() );

            if( display_messages ) {
                add_msg( m_good, _( "%s increases their %s level." ), learner.disp_name(),
                         skill_name );
            }

            // For study zone activity, we want to continue to the next book, not restart the same one
            // So we set continuous to false, but the finish() function will handle restarting the multi-activity
            continuous = false;

        } else if( display_messages ) {
            add_msg( m_info, _( "%s learns a little about %s!" ), learner.disp_name(),
                     skill_name );
        }

        if( display_messages &&
            ( skill_level == islotbook->level || !skill_level.can_train() || learner.schizo_symptoms( 25 ) ) ) {
            add_msg( m_info, _( "%s can no longer learn from %s." ), learner.disp_name(),
                     book->type_name() );
        }

    } else if( display_messages && skill ) {
        add_msg( m_info, _( "%s can no longer learn from %s." ), learner.disp_name(),
                 book->type_name() );
        continuous = false;
        // read non-skill books only once
    } else if( !skill ) {
        continuous = false;
    }

    return false;
}

void read_activity_actor::finish( player_activity &act, Character &who )
{
    if( cancel_if_book_invalid( act, book, who ) ) {
        return;
    }

    const bool is_mabook = bktype.value() == book_type::martial_art;
    if( who.is_avatar() ) {
        get_event_bus().send<event_type::reads_book>( who.getID(), book->typeId() );

        const bool should_null = is_mabook ?
                                 player_readma( *who.as_avatar() ) : player_read( *who.as_avatar() );

        if( should_null ) {
            act.set_to_null();
            return;
        }
    } else { // who.is_npc()

        // npcs can't read martial arts books yet
        if( is_mabook ) {
            act.set_to_null();
            return;
        }

        if( npc_read( static_cast<npc &>( who ) ) ) {
            act.set_to_null();
            return;
        }
    }

    if( continuous ) {
        time_duration time_taken;

        // caller should check if npc can read first
        if( who.is_npc() ) {
            npc &n = static_cast<npc &>( who );
            time_taken = n.time_to_read( *book, n );

        } else {    // who.is_avatar()

            // check if there can still be a reader before restarting
            // because npcs can move while reading for the player
            std::vector<std::string> fail_messages;
            const Character *reader = who.as_avatar()->get_book_reader( *book, fail_messages );
            if( reader == nullptr ) {
                // We can't read, and neither can our followers
                for( const std::string &reason : fail_messages ) {
                    add_msg( m_bad, reason );
                }
                act.set_to_null();
                return;
            }

            time_taken = who.as_avatar()->time_to_read( *book, *reader );
            add_msg_debug( debugmode::DF_ACT_READ, "reading time = %s",
                           to_string_writable( time_taken ) );
        }

        // For study zone activity, we want to go back to the multi-activity handler to find the next book
        // So we set activity to null to let the backlog restart ACT_MULTIPLE_STUDY
        if( handle_study_zone_resume( act, who ) ) {
            return;
        }

        // restart the activity (for non-study-zone activities that want to continue reading the same book)
        moves_total = to_moves<int>( time_taken );
        act.moves_total = to_moves<int>( time_taken );
        act.moves_left = to_moves<int>( time_taken );
        return;
    } else  {
        who.add_msg_if_player( m_info, _( "You finish reading." ) );
        // For study zone activity, we want to continue looking for more books
        // So we set activity to null to let the backlog restart the multi-activity handler
        if( handle_study_zone_resume( act, who ) ) {
            return;
        }
    }

    act.set_to_null();
}

bool read_activity_actor::can_resume_with_internal( const activity_actor &other,
        const Character & ) const
{
    const read_activity_actor &actor = static_cast<const read_activity_actor &>( other );

    // The ereader gets transformed into the _on version
    // which means the item_location of the book changes
    // this check is to prevent a segmentation fault
    if( !is_valid_book( book ) || !is_valid_book( actor.book ) ) {
        return false;
    }

    return continuous == actor.continuous &&
           learner_id == actor.learner_id &&
           book->typeId() == actor.book->typeId();
}

std::string read_activity_actor::get_progress_message( const player_activity & ) const
{
    if( !is_valid_book( book ) ) {
        return std::string();
    }

    Character &you = get_player_character();
    const cata::value_ptr<islot_book> &islotbook = book->type->book;
    const skill_id &skill = islotbook->skill;

    if( skill &&
        you.get_knowledge_level( skill ) < islotbook->level &&
        you.get_skill_level_object( skill ).can_train() &&
        you.has_identified( book->typeId() ) ) {
        const SkillLevel &skill_level = you.get_skill_level_object( skill );
        //~ skill_name current_skill_level  (% of next level) -> next_skill_level
        return string_format( pgettext( "reading progress", "%1$s %2$d (%4$d%%) -> %3$d" ),
                              skill.obj().name(),
                              skill_level.knowledgeLevel(),
                              skill_level.knowledgeLevel() + 1,
                              skill_level.knowledgeExperience() );
    }

    return std::string();
}

void read_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves_total", moves_total );
    if( is_valid_book( book ) ) {
        jsout.member( "book", book );
    }
    if( ereader ) {
        jsout.member( "ereader", ereader );
    }
    jsout.member( "using_ereader", using_ereader );
    jsout.member( "continuous", continuous );
    jsout.member( "learner_id", learner_id );

    jsout.end_object();
}

std::unique_ptr<activity_actor> read_activity_actor::deserialize( JsonValue &jsin )
{
    read_activity_actor actor;
    JsonObject data = jsin.get_object();

    data.read( "moves_total", actor.moves_total );
    data.read( "book", actor.book );
    data.read( "ereader", actor.ereader );
    data.read( "using_ereader", actor.using_ereader );
    data.read( "continuous", actor.continuous );
    data.read( "learner_id", actor.learner_id );

    return actor.clone();
}

std::unique_ptr<activity_actor> multi_read_activity_actor::deserialize( JsonValue & )
{
    multi_read_activity_actor actor;
    return actor.clone();
}

std::unique_ptr<activity_actor> multi_study_activity_actor::deserialize( JsonValue & )
{
    multi_study_activity_actor actor;
    return actor.clone();
}

void study_spell_activity_actor::start( player_activity &act, Character &who )
{
    if( learning ) {
        initial_moves = who.magic->time_to_learn_spell( who, selected_spell );
    }
    if( until_level_gained ) {
        initial_moves = calendar::INDEFINITELY_LONG_DURATION;
    }
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void study_spell_activity_actor::do_turn( player_activity &act, Character &who )
{
    // Stop if there is not enough light to study
    if( who.fine_detail_vision_mod() > 4 ) {
        cancelled = true;
        act.moves_left = 0;
        return;
    }
    // "study" if we already know the spell, and want to study it more
    if( !learning ) {
        spell &studying = who.magic->get_spell( selected_spell );
        // If we are studying to gain a level, keep studying until level changes
        if( until_level_gained ) {
            if( studying.get_level() < next_spell_level ) {
                act.moves_left = calendar::INDEFINITELY_LONG;
            } else {
                act.moves_left = 0;
                return;
            }
        }
        const int old_level = studying.get_level();
        // Gain some experience from studying
        const float base_xp_per_tick = studying.exp_modifier( who ) / to_turns<float>( 6_seconds );

        float xp_multiplier = 1.0f;
        if( old_level >= 9 ) {
            xp_multiplier = 0.25f; // halved at 3, halved again at 9 -> 0.5 * 0.5 = 0.25
        } else if( old_level >= 3 ) {
            xp_multiplier = 0.5f;
        }

        const int xp = roll_remainder( base_xp_per_tick * xp_multiplier );

        xp_gained += xp;
        studying.gain_exp( who, xp );
        bool leveled_up = who.practice( studying.skill(), xp, studying.get_difficulty( who ), true );
        if( leveled_up &&
            studying.get_difficulty( who ) < static_cast<int>( who.get_skill_level( studying.skill() ) ) ) {
            who.handle_skill_warning( studying.skill(),
                                      true ); // show the skill warning on level up, since we suppress it in practice() above
        }
        // Notify player if the spell leveled up
        if( studying.get_level() > old_level ) {
            who.add_msg_if_player( m_good, _( "You gained a level in %s!" ), studying.name() );
        }
    }
}

void study_spell_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    const int total_exp_gained = xp_gained;

    if( !learning ) {
        who.add_msg_if_player( m_good, _( "You gained %i experience from your study session." ),
                               total_exp_gained );
    } else if( learning && !cancelled ) {
        who.magic->learn_spell( selected_spell, who );
    }
    if( cancelled ) {
        who.add_msg_if_player( m_bad, _( "It's too dark to read." ) );
    }
}

void study_spell_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "initial_moves", initial_moves );
    jsout.member( "selected_spell", selected_spell );
    jsout.member( "next_spell_level", next_spell_level );
    jsout.member( "learning", learning );
    jsout.member( "until_level_gained", until_level_gained );
    jsout.member( "xp_gained", xp_gained );
    jsout.member( "cancelled", cancelled );
    jsout.end_object();
}

std::unique_ptr<activity_actor> study_spell_activity_actor::deserialize( JsonValue &jsin )
{
    study_spell_activity_actor actor;
    JsonObject data = jsin.get_object();

    data.read( "initial_moves", actor.initial_moves );
    data.read( "selected_spell", actor.selected_spell );
    data.read( "next_spell_level", actor.next_spell_level );
    data.read( "learning", actor.learning );
    data.read( "until_level_gained", actor.until_level_gained );
    data.read( "xp_gained", actor.xp_gained );
    data.read( "cancelled", actor.cancelled );

    return actor.clone();
}

void spellcasting_activity_actor::start( player_activity &act, Character &who )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;

    if( who.magic->casting_ignore ) {
        const std::vector<distraction_type> ignored_distractions = {
            distraction_type::noise,
            distraction_type::pain,
            distraction_type::attacked,
            distraction_type::hostile_spotted_near,
            distraction_type::hostile_spotted_far,
            distraction_type::talked_to,
            distraction_type::asthma,
            distraction_type::motion_alarm,
            distraction_type::weather_change,
            distraction_type::mutation
        };
        for( const distraction_type ignored : ignored_distractions ) {
            act.ignore_distraction( ignored );
        }
    }
}

void spellcasting_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    const int mana_override = mana_cost_override;
    const spell_id sp = spell_selected;
    bool is_fake_spell = !!fake_spell_level;

    // bionic spells are built from the ground up
    spell temp_spell( sp );
    spell &spell_being_cast = !is_fake_spell ? who.magic->get_spell( sp ) : temp_spell;

    // we need to set the bionic spell's level
    if( is_fake_spell ) {
        spell_being_cast.set_level( who, *fake_spell_level );
    }

    // choose target for spell before continuing
    const std::optional<tripoint_bub_ms> target = !spell_target ? spell_being_cast.select_target(
                &who ) : get_map().get_bub( *spell_target );
    if( target ) {
        // npcs check for target viability
        if( !who.is_npc() || spell_being_cast.is_valid_target( who, *target ) ) {
            // no turning back now. it's all said and done.
            bool success = always_succeeds ||
                           rng_float( 0.0f, 1.0f ) >= spell_being_cast.spell_fail( who );
            int exp_gained = spell_being_cast.casting_exp( who );
            if( !success ) {
                who.add_msg_if_player( game_message_params{ m_bad, gmf_bypass_cooldown },
                                       _( "You lose your concentration!" ) );
                if( !spell_being_cast.is_max_level( who ) && !is_fake_spell ) {
                    // still get some experience for trying
                    exp_gained *= spell_being_cast.get_failure_exp_percent( who );
                    spell_being_cast.gain_exp( who, exp_gained );
                }
                if( !mana_override ) {
                    spell_being_cast.consume_spell_cost( who, false );
                }
                dialogue character_talker( get_talker_for( who ), nullptr );
                std::vector<effect_on_condition_id> failure_eocs = spell_being_cast.get_failure_eoc_ids();
                for( effect_on_condition_id failure_eoc : failure_eocs ) {
                    failure_eoc->activate( character_talker );
                }
                get_event_bus().send<event_type::spellcasting_finish>( who.getID(), false, sp,
                        spell_being_cast.spell_class(), spell_being_cast.get_difficulty( who ),
                        spell_being_cast.energy_cost( who ), spell_being_cast.casting_time( who ),
                        spell_being_cast.damage( who ) );
                return;
            }

            if( spell_being_cast.has_flag( spell_flag::VERBAL ) && !who.has_flag( json_flag_SILENT_SPELL ) ) {
                sounds::sound( who.pos_bub(), who.get_shout_volume() / 2, sounds::sound_t::speech,
                               _( "cast a spell" ),
                               false );
            }

            who.add_msg_if_player( spell_being_cast.message(), spell_being_cast.name() );

            // this is here now so that the spell first consume its components then casts its effects, necessary to cast
            // spells with the components in hand.
            spell_being_cast.use_components( who );

            if( !mana_override ) {
                spell_being_cast.consume_spell_cost( who, true );
            }

            if( spell_item_casting ) {
                item *it = spell_item_casting.get_item();
                if( it != nullptr && it->has_flag( flag_SINGLE_USE ) ) {
                    who.i_rem( it );
                    spell_item_casting = item_location::nowhere;
                } else if( it && !it->has_flag( flag_USE_PLAYER_ENERGY ) ) {
                    it->consume_tool_uses( 1, get_map(), who.pos_bub(), &who );
                }
            }

            spell_being_cast.cast_all_effects( who, *target );

            if( !is_fake_spell ) {
                if( !spell_being_cast.is_max_level( who ) ) {
                    // reap the reward
                    int old_level = spell_being_cast.get_level();
                    if( old_level == 0 ) {
                        spell_being_cast.gain_level( who );
                        who.add_msg_if_player( m_good,
                                               _( "Something about how this spell works just clicked!  You gained a level!" ) );
                    } else {
                        spell_being_cast.gain_exp( who, exp_gained );
                    }
                    if( spell_being_cast.get_level() != old_level ) {
                        // Level 0-1 message is printed above - notify player when leveling up further
                        if( old_level > 0 ) {
                            who.add_msg_if_player( m_good, _( "You gained a level in %s!" ), spell_being_cast.name() );
                        }
                    }
                }
            }
            get_event_bus().send<event_type::spellcasting_finish>( who.getID(), true, sp,
                    spell_being_cast.spell_class(), spell_being_cast.get_difficulty( who ),
                    spell_being_cast.energy_cost( who ), spell_being_cast.casting_time( who ),
                    spell_being_cast.damage( who ) );
        }
        who.last_magic_target_pos = get_map().get_abs( *target );
        if( spell_being_cast.is_channeling_spell() ) {
            who.add_effect( effect_magic_channeling, calendar::INDEFINITELY_LONG_DURATION );
        }
    }
}

std::string spellcasting_activity_actor::get_progress_message( const player_activity & ) const
{
    return spell_selected->name.translated();
}

void spellcasting_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "initial_moves", initial_moves );
    jsout.member( "spell_selected", spell_selected );
    jsout.member( "fake_spell_level", fake_spell_level );
    jsout.member( "always_succeeds", always_succeeds );
    jsout.member( "mana_cost_override", mana_cost_override );
    jsout.member( "spell_target", spell_target );
    jsout.member( "spell_item_casting", spell_item_casting );
    jsout.end_object();
}

std::unique_ptr<activity_actor> spellcasting_activity_actor::deserialize( JsonValue &jsin )
{
    spellcasting_activity_actor actor;
    JsonObject data = jsin.get_object();

    data.read( "initial_moves", actor.initial_moves );
    data.read( "spell_selected", actor.spell_selected );
    data.read( "fake_spell_level", actor.fake_spell_level );
    data.read( "always_succeeds", actor.always_succeeds );
    data.read( "mana_cost_override", actor.mana_cost_override );
    data.read( "spell_target", actor.spell_target );
    data.read( "spell_item_casting", actor.spell_item_casting );

    return actor.clone();
}

void move_items_activity_actor::do_turn( player_activity &act, Character &who )
{
    map &here = get_map();

    const tripoint_bub_ms dest = relative_destination + who.pos_bub();

    while( who.get_moves() > 0 && !target_items.empty() ) {
        item_location target = std::move( target_items.back() );
        const int quantity = quantities.back();
        target_items.pop_back();
        quantities.pop_back();

        if( !target ) {
            debugmsg( "Lost target item of ACT_MOVE_ITEMS" );
            continue;
        }

        // Check that we can pick it up.
        if( !target->made_of_from_type( phase_id::SOLID ) ) {
            continue;
        }
        // Spill out any invalid contents first
        target.overflow( here );

        item &leftovers = *target;
        // Make a copy to be put in the destination location
        item newit = leftovers;

        Character &player_character = get_player_character();

        if( newit.is_owned_by( who, true ) ||
            ( who.getID() == player_character.getID() &&
              player_character.get_value( "THIEF_MODE" ).str() == "THIEF_STEAL" ) ) {
            // There are two distinct reasons we could get here:
            //
            //  1. This item was already owned by our 'who' at top level.
            //  2. This item is NOT owned by 'who,' but 'who' is a player character with a THIEF_STEAL preference.
            //     By setting the preference, the player is explicitly telling us to steal it, so we do.
            //
            // Either way, handle_pickup_ownership() will do the right thing.
            newit.handle_pickup_ownership( who );
        } else {
            continue;
        }

        // Handle charges, quantity == 0 means move all
        if( quantity != 0 && newit.count_by_charges() ) {
            newit.charges = std::min( newit.charges, quantity );
            leftovers.charges -= quantity;
        } else {
            leftovers.charges = 0;
        }

        // This is for hauling across zlevels, remove when going up and down stairs
        // is no longer teleportation
        const tripoint_bub_ms src = target.pos_bub( here );
        const int distance = src.z() == dest.z() ? std::max( rl_dist( src, dest ), 1 ) : 1;
        // Yuck, I'm sticking weariness scaling based on activity level here
        const float weary_mult = who.exertion_adjusted_move_multiplier( exertion_level() );
        who.mod_moves( -Pickup::cost_to_move_item( who, newit ) * distance / weary_mult );
        if( to_vehicle ) {
            put_into_vehicle_or_drop( who, item_drop_reason::deliberate, { newit }, &here, dest );
        } else {
            std::vector<item_location> dropped_items = drop_on_map( who, item_drop_reason::deliberate, { newit },
                    &here, dest );
            if( hauling_mode ) {
                who.haul_list.insert( who.haul_list.end(), dropped_items.begin(), dropped_items.end() );
            }
        }
        // If we picked up a whole stack, remove the leftover item
        if( leftovers.charges <= 0 ) {
            target.remove_item();
        }
    }

    if( target_items.empty() ) {
        // Nuke the current activity, leaving the backlog alone.
        act.set_to_null();
        if( hauling_mode ) {
            std::vector<item_location> haulable_items = here.get_haulable_items( who.pos_bub() );
            bool overflow = who.trim_haul_list( haulable_items );
            if( who.is_hauling() && haulable_items.empty() ) {
                who.stop_hauling();
            }

            if( overflow ) {
                add_msg( m_warning,
                         _( "You lose track of some hauled items as they didn't fit on the current tile." ) );
            }
        }
    }
}

void move_items_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "target_items", target_items );
    jsout.member( "quantities", quantities );
    jsout.member( "to_vehicle", to_vehicle );
    jsout.member( "relative_destination", relative_destination );
    jsout.member( "hauling_mode", hauling_mode );

    jsout.end_object();
}

std::unique_ptr<activity_actor> move_items_activity_actor::deserialize( JsonValue &jsin )
{
    move_items_activity_actor actor( {}, {}, false, tripoint_rel_ms::zero );

    JsonObject data = jsin.get_object();

    data.read( "target_items", actor.target_items );
    data.read( "quantities", actor.quantities );
    data.read( "to_vehicle", actor.to_vehicle );
    data.read( "relative_destination", actor.relative_destination );
    data.read( "hauling_mode", actor.hauling_mode );

    return actor.clone();
}

static void cancel_pickup( Character &who )
{
    who.cancel_activity();
    if( who.is_hauling() && !get_map().has_haulable_items( who.pos_bub() ) ) {
        who.stop_hauling();
    }
    who.drop_invalid_inventory();
}

void pickup_activity_actor::do_turn( player_activity &, Character &who )
{
    // If we don't have target items bail out
    if( target_items.empty() ) {
        cancel_pickup( who );
        return;
    }

    // If the player moves while picking up (i.e.: in a moving vehicle) cancel
    // the activity, only populate starting_pos when grabbing from the ground
    if( starting_pos && *starting_pos != who.pos_bub() ) {
        who.add_msg_if_player( _( "Moving canceled auto-pickup." ) );
        cancel_pickup( who );
        return;
    }

    // Pickup::do_pickup() actively assumes the player. Calling it with anyone else is a mistake.
    cata_assert( &who == &get_player_character() );
    // False indicates that the player canceled pickup when met with some prompt
    const bool keep_going = Pickup::do_pickup( target_items, quantities, autopickup,
                            stash_successful, info );

    // If there are items left we ran out of moves, so continue the activity
    // Otherwise, we are done.
    if( !keep_going || target_items.empty() ) {
        if( !stash_successful && !autopickup ) {
            add_msg( m_bad, _( "Some items were not picked up!" ) );
        }

        cancel_pickup( who );

        if( !keep_going ) {
            // The user canceled the activity, so we're done
            // AIM might have more pickup activities pending, also cancel them.
            // TODO: Move this to advanced inventory instead of hacking it in here
            cancel_aim_processing();
        }
    }
}

void pickup_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "target_items", target_items );
    jsout.member( "quantities", quantities );
    jsout.member( "starting_pos", starting_pos );
    jsout.member( "stash_successful", stash_successful );
    jsout.member( "autopickup", autopickup );
    jsout.member( "info", info );

    jsout.end_object();
}

std::unique_ptr<activity_actor> pickup_activity_actor::deserialize( JsonValue &jsin )
{
    pickup_activity_actor actor( {}, {}, std::nullopt, false );

    JsonObject data = jsin.get_object();

    data.read( "target_items", actor.target_items );
    data.read( "quantities", actor.quantities );
    data.read( "starting_pos", actor.starting_pos );
    data.read( "stash_successful", actor.stash_successful );
    data.read( "autopickup", actor.autopickup );
    data.read( "info", actor.info );

    return actor.clone();
}

void boltcutting_activity_actor::start( player_activity &act, Character &/*who*/ )
{
    const map &here = get_map();

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->boltcut->valid() ) {
            if( !testing ) {
                debugmsg( "%s boltcut is invalid", furn_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        act.moves_total = to_moves<int>( furn_type->boltcut->duration() );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->boltcut->valid() ) {
            if( !testing ) {
                debugmsg( "%s boltcut is invalid", ter_type.id().str() );
            }
            act.set_to_null();
            return;
        }
        act.moves_total = to_moves<int>( ter_type->boltcut->duration() );
    } else {
        if( !testing ) {
            debugmsg( "boltcut activity called on invalid terrain" );
        }
        act.set_to_null();
        return;
    }

    add_msg_debug( debugmode::DF_ACTIVITY, "%s moves_total: %d", act.id().str(), act.moves_total );
    act.moves_left = act.moves_total;
}

void boltcutting_activity_actor::do_turn( player_activity &/*act*/, Character &who )
{
    map &here = get_map();

    if( tool->ammo_sufficient( &who ) ) {
        tool->consume_tool_uses( 1, here, tool.pos_bub( here ), &who );
    } else {
        tool_out_of_charges( who, tool->tname() );
    }
}

void boltcutting_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const activity_data_common *data;

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->boltcut->valid() ) {
            if( !testing ) {
                debugmsg( "%s boltcut is invalid", furn_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        const furn_str_id new_furn = furn_type->boltcut->result();
        if( !new_furn.is_valid() ) {
            if( !testing ) {
                debugmsg( "boltcut furniture: %s invalid furniture", new_furn.str() );
            }
            act.set_to_null();
            return;
        }

        data = static_cast<const activity_data_common *>( &*furn_type->boltcut );
        here.furn_set( target, new_furn );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->boltcut->valid() ) {
            if( !testing ) {
                debugmsg( "%s boltcut is invalid", ter_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        const ter_str_id new_ter = ter_type->boltcut->result();
        if( !new_ter.is_valid() ) {
            if( !testing ) {
                debugmsg( "boltcut terrain: %s invalid terrain", new_ter.str() );
            }
            act.set_to_null();
            return;
        }

        data = static_cast<const activity_data_common *>( &*ter_type->boltcut );
        here.ter_set( target, new_ter );
    } else {
        if( !testing ) {
            debugmsg( "boltcut activity finished on invalid terrain" );
        }
        act.set_to_null();
        return;
    }

    if( data->sound().empty() ) {
        sounds::sound( target, 5, sounds::sound_t::combat, _( "Snick, snick, gachunk!" ),
                       true, "tool", "boltcutters" );
    } else {
        sounds::sound( target, 5, sounds::sound_t::combat, data->sound().translated(),
                       true, "tool", "boltcutters" );
    }

    for( const activity_byproduct &byproduct : data->byproducts() ) {
        const int amount = byproduct.roll();
        if( byproduct.item->count_by_charges() ) {
            item byproduct_item( byproduct.item, calendar::turn, amount );
            here.add_item_or_charges( target, byproduct_item );
        } else {
            item byproduct_item( byproduct.item, calendar::turn );
            for( int i = 0; i < amount; ++i ) {
                here.add_item_or_charges( target, byproduct_item );
            }
        }
    }

    if( !data->message().empty() ) {
        who.add_msg_if_player( m_info, data->message().translated() );
    }

    act.set_to_null();
}

void boltcutting_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "target", target );
    jsout.member( "tool", tool );
    jsout.end_object();
}

std::unique_ptr<activity_actor> boltcutting_activity_actor::deserialize( JsonValue &jsin )
{
    boltcutting_activity_actor actor( {}, {} );
    JsonObject data = jsin.get_object();
    data.read( "target", actor.target );
    data.read( "tool", actor.tool );
    return actor.clone();
}

lockpick_activity_actor lockpick_activity_actor::use_item(
    const item_location &lockpick,
    const tripoint_abs_ms &target,
    const Character &who
)
{
    return lockpick_activity_actor {
        lockpicking_moves( lockpick, who ),
        lockpick,
        std::nullopt,
        target
    };
}

lockpick_activity_actor lockpick_activity_actor::use_bionic(
    const tripoint_abs_ms &target
)
{
    return lockpick_activity_actor {
        to_moves<int>( 4_seconds ),
        std::nullopt,
        item( itype_pseudo_bio_picklock ),
        target
    };
}

int lockpick_activity_actor::lockpicking_moves(
    const item_location &lockpick_location,
    const Character &who
)
{
    const item *lockpick = lockpick_location.get_item();
    int qual;
    if( !lockpick ) {
        debugmsg( "Lost lockpick item for lockpicking activity." );
        qual = 1;
    } else {
        qual = lockpick->get_quality( qual_LOCKPICK );
    }
    if( qual < 1 ) {
        debugmsg( "Item %s with 'PICK_LOCK' use action requires LOCKPICK quality of at least 1.",
                  lockpick->typeId().c_str() );
        qual = 1;
    }

    /** @EFFECT_LOCKPICK speeds up door lock picking */
    int duration_proficiency_factor = 1;
    if( !who.has_proficiency( proficiency_prof_lockpicking ) ) {
        duration_proficiency_factor *= proficiency_prof_lockpicking->default_time_multiplier();
    }
    if( !who.has_proficiency( proficiency_prof_lockpicking_expert ) ) {
        duration_proficiency_factor *= proficiency_prof_lockpicking_expert->default_time_multiplier();
    }

    // Weighting of skills that matches success calculations in finish()
    const float weighted_skill_average = ( 3.0f * who.get_skill_level(
            skill_traps ) + who.get_skill_level( skill_mechanics ) ) / 4.0f;

    if( lockpick->has_flag( flag_PERFECT_LOCKPICK ) ) {
        return to_moves<int>( 5_seconds );
    } else {
        /** @EFFECT_DEX speeds up door lock picking */
        return to_moves<int>(
                   std::max( 30_seconds,
                             ( 10_minutes - time_duration::from_minutes( qual + static_cast<float>( who.get_dex() ) / 4.0f +
                                     weighted_skill_average ) ) * duration_proficiency_factor ) );
    }
}

void lockpick_activity_actor::start( player_activity &act, Character & )
{
    act.moves_left = moves_total;
    act.moves_total = moves_total;

    const time_duration lockpicking_time = time_duration::from_moves( moves_total );
    add_msg_debug( debugmode::DF_ACT_LOCKPICK, "lockpicking time = %s",
                   to_string_writable( lockpicking_time ) );
}

void lockpick_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();

    item *it;
    if( lockpick.has_value() ) {
        it = ( *lockpick ).get_item();
    } else {
        it = &*fake_lockpick;
    }

    if( !it ) {
        debugmsg( "Lost ACT_LOCKPICK item" );
        return;
    }

    map &here = get_map();
    const tripoint_bub_ms target = here.get_bub( this->target );
    const ter_id &ter_type = here.ter( target );
    const furn_id &furn_type = here.furn( target );
    optional_vpart_position const veh = here.veh_at( target );
    int locked_part = -1;
    ter_id new_ter_type;
    furn_id new_furn_type;
    std::string open_message = _( "The lock opens…" );

    if( veh ) {
        std::vector<vehicle_part *> parts_at_target = veh->vehicle().get_parts_at(
                    &here, target, "LOCKABLE_DOOR", part_status_flag::available );
        if( !parts_at_target.empty() ) {
            locked_part = veh->vehicle().next_part_to_unlock(
                              veh->vehicle().index_of_part( parts_at_target.front() ) );
        }
    }

    if( here.has_furn( target ) ) {
        if( furn_type->lockpick_result.is_null() ) {
            who.add_msg_if_player( m_bad, _( "You can't open this lock." ) );
            return;
        }

        new_furn_type = furn_type->lockpick_result;
        if( !furn_type->lockpick_message.empty() ) {
            open_message = furn_type->lockpick_message.translated();
        }
    } else if( locked_part >= 0 ) {
        // no-op.
    } else {
        if( ter_type->lockpick_result.is_null() ) {
            who.add_msg_if_player( m_bad, _( "You can't open this lock." ) );
            return;
        }

        new_ter_type = ter_type->lockpick_result;
        if( !ter_type->lockpick_message.empty() ) {
            open_message = ter_type->lockpick_message.translated();
        }
    }

    bool perfect = it->has_flag( flag_PERFECT_LOCKPICK );
    bool destroy = false;

    // Your devices skill is the primary skill that applies to your roll. Your mechanics skill has a little input.
    const float weighted_skill_average = ( 3.0f * who.get_skill_level(
            skill_traps ) + who.get_skill_level( skill_mechanics ) ) / 4.0f;

    // Your dexterity determines most of your stat contribution, but your intelligence and perception combined are about half as much.
    const float weighted_stat_average = ( 6.0f * who.get_dex() + 2.0f * who.get_per() +
                                          who.get_int() ) / 9.0f;

    // Get a bonus from your lockpick quality if the quality is higher than 3, or a penalty if it is lower. For a bobby pin this puts you at -2, for a locksmith kit, +2.
    const float tool_effect = ( it->get_quality( qual_LOCKPICK ) - 3 ) - ( it->damage() / 2000.0 );

    // With both Proficiencies your skill is effectively 3 levels higher.
    int proficiency_effect = 3;
    int duration_proficiency_factor = 1;
    if( !who.has_proficiency( proficiency_prof_lockpicking ) ) {
        // Without any lockpick proficiency, your skill level is effectively 3 levels lower.
        proficiency_effect -= 3;
        duration_proficiency_factor *= proficiency_prof_lockpicking->default_time_multiplier();
    }
    if( !who.has_proficiency( proficiency_prof_lockpicking_expert ) ) {
        // No bonus or penalty if you have only the basic proficiency.
        proficiency_effect -= 3;
        duration_proficiency_factor *= proficiency_prof_lockpicking_expert->default_time_multiplier();
    }

    // We get our average roll by adding the above factors together. For a person with no skill, average stats, no proficiencies, and an improvised lockpick, mean_roll will be 2.
    const float mean_roll = weighted_skill_average + ( weighted_stat_average / 4 ) + proficiency_effect
                            + tool_effect;

    // A standard deviation of 2 means that about 2/3 of rolls will come within 2 points of your mean_roll. Lockpicking
    int pick_roll = std::round( normal_roll( mean_roll, 2 ) );

    // Lock_roll should be replaced with a flat value defined by the door, soon.
    // In the meantime, let's roll 3d5-3, giving us a range of 0-12.
    int lock_roll = rng( 0, 4 ) + rng( 0, 4 ) + rng( 0, 4 );

    add_msg_debug( debugmode::DF_ACT_LOCKPICK, "Rolled %i. Mean_roll %g. Difficulty %i.",
                   pick_roll, mean_roll, lock_roll );

    // Your base skill XP gain is derived from the lock difficulty (which is currently random but shouldn't be).
    int xp_gain = 3 * lock_roll;
    if( perfect || ( pick_roll >= lock_roll ) ) {
        if( !perfect ) {
            // Increase your XP if you successfully pick the lock, unless you were using a Perfect Lockpick.
            xp_gain = xp_gain * 2;
        }
        if( here.has_furn( target ) ) {
            here.furn_set( target, new_furn_type );
        } else if( locked_part >= 0 ) {
            veh->vehicle().unlock( locked_part );
        } else {
            here.ter_set( target, new_ter_type );
        }
        sounds::sound( target, 5, sounds::sound_t::combat, _( "Click!" ),
                       true, "tool", "lockpick_success" );
        who.add_msg_if_player( m_good, open_message );
    } else if( furn_type == furn_f_gunsafe_ml && lock_roll > ( 3 * pick_roll ) ) {
        who.add_msg_if_player( m_bad, _( "Your clumsy attempt jams the lock!" ) );
        here.furn_set( target, furn_f_gunsafe_mj );
    } else if( lock_roll > ( 1.5 * pick_roll ) ) {
        if( it->inc_damage() ) {
            sounds::sound( target, 5, sounds::sound_t::combat, _( "Snap!" ),
                           true, "tool", "lockpick_break" );
            who.add_msg_if_player( m_bad,
                                   _( "The lock stumps your efforts to pick it, and you destroy your tool." ) );
            destroy = true;
        } else {
            sounds::sound( target, 5, sounds::sound_t::combat, _( "Crrk!" ),
                           true, "tool", "lockpick_damage" );
            who.add_msg_if_player( m_bad,
                                   _( "The lock stumps your efforts to pick it, and you damage your tool." ) );
        }
    } else {
        who.add_msg_if_player( m_bad, _( "The lock stumps your efforts to pick it." ) );
    }

    if( avatar *you = dynamic_cast<avatar *>( &who ) ) {
        // Gives another boost to XP, reduced by your skill level.
        // Higher skill levels require more difficult locks to gain a meaningful amount of xp.
        // Again, we're using randomized lock_roll until a defined lock difficulty is implemented.
        if( lock_roll > round( you->get_skill_level( skill_traps ) ) ) {
            xp_gain += lock_roll + ( xp_gain / ( you->get_skill_level( skill_traps ) + 1 ) );
        } else {
            xp_gain += xp_gain / ( you->get_skill_level( skill_traps ) + 1 );
        }
        you->practice( skill_traps, xp_gain );
    }

    if( !perfect && ter_type == ter_t_door_locked_alarm && ( lock_roll + dice( 1, 30 ) ) > pick_roll ) {
        sounds::sound( who.pos_bub(), 40, sounds::sound_t::alarm, _( "an alarm sound!" ), true,
                       "environment",
                       "alarm" );
    }

    if( destroy && lockpick.has_value() ) {
        ( *lockpick ).remove_item();
    }

    who.practice_proficiency( proficiency_prof_lockpicking,
                              time_duration::from_moves( act.moves_total ) / duration_proficiency_factor );
    who.practice_proficiency( proficiency_prof_lockpicking_expert,
                              time_duration::from_moves( act.moves_total ) / duration_proficiency_factor );
}

std::optional<tripoint_bub_ms> lockpick_activity_actor::select_location( avatar &you )
{
    map &here = get_map();

    if( you.cant_do_mounted() ) {
        return std::nullopt;
    }

    const std::function<bool( const tripoint_bub_ms & )> is_pickable = [&you, &here](
    const tripoint_bub_ms & p ) {
        const optional_vpart_position vpart = here.veh_at( p );
        if( p == you.pos_bub() ) {
            return false;
        }
        return here.has_flag( ter_furn_flag::TFLAG_PICKABLE, p ) ||
               ( vpart && vpart->vehicle().next_part_to_unlock( vpart->part_index() ) >= 0 );
    };

    std::optional<tripoint_bub_ms> target = choose_adjacent_highlight(
            here, _( "Use your lockpick where?" ), _( "There is nothing to lockpick nearby." ), is_pickable,
            false );
    if( !target ) {
        return std::nullopt;
    }

    if( is_pickable( *target ) ) {
        return target;
    }

    const ter_id &terr_type = here.ter( *target );
    if( *target == you.pos_bub() ) {
        you.add_msg_if_player( m_info, _( "You pick your nose and your sinuses swing open." ) );
    } else if( get_creature_tracker().creature_at<npc>( *target ) ) {
        you.add_msg_if_player( m_info,
                               _( "You can pick your friends, and you can\npick your nose, but you can't pick\nyour friend's nose." ) );
    } else if( terr_type == ter_t_door_c ) {
        you.add_msg_if_player( m_info, _( "That door isn't locked." ) );
    } else {
        you.add_msg_if_player( m_info, _( "That cannot be picked." ) );
    }
    return std::nullopt;
}

void lockpick_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves_total", moves_total );
    jsout.member( "lockpick", lockpick );
    jsout.member( "fake_lockpick", fake_lockpick );
    jsout.member( "target", target );

    jsout.end_object();
}

std::unique_ptr<activity_actor> lockpick_activity_actor::deserialize( JsonValue &jsin )
{
    lockpick_activity_actor actor( 0, std::nullopt, std::nullopt, tripoint_abs_ms::zero );

    JsonObject data = jsin.get_object();

    data.read( "moves_total", actor.moves_total );
    data.read( "lockpick", actor.lockpick );
    data.read( "fake_lockpick", actor.fake_lockpick );
    data.read( "target", actor.target );

    return actor.clone();
}

int ebooksave_activity_actor::total_pages(
    const std::vector<item_location> &books )
{
    int pages = 0;
    for( const item_location &book : books ) {
        pages += item::pages_in_book( *book->type );
    }
    return pages;
}

time_duration ebooksave_activity_actor::required_time(
    const std::vector<item_location> &books )
{
    return total_pages( books ) * time_per_page;
}

// TODO(multimag): UI estimate uses ammo_required for legacy compatibility;
// for multimag conversions of e-readers this would need a uses-based formula.
int ebooksave_activity_actor::required_charges(
    const std::vector<item_location> &books,
    const item_location &ereader )
{
    const int charges = total_pages( books ) / pages_per_charge;
    return charges * ereader->ammo_required();
}

void ebooksave_activity_actor::start_scanning_next_book( player_activity &act )
{
    while( !books.empty() && !books.back() ) {
        add_msg_debug( debugmode::DF_ACT_EBOOK, "Skipping unavailable book at %s",
                       books.back().describe() );
        books.pop_back();
    }
    if( books.empty() ) {
        act.moves_left = 0;
        return;
    }
    const item_location &current_book = books.back();
    const int pages_in_current_book = item::pages_in_book( *current_book->type );
    turns_left_on_current_book = to_turns<int>( pages_in_current_book * time_per_page );
    act.moves_left = to_moves<int>( required_time( books ) );
}

void ebooksave_activity_actor::start( player_activity &act, Character &/*who*/ )
{
    const time_duration scanning_time = required_time( books );
    add_msg_debug( debugmode::DF_ACT_EBOOK, "scanning_time time = %s",
                   to_string_writable( scanning_time ) );
    act.moves_total = to_moves<int>( scanning_time );
    start_scanning_next_book( act );
}

void ebooksave_activity_actor::do_turn( player_activity &act, Character &who )
{
    // only consume charges every pages_per_charge pages
    if( calendar::once_every( pages_per_charge * time_per_page ) ) {
        if( !ereader->ammo_sufficient( &who ) ) {
            who.add_msg_player_or_npc(
                _( "Your %s ran out of batteries." ),
                _( "<npcname>'s %s ran out of batteries." ),
                item::nname( ereader->typeId() ) );
            who.cancel_activity();
            return;
        }

        ereader->consume_tool_uses( 1, get_map(), who.pos_bub(), &who );
    }

    turns_left_on_current_book--;
    if( turns_left_on_current_book > 0 ) {
        return; // not fully scanned yet
    }

    // We have now spent enough time to fully scan current book
    completed_scanning_current_book( act, who );
}

void ebooksave_activity_actor::completed_scanning_current_book( player_activity &act,
        Character &who )
{
    item_location scanned_book = books.back();

    books.pop_back();
    if( scanned_book ) {

        ereader->put_in( *scanned_book, pocket_type::E_FILE_STORAGE );

        if( who.is_avatar() ) {
            if( scanned_book->is_identifiable() && !who.has_identified( scanned_book->typeId() ) ) {
                who.identify( *scanned_book );
            }
        }
        handled_books++;
    } else {
        add_msg_debug( debugmode::DF_ACT_EBOOK,
                       "Spent time to scan book at %s, but it is no longer available?",
                       scanned_book.describe() );
    }
    start_scanning_next_book( act );
}

void ebooksave_activity_actor::finish( player_activity &act, Character &who )
{
    while( !books.empty() ) {
        // We can end up here with books left if the player has speed>100
        completed_scanning_current_book( act, who );
    }
    if( who.is_avatar() ) {
        add_msg( m_info, _( "You scan %1$d %2$s into your device." ), handled_books,
                 n_gettext( "book", "books", handled_books ) );
    } else { // who.is_npc()
        add_msg_if_player_sees( who, _( "%1$s scans %2$d %3$s into their device." ),
                                who.disp_name( true ), handled_books, n_gettext( "book", "books", handled_books ) );
    }
    act.set_to_null();
}

void ebooksave_activity_actor::canceled( player_activity &act, Character &who )
{
    if( who.is_avatar() ) {
        add_msg( m_info, _( "You stop scanning the remaining books." ) );
    } else { // who.is_npc()
        add_msg_if_player_sees( who, _( "%s stops scanning books." ),
                                who.disp_name( true ) );
    }
    act.set_to_null();
}

void ebooksave_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "books", books );
    jsout.member( "ereader", ereader );
    jsout.member( "handled_books", handled_books );
    jsout.member( "turns_left_on_current_book", turns_left_on_current_book );
    jsout.end_object();
}

std::unique_ptr<activity_actor> ebooksave_activity_actor::deserialize( JsonValue &jsin )
{
    ebooksave_activity_actor actor = ebooksave_activity_actor( {}, {} );

    JsonObject data = jsin.get_object();
    data.read( "books", actor.books );
    data.read( "ereader", actor.ereader );
    data.read( "handled_books", actor.handled_books );
    data.read( "turns_left_on_current_book", actor.turns_left_on_current_book );
    return actor.clone();
}

namespace io
{
template<>
std::string enum_to_string<zone_activity_stage>( zone_activity_stage stage )
{
    switch( stage ) {
        case UNINIT: {
            return "UNINIT";
        };
        case INIT: {
            return "INIT";
        };
        case THINK: {
            return "THINK";
        };
        case DO: {
            return "DO";
        };
        default:
            return "LAST";
    }
}
template<>
std::string enum_to_string<do_activity_reason>( do_activity_reason reason )
{
    switch( reason ) {
        case do_activity_reason::CAN_DO_CONSTRUCTION:
            return _( "The construction can be performed." );
        case do_activity_reason::CAN_DO_FETCH:
            return _( "The needed items are being fetched." );
        case do_activity_reason::NO_COMPONENTS:
            return _( "The required components or tools are missing." );
        case do_activity_reason::DONT_HAVE_SKILL:
            return _( "The required skill is missing." );
        case do_activity_reason::NO_ZONE:
            return _( "The required zone could not be found." );
        case do_activity_reason::NO_VEHICLE:
            return _( "No accessible vehicle was found at this location." );
        case do_activity_reason::ALREADY_DONE:
            return _( "The work has already been completed." );
        case do_activity_reason::UNKNOWN_ACTIVITY:
            return _( "The activity could not be identified." );
        case do_activity_reason::NEEDS_CLEARING:
            return _( "This tile can be cleared." );
        case do_activity_reason::NEEDS_HARVESTING:
            return _( "This tile can be harvested." );
        case do_activity_reason::NEEDS_PLANTING:
            return _( "This tile can be planted." );
        case do_activity_reason::NEEDS_TILLING:
            return _( "This tile can be tilled." );
        case do_activity_reason::NEEDS_FERTILIZING:
            return _( "This tile can be fertilized." );
        case do_activity_reason::BLOCKING_TILE:
            return _( "Something is blocking this tile." );
        case do_activity_reason::NEEDS_BOOK_TO_LEARN:
            return _( "There is a book here to learn from." );
        case do_activity_reason::NEEDS_CHOPPING:
            return _( "There is wood here to chop." );
        case do_activity_reason::NEEDS_TREE_CHOPPING:
            return _( "There is a tree here to chop." );
        case do_activity_reason::NEEDS_BIG_BUTCHERING:
            return _( "There is a large corpse here to butcher." );
        case do_activity_reason::NEEDS_BUTCHERING:
            return _( "There is a corpse here to butcher." );
        case do_activity_reason::NEEDS_CUT_HARVESTING:
            return _( "This plant needs a grass-cutting tool to harvest." );
        case do_activity_reason::ALREADY_WORKING:
            return _( "Someone is already working here." );
        case do_activity_reason::NEEDS_VEH_DECONST:
            return _( "There is a vehicle part here to deconstruct." );
        case do_activity_reason::NEEDS_VEH_REPAIR:
            return _( "There is a vehicle part here to repair." );
        case do_activity_reason::WOULD_PREVENT_VEH_FLYING:
            return _( "This work would prevent the vehicle from flying." );
        case do_activity_reason::NEEDS_MINING:
            return _( "This spot can be mined with the right tool." );
        case do_activity_reason::NEEDS_MOP:
            return _( "This spot can be mopped." );
        case do_activity_reason::NEEDS_FISHING:
            return _( "This spot can be fished with the right tool." );
        case do_activity_reason::NEEDS_CRAFT:
            return _( "There is at least one item to craft." );
        case do_activity_reason::NEEDS_DISASSEMBLE:
            return _( "There is at least one item to disassemble." );
        case do_activity_reason::REFUSES_THIS_WORK:
            return _( "The character refuses to do this work." );
        default:
            cata_fatal( "Invalid do_activity_reason in enum_to_string" );
    }
}
template<>
std::string enum_to_string<efile_action>( efile_action data )
{
    return efile_activity_actor::efile_action_name( data );
}
template<>
std::string enum_to_string<efile_combo>( efile_combo data )
{
    switch( data ) {
            // *INDENT-OFF*
        case efile_combo::COMBO_MOVE_ONTO_BROWSE: return "COMBO_MOVE_ONTO_BROWSE";
        case efile_combo::COMBO_NONE: return "COMBO_NONE";
            // *INDENT-ON*
        default:
            cata_fatal( "Invalid based_on_type in enum_to_string" );
    }
}
template<>
std::string enum_to_string<open_tile_result>( open_tile_result data )
{
    switch( data ) {
            // *INDENT-OFF*
        case open_tile_result::OPEN_DOOR: return "OPEN_DOOR";
        case open_tile_result::OPEN_VEHICLE_SINGLE: return "OPEN_VEHICLE_SINGLE";
        case open_tile_result::OPEN_VEHICLE_ALL: return "OPEN_VEHICLE_ALL";
            // *INDENT-ON*
        default:
            cata_fatal( "Invalid based_on_type in enum_to_string" );
    }
}
template<>
std::string enum_to_string<close_tile_result>( close_tile_result data )
{
    switch( data ) {
            // *INDENT-OFF*
        case close_tile_result::CLOSE_DOOR: return "CLOSE_DOOR";
        case close_tile_result::CLOSE_VEHICLE: return "CLOSE_VEHICLE";
            // *INDENT-ON*
        default:
            cata_fatal( "Invalid based_on_type in enum_to_string" );
    }
}
template<>
std::string enum_to_string<repair_stage>(
    repair_stage data )
{
    switch( data ) {
            // *INDENT-OFF*
        case repair_stage::INIT: return "INIT";
        case repair_stage::ONCE: return "ONCE";
        case repair_stage::FULL: return "FULL";
        case repair_stage::EVENT: return "EVENT";
        case repair_stage::REFIT_ONCE: return "REFIT_ONCE";
        case repair_stage::REFIT_FULL: return "REFIT_FULL";
        case repair_stage::CANCEL: return "CANCEL";
        case repair_stage::LAST: return "LAST";
            // *INDENT-ON*
        default:
            cata_fatal( "Invalid based_on_type in enum_to_string" );
    }
}
} // namespace io

bool efile_activity_actor::processed_edevices_remain() const
{
    return target_edevices.empty();
}

bool  efile_activity_actor::processed_efiles_remain() const
{
    return currently_processed_efiles.empty();
}

item_location &efile_activity_actor::get_currently_processed_edevice()
{
    return target_edevices.back();
}

item_location &efile_activity_actor::get_currently_processed_efile()
{
    return currently_processed_efiles.back();
}
void efile_activity_actor::start( player_activity &act, Character &who )
{
    if( combo_type == COMBO_MOVE_ONTO_BROWSE ) {
        target_edevices_copy = target_edevices;
    }
    //handle combo move e-device (browsing may have included used e-device)
    if( action_type == EF_MOVE_ONTO_THIS ) {
        auto i = target_edevices.begin();
        while( i != target_edevices.end() ) {
            if( *i == used_edevice ) {
                i = target_edevices.erase( i );
                break;
            } else {
                i++;
            }
        }
    }
    for( item_location &i : target_edevices ) {
        if( !i->has_pocket_type( pocket_type::E_FILE_STORAGE ) ) {
            debugmsg( "invalid item %s provided to efile activity; must have \"E_FILE_STORAGE\" pocket",
                      i->tname() );
        }
        add_msg_debug( debugmode::DF_ACT_EBOOK, "initialized with edevice %s with %d efiles",
                       i->display_name(), i->efiles().size() );
    }
    //only skip if loaded through deserialization
    if( !started_processing ) {
        started_processing = true;
        computer_low_skill = who.get_skill_level( skill_computer ) < 1;
    }

    if( !processed_edevices_remain() ) {
        const time_duration total_time = total_processing_time( used_edevice, target_edevices,
                                         selected_efiles, action_type, who, computer_low_skill );
        act.moves_total = to_moves<int>( total_time );
        target_edevices_count = target_edevices.size();
        add_msg_debug( debugmode::DF_ACT_EBOOK, "total processing moves: %d",
                       act.moves_total );
    } else {
        act.moves_total = 0;
        done_processing = true;
        add_msg_debug( debugmode::DF_ACT_EBOOK, "no e-devices found to process!" );
    }
    act.moves_left = act.moves_total;
}

void efile_activity_actor::do_turn( player_activity &act, Character &who )
{
    map &here = get_map();

    auto edevice_reduce_charge = [&]( item_location & edevice ) {
        if( calendar::once_every( charge_time( action_type ) ) ) {
            if( !edevice->ammo_sufficient( &who ) ) {
                add_msg_if_player_sees(
                    who, m_warning, string_format( _( "The %s ran out of batteries!" ),
                                                   edevice->display_name() ) );
                return false;
            }
            edevice->consume_tool_uses( 1, here, edevice.pos_bub( here ), &who );
            add_msg_debug( debugmode::DF_ACT_EBOOK, "%s power check", edevice->display_name() );
        }
        return true;
    };

    //check for zero devices selected, for combo call
    if( act.moves_left > 0 ) {
        //if an e-device was booted, make sure it still exists
        if( !!turns_left_on_current_edevice ) {
            if( !used_edevice || !edevice_reduce_charge( used_edevice ) ) {
                //if the used device runs out of power or is missing, fail all remaining devices
                do {
                    failed_processing_current_edevice();
                } while( !done_processing );
            } else {
                item_location next_edevice = get_currently_processed_edevice();
                if( !next_edevice || !edevice_reduce_charge( next_edevice ) ) {
                    failed_processing_current_edevice();
                }
            }
        }
    }
    //done check (handles return)
    if( done_processing ) {
        act.moves_left = 0;
        add_msg_debug( debugmode::DF_ACT_EBOOK, "efile_transfer completed through done_processing" );
        return;
    }
    //computer practice
    if( one_in( 3 ) && computer_low_skill ) {
        if( who.practice( skill_computer, 1 ) ) {
            computer_low_skill = false;
        }
    }

    if( !next_edevice_booted ) {
        if( !turns_left_on_current_edevice ) {
            start_processing_next_edevice(); //only sets if device exists
        }
        ( *turns_left_on_current_edevice )--;
        if( turns_left_on_current_edevice == 0 ) {
            next_edevice_booted = true;
            start_processing_next_efile( act, who ); //sets turns_left_file if file exists
        }
    }
    if( next_edevice_booted ) { //should not be an "else" because files start processing in same turn
        //current file exists check
        if( !get_currently_processed_efile() ) {
            failed_processing_current_efile( act, who );
        } else if( turns_left_on_current_efile > 0 ) {
            turns_left_on_current_efile--;
        }
        if( turns_left_on_current_efile == 0 ) {
            completed_processing_current_efile( act, who );
            start_processing_next_efile( act, who );
        }

    }
}

void efile_activity_actor::start_processing_next_edevice()
{
    item_location &current_edevice = get_currently_processed_edevice();
    const time_duration process_time = device_bootup_time;
    bool ignore_filter = efile_action_is_from( action_type );
    if( current_edevice ) {
        turns_left_on_current_edevice = to_turns<int>( process_time );
        item_location &edevice_filter = ignore_filter ? used_edevice : current_edevice;
        currently_processed_efiles = ignore_filter ? selected_efiles :
                                     filter_edevice_efiles( edevice_filter, selected_efiles );
    }
    add_msg_debug( debugmode::DF_ACT_EBOOK, string_format( "started processing edevice %s",
                   current_edevice->display_name() ) );
}

void efile_activity_actor::start_processing_next_efile( player_activity &/*act*/, Character &who )
{
    if( !processed_efiles_remain() ) {
        //separate for easy debugging
        item_location &current_efile = get_currently_processed_efile();
        item_location &current_edevice = get_currently_processed_edevice();
        efile_transfer transfer( used_edevice, current_edevice );
        time_duration transfer_time = efile_processing_time( current_efile, transfer, action_type, who,
                                      computer_low_skill );
        turns_left_on_current_efile = to_turns<int>( transfer_time );
        add_msg_debug( debugmode::DF_ACT_EBOOK, string_format( "started processing efile %s",
                       current_efile->display_name() ) );
    } else {
        completed_processing_current_edevice();
    }
}

void efile_activity_actor::completed_processing_current_edevice()
{
    if( action_type == EF_BROWSE ) {
        get_currently_processed_edevice()->set_browsed( true );
    }
    processed_edevices++;
    add_msg_debug( debugmode::DF_ACT_EBOOK, string_format( "completed processing edevice %s",
                   get_currently_processed_edevice()->display_name() ) );

    next_edevice_booted = false;
    turns_left_on_current_edevice.reset();
    target_edevices.pop_back();
    if( processed_edevices_remain() ) {
        done_processing = true;
    }
}

void efile_activity_actor::completed_processing_current_efile( player_activity &/*act*/,
        Character &who )
{
    item_location &current_edevice = get_currently_processed_edevice();
    item_location current_efile = get_currently_processed_efile();
    efile_transfer current_transfer( used_edevice, current_edevice );

    auto remove_efile = []( item_location & edevice, const item & efile_remove ) {
        edevice->get_contents().remove_items_if( [&efile_remove]( item & efile ) {
            return &efile == &efile_remove;
        } );
    };
    auto add_efile = [&current_transfer]( item_location & edevice,
    item & efile, bool copy ) {
        if( !efile_skip_copy( current_transfer, efile ) ) {
            item &added_efile = efile;
            if( copy ) {
                const item &new_efile = efile;
                added_efile = new_efile;
            }
            //instead of moving the recipe e-file, instead try to combine it with an existing one
            if( added_efile.typeId()->memory_card_data ) {
                item *edevice_recipe_catalog = edevice->get_recipe_catalog();
                if( edevice_recipe_catalog != nullptr ) {
                    std::set<recipe_id> merged_catalogs = edevice_recipe_catalog->get_saved_recipes();
                    for( const auto &recipe : added_efile.get_saved_recipes() ) {
                        merged_catalogs.emplace( recipe );
                    }
                    edevice_recipe_catalog->set_saved_recipes( merged_catalogs );
                    return;
                }
            } else if( added_efile.typeId() == itype_efile_photos ) {
                const std::function<bool( const item &i )> filter = []( const item & i ) {
                    return i.typeId() == itype_efile_photos;
                };
                item *edevice_photos = edevice->get_contents().get_item_with( filter );
                if( edevice_photos != nullptr ) {
                    std::vector<item::extended_photo_def> extended_photos;
                    edevice_photos->read_extended_photos( extended_photos, "CAMERA_EXTENDED_PHOTOS", false );
                    added_efile.read_extended_photos( extended_photos, "CAMERA_EXTENDED_PHOTOS", true );
                    edevice_photos->write_extended_photos( extended_photos, "CAMERA_EXTENDED_PHOTOS" );
                    return;
                }

            }
            edevice->get_contents().insert_item( added_efile, pocket_type::E_FILE_STORAGE );
        }
    };

    const auto add_completion_message = [&]( const std::string & player_message,
    const std::string & npc_message ) {
        who.add_msg_player_or_npc( m_info, player_message, npc_message,
                                   current_efile->display_name() );
    };
    switch( action_type ) {
        case EF_BROWSE:
            add_completion_message( _( "You finish browsing a file: %s." ),
                                    _( "<npcname> finishes browsing a file: %s." ) );
            break;
        case EF_READ:
            add_completion_message( _( "You finish reading a file: %s." ),
                                    _( "<npcname> finishes reading a file: %s." ) );
            break;
        case EF_MOVE_FROM_THIS:
        case EF_MOVE_ONTO_THIS:
            add_completion_message( _( "You finish moving a file: %s." ),
                                    _( "<npcname> finishes moving a file: %s." ) );
            break;
        case EF_COPY_FROM_THIS:
        case EF_COPY_ONTO_THIS:
            add_completion_message( _( "You finish copying a file: %s." ),
                                    _( "<npcname> finishes copying a file: %s." ) );
            break;
        case EF_WIPE:
            add_completion_message( _( "You finish wiping a file: %s." ),
                                    _( "<npcname> finishes wiping a file: %s." ) );
            break;
        case EF_INVALID:
        case EF_ACTION_COUNT:
            break;
    }
    switch( action_type ) {
        case EF_BROWSE:
            if( current_efile->typeId() == itype_efile_junk ) {
                remove_efile( current_edevice, *current_efile );
                break;
            }
            if( current_efile->get_recipe_catalog() != nullptr ) {
                if( current_efile->get_saved_recipes().empty() ) {
                    current_efile->generate_recipes();
                }
            }
            current_efile->set_browsed( true );
            break;
        case EF_MOVE_ONTO_THIS:
            add_efile( used_edevice, *current_efile, false );
            remove_efile( current_edevice, *current_efile );
            break;
        case EF_MOVE_FROM_THIS:
            add_efile( current_edevice, *current_efile, false );
            remove_efile( used_edevice, *current_efile );
            break;
        case EF_COPY_ONTO_THIS:
            add_efile( used_edevice, *current_efile, true );
            break;
        case EF_COPY_FROM_THIS:
            add_efile( current_edevice, *current_efile, true );
            break;
        case EF_WIPE:
            remove_efile( current_edevice, *current_efile );
            break;
        default:
            break;
    }
    processed_efiles++;
    currently_processed_efiles.pop_back();
}

void efile_activity_actor::failed_processing_current_edevice()
{
    failed_edevices++;

    turns_left_on_current_edevice.reset();
    next_edevice_booted = false;
    target_edevices.pop_back();
    if( processed_edevices_remain() ) {
        done_processing = true;
    }
}

void efile_activity_actor::failed_processing_current_efile( player_activity &act,
        Character &who )
{
    turns_left_on_current_edevice.reset();
    start_processing_next_efile( act, who );
}

void efile_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    std::string action_name = efile_action_name( action_type, true, true );
    int total_edevices = target_edevices_count;
    if( total_edevices == 0 && processed_edevices == 0 ) {
        add_msg_if_player_sees( who, m_info, _( "No devices needed to be processed." ) );
    } else if( processed_edevices == 0 ) {
        add_msg_if_player_sees( who, m_warning, _( "You failed to %s %d device(s)." ),
                                efile_action_name( action_type, false, true ), total_edevices );
    } else {
        add_msg_if_player_sees( who, m_good, _( "You successfully %s %d/%d device(s)." ),
                                action_name, processed_edevices, total_edevices );
    }
    combo_next_activity( who );
}

std::vector<item_location> efile_activity_actor::filter_edevice_efiles(
    const item_location &edevice, std::vector<item_location> &filter_files )
{
    std::vector<item_location> filtered_efiles;
    std::vector<item_location>::iterator it = filter_files.begin();
    while( it != filter_files.end() ) {
        if( it->parent_item() == edevice ) {
            filtered_efiles.emplace_back( *it );
            it = filter_files.erase( it );
        } else {
            ++it;
        }
    }
    return filtered_efiles;
}

item_location efile_activity_actor::find_external_transfer_estorage( Character &p,
        const item_location &efile, const item_location &ed1, const item_location &ed2 )
{
    item_location fastest_edevice;
    if( edevices_compatible( ed1, ed2 ) == ECOMPAT_FAST ) {
        return fastest_edevice;
    }
    units::ememory largest_efile_size = efile->ememory_size();
    //search for fastest, large-enough, browsed, non-tool, estorage device in radius or on person
    units::ememory fastest_rate = 0_KB;
    const std::function<bool( item_location )> func = [&]( item_location it ) {
        return it->is_browsed() &&
               !edevice_has_use( it.get_item() ) && //is not a usable e-device (e.g. a USB drive)
               it->is_estorage() &&
               it->remaining_ememory() >= largest_efile_size &&
               it->is_tool();
    };
    std::vector<item_location> nearby_etds = p.nearby( func, PICKUP_RANGE );
    for( item_location &loc : nearby_etds ) {
        if( loc->type->tool->etransfer_rate > fastest_rate ) {
            fastest_edevice = loc;
        }
    }
    return fastest_edevice;
}

bool efile_activity_actor::edevice_has_use( const item *edevice )
{
    return edevice->type->can_use( "E_FILE_DEVICE" );
}

efile_activity_actor::edevice_compatible efile_activity_actor::edevices_compatible(
    const item_location &ed1, const item_location &ed2 )
{
    return edevices_compatible( *ed1.get_item(), *ed2.get_item() );
}

efile_activity_actor::edevice_compatible efile_activity_actor::edevices_compatible(
    const item &ed1, const item &ed2 )
{
    if( !ed1.is_tool() || !ed2.is_tool() ) {
        return efile_activity_actor::ECOMPAT_NONE;
    }
    std::string &port1 = ed1.type->tool->e_port;
    std::string &port2 = ed2.type->tool->e_port;
    if( port1 == port2 ) {
        return efile_activity_actor::ECOMPAT_SLOW;
    }
    std::vector<std::string> &banned1 = ed1.type->tool->e_ports_banned;
    std::vector<std::string> &banned2 = ed2.type->tool->e_ports_banned;
    for( std::string &ban : banned1 ) {
        if( ban == port2 ) {
            return efile_activity_actor::ECOMPAT_NONE;
        }
    }
    for( std::string &ban : banned2 ) {
        if( ban == port1 ) {
            return efile_activity_actor::ECOMPAT_NONE;
        }
    }
    return efile_activity_actor::ECOMPAT_FAST;
}

void efile_activity_actor::combo_next_activity( Character &who )
{
    efile_combo new_combo = COMBO_NONE;
    efile_action new_action = EF_INVALID;
    std::vector<item_location> all_updated_files;

    if( combo_type == COMBO_MOVE_ONTO_BROWSE ) {
        for( item_location &edevice : target_edevices_copy ) {
            for( item *efile : edevice->efiles() ) {
                all_updated_files.emplace_back( edevice, efile );
            }
        }

        units::ememory total_ememory;
        for( item_location &edevice : target_edevices_copy ) {
            if( edevice->is_browsed() ) {
                for( item *efile : edevice->efiles() ) {
                    total_ememory += efile->ememory_size();
                }
            }
        }
        if( total_ememory <= used_edevice->remaining_ememory() ) {
            new_action = EF_MOVE_ONTO_THIS;
        } else {
            add_msg_if_player_sees( who, m_warning,
                                    _( "File size exceeds available memory; canceling file move." ) );
        }
    }
    if( new_action != EF_INVALID ) {
        const efile_activity_actor new_activity( used_edevice, target_edevices_copy,
                all_updated_files, new_action, new_combo );
        who.assign_activity( player_activity( new_activity ) );
    }
}

time_duration efile_activity_actor::charge_time( efile_action action_type )
{
    if( action_type == EF_BROWSE ) {
        return charge_per_browse_time;
    }
    return charge_per_transfer_time;
}

void efile_activity_actor::canceled( player_activity &act, Character &who )
{
    if( who.is_avatar() ) {
        add_msg( m_info, _( "You stop processing the remaining devices." ) );
    } else {
        add_msg_if_player_sees( who, _( "%s stops processing devices." ),
                                who.disp_name( true ) );
    }
    act.set_to_null();
}

void efile_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "used_edevice", used_edevice );
    jsout.member( "target_edevices", target_edevices );
    jsout.member( "target_edevices_copy", target_edevices_copy );
    jsout.member( "action_type", action_type );
    jsout.member( "combo_type", combo_type );
    jsout.member( "selected_efiles", selected_efiles );
    jsout.member( "currently_processed_efiles", currently_processed_efiles );
    jsout.member( "target_edevices_count", target_edevices_count );
    jsout.member( "processed_edevices", processed_edevices );
    jsout.member( "failed_edevices", failed_edevices );
    jsout.member( "processed_efiles", processed_efiles );
    jsout.member( "failed_efiles", failed_efiles );
    jsout.member( "started_processing", started_processing );
    jsout.member( "done_processing", done_processing );
    jsout.member( "next_edevice_booted", next_edevice_booted );
    jsout.member( "computer_low_skill", computer_low_skill );
    jsout.member( "turns_left_on_current_edevice", turns_left_on_current_edevice );
    jsout.member( "turns_left_on_current_efile", turns_left_on_current_efile );
    jsout.end_object();
}

std::unique_ptr<activity_actor> efile_activity_actor::deserialize( JsonValue &jsin )
{
    efile_activity_actor actor = efile_activity_actor();

    JsonObject data = jsin.get_object();
    data.read( "used_edevice", actor.used_edevice );
    data.read( "target_edevices", actor.target_edevices );
    data.read( "target_edevices_copy", actor.target_edevices_copy );
    data.read( "turns_left_on_current_edevice", actor.turns_left_on_current_edevice );
    data.read( "action_type", actor.action_type );
    data.read( "combo_type", actor.combo_type );
    data.read( "target_edevices_count", actor.target_edevices_count );
    data.read( "processed_edevices", actor.processed_edevices );
    data.read( "selected_efiles", actor.selected_efiles );
    data.read( "currently_processed_efiles", actor.currently_processed_efiles );
    data.read( "failed_edevices", actor.failed_edevices );
    data.read( "processed_efiles", actor.processed_efiles );
    data.read( "failed_efiles", actor.failed_efiles );
    data.read( "started_processing", actor.started_processing );
    data.read( "done_processing", actor.done_processing );
    data.read( "next_edevice_booted", actor.next_edevice_booted );
    data.read( "computer_low_skill", actor.computer_low_skill );
    data.read( "turns_left_on_current_efile", actor.turns_left_on_current_efile );
    return actor.clone();
}

time_duration efile_activity_actor::total_processing_time(
    const item_location &used_edevice, const std::vector<item_location> &currently_processed_edevices,
    const std::vector<item_location> &selected_efiles,
    efile_action action_type, Character &who, bool computer_low_skill )
{
    time_duration total_time = device_bootup_time * currently_processed_edevices.size();
    for( const item_location &edevice : currently_processed_edevices ) {
        for( const item_location &efile : selected_efiles ) {
            efile_transfer transfer( used_edevice, edevice );
            total_time += efile_processing_time( efile, transfer, action_type, who, computer_low_skill );
        }
    }

    return total_time;
}

time_duration efile_activity_actor::efile_processing_time( const item_location &efile,
        const efile_transfer &transfer, efile_action action_type, Character &who, bool computer_low_skill )
{
    time_duration processing_time;
    if( action_type == EF_BROWSE ) {
        processing_time = time_per_browsed_efile;
    } else if( action_type == EF_WIPE ) {
        processing_time = 1_seconds + ( efile->ememory_size() / local_etransfer_rate ) * 1_seconds;
    } else if( efile_skip_copy( transfer, *efile ) ) {
        return 1_seconds;
    } else {
        //otherwise, this is a basic file transfer
        processing_time = 1_seconds + ( efile->ememory_size() / current_etransfer_rate(
                                            who, transfer, efile ) ) * 1_seconds;
    }
    if( computer_low_skill ) {
        processing_time *= 3;
    }
    return processing_time;
}

units::ememory efile_activity_actor::current_etransfer_rate( Character &who,
        const efile_transfer &transfer, const item_location &efile )
{
    const item_location &target_edevice = transfer.target_edevice;
    const item_location &used_edevice = transfer.used_edevice;
    const item_location &external_transfer_edevice =
        find_external_transfer_estorage( who, efile, target_edevice, used_edevice );

    auto get_etransfer_rate = []( const item_location & loc ) {
        units::ememory rate = loc->type->tool->etransfer_rate;
        if( rate == 0_KB ) {
            debugmsg( "%s is candidate for transferring e-files but has no etransfer_rate", loc->tname() );
            rate = 1_KB;
        }
        return rate;
    };

    units::ememory used_rate = get_etransfer_rate( used_edevice );
    units::ememory target_rate = get_etransfer_rate( target_edevice );
    units::ememory external_transfer_rate = external_transfer_edevice ?
                                            get_etransfer_rate( external_transfer_edevice ) / 2 : 0_KB;
    units::ememory slow_transfer_rate = 1_MB; //bluetooth

    units::ememory final_rate = std::min( used_rate, target_rate );

    edevice_compatible compat = edevices_compatible( used_edevice, target_edevice );
    if( compat == ECOMPAT_FAST ) {
        //do nothing
    } else if( compat == ECOMPAT_SLOW ) {
        if( external_transfer_rate > slow_transfer_rate ) {
            final_rate = external_transfer_rate;
        } else {
            final_rate = slow_transfer_rate; //bluetooth
        }
    } else {
        debugmsg( "incompatible devices %s, %s provided to efile_activity_actor",
                  used_edevice->display_name(), target_edevice->display_name() );
    }
    return final_rate;
}

std::string efile_activity_actor::efile_action_name( efile_action action_type, bool past_tense,
        bool extended )
{
    std::vector<std::string> base_names = { _( "browse" ), _( "read" ), _( "move" ), _( "move" ), _( "copy" ), _( "copy" ), _( "wipe" ) };
    std::vector<std::string> past_names = { _( "browsed" ), _( "read" ), _( "moved" ), _( "moved" ), _( "copied" ), _( "copied" ), _( "wiped" ) };
    std::vector<std::string> extensions = { "", "", _( " files onto" ), _( " files off of" ), _( " files onto" ), _( " files off of" ), "" };
    const std::string name_output = ( past_tense ? past_names : base_names )[action_type];
    return extended ? name_output + extensions[action_type] : name_output;
}

bool efile_activity_actor::efile_action_exclude_used( efile_action action_type )
{
    return action_type == EF_MOVE_FROM_THIS || action_type == EF_COPY_FROM_THIS ||
           action_type == EF_MOVE_ONTO_THIS || action_type == EF_COPY_ONTO_THIS;
}

bool efile_activity_actor::efile_action_is_from( efile_action action_type )
{
    return action_type == EF_MOVE_FROM_THIS || action_type == EF_COPY_FROM_THIS;
}

bool efile_activity_actor::efile_skip_copy( const efile_transfer &transfer, const item &efile )
{
    auto check_for_file = [&efile]( const item_location & edevice ) {
        for( const item *i : edevice->efiles() ) {
            if( i->typeId() == efile.typeId() ) {
                return true;
            }
        }
        return false;
    };
    if( efile.is_ecopiable() && !efile.has_flag( flag_E_FILE_COLLECTION ) ) {
        return check_for_file( transfer.used_edevice ) && check_for_file( transfer.target_edevice );
    }
    return false;
}

void atm_activity_actor::start( player_activity &act, Character & )
{
    time_duration total_time = 0_seconds;
    switch( option_selected ) {
        case purchase_card:
            total_time = 5_seconds;
            break;
        case deposit_money:
        case withdraw_money:
            total_time = 10_seconds;
            break;
        case exchange_cash:
        case transfer_all_money:
        default:
            break;
    }
    act.moves_total = to_moves<int>( total_time );
    act.moves_left = act.moves_total;
}

void atm_activity_actor::do_turn( player_activity &act, Character &who )
{

    if( option_selected == exchange_cash ) {
        // while the ATM activity is time-based, this option runs until invalid
        act.moves_left = calendar::INDEFINITELY_LONG;
        // get cash card
        item_location destination_cash_card;
        const std::vector<item_location> cash_cards = who.cache_get_items_with( "is_cash_card",
                &item::is_cash_card );
        if( cash_cards.empty() ) {
            popup( _( "You do not have a cash card." ) );
            act.set_to_null();
            return;
        }
        destination_cash_card = *std::max_element( cash_cards.begin(),
        cash_cards.end(), []( const item_location & a, const item_location & b ) {
            return a->ammo_remaining() < b->ammo_remaining();
        } );

        // get first physical cash item; deposit exactly one bill per turn
        item_location cash_item;
        who.visit_items( [&]( item_location e ) {
            if( e->type->has_flag( flag_OLD_CURRENCY ) ) {
                cash_item = e;
                return VisitResponse::ABORT;
            }
            return VisitResponse::NEXT;
        } );
        if( !cash_item ) {
            finish( act, who );
            return;
        }

        // immediately convert bill to e-money
        int value = units::to_cent( cash_item->type->price );
        value *= 0.99;  // subtract fee
        if( value > destination_cash_card->ammo_capacity( ammo_money ) -
            destination_cash_card->ammo_remaining() ) {
            popup( _( "Destination card is full." ) );
            act.set_to_null();
            return;
        }
        if( cash_item->charges > 1 ) {
            cash_item->charges--;
        } else {
            cash_item.remove_item();
        }
        destination_cash_card->ammo_set( destination_cash_card->ammo_default(),
                                         destination_cash_card->ammo_remaining() + value );

    } else if( option_selected == transfer_all_money ) {
        // while the ATM activity is time-based, this option runs until invalid
        act.moves_left = calendar::INDEFINITELY_LONG;
        // get first available cash card
        item_location destination_cash_card;
        std::vector<item_location> cash_cards_on_hand = who.cache_get_items_with( "is_cash_card",
                &item::is_cash_card );
        // if there aren't any, then we're done
        if( cash_cards_on_hand.empty() ) {
            add_msg( m_info, _( "You do not have any cash cards!" ) );
            act.set_to_null();
            return;
        }
        destination_cash_card = *cash_cards_on_hand.begin();

        bool card_transferred = false;
        // find first available non-destination cash card with e-cash, re-run next turn
        for( item_location &cash_card_withdraw : cash_cards_on_hand ) {
            if( cash_card_withdraw == destination_cash_card ||
                cash_card_withdraw->ammo_remaining() <= 0 ||
                cash_card_withdraw->typeId() != itype_cash_card ) {
                continue;
            }
            // should we check for max capacity here?
            if( cash_card_withdraw->ammo_remaining() >
                destination_cash_card->ammo_capacity( ammo_money ) - destination_cash_card->ammo_remaining() ) {
                add_msg( m_info,
                         _( "Your highest-value cash card is full; remove from inventory and try another cash card." ) );
                act.set_to_null();
                return;
            }
            destination_cash_card->ammo_set( destination_cash_card->ammo_default(),
                                             cash_card_withdraw->ammo_remaining() + destination_cash_card->ammo_remaining() );
            cash_card_withdraw->ammo_set( cash_card_withdraw->ammo_default(), 0 );
            card_transferred = true;
            break;
        }
        if( !card_transferred ) {
            finish( act, who );
            return;
        }
    }
}

void atm_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    if( option_selected == purchase_card ) {
        item card( itype_cash_card, calendar::turn );
        card.ammo_set( card.ammo_default(), 0 );
        who.i_add( card );
        who.cash -= 1000;
    } else if( option_selected == deposit_money ) {
        add_msg( m_info, _( "You deposit %s into your account." ), format_money( cash_amount ) );
        who.use_charges( itype_cash_card, cash_amount );
        who.cash += cash_amount;
    } else if( option_selected == withdraw_money ) {
        std::vector<item_location> cash_cards_on_hand = who.cache_get_items_with( "is_cash_card",
                &item::is_cash_card );
        if( cash_cards_on_hand.empty() ) {
            //Just in case we run into an edge case
            add_msg( m_info, _( "You do not have a cash card to withdraw money!" ) );
            act.set_to_null();
            return;
        }

        int inserted = 0;
        int remaining = cash_amount;

        std::sort( cash_cards_on_hand.begin(), cash_cards_on_hand.end(), []( item_location one,
        item_location  two ) {
            int balance_one = one->ammo_remaining();
            int balance_two = two->ammo_remaining();
            return balance_one > balance_two;
        } );

        for( item_location &cc : cash_cards_on_hand ) {
            if( inserted == cash_amount ) {
                break;
            }
            int max_cap = cc->ammo_capacity( ammo_money ) - cc->ammo_remaining();
            int to_insert = std::min( max_cap, remaining );
            // insert whatever there's room for + the old balance.
            cc->ammo_set( cc->ammo_default(), to_insert + cc->ammo_remaining() );
            inserted += to_insert;
            remaining -= to_insert;
        }

        if( remaining ) {
            add_msg( m_info, _( "All cash cards at maximum capacity." ) );
        }
        who.cash -= cash_amount - remaining;

    } else if( option_selected == exchange_cash ) {
        add_msg( m_info, _( "You have exchanged all of your cash." ) );
        return;
    } else if( option_selected == transfer_all_money ) {
        add_msg( m_info, _( "You have consolidated all of your cash cards." ) );
        return;
    }

    if( who.cash < 0 ) {
        add_msg( m_info, _( "Your debt is now %s." ), format_money( who.cash ) );
    } else {
        add_msg( m_info, _( "Your account now holds %s." ), format_money( who.cash ) );
    }

}


void atm_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "option_selected", static_cast<int>( option_selected ) );
    jsout.member( "cash_amount", cash_amount );

    jsout.end_object();
}

std::unique_ptr<activity_actor> atm_activity_actor::deserialize( JsonValue &jsin )
{
    atm_activity_actor actor;

    JsonObject data = jsin.get_object();

    int option_as_int = 0;
    data.read( "option_selected", option_as_int );
    data.read( "cash_amount", actor.cash_amount );

    actor.option_selected = static_cast<atm_options>( option_as_int );

    return actor.clone();
}

// fish-with-rod fish catching function.
static void rod_fish( Character &who, const std::vector<monster *> &fishables )
{
    map &here = get_map();
    constexpr auto caught_corpse = []( Character & who, map & here, const mtype & corpse_type ) {
        item corpse = item::make_corpse( corpse_type.id,
                                         calendar::turn + rng( 0_turns,
                                                 3_hours ) );
        corpse.set_var( "activity_var", who.name );
        item_location loc = here.add_item_or_charges_ret_loc( who.pos_bub(), corpse );
        who.add_msg_if_player( m_good, _( "You caught a %s." ), corpse_type.nname() );
        if( loc ) {
            who.may_activity_occupancy_after_end_items_loc.push_back( loc );
        }
    };
    //if the vector is empty (no fish around) the player is still given a small chance to get a (let us say it was hidden) fish
    if( fishables.empty() ) {
        const std::vector<mtype_id> fish_group = MonsterGroupManager::GetMonstersFromGroup(
                    GROUP_FISH, true );
        const mtype_id fish_mon = random_entry_ref( fish_group );
        caught_corpse( who, here, fish_mon.obj() );
    } else {
        monster *chosen_fish = random_entry( fishables );
        chosen_fish->fish_population -= 1;
        if( chosen_fish->fish_population <= 0 ) {
            Character *who_ptr = &who;
            g->catch_a_monster( chosen_fish, who.pos_bub(), who_ptr, 50_hours );
        } else {
            if( chosen_fish->type != nullptr ) {
                caught_corpse( who, here, *( chosen_fish->type ) );
            }
        }
    }
}

void fish_activity_actor::start( player_activity &act, Character & )
{
    act.moves_left = to_moves<int>( fishing_duration );
}

void fish_activity_actor::do_turn( player_activity &, Character &who )
{

    float fish_chance = 1.0f;
    float survival_skill = who.get_skill_level( skill_survival );
    switch( fishing_rod->get_quality( qual_FISHING_ROD ) ) {
        case 1:
            survival_skill += dice( 1, 6 );
            break;
        case 2:
            // Much better chances with a good fishing implement.
            survival_skill += dice( 4, 9 );
            survival_skill *= 2;
            break;
        default:
            debugmsg( "ERROR: Invalid FISHING_ROD tool quality on %s", item::nname( fishing_rod->typeId() ) );
            break;
    }
    std::vector<monster *> fishables = g->get_fishable_monsters( fishing_zone );
    // Fish are always there, even if it doesn't seem like they are visible!
    if( fishables.empty() ) {
        fish_chance += survival_skill / 2;
    } else {
        // if they are visible however, it implies a larger population
        for( monster *elem : fishables ) {
            fish_chance += elem->fish_population;
        }
        fish_chance += survival_skill;
    }
    // no matter the population of fish, your skill and tool limits the ease of catching.
    fish_chance = std::min( survival_skill * 10, fish_chance );
    if( x_in_y( fish_chance, 600000 ) ) {
        who.add_msg_if_player( m_good, _( "You feel a tug on your line!" ) );
        rod_fish( who, fishables );
    }
    if( calendar::once_every( 60_minutes ) ) {
        who.practice( skill_survival, rng( 1, 3 ) );
    }
}

void fish_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    who.add_msg_if_player( m_info, _( "You finish fishing" ) );
    if( !who.backlog.empty() && who.backlog.front().id() == ACT_MULTIPLE_FISH ) {
        who.backlog.clear();
    }
}

void fish_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "fishing_zone", fishing_zone );
    jsout.member( "fishing_rod", fishing_rod );
    jsout.member( "fishing_duration", fishing_duration );

    jsout.end_object();
}

std::unique_ptr<activity_actor> fish_activity_actor::deserialize( JsonValue &jsin )
{
    fish_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "fishing_zone", actor.fishing_zone );
    data.read( "fishing_rod", actor.fishing_rod );
    data.read( "fishing_duration", actor.fishing_duration );

    return actor.clone();
}

bool target_practice_activity_actor::check_character( Character &who )
{
    if( who.is_blind() ) {
        who.add_msg_if_player( m_bad,
                               _( "You need to be able to see for target practice." ) );
        return false;
    }

    if( who.cant_do_underwater() ) {
        who.add_msg_if_player( m_bad,
                               _( "And how exactly are you planning on doing that underwater?" ) );
        return false;
    }

    if( who.is_limb_broken( body_part_arm_l ) && who.is_limb_broken( body_part_arm_r ) ) {
        who.add_msg_if_player( m_bad,
                               _( "Both your arms are broken!  You can't do target practice." ) );
        return false;
    }

    return true;
}

bool target_practice_activity_actor::get_gun( Character &who )
{
    const item_location g = game_menus::inv::pick_target_practice_gun( who );

    // check if location is valid
    if( !g ) {
        return false;
    }

    gun_loc = g;
    return true;
}

bool target_practice_activity_actor::check_character_and_gun( Character &who )
{

    if( !who.can_use( *gun_loc ) ) {
        return false;
    }

    // todo: move this to pick_target_practice_gun() maybe?
    // todo2: limb scores boogalo
    if( who.is_limb_broken( body_part_arm_l ) || who.is_limb_broken( body_part_arm_r ) ) {
        const bool is_pistol = gun_loc->gun_type() == gun_type_type( "pistol" );

        if( is_pistol ) {
            who.add_msg_if_player( m_good,
                                   _( "Even though your arm is broken, you can still get some useful practice with this pistol." ) );
        } else {
            who.add_msg_if_player( m_bad,
                                   _( "Both your arms need to be intact to do target practice with this weapon." ) );
            return false;
        }
    }

    static const std::set<itype_id> transforms_into_hearing_protection = {
        itype_attachable_ear_muffs,
        itype_powered_earmuffs,
        itype_powered_earplugs,
        itype_flight_helmet,
        itype_attached_ear_plugs_off,
        itype_makeshift_ear_plugs_off
    };

    const bool has_hearing_protection =
        who.cache_has_item_with( flag_DEAF ) || who.cache_has_item_with( flag_PARTIAL_DEAF ) ||
        who.has_flag( json_flag_DEAF ) || who.has_flag( json_flag_PARTIAL_DEAF ) ||
    who.has_item_with( [&]( const item & held_item ) {
        return transforms_into_hearing_protection.count( held_item.typeId() ) > 0;
    } );

    const bool immune = who.has_flag( json_flag_IMMUNE_HEARING_DAMAGE );
    const bool gun_is_quiet = gun_loc->has_flag( flag_PRIMITIVE_RANGED_WEAPON ) ||
                              gun_loc->gun_type() == gun_type_type( "bow" ) ||
                              gun_loc->gun_type() == gun_type_type( "crossbow" );

    if( !has_hearing_protection && !immune && !gun_is_quiet ) {
        who.add_msg_if_player( m_bad,
                               _( "You need hearing protection, basic earplugs would do." ) );
        return false;
    }

    return true;
}

bool target_practice_activity_actor::get_round_qty()
{
    number_input_popup<int> popup( 45, 0, _( "How many rounds to fire?" ) );
    popup.set_description( _( "Enter the number of rounds (500 max):" ) );

    rounds_planned = std::min( popup.query(), 500 );

    if( popup.cancelled() ) {
        return false;
    }

    return true;
}

bool target_practice_activity_actor::get_trajectory( Character &who )
{
    const int range = gun_loc->gun_range();
    target_handler::trajectory traj = target_handler::mode_select_only( *who.as_avatar(), range );

    if( traj.empty() ) {
        return false;
    }

    const tripoint_bub_ms target_local = traj.back();

    target_position = get_map().get_abs( target_local );

    map &here = get_map();

    if( !who.sees( here, target_local ) ) {
        who.add_msg_if_player( m_bad, _( "You cannot see the target!" ) );
        return false;
    }

    if( rl_dist( who.pos_bub(), target_local ) < 5 ) {
        who.add_msg_if_player( m_bad, _( "You cannot practice shooting if target is this close." ) );
        return false;
    }

    return true;
}

bool target_practice_activity_actor::check_target_valid( Character &who )
{
    const int range = gun_loc->gun_range();
    const int distance = rl_dist( who.pos_abs(), target_position );

    if( distance > range ) {
        who.add_msg_if_player( m_bad, _( "The target is out of range!" ) );
        return false;
    }

    map &here = get_map();
    const tripoint_bub_ms target_local = here.get_bub( target_position );

    if( !who.sees( here, target_local ) ) {
        who.add_msg_if_player( m_bad, _( "You cannot see the target!" ) );
        return false;
    }

    return true;
}

void target_practice_activity_actor::start( player_activity &act, Character &who )
{
    // if( gun_loc->ammo_remaining() == 0 ) {
    //     who.add_msg_if_player( m_bad,
    //                            _( "You need a loaded gun to start target practice." ) );
    //     return act.set_to_null();
    //     return;
    // }

    if( !check_character( who ) ) {
        act.set_to_null();
        return;
    }

    if( !get_gun( who ) ) {
        act.set_to_null();
        return;
    }

    if( !check_character_and_gun( who ) ) {
        act.set_to_null();
        return;
    }

    if( !get_round_qty() ) {
        act.set_to_null();
        return;
    }

    if( !get_trajectory( who ) ) {
        act.set_to_null();
        return;
    }

    if( !who.is_wielding( *gun_loc ) ) {
        who.wield( gun_loc );
        // who.wield() invalidates location, so locate it back
        gun_loc = who.get_wielded_item();
    }

    map &here = get_map();
    tripoint_bub_ms target_local = here.get_bub( target_position );
    is_spinner_target = ( here.tr_at( target_local ).id == tr_target_spinner );

    if( is_spinner_target ) {
        who.add_msg_if_player( m_info,
                               _( "You begin target practice with a spinner target." ) );
    } else {
        who.add_msg_if_player( m_info, _( "You begin practicing your marksmanship." ) );
    }


    // Try to employ a follower as a coach
    const skill_id weapon_skill = gun_loc.get_item()->gun_skill();
    npc *found_coach = find_coach( who, weapon_skill );
    if( found_coach ) {
        coach_id = found_coach->getID();
        who.add_msg_if_player( m_good, _( "%s offers to coach you during your practice." ),
                               found_coach->get_name() );
    }

}

bool target_practice_activity_actor::check_weapon_valid( Character &who )
{
    item *gun = gun_loc.get_item();
    if( !gun ) {
        who.add_msg_if_player( m_bad, _( "Your weapon is no longer available." ) );
        return false;
    }

    if( !who.is_wielding( *gun ) ) {
        who.add_msg_if_player( m_bad, _( "You aren't holding your weapon anymore." ) );
        return false;
    }

    return true;
}

bool target_practice_activity_actor::attempt_reload( Character &who )
{
    // TODO(multimag): pocket_index defaults to -1; target practice cannot
    // pick a specific well on multi-well guns yet.
    item *gun = gun_loc.get_item();

    std::vector<item_location> ammo_locs;
    item_location reload_target = gun_loc;

    // Try to find compatible loaded magazines, or ammo for guns without detachable magazines
    ammo_locs = who.find_ammo( *gun, false, 3 );

    // Didn't find loaded magazines, try to find loose ammo for the magazine inside the gun
    if( ammo_locs.empty() && gun->magazine_current() ) {
        const item *mag = gun->magazine_current();
        ammo_locs = who.find_ammo( *mag, false, 3 );
        reload_target = item_location( gun_loc, const_cast<item *>( mag ) );
    }

    if( ammo_locs.empty() ) {
        who.add_msg_if_player( m_bad, _( "You ran out of ammunition." ) );
        return false;
    }

    item_location ammo_loc = ammo_locs.front();
    item *ammo = ammo_loc.get_item();

    int quantity_to_reload = reload_target->ammo_capacity( ammo->ammo_type() );

    if( !reload_target->reload( who, ammo_loc, quantity_to_reload ) ) {
        who.add_msg_if_player( m_bad, _( "Failed to reload." ) );
        return false;
    }

    return true;
}

void target_practice_activity_actor::fire_shot( Character &who, player_activity &act )
{
    item *gun = gun_loc.get_item();
    map &here = get_map();
    tripoint_bub_ms target_local = here.get_bub( target_position );

    // Simulate max aim
    who.recoil = 0;

    int shots_fired = who.fire_gun( here, target_local, 1, *gun );

    if( shots_fired > 0 ) {
        rounds_fired++;
    } else {
        // Firing failed, check if it requires player attention to fix
        // otherwise it's a simple misfire that can be fixed by firing again
        if( gun->has_fault_of_type( gun_mechanical_simple ) ) {
            finish( act, who );
        }
    }
}

void target_practice_activity_actor::show_flavor_message( Character &who,
        float effective_skill ) const
{
    if( one_in( 2 ) ) {
        return;
    }

    if( effective_skill < 3.0f && one_in( 2 ) ) {
        who.add_msg_if_player( m_warning,
                               SNIPPET.random_from_category( "target_practice_novice" ).value_or( translation() ).translated() );
    } else {
        who.add_msg_if_player( m_good,
                               SNIPPET.random_from_category( "target_practice_common" ).value_or( translation() ).translated() );
    }

    if( is_spinner_target && one_in( 5 ) ) {
        who.add_msg_if_player( m_good,
                               SNIPPET.random_from_category( "target_practice_spinner" ).value_or( translation() ).translated() );
    }
}

npc *target_practice_activity_actor::find_coach( Character &who, const skill_id &weapon_skill )
{
    map &here = get_map();
    const float trainee_marksmanship_skill = who.get_skill_level( skill_gun );
    const float trainee_weapon_skill = who.get_skill_level( weapon_skill );

    std::vector<npc *> potential_coaches = g->get_npcs_if( [&]( const npc & npc ) {
        if( !npc.is_player_ally() || !npc.is_following() ) {
            return false;
        }

        if( !who.sees( here, npc ) || !npc.sees( here, who ) ) {
            return false;
        }

        const float npc_marksmanship_skill = npc.get_skill_level( skill_gun );
        const float npc_weapon_skill = npc.get_skill_level( weapon_skill );

        return npc_marksmanship_skill > trainee_marksmanship_skill ||
               npc_weapon_skill > trainee_weapon_skill;
    } );

    npc *best_coach = nullptr;
    float best_coach_skill = 0.0f;

    // Find the best coach
    for( npc *coach : potential_coaches ) {
        const float coach_skill = coach->get_skill_level( skill_gun ) +
                                  coach->get_skill_level( weapon_skill );
        if( coach_skill > best_coach_skill ) {
            best_coach = coach;
            best_coach_skill = coach_skill;
        }
    }

    return best_coach;
}

void target_practice_activity_actor::apply_coaching( Character &who,
        const skill_id &weapon_skill )
{
    if( coach_id.is_valid() ) {
        npc *coach_ptr = g->critter_by_id<npc>( coach_id );

        if( !coach_ptr ) {
            return;
        }

        const float coach_marksmanship_skill = coach_ptr->get_knowledge_level( skill_gun );
        const float coach_weapon_skill = coach_ptr->get_knowledge_level( weapon_skill );
        const float trainee_marksmanship_skill = who.get_skill_level( skill_gun );
        const float trainee_weapon_skill = who.get_skill_level( weapon_skill );

        // Scale the XP bonus based on the skill delta between the coach and trainee
        // 1XP (+20%) for each point of skill difference
        // For reference, the normal XP gain for 1 shot is 5XP, with a bonus 5XP for hitting a living target
        const int marksmanship_bonus = std::max( 0,
                                       static_cast<int>( coach_marksmanship_skill - trainee_marksmanship_skill ) );
        const int weapon_bonus = std::max( 0,
                                           static_cast<int>( coach_weapon_skill - trainee_weapon_skill ) );

        if( marksmanship_bonus > 0 ) {
            who.practice( skill_gun, marksmanship_bonus );
        }
        if( weapon_bonus > 0 ) {
            who.practice( weapon_skill, weapon_bonus );
        }

        // Show coaching flavour messages every ~10th shot
        if( !one_in( 10 ) ) {
            return;
        }

        const std::string message_category = ( trainee_marksmanship_skill < 2.0f ||
                                               trainee_weapon_skill < 2.0f )
                                             ? "target_practice_coaching_beginner" : "target_practice_coaching_advanced";
        who.add_msg_if_player( m_good,
                               SNIPPET.random_from_category( message_category ).value_or( translation() ).translated(),
                               coach_ptr->get_name() );
    }
}

void target_practice_activity_actor::apply_skill_modifiers( Character &who,
        const skill_id &weapon_skill, float effective_skill ) const
{
    // Boost XP gain from using spinner target by 2XP (+40%) when you're skilled, and by 0.5XP (+10%) when you're noob
    // For reference, the normal XP gain for 1 shot is 5XP, with a bonus 5XP for hitting a living target
    if( is_spinner_target ) {
        if( effective_skill > 4 ) {
            who.practice( weapon_skill, 2 );
            who.practice( skill_gun, 2 );
        } else if( one_in( 2 ) ) {
            who.practice( weapon_skill, 1 );
            who.practice( skill_gun, 1 );
        }
    }

    // Give a hint every ~50 shots
    if( !is_spinner_target && ( effective_skill > 4 ) && one_in( 50 ) ) {
        who.add_msg_if_player( m_neutral,
                               _( "At your level, you could benefit from a spinner target to better refine your skills." ) );
    }
}

void target_practice_activity_actor::do_turn( player_activity &act, Character &who )
{
    if( !check_weapon_valid( who ) ) {
        finish( act, who );
        who.add_msg_if_player( m_bad, _( "Your weapon is gone!" ) );
        return;
    }

    // Process artificial/flavor delay between shots
    if( delay_between_shots > 0 ) {
        const int moves_this_turn = std::min( delay_between_shots, who.get_moves() );
        delay_between_shots -= moves_this_turn;
        who.mod_moves( -moves_this_turn );
        return;
    }

    // Fired the planned amount of rounds? C'est fini
    if( rounds_fired >= rounds_planned ) {
        finish( act, who );
        return;
    }

    // Need a reload?
    item *gun = gun_loc.get_item();
    if( gun->ammo_remaining() == 0 ) {
        if( !attempt_reload( who ) ) {
            who.add_msg_if_player( m_info,
                                   _( "You finish your target practice session because you've run out of ammo." ) );
            finish( act, who );
            return;
        }
    }

    if( !check_target_valid( who ) ) {
        finish( act, who );
        return;
    }

    const skill_id &weapon_skill = gun->gun_skill();
    const float effective_skill = who.get_skill_level( weapon_skill ) +
                                  ( who.get_skill_level( skill_gun ) * 0.5f );
    apply_coaching( who, weapon_skill );
    apply_skill_modifiers( who, weapon_skill, effective_skill );
    show_flavor_message( who, effective_skill );
    fire_shot( who, act );

    // Artificial delay between shots; 100 = 1 second
    constexpr int base_delay = 2000;

    delay_between_shots = base_delay;
}

void target_practice_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( m_good, _( "You finish your target practice session." ) );
    who.add_msg_if_player( m_info, _( "Rounds fired: %d/%d" ), rounds_fired, rounds_planned );

    act.set_to_null();
}

void target_practice_activity_actor::canceled( player_activity &act, Character &who )
{
    finish( act, who );
}

std::string target_practice_activity_actor::get_progress_message( const player_activity & ) const
{
    if( rounds_planned >= 0 ) {
        return string_format( _( "%d / %d rounds" ), rounds_fired, rounds_planned );
    }
    return string_format( _( "%d rounds" ), rounds_fired );
}

void target_practice_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "gun_loc", gun_loc );
    jsout.member( "target_position", target_position );
    jsout.member( "rounds_planned", rounds_planned );
    jsout.member( "rounds_fired", rounds_fired );
    jsout.member( "delay_between_shots", delay_between_shots );
    jsout.member( "coach_id", coach_id );
    jsout.member( "is_spinner_target", is_spinner_target );

    jsout.end_object();
}

std::unique_ptr<activity_actor> target_practice_activity_actor::deserialize( JsonValue &jsin )
{
    target_practice_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "gun_loc", actor.gun_loc );
    data.read( "target_position", actor.target_position );
    data.read( "rounds_planned", actor.rounds_planned );
    data.read( "rounds_fired", actor.rounds_fired );
    data.read( "delay_between_shots", actor.delay_between_shots );
    data.read( "coach_id", actor.coach_id );
    data.read( "is_spinner_target", actor.is_spinner_target );

    return actor.clone();
}

std::unique_ptr<activity_actor> multi_fish_activity_actor::deserialize( JsonValue & )
{
    multi_fish_activity_actor actor;
    return actor.clone();
}

std::unordered_set<tripoint_abs_ms> multi_zone_activity_actor::multi_activity_locations(
    Character  &you )
{
    return multi_activity_actor::generic_locations( you, get_type() );
}

std::optional<requirement_id> multi_zone_activity_actor::multi_activity_requirements(
    Character &, activity_reason_info &, const tripoint_bub_ms &, const zone_data * )
{
    return std::nullopt;
}

void multi_zone_activity_actor::do_turn( player_activity &act, Character &you )
{
    activity_id prior_act = get_type();
    bool activity_continues = simulate_turn( act, you, false );
    // If this activity still exists and was not successful or resulted in a new travel route, end it
    if( ( you.has_destination() || !activity_continues ) &&
        !act.is_null() && ( prior_act == you.activity.id() ) ) {
        // Nuke the current activity, leaving the backlog alone
        // No multi_zone_activity_actor functions will be called from this point, so `this` can be nullptr
        you.activity = player_activity();
    }
}

bool multi_zone_activity_actor::simulate_turn( player_activity &act, Character &you,
        bool check_only )
{
    map &here = get_map();
    const tripoint_abs_ms abspos = here.get_abs( you.pos_bub() );
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
    player_activity current_act_copy = act;
    activity_id current_activity = current_act_copy.id();

    // Prevent zero-move spinning from auto_resume backlog restore.
    if( !check_only ) {
        you.mod_moves( -1 );
    }

    // Cache checked-and-failed sources so the move budget makes
    // progress across turns. Stored as a static because multi_zone
    // actors get cloned through the backlog (member state won't
    // persist). Fetch activities bypass it (dynamic requirement state).
    struct source_cache {
        std::unordered_set<tripoint_abs_ms> sources;
        size_t initial_count = 0;
        activity_id act_type = activity_id::NULL_ID();
        tripoint_abs_ms origin;
        character_id who;
        unsigned int zone_count = 0;
        // one report per scan, not per site lacking the same items
        bool missing_items_reported = false;
    };
    static source_cache cache;

    const bool use_cache = !check_only && current_activity != ACT_FETCH_REQUIRED;
    const unsigned int cur_zone_count = zone_manager::get_manager().size();

    bool cache_hit = use_cache &&
                     cache.act_type == current_activity &&
                     cache.origin == abspos &&
                     cache.who == you.getID() &&
                     cache.zone_count == cur_zone_count &&
                     ( !cache.sources.empty() || cache.initial_count == 0 );

    std::unordered_set<tripoint_abs_ms> src_set;
    if( cache_hit ) {
        src_set = cache.sources;
    } else {
        src_set = multi_activity_locations( you );
        if( use_cache ) {
            cache.initial_count = src_set.size();
            cache.sources = src_set;
            cache.act_type = current_activity;
            cache.origin = abspos;
            cache.who = you.getID();
            cache.zone_count = cur_zone_count;
            cache.missing_items_reported = false;
        }
    }

    std::vector<tripoint_abs_ms> src_sorted = get_sorted_tiles_by_distance( abspos, src_set );
    if( current_activity == ACT_MULTIPLE_CONSTRUCTION ) {
        // joins another builder's site only once no free site can be worked
        const std::unordered_set<tripoint_abs_ms> occupied =
            multi_activity_actor::occupied_construction_sites( you );
        std::stable_partition( src_sorted.begin(), src_sorted.end(),
        [&occupied]( const tripoint_abs_ms & site ) {
            return occupied.count( site ) == 0;
        } );
    }
    // now loop through the work-spot tiles and judge whether its worth traveling to it yet
    // or if we need to fetch something first.

    // check: if a fetch activity was assigned but there's nothing to fetch, end fetch activity (restoring backlog)
    // may cause infinite loop if something goes wrong
    // TODO: this could be moved to a multi_zone_activity_actor virtual function for post-location checking
    if( current_activity == ACT_FETCH_REQUIRED && src_sorted.empty() ) {
        fetch_required_activity_actor *as_fetch = static_cast<fetch_required_activity_actor *>( this );
        if( !check_only ) {
            // remind what you failed to fetch
            as_fetch->set_npc_fetch_history( you );
        }
        if( !check_only &&
            as_fetch->last_plan == fetch_required_activity_actor::fetch_plan::cannot_supply ) {
            // task asks for same fetch every turn if left alone
            add_msg_if_player_sees( you, m_info,
                                    _( "%1$s can't bring what the \"%2$s\" task still needs." ),
                                    you.disp_name( true ), you.backlog.front().id().obj().verb().translated() );
            multi_activity_actor::call_off_fetch_and_task( you );
            return false;
        }
        act.set_to_null();
        return true;
    }

    requirement_failure_reasons req_fail_reason;
    bool uncached_missing_items_reported = false;
    bool &missing_items_reported = use_cache ? cache.missing_items_reported :
                                   uncached_missing_items_reported;

    for( const tripoint_abs_ms &src : src_sorted ) {
        const tripoint_bub_ms &src_bub = here.get_bub( src );
        if( !check_only ) {
            if( !here.inbounds( src_bub ) ) {
                if( zone_sorting::sorter_out_of_bounds( you, current_activity ) ) {
                    // activity cancelled
                    return false;
                }
                //TODO: remove dummy argument
                zone_activity_stage dummy;
                // if route successful, activity cancelled
                if( !zone_sorting::route_to_destination( you, act, src_bub, dummy ) ) {
                    continue;
                } else {
                    return false;
                }
            }
        }

        you.invalidate_crafting_inventory();
        // can we do the activity for position src_loc? if so, what stage of the activity?
        activity_reason_info act_info = multi_activity_can_do( you, src_bub );

        // do we have requirements for this activity stage? if so, are they satisfied?
        // see activity_handlers.h enum for requirement_check_result
        req_fail_reason = requirement_failure_reasons();
        const requirement_check_result req_res = check_requirements( you, act_info, src, src_bub, src_set,
                missing_items_reported, check_only );
        if( req_res == requirement_check_result::RETURN_EARLY || !you.activity ) {
            // Fetch dispatched -- prune so we don't re-trigger it.
            if( use_cache ) {
                cache.sources.erase( src );
            }
            return false;
        }
        req_fail_reason.convert_requirement_check_result( req_res );
        if( req_fail_reason.check_skip_location() ) {
            if( use_cache ) {
                cache.sources.erase( src );
            }
            // Charge 1 move for expensive skips (zone/inventory scan).
            if( !check_only &&
                multi_activity_actor::activity_reason_continue( act_info.reason ) ) {
                you.mod_moves( -1 );
                if( you.get_moves() <= 0 ) {
                    break;
                }
            }
            continue;
        }

        // route to destination if needed
        // this stores a destination_activity that is resumed via
        // can_resume_with_internal() in Character::assign_activity()
        std::optional<bool> route_result = multi_activity_actor::route(
                                               you, current_act_copy, src_bub, req_fail_reason, check_only );
        if( !you.activity ) {
            debugmsg( "%s lost its \"%s\" activity while routing to a work spot", you.disp_name(),
                      current_activity.str() );
            return false;
        }
        if( !route_result ) {
            if( use_cache ) {
                cache.sources.erase( src );
            }
            continue;
        }
        if( *route_result ) {
            // activity re-assigned OR route set; leave the multi-activity alone,
            // it won't process turns while auto-moving
            return true;
        }

        // darkness is checked for in work locations
        // but there is a niche case (e.g. constructions) where the player is in darkness but the work location is not
        // this can create infinite loops
        // we can't check player.pos() for darkness before they've traveled to the work location
        // but now that the player is there, check
        if( !multi_activity_actor::can_do_in_dark( current_activity ) &&
            you.fine_detail_vision_mod( you.pos_bub() ) > LIGHT_AMBIENT_DIM ) {
            you.add_msg_player_or_npc( m_info, _( "It is too dark to work here." ),
                                       _( "%s aborts the \"%s\" activity because it's too dark to continue." ), you.disp_name(),
                                       current_activity.obj().verb().translated() );
            return false;
        }

        // do the activity!
        if( !check_only ) {
            if( !multi_activity_do( you, act_info, src, src_bub ) ) {
                // if the activity was successful
                // then a new activity was assigned
                // and the multi-act is now in the backlog
                return true;
            }
            if( !you.activity ) {
                debugmsg( "%s lost its \"%s\" activity in a work step that went on scanning",
                          you.disp_name(), current_activity.str() );
                return false;
            }
        } else {
            return true;
        }
    }

    if( !check_only ) {
        if( multi_activity_actor::out_of_moves( you ) ) {
            // being out of moves means we need to try again next turn
            return true;
        }
        multi_activity_actor::revert_npc_post_activity( you, current_activity, src_set.empty() );
    }
    // scanned every location, tried every route, we're out of eligible zone tiles and the activity is over.
    if( !check_only ) {
        if( you.is_npc() ) {
            multi_activity_actor::activity_failure_message( you, current_activity, req_fail_reason,
                    src_sorted.empty() );
        }
    }
    return false;
}

/** Check if this activity can not be done immediately because it has some requirements */
requirement_check_result multi_zone_activity_actor::check_requirements( Character &you,
        activity_reason_info &act_info,
        const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc,
        const std::unordered_set<tripoint_abs_ms> &src_set, bool &missing_items_reported,
        bool check_only )
{
    map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();
    const activity_id act_id = get_type();

    bool &can_do_it = act_info.can_do;
    const do_activity_reason &reason = act_info.reason;
    const faction_id fac_id = you.get_faction_id();
    const zone_data *zone =
        mgr.get_zone_at( src, multi_activity_actor::get_zone_for_act( src_loc, mgr, act_id, fac_id ),
                         fac_id );

    const bool needs_to_be_in_zone = multi_activity_actor::activity_must_be_in_zone( act_id, src_loc );
    // some activities require the target tile to be part of a zone.
    // tidy up activity doesn't - it wants things that may not be in a zone already - things that may have been left lying around.
    if( needs_to_be_in_zone && !zone ) {
        can_do_it = false;
        return requirement_check_result::SKIP_LOCATION_NO_ZONE;
    }
    // requirements were pre-satisfied
    if( can_do_it ) {
        return requirement_check_result::CAN_DO_LOCATION;
    }
    if( reason == do_activity_reason::REFUSES_THIS_WORK ) {
        you.add_msg_if_player( m_info,
                               _( "There's a human corpse there.  You wouldn't want to butcher it by accident." ) );
        if( you.is_npc() ) {
            add_msg_if_player_sees( you, m_info, _( "%s refuses to butcher a human corpse." ),
                                    you.disp_name() );
        }
    }

    if( multi_activity_actor::activity_reason_quit( reason ) ) {
        return multi_activity_actor::requirement_fail( you, reason, act_id, zone );
    } else if( multi_activity_actor::activity_reason_continue( reason ) ) {
        // we can do it, but we need to fetch some stuff first
        // before we set the task to fetch components - is it even worth it? are the components anywhere?
        if( you.is_npc() && !missing_items_reported ) {
            if( zone ) {
                add_msg_if_player_sees( you, m_info,
                                        _( "%1$s is trying to find necessary items for \"%2$s\" in zone %3$s. %4$s" ),
                                        you.disp_name(), act_id.obj().verb().translated(), zone->get_name(),
                                        io::enum_to_string( reason ) );
            } else {
                add_msg_if_player_sees( you, m_info,
                                        _( "%1$s is trying to find necessary items for \"%2$s\". %3$s" ),
                                        you.disp_name(), act_id.obj().verb().translated(),
                                        io::enum_to_string( reason ) );
            }
        }

        //set up loot and in-range locations
        std::vector<tripoint_bub_ms> loot_zone_spots;
        std::vector<tripoint_bub_ms> combined_spots;
        for( const tripoint_bub_ms &elem : mgr.get_point_set_loot(
                 you.pos_abs(), MAX_VIEW_DISTANCE, you.is_npc(), fac_id ) ) {
            loot_zone_spots.emplace_back( elem );
            combined_spots.emplace_back( elem );
        }
        for( const tripoint_bub_ms &elem : here.points_in_radius( src_loc, PICKUP_RANGE,
                PICKUP_RANGE ) ) {
            combined_spots.push_back( elem );
        }
        multi_activity_actor::add_basecamp_storage_to_loot_zone_list( mgr, src_loc, you, loot_zone_spots,
                combined_spots );

        //begin requirements
        std::optional<requirement_id> activity_requirements = multi_activity_requirements( you, act_info,
                src_loc, zone );
        //end requirements

        // requirement check was invalid, skip this location
        if( !activity_requirements || *activity_requirements == requirement_id::NULL_ID() ) {
            return requirement_check_result::SKIP_LOCATION;
        }
        // Remove the requirements already met
        requirement_id what_we_need = multi_activity_actor::remove_met_requirements( *activity_requirements,
                                      you );

        bool tool_pickup = multi_activity_actor::activity_reason_picks_up_tools( reason );
        // is it even worth fetching anything if there isn't enough nearby?
        if( !multi_activity_actor::are_requirements_nearby( tool_pickup ? loot_zone_spots : combined_spots,
                what_we_need, you, act_id, tool_pickup, src_loc ) ) {
            const tripoint_bub_ms you_pos_bub = you.pos_bub();
            if( !missing_items_reported && zone ) {
                add_msg_if_player_sees( you_pos_bub, m_info, string_format(
                                            _( "The required items are not available to complete the \"%1$s\" task at zone %2$s." ),
                                            act_id.obj().verb().translated(), zone->get_name() ) );
            } else if( !missing_items_reported ) {
                add_msg_if_player_sees( you_pos_bub, m_info, string_format(
                                            _( "The required items are not available to complete the \"%s\" task." ),
                                            act_id.obj().verb().translated() ) );
            }
            missing_items_reported = true;
            //TODO: this is hacky, move it
            if( reason == do_activity_reason::NEEDS_VEH_DECONST ||
                reason == do_activity_reason::NEEDS_VEH_REPAIR ) {
                you.activity_vehicle_part_index = -1;
            }
            return requirement_check_result::SKIP_LOCATION;
        } else {
            if( !check_only ) {
                return fetch_requirements( you, what_we_need, act_info, src, src_loc, src_set );
            }
            return requirement_check_result::RETURN_EARLY;
        }
    }
    return requirement_check_result::SKIP_LOCATION_NO_MATCH;
}

bool multi_zone_activity_actor::can_resume_with_internal( const activity_actor &,
        const Character & ) const
{
    return true;
}

requirement_check_result multi_zone_activity_actor::fetch_requirements( Character &you,
        requirement_id what_we_need, activity_reason_info &act_info, const tripoint_abs_ms &src,
        const tripoint_bub_ms &src_loc, const std::unordered_set<tripoint_abs_ms> &src_set )
{

    map &here = get_map();

    if( you.as_npc() && you.as_npc()->job.fetch_history.count( what_we_need.str() ) != 0 &&
        you.as_npc()->job.fetch_history[what_we_need.str()] == calendar::turn ) {
        // this may be a failed fetch already. Quit task to avoid infinite loop.
        you.activity = player_activity();
        you.backlog.clear();
        multi_activity_actor::check_npc_revert( you );
        return requirement_check_result::SKIP_LOCATION;
    }
    // come back here after successfully fetching your stuff
    std::vector<tripoint_bub_ms> local_src_set;
    local_src_set.reserve( src_set.size() );
    for( const tripoint_abs_ms &elem : src_set ) {
        local_src_set.push_back( here.get_bub( elem ) );
    }
    std::vector<tripoint_bub_ms> candidates;
    for( const tripoint_bub_ms &point_elem :
         here.points_in_radius( src_loc, PICKUP_RANGE - 1, 0 ) ) {
        // we don't want to place the components where they could interfere with our ( or someone else's ) construction spots
        if( ( std::find( local_src_set.begin(), local_src_set.end(),
                         point_elem ) != local_src_set.end() ) || !here.can_put_items_ter_furn( point_elem ) ) {
            continue;
        }
        candidates.push_back( point_elem );
    }
    if( candidates.empty() ) {
        add_msg_if_player_sees( you,
                                _( "Failed to find a non-zoned suitably empty tile to drop fetched items within range of work activity." ) );
        you.activity = player_activity();
        you.backlog.clear();
        multi_activity_actor::check_npc_revert( you );
        return requirement_check_result::SKIP_LOCATION_NO_LOCATION;
    }

    you.assign_activity( fetch_required_activity_actor( what_we_need, act_info.reason, here.get_abs(
                             candidates[std::max( 0, static_cast<int>( candidates.size() / 2 ) )] ), src ) );
    return requirement_check_result::RETURN_EARLY;
}

void multi_zone_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.end_object();
}

void fetch_required_activity_actor::set_npc_fetch_history( Character &you )
{
    if( !fetch_requirements.is_empty() && you.as_npc() ) {
        you.as_npc()->job.fetch_history[fetch_requirements.str()] = calendar::turn;
    }
}

bool fetch_required_activity_actor::fetch_activity_valid( const Character &you ) const
{
    if( you.backlog.empty() ) {
        debugmsg( "fetch activity assigned without a corresponding multi-activity" );
        return false;
    }
    return true;
}

std::unordered_set<tripoint_abs_ms> fetch_required_activity_actor::multi_activity_locations(
    Character &you )
{
    map &here = get_map();
    std::unordered_set<tripoint_abs_ms> src_set;

    // get the right zones for the items in the requirements.
    // we previously checked if the items are nearby before we set the fetch task
    // but we will check again later, to be sure nothings changed.
    std::vector<std::tuple<tripoint_bub_ms, itype_id, int>> mental_map =
                requirements_map( you, MAX_VIEW_DISTANCE );
    for( const auto &elem : mental_map ) {
        const tripoint_bub_ms &elem_point = std::get<0>( elem );
        src_set.insert( here.get_abs( elem_point ) );
    }
    multi_activity_actor::prune_dangerous_field_locations( src_set );

    return src_set;
}

bool fetch_required_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::CAN_DO_FETCH ) {
        if( fetch_activity( you, src_loc, ACT_FETCH_REQUIRED, MAX_VIEW_DISTANCE ) ) {
            return false;
        }
    }
    return true;
}

std::unique_ptr<activity_actor> fetch_required_activity_actor::deserialize( JsonValue & )
{
    fetch_required_activity_actor actor;
    return actor.clone();
}

std::unique_ptr<activity_actor> multi_mine_activity_actor::deserialize( JsonValue & )
{
    multi_mine_activity_actor actor;
    return actor.clone();
}

void migration_cancel_activity_actor::do_turn( player_activity &act, Character &who )
{
    // Stop the activity
    act.set_to_null();

    // Do activity-specific reversion
    revert( act, who );

    // Ensure that neither avatars nor npcs end up in an invalid state
    if( who.is_npc() ) {
        npc &npc_who = dynamic_cast<npc &>( who );
        npc_who.revert_after_activity();
    } else {
        avatar &avatar_who = dynamic_cast<avatar &>( who );
        avatar_who.clear_destination();
        avatar_who.backlog.clear();
    }
}

void migration_cancel_activity_actor::revert( player_activity &, Character &who )
{
    if( migrated_id == ACT_OPERATION ) {
        who.remove_effect( effect_under_operation );
        who.remove_effect( effect_narcosis );
        who.remove_effect( effect_sleep );
    }
}

void migration_cancel_activity_actor::serialize( JsonOut &jsout ) const
{
    // This will probably never be called, but write null to avoid invalid json in
    // the case that it is
    jsout.write_null();
}

std::unique_ptr<activity_actor> migration_cancel_activity_actor::deserialize( JsonValue & )
{
    return migration_cancel_activity_actor().clone();
}

void open_gate_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void open_gate_activity_actor::finish( player_activity &act, Character & )
{
    gates::open_gate( placement );
    act.set_to_null();
}

void open_gate_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves_total );
    jsout.member( "placement", placement );

    jsout.end_object();
}

std::unique_ptr<activity_actor> open_gate_activity_actor::deserialize( JsonValue &jsin )
{
    open_gate_activity_actor actor( 0, tripoint_bub_ms::zero );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves_total );
    data.read( "placement", actor.placement );

    return actor.clone();
}

void open_tile_activity_actor::start( player_activity &act, Character &who )
{
    act.moves_total = to_moves<int>( 1_seconds );
    act.moves_left = act.moves_total;

    map &here = get_map();

    avatar &player_character = get_avatar();
    if( !tile_location ) {
        tile_location = choose_adjacent_highlight( here, _( "Open where?" ),
                        pgettext( "no door, gate, curtain, etc.", "There is nothing that can be opened nearby." ),
                        ACTION_OPEN, false );
    }

    // no valid tile selected or provided
    if( !tile_location ) {
        act.set_to_null();
        return;
    }

    const tripoint_bub_ms openp = *tile_location;
    if( const optional_vpart_position vp = here.veh_at( openp ) ) {
        vehicle *const veh = &vp->vehicle();

        // vehicle theft denied
        if( !veh->handle_potential_theft( who ) ) {
            act.set_to_null();
            return;
        }

        // Check if vehicle has a part here that can be opened
        opened_vehicle_part = veh->next_part_to_open( vp->part_index() );
        if( opened_vehicle_part >= 0 ) {
            // If player is inside vehicle, open the door/window/curtain
            const vehicle *player_veh = veh_pointer_or_null( here.veh_at( who.pos_bub() ) );
            const std::string part_name = veh->part( opened_vehicle_part ).name();
            bool outside = !player_veh || player_veh != veh;
            if( !outside ) {
                open_success = open_tile_result::OPEN_VEHICLE_SINGLE;
            } else {
                // Outside means we check if there's anything in that tile outside-openable.
                // If there is, we open everything on tile. This means opening a closed,
                // curtained door from outside is possible, but it will magically open the
                // curtains as well.
                int outside_openable = veh->next_part_to_open( vp->part_index(), true );
                if( outside_openable == -1 ) {
                    add_msg( m_info, _( "That %s can only be opened from the inside." ), part_name );
                    act.set_to_null();
                    return;
                } else {
                    open_success = open_tile_result::OPEN_VEHICLE_ALL;
                }
            }
        } else {
            // If there are any OPENABLE parts here, they must be already open or locked
            if( const std::optional<vpart_reference> openable_part = vp.part_with_feature( "OPENABLE",
                    true ); openable_part.has_value() ) {
                const std::string name = openable_part->info().name();
                if( vp->vehicle().part( openable_part->part_index() ).locked ) {
                    add_msg( m_info, _( "That %s is locked." ), name );
                } else {
                    add_msg( m_info, _( "That %s is already open." ), name );
                }
            }
            act.set_to_null();
            return;
        }
    } else {
        // Not a vehicle part, just a regular door
        bool could_open_door = here.open_door( player_character, openp,
                                               !here.is_outside( player_character.pos_bub() ), true );
        if( !could_open_door ) {
            const ter_str_id tid = here.ter( openp ).id();

            if( here.has_flag( ter_furn_flag::TFLAG_LOCKED, openp ) ) {
                add_msg( m_info, _( "The door is locked!" ) );
                act.set_to_null();
                return;
            } else if( tid.obj().close ) {
                // if the following message appears unexpectedly, the prior check was for t_door_o
                add_msg( m_info, _( "The door is already open." ) );
                act.set_to_null();
                return;
            }
            add_msg( m_info, _( "No door there." ) );
            act.set_to_null();
        }
        open_success = open_tile_result::OPEN_DOOR;
    }
}

void open_tile_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();

    const tripoint_bub_ms openp = *tile_location;

    if( open_success == open_tile_result::OPEN_FAIL ) {
        debugmsg( "invalid open_tile_activity_actor finish state" );
        act.set_to_null();
        return;
    }

    if( open_success == open_tile_result::OPEN_DOOR ) {
        who.add_msg_if_player( _( "You open the %s." ), here.name( openp ) );
        here.open_door( who, openp,
                        !here.is_outside( who.pos_bub() ) );
    } else if( optional_vpart_position vp = here.veh_at( *tile_location ) ) {
        vehicle *const veh = &vp->vehicle();
        const std::string part_name = veh->part( opened_vehicle_part ).name();

        switch( open_success ) {
            case open_tile_result::OPEN_VEHICLE_SINGLE: {
                who.add_msg_if_player( _( "You open the %1$s's %2$s." ), veh->name, part_name );
                veh->open( here, opened_vehicle_part );
                break;
            }
            case open_tile_result::OPEN_VEHICLE_ALL: {
                who.add_msg_if_player( _( "You open the %1$s's %2$s." ), veh->name, part_name );
                veh->open_all_at( here, opened_vehicle_part );
                break;
            }
            default:
                debugmsg( "invalid open_tile_activity_actor finish state" );
        }
    }
    act.set_to_null();
}

void open_tile_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "tile_location", tile_location );
    jsout.member( "open_success", open_success );
    jsout.member( "opened_vehicle_part", opened_vehicle_part );

    jsout.end_object();
}

std::unique_ptr<activity_actor> open_tile_activity_actor::deserialize( JsonValue &jsin )
{
    open_tile_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "tile_location", actor.tile_location );
    data.read( "open_success", actor.open_success );
    data.read( "opened_vehicle_part", actor.opened_vehicle_part );

    return actor.clone();
}

void close_tile_activity_actor::start( player_activity &act, Character &who )
{
    act.moves_total = 90; // TODO: Vary this? Based on strength, broken legs, and so on.
    map &here = get_map();

    const bool inside = !here.is_outside( who.pos_bub() );
    const tripoint_bub_ms closep = tile_location;

    if( doors::check_mon_blocking_door( who, here.get_abs( closep ) ) ) {
        act.set_to_null();
        return;
    }

    if( optional_vpart_position vp = here.veh_at( closep ) ) {
        // There is a vehicle part here; see if it has anything that can be closed
        vehicle *const veh = &vp->vehicle();
        const int vpart = vp->part_index();
        closed_vehicle_part = veh->next_part_to_close( vpart,
                              veh_pointer_or_null( here.veh_at( who.pos_bub() ) ) != veh );
        const int inside_closable = veh->next_part_to_close( vpart );
        const int openable = veh->next_part_to_open( vpart );
        if( closed_vehicle_part >= 0 ) {
            if( !veh->handle_potential_theft( get_avatar() ) ) {
                act.set_to_null();
                return;
            }
            if( veh->can_close( closed_vehicle_part, who ) ) {
                close_success = close_tile_result::CLOSE_VEHICLE;
                act.moves_left = act.moves_total;
                return;
            }
        } else if( inside_closable >= 0 ) {
            who.add_msg_if_player( m_info, _( "That %s can only be closed from the inside." ),
                                   veh->part( inside_closable ).name() );
        } else if( openable >= 0 ) {
            who.add_msg_if_player( m_info, _( "That %s is already closed." ),
                                   veh->part( openable ).name() );
        } else {
            who.add_msg_if_player( m_info, _( "You cannot close the %s." ), veh->part( vpart ).name() );
        }
        act.set_to_null();
        return;
    } else if( here.furn( closep ) == furn_f_crate_o ) {
        who.add_msg_if_player( m_info, _( "You'll need to construct a seal to close the crate!" ) );
        act.set_to_null();
        return;
    } else if( !here.close_door( closep, inside, true ) ) {
        if( here.close_door( closep, true, true ) ) {
            who.add_msg_if_player( m_info,
                                   _( "You cannot close the %s from outside.  You must be inside the building." ),
                                   here.name( closep ) );
        } else {
            who.add_msg_if_player( m_info, _( "You cannot close the %s." ), here.name( closep ) );
        }
        act.set_to_null();
        return;
    } else {
        map_stack items_in_way = here.i_at( closep );
        // Scoot up to 25 liters of items out of the way
        if( here.furn( closep ) != furn_f_safe_o && !items_in_way.empty() ) {
            const units::volume max_nudge = 25_liter;

            const auto toobig = std::find_if( items_in_way.begin(), items_in_way.end(),
            [&max_nudge]( const item & it ) {
                return it.volume() > max_nudge;
            } );
            if( toobig != items_in_way.end() ) {
                who.add_msg_if_player( m_info, _( "The %s is too big to just nudge out of the way." ),
                                       toobig->tname() );
                act.set_to_null();
                return;
            } else if( items_in_way.stored_volume() > max_nudge ) {
                who.add_msg_if_player( m_info, _( "There is too much stuff in the way." ) );
                act.set_to_null();
                return;
            }
            act.moves_total += std::min( items_in_way.stored_volume() / ( max_nudge / 50 ), 100 );
        }
        close_success = close_tile_result::CLOSE_DOOR;
    }

    act.moves_left = act.moves_total;
}

void close_tile_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms closep = tile_location;
    const bool inside = !here.is_outside( who.pos_bub() );
    map_stack items_in_way = here.i_at( closep );

    if( close_success == close_tile_result::CLOSE_FAIL ) {
        debugmsg( "invalid close_tile_activity_actor finish state" );
        act.set_to_null();
        return;
    }

    if( close_success == close_tile_result::CLOSE_VEHICLE ) {
        // vehicle might have moved since start(): close what's on the tile now, if anything
        const optional_vpart_position vp = here.veh_at( closep );
        if( !vp ) {
            act.set_to_null();
            return;
        }
        vehicle *const veh = &vp->vehicle();
        closed_vehicle_part = veh->next_part_to_close( vp->part_index(),
                              veh_pointer_or_null( here.veh_at( who.pos_bub() ) ) != veh );
        if( closed_vehicle_part < 0 ) {
            act.set_to_null();
            return;
        }
        who.add_msg_if_player( _( "You close the %1$s's %2$s." ), veh->name,
                               veh->part( closed_vehicle_part ).name() );
        // close vehicle part
        veh->close( here, closed_vehicle_part );
    } else if( close_success == close_tile_result::CLOSE_DOOR ) {

        const std::string door_name = here.obstacle_name( closep );
        who.add_msg_if_player( _( "You close the %s." ), door_name );
        here.close_door( closep, inside, false );
        // push items if necessary
        if( !items_in_way.empty() ) {
            who.add_msg_if_player( m_info, _( "You push the %s out of the way." ),
                                   items_in_way.size() == 1 ? items_in_way.only_item().tname() : _( "stuff" ) );

            if( here.has_flag( ter_furn_flag::TFLAG_NOITEM, closep ) ) {
                // Just plopping items back on their origin square will displace them to adjacent squares
                // since the door is closed now.
                for( item &elem : items_in_way ) {
                    here.add_item_or_charges( closep, elem );
                }
                here.i_clear( closep );
            }
        }
    }
    act.set_to_null();
}

void close_tile_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "tile_location", tile_location );
    jsout.member( "close_success", close_success );
    jsout.member( "closed_vehicle_part", closed_vehicle_part );

    jsout.end_object();
}

std::unique_ptr<activity_actor> close_tile_activity_actor::deserialize( JsonValue &jsin )
{
    close_tile_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "tile_location", actor.tile_location );
    data.read( "close_success", actor.close_success );
    data.read( "closed_vehicle_part", actor.closed_vehicle_part );

    return actor.clone();
}

void consume_activity_actor::start( player_activity &act, Character &guy )
{
    int moves = 0;
    auto will_eat = [this, &moves, &guy]( const item & it ) {
        ret_val<edible_rating> ret = guy.will_eat( it, guy.is_avatar() );
        if( !ret.success() ) {
            was_canceled = true;
            if( guy.is_avatar() ) {
                uistate.consume_uistate.clear();
            }
        } else {
            moves = to_moves<int>( guy.get_consume_time( it ) );
        }
    };

    if( consume_location ) {
        will_eat( *consume_location );
    } else if( !!consume_liquid ) {
        will_eat( *consume_liquid.get_item() );
    } else if( !consume_item.is_null() ) {
        will_eat( consume_item );
    } else {
        debugmsg( "Item/location to be consumed should not be null." );
        was_canceled = true;
    }

    act.moves_total = moves;
    act.moves_left = moves;
}

void consume_activity_actor::finish( player_activity &act, Character &who )
{
    // Prevent interruptions from this point onwards, so that e.g. pain from
    // injecting serum doesn't pop up messages about cancelling consuming (it's
    // too late; we've already consumed).
    act.interruptable = false;

    item_location consume_loc = consume_location;
    bool using_liquid_wrapper = !!consume_liquid;

    // food that changed hands, was claimed or serves no need is left uneaten
    if( !was_canceled && consume_loc && who.is_npc() && !who.as_npc()->may_eat_from( consume_loc ) ) {
        was_canceled = true;
    }
    if( !was_canceled ) {
        if( consume_loc ) {
            who.consume( consume_loc, /*force=*/true );
        } else if( !!consume_liquid ) {
            item *consume_liquid_item = consume_liquid.get_item();
            who.consume( *consume_liquid_item, /*force=*/true );
            if( consume_liquid_item->charges > 0 ) {
                liquid_handler::handle_liquid( consume_liquid );
            }
        } else if( !consume_item.is_null() ) {
            who.consume( consume_item, /*force=*/true );
        } else {
            debugmsg( "Item location/name to be consumed should not be null." );
        }
    } else if( !!consume_liquid ) {
        liquid_handler::handle_liquid( consume_liquid );
        return;
    }
    /*
    At this point, this consume_activity_actor may have been cancelled
    and a new activity (e.g. firstaid_activity_actor) assigned.
    */
    if( act.id() == ACT_CONSUME ) {
        // only set to null if there isn't a new activity
        act.set_to_null();
    }

    if( !who.is_avatar() ) {
        return;
    }
    if( act.id() == ACT_FIRSTAID && consume_loc ) {
        uistate.consume_uistate.consume_menu_selected_items = { consume_loc };
    }

    avatar &player_character = *who.as_avatar();
    if( !avatar_action::eat_here( player_character ) && reprompt_consume_menu ) {
        uistate.open_menu = []() {
            avatar_action::eat_or_use( get_avatar(),
                                       game_menus::inv::consume( uistate.consume_uistate.consume_menu_comestype ) );
        };
    }
}

void consume_activity_actor::canceled( player_activity &, Character &who )
{
    if( who.is_avatar() ) {
        uistate.consume_uistate.clear();
    }
}

void consume_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "consume_location", consume_location );
    jsout.member( "consume_item", consume_item );
    jsout.member( "canceled", was_canceled );
    jsout.member( "reprompt_consume_menu", reprompt_consume_menu );

    jsout.end_object();
}

std::unique_ptr<activity_actor> consume_activity_actor::deserialize( JsonValue &jsin )
{
    item_location null;
    consume_activity_actor actor( null );

    JsonObject data = jsin.get_object();

    data.read( "consume_location", actor.consume_location );
    data.read( "consume_item", actor.consume_item );
    data.read( "canceled", actor.was_canceled );
    if( data.has_member( "reprompt_consume_menu" ) ) {
        data.read( "reprompt_consume_menu", actor.reprompt_consume_menu );
    }
    //Remove obsolete reads after 0.J
    std::vector<int> obsolete_consume_menu_selections;
    std::vector < item_location > obsolete_cconsume_menu_selected_items;
    std::string obsolete_cconsume_menu_filter;
    activity_id obsolete_type;
    data.read( "consume_menu_selections", obsolete_consume_menu_selections );
    data.read( "consume_menu_selected_items", obsolete_cconsume_menu_selected_items );
    data.read( "consume_menu_filter", obsolete_cconsume_menu_filter );
    data.read( "type", obsolete_type );

    return actor.clone();
}

static item camp_meal_of( const basecamp &camp, const int kcal )
{
    nutrients portion;
    portion.calories = static_cast<int64_t>( kcal ) * 1000;
    return camp.make_fake_food( portion );
}

void camp_meal_activity_actor::start( player_activity &act, Character &who )
{
    const basecamp *bcp = overmap_buffer.find_camp( camp.xy() ).value_or( nullptr );
    if( bcp == nullptr || kcal <= 0 ) {
        act.set_to_null();
        return;
    }
    act.moves_total = to_moves<int>( who.get_consume_time( camp_meal_of( *bcp, kcal ) ) );
    act.moves_left = act.moves_total;
}

void camp_meal_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    basecamp *bcp = overmap_buffer.find_camp( camp.xy() ).value_or( nullptr );
    if( bcp == nullptr || !bcp->allowed_access_by( who ) ) {
        return;
    }
    // whether more food fits is asked again at the end, as for any meal
    if( who.is_npc() && !who.as_npc()->intake_fits( npc::need_goal_id::eat_food ) ) {
        return;
    }
    // refused meal satisfies nothing; NPC turns to its own food
    if( bcp->feed_workers( who, bcp->camp_food_supply( -kcal ), camp_meal::personal ) <= 0 &&
        who.is_npc() ) {
        who.as_npc()->refuse_camp_meal();
    }
}

void camp_meal_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "camp", camp );
    jsout.member( "kcal", kcal );
    jsout.end_object();
}

std::unique_ptr<activity_actor> camp_meal_activity_actor::deserialize( JsonValue &jsin )
{
    camp_meal_activity_actor actor( tripoint_abs_omt(), 0 );
    JsonObject data = jsin.get_object();
    data.read( "camp", actor.camp );
    data.read( "kcal", actor.kcal );
    return actor.clone();
}

void try_sleep_activity_actor::start( player_activity &act, Character &who )
{
    act.moves_total = to_moves<int>( duration );
    act.moves_left = act.moves_total;
    get_event_bus().send<event_type::character_attempt_to_fall_asleep>( who.getID() );
    who.set_movement_mode( move_mode_prone );
    who.add_msg_if_player( _( "You lie down preparing to fall asleep." ) );
}

void try_sleep_activity_actor::do_turn( player_activity &act, Character &who )
{
    if( who.has_effect( effect_sleep ) ) {
        return;
    }
    if( who.can_sleep() ) {
        who.fall_asleep(); // calls act.set_to_null()
        if( !who.has_effect( effect_sleep ) ) {
            // Character can potentially have immunity for 'effect_sleep'
            who.add_msg_if_player(
                _( "You feel you should've fallen asleep by now, but somehow you're still awake." ) );
        }
        return;
    }
    if( one_in( 1000 ) ) {
        who.add_msg_if_player( _( "You toss and turn…" ) );
    }
    if( calendar::once_every( 30_minutes ) ) {
        query_keep_trying( act, who );
    }
}

void try_sleep_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    if( !who.has_effect( effect_sleep ) ) {
        who.add_msg_if_player( _( "You try to sleep, but can't." ) );
    }
    who.set_movement_mode( move_mode_walk );
}

void try_sleep_activity_actor::canceled( player_activity &, Character &who )
{
    if( who.movement_mode_is( move_mode_prone ) ) {
        who.set_movement_mode( move_mode_walk );
    }
}

void try_sleep_activity_actor::query_keep_trying( player_activity &act, Character &who )
{
    if( disable_query || !who.is_avatar() ) {
        return;
    }

    uilist sleep_query;
    sleep_query.text = _( "You have trouble sleeping, keep trying?" );
    sleep_query.addentry( 1, true, 'S', _( "Stop trying to fall asleep and get up." ) );
    sleep_query.addentry( 2, true, 'c', _( "Continue trying to fall asleep." ) );
    sleep_query.addentry( 3, true, 'C',
                          _( "Continue trying to fall asleep and don't ask again." ) );
    sleep_query.query();
    switch( sleep_query.ret ) {
        case UILIST_CANCEL:
        case 1:
            act.set_to_null();
            who.set_movement_mode( move_mode_walk );
            break;
        case 3:
            disable_query = true;
            break;
        case 2:
        default:
            break;
    }
}

void try_sleep_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "disable_query", disable_query );
    jsout.member( "duration", duration );

    jsout.end_object();
}

std::unique_ptr<activity_actor> try_sleep_activity_actor::deserialize( JsonValue &jsin )
{
    try_sleep_activity_actor actor = try_sleep_activity_actor( 0_seconds );

    JsonObject data = jsin.get_object();

    data.read( "disable_query", actor.disable_query );
    data.read( "duration", actor.duration );

    return actor.clone();
}

time_duration safecracking_activity_actor::safecracking_time( const Character &who )
{
    time_duration cracking_time = 150_minutes;
    /** @EFFECT_DEVICES decreases time needed for safe cracking */
    cracking_time -= 20_minutes * ( who.get_skill_level( skill_traps ) - 3 ) ;
    /** @EFFECT_PER decreases time needed for safe cracking */
    cracking_time -= 10_minutes * ( who.get_per() - 8 );
    cracking_time = std::max( 30_minutes, cracking_time );

    if( !who.has_proficiency( proficiency_prof_safecracking ) ) {
        cracking_time *= 3;
    }

    return cracking_time;
}

void safecracking_activity_actor::start( player_activity &act, Character &who )
{
    time_duration cracking_time = safecracking_time( who );

    if( who.is_avatar() ) {
        add_msg( m_info, _( "You start cracking the safe." ) );
    } else { // who.is_npc
        // npcs can't crack safes yet, this is for when they are able to
        add_msg_if_player_sees( who, _( "%1$s starts cracking the safe." ), who.disp_name() );
    }

    add_msg_debug( debugmode::DF_ACT_SAFECRACKING, "safecracking time = %s",
                   to_string_writable( cracking_time ) );

    act.moves_total = to_moves<int>( cracking_time );
    act.moves_left = act.moves_total;
}

void safecracking_activity_actor::do_turn( player_activity &act, Character &who )
{
    bool can_crack = who.has_flag( json_flag_SAFECRACK_NO_TOOL );
    // short-circuit to avoid the more expensive iteration over items
    can_crack = can_crack || who.cache_has_item_with( flag_SAFECRACK );

    if( !can_crack ) {
        // We lost our cracking tool somehow, bail out.
        act.set_to_null();
        return;
    }

    if( calendar::once_every( 5_minutes ) ) {
        add_msg_debug( debugmode::DF_ACT_SAFECRACKING, "safecracking time left = %s",
                       to_string_writable( time_duration::from_moves( act.moves_left ) ) );
    }

    /* Split experience gain in 20 parts, each giving 5% of the total*/
    const int current_step =
        ( 100 * ( act.moves_total - act.moves_left ) / act.moves_total ) / 5;
    const int difference = current_step - exp_step ;
    if( difference > 0 ) {
        exp_step += difference;
        if( !who.has_proficiency( proficiency_prof_safecracking ) ) {
            who.practice_proficiency( proficiency_prof_safecracking, 3_minutes * difference );
            // player gained the proficiency mid-way through cracking
            if( who.has_proficiency( proficiency_prof_safecracking ) ) {
                int new_time = to_moves<int>( safecracking_time( who ) );
                act.moves_total = act.moves_total > new_time ? new_time : act.moves_total;
                act.moves_left = act.moves_left > new_time ? new_time : act.moves_left;
            }
        }

        const float skill_level = who.get_skill_level( skill_traps );
        who.practice( skill_traps, std::max( 1.0f,  skill_level / 2 ) );
        if( who.get_skill_level( skill_traps ) > skill_level ) {
            int new_time = to_moves<int>( safecracking_time( who ) );
            act.moves_total = act.moves_total > new_time ? new_time : act.moves_total;
            act.moves_left = act.moves_left > new_time ? new_time : act.moves_left;
        }
    }
}

void safecracking_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( m_good, _( "With a satisfying click, the lock on the safe opens!" ) );
    get_map().furn_set( safe, furn_f_safe_c );
    act.set_to_null();
}

void safecracking_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "safe", safe );
    jsout.member( "exp_step", exp_step );
    jsout.end_object();
}

std::unique_ptr<activity_actor> safecracking_activity_actor::deserialize( JsonValue &jsin )
{
    safecracking_activity_actor actor = safecracking_activity_actor( {} );

    JsonObject data = jsin.get_object();
    data.read( "safe", actor.safe );
    data.read( "exp_step", actor.exp_step );
    return actor.clone();
}

void unload_activity_actor::start( player_activity &act, Character & )
{
    act.moves_left = moves_total;
    act.moves_total = moves_total;
}

void unload_activity_actor::finish( player_activity &act, Character &who )
{
    // Need to copy `target` here because `::unload` is static and `this` might be invalidated
    // after `act.set_to_null()` has been called (so `this.target` might also be invalidated)
    item_location target_copy = target;
    act.set_to_null();
    unload( who, target_copy );
}

void unload_activity_actor::unload( Character &who, item_location &target )
{
    int qty = 0;
    item &it = *target.get_item();
    bool actually_unloaded = false;

    if( it.is_container() ) {
        contents_change_handler handler;
        bool changed = false;

        for( pocket_type ptype : {
                 pocket_type::CONTAINER,
                 pocket_type::MAGAZINE_WELL,
                 pocket_type::MAGAZINE
             } ) {

            for( item *contained : it.all_items_top( ptype, true ) ) {
                int old_charges = contained->charges;
                item_location contained_loc( target, contained );
                const bool consumed = who.add_or_drop_with_msg( contained_loc, true, &it, contained );
                if( consumed || contained->charges != old_charges ) {
                    changed = true;
                    handler.unseal_pocket_containing( item_location( target, contained ) );
                }
                // handle_liquid handles removal
                if( consumed && !contained->made_of( phase_id::LIQUID ) ) {
                    target.remove_item( *contained );
                }
            }

            if( changed ) {
                it.on_contents_changed();
                who.invalidate_weight_carried_cache();
                handler.handle_by( who );
                // Warning: the above call to `contents_change_handler::handle_by` will
                // call `Character::handle_contents_changed`, which might invalidate items
                // and item_locations. See description for `::handle_contents_changed`
                // in character.h .
                // Therefore, it is important that we don't use `target` or `it` after here.
                break;
            }
        }

        return;
    }

    std::vector<item_location> remove_contained;
    it.visit_contents(
    [&]( item_location contained ) {
        if( contained->ammo_type() == ammo_plutonium ) {
            contained->charges /= PLUTONIUM_CHARGES;
        }
        if( who.add_or_drop_with_msg( contained, true, &it, contained.get_item() ) ) {
            if( !contained->made_of_from_type( phase_id::LIQUID ) ) {
                qty += contained->charges;
                remove_contained.push_back( contained );
                actually_unloaded = true;
            } else {
                return VisitResponse::ABORT;
            }
        }

        return VisitResponse::SKIP;
    },
    target, {pocket_type::CONTAINER, pocket_type::MAGAZINE, pocket_type::MAGAZINE_WELL}
    );
    // remove the ammo leads in the belt
    for( item_location remove : remove_contained ) {
        target.remove_item( *remove );
        actually_unloaded = true;
    }

    // remove the belt linkage
    if( it.is_ammo_belt() ) {
        if( it.type->magazine->linkage ) {
            item link( *it.type->magazine->linkage, calendar::turn, qty );
            if( who.add_or_drop_with_msg( link, true ) ) {
                actually_unloaded = true;
            }
        }
        if( actually_unloaded ) {
            who.add_msg_if_player( _( "You disassemble your %s." ), it.tname() );
        }
    } else if( actually_unloaded ) {
        who.add_msg_if_player( _( "You unload your %s." ), it.tname() );
    }

    if( it.has_flag( flag_MAG_DESTROY ) && it.ammo_remaining( ) == 0 ) {
        target.remove_item();
    }

    who.recoil = MAX_RECOIL;
}

void unload_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves_total", moves_total );
    jsout.member( "target", target );

    jsout.end_object();
}

std::unique_ptr<activity_actor> unload_activity_actor::deserialize( JsonValue &jsin )
{
    unload_activity_actor actor = unload_activity_actor( 0, item_location::nowhere );

    JsonObject data = jsin.get_object();

    data.read( "moves_total", actor.moves_total );
    data.read( "target", actor.target );

    return actor.clone();
}

void fill_liquid_activity_actor::reprompt( player_activity &act, Character & )
{
    //act.set_to_null();
    if( source.source_item_was_new() ) {
        liquid_handler::handle_liquid( source, std::nullopt, dest_container_search_radius );
    }
}

void fill_liquid_activity_actor::do_turn( player_activity &act, Character &who )
{
    handle_liquid( who );
}

void fill_liquid_activity_actor::handle_liquid( Character &who )
{
    try {
        // 1. Gather the source item.
        if( !source.validate() ) {
            debugmsg( "liquid_wrapper invalid for fill_liquid_activity_actor::do_turn" );
            return;
        }

        item &liquid = *source.get_item();
        map &here = get_map();
        const tripoint_bub_ms source_pos = source.get_item_pos_bub(
                                               here );
        const liquid_source_type source_type = source.type;

        // we can't (currently) specify a charge amount for the pour_into functions
        // so make a copy of the liquid transferred and find how many charges were removed
        item liquid_copy = liquid;
        static const units::volume volume_per_second = units::from_liter( 4.0F / 6.0F );
        const int charges_per_second = std::max( 1, liquid.charges_per_volume( volume_per_second ) );
        const int charges_transferred = std::min( charges_per_second, liquid.charges );
        const int original_charges = liquid.charges;
        if( liquid.has_temperature() && units::to_joule_per_gram( liquid.specific_energy ) < 0 ) {
            liquid.set_item_temperature( std::max( get_weather().get_temperature( who.pos_bub() ),
                                                   temperatures::cold ) );
        }

        // 2. Transfer charges.

        const vehicle *veh = nullptr;
        size_t part;
        switch( destination.dest_opt ) {
            case liquid_dest::LD_VEH: {
                const optional_vpart_position vp = here.veh_at( destination.pos );
                if( vp ) {
                    std::function<bool ( const vehicle_part & )> match_vp = [&veh, &part]( const vehicle_part & pa ) {
                        return &veh->part( part ) != &pa;
                    };

                    const vpart_reference vpr( vp->vehicle(), destination.vp_index );
                    veh = &vp->vehicle();
                    if( source.type == liquid_source_type::VEHICLE &&
                        here.veh_at( *source.as_vehicle_part )->vehicle().fuel_left( here, liquid.typeId(),
                                ( veh ? match_vp : return_true<const vehicle_part &> ) ) <= 0 ) {
                        // there is no liquid to transfer at source, cancel activity
                        //act.set_to_null();
                        return;
                    }
                    who.pour_into( vpr, liquid_copy );

                } else {
                    throw std::runtime_error( "could not find target vehicle for liquid transfer" );
                }
                break;
            }
            case liquid_dest::LD_ITEM:
                who.pour_into( destination.item_loc, liquid_copy, true, true );
                break;
            case liquid_dest::LD_GROUND:
            case liquid_dest::LD_KEG:
                if( iexamine::has_keg( destination.pos ) ) {
                    iexamine::pour_into_keg( destination.pos, liquid_copy, false );
                } else {
                    here.add_item_or_charges( destination.pos, liquid_copy );
                    who.add_msg_if_player( _( "You pour %1$s onto the ground." ), liquid.tname() );
                    liquid_copy.charges = 0;
                }
                break;
        }

        const int removed_charges = original_charges - liquid_copy.charges;
        if( removed_charges == 0 ) {
            // Nothing has been transferred, target must be full.
            reprompt();
            return;
        }

        // successfully completing a liquid transfer uses all moves
        who.set_moves( 0 );

        // 3. Remove charges from source.

        switch( source_type ) {
            case liquid_source_type::VEHICLE: {
                vehicle &source_veh = here.veh_at( source_pos )->vehicle();

                const size_t vp_index = source.vp_index;
                const vehicle_part &pt = source_veh.part( vp_index );
                if( pt.is_leaking() && !pt.ammo_remaining() ) {
                    // leaky tank spilled while we were transferring; source liquid gone
                    //act.set_to_null();
                    return;
                }
                source_veh.drain( here, vp_index, removed_charges );
                liquid.charges -= removed_charges;
                // If there's no liquid left in this tank we're done, otherwise
                // we need to update our liquid serialization to reflect how
                // many charges are actually left for the next time we come
                // around this loop.
                if( !liquid.charges ) {
                    //act.set_to_null();
                }

                break;
            }
            case liquid_source_type::MAP_ITEM: {
                liquid.charges -= removed_charges;
                if( liquid.charges <= 0 ) {
                    source.standard_item.remove_item();
                    if( here.ter( source_pos )->has_examine( iexamine::gaspump ) ) {
                        add_msg( _( "With a clang and a shudder, the %s pump goes silent." ),
                                 liquid.type_name( 1 ) );
                    } else if( const furn_id &f = here.furn( source_pos ); f->has_examine( iexamine::fvat_full ) ) {
                        add_msg( _( "You squeeze the last drops of %s from the vat." ),
                                 liquid.type_name( 1 ) );
                        map_stack items_here = here.i_at( source_pos );
                        if( items_here.empty() ) {
                            if( f == furn_f_fvat_wood_full ) {
                                here.furn_set( source_pos, furn_f_fvat_wood_empty );
                            } else {
                                here.furn_set( source_pos, furn_f_fvat_empty );
                            }
                        }
                    } else if( f->has_examine( iexamine::compost_full ) ) {
                        add_msg( _( "You squeeze the last drops of %s from the tank." ),
                                 liquid.type_name( 1 ) );
                        map_stack items_here = here.i_at( source_pos );
                        if( items_here.empty() ) {
                            if( f == furn_f_compost_full ) {
                                here.furn_set( source_pos, furn_f_compost_empty );
                            }
                        }
                    }
                    //act.set_to_null();
                }
                break;
            }
            case liquid_source_type::INFINITE_MAP:
                // nothing, the liquid source is infinite
                break;
            case liquid_source_type::MONSTER:
                // liquid source charges handled in monexamine::milk_source
                liquid.charges -= removed_charges;
                if( liquid.charges == 0 ) {
                    //act.set_to_null();
                }
                break;
            case liquid_source_type::NEW_ITEM:
                liquid.charges -= removed_charges;
                if( liquid.charges == 0 ) {
                    //act.set_to_null();
                }
                break;
        }

        if( removed_charges < original_charges ) {
            // Transferred less than the available charges -> target must be full
            reprompt();
        }

    } catch( const std::runtime_error &err ) {
        debugmsg( "error in activity data: \"%s\"", err.what() );
        //act.set_to_null();
        return;
    }
}

void fill_liquid_activity_actor::finish( player_activity &, Character & )
{
    item_location &dest_loc = destination.item_loc;
    if( dest_loc != item_location::nowhere ) {
        if( ( ( destination.dest_opt == LD_ITEM &&
                dest_loc->is_watertight_container() ) || destination.dest_opt == LD_KEG ) ) {
            //dest_loc->unset_flag(flag_id(json_flag_FROM_FROZEN_LIQUID));
            if( dest_loc.where() == item_location::type::container ) {
                dest_loc.parent_item().on_contents_changed();
            }
            if( dest_loc->charges == 0 ) {
                dest_loc.remove_item();
            }
        }
    }
}

void fill_liquid_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "source", source );
    jsout.member( "destination", destination );

    jsout.end_object();
}

std::unique_ptr<activity_actor> fill_liquid_activity_actor::deserialize( JsonValue &jsin )
{
    fill_liquid_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "source", actor.source );
    data.read( "destination", actor.destination );

    return actor.clone();
}

craft_activity_actor::craft_activity_actor( item_location &it, const bool is_long ) :
    craft_item( it ), is_long( is_long )
{
    cached_crafting_speed = 0;
    cached_assistants = 0;
    cached_base_total_moves = 1;
    cached_cur_total_moves = 1;
    cached_workbench_multiplier = 0;
    use_cached_workbench_multiplier = false;
}

bool craft_activity_actor::check_if_craft_okay( item_location &craft_item, Character &crafter )
{
    item *craft = craft_item.get_item();

    // item_location::get_item() will return nullptr if the item is lost
    if( !craft || square_dist( craft_item.pos_abs(), crafter.pos_abs() ) > 1 ) {
        crafter.add_msg_player_or_npc(
            _( "You no longer have the in progress craft in your possession.  "
               "You stop crafting.  "
               "Reactivate the in progress craft to continue crafting." ),
            _( "<npcname> no longer has the in progress craft in their possession.  "
               "<npcname> stops crafting." ) );
        return false;
    }

    if( !craft->is_craft() ) {
        debugmsg( "ACT_CRAFT target '%s' is not a craft.  Aborting ACT_CRAFT.", craft->tname() );
        return false;
    }

    if( !cached_continuation_requirements ) {
        cached_continuation_requirements = craft->get_continue_reqs();
    }
    return crafter.can_continue_craft( *craft, *cached_continuation_requirements );
}

void craft_activity_actor::start( player_activity &act, Character &crafter )
{
    if( !check_if_craft_okay( craft_item, crafter ) ) {
        act.set_to_null();
    }
    activity_override = craft_item.get_item()->get_making().exertion_level();
    cached_crafting_speed = 0;
    cached_workbench_multiplier = 0;
    use_cached_workbench_multiplier = false;
    act.targets.clear();
    act.targets.push_back( craft_item );
}

void craft_activity_actor::do_turn( player_activity &act, Character &crafter )
{
    map &here = get_map();

    if( !check_if_craft_okay( craft_item, crafter ) ) {
        act.set_to_null();
        return;
    }

    // We already checked if this is nullptr above
    item &craft = *craft_item.get_item();

    const std::optional<tripoint_bub_ms> location = craft_item.where() == item_location::type::character
            ? std::optional<tripoint_bub_ms>() : std::optional<tripoint_bub_ms>( craft_item.pos_bub( here ) );
    const recipe &rec = craft.get_making();

    migrate_craft_step( crafter );

    mode_ = derive_mode();

    if( unattended_craft_step( act, crafter ) ) {
        return;
    }

    if( !use_cached_workbench_multiplier ) {
        cached_workbench_multiplier = crafter.workbench_crafting_speed_multiplier( craft, location );
        use_cached_workbench_multiplier = true;
    }
    const float crafting_speed = crafter.crafting_speed_multiplier( craft, location,
                                 use_cached_workbench_multiplier,
                                 cached_workbench_multiplier );
    const int assistants = crafter.available_assistant_count( craft.get_making() );

    if( crafting_speed <= 0.0f ) {
        craft.erase_var( "crafter" );
        crafter.cancel_activity();
        return;
    }

    // Book bonuses and tool speeds come from the nearby inventory, not the
    // crafter's proficiency, so they survive the per-5% proficiency invalidation.
    // batch_time still applies the live proficiency malus on top of this context,
    // so the move totals stay current without rebuilding it each step.
    if( !cost_ctx_ready ) {
        cached_cost_ctx = { crafter.book_bonuses_nearby(), compute_tool_speeds( rec, crafter ) };
        cost_ctx_ready = true;
    }

    if( cached_crafting_speed != crafting_speed || cached_assistants != assistants ) {
        cached_crafting_speed = crafting_speed;
        cached_assistants = assistants;
        // Base moves for batch size with no speed modifier or assistants
        // Must ensure >= 1 so we don't divide by 0;
        cached_base_total_moves = std::max( static_cast<int64_t>( 1 ),
                                            rec.batch_time( crafter, craft.get_making_batch_size(), 1.0f, 0,
                                                    cached_cost_ctx ) );
        // Current expected total moves, includes crafting speed modifiers and assistants
        cached_cur_total_moves = std::max( static_cast<int64_t>( 1 ),
                                           rec.batch_time( crafter, craft.get_making_batch_size(), crafting_speed,
                                                   assistants, cached_cost_ctx ) );
    }
    const double base_total_moves = cached_base_total_moves;
    const double cur_total_moves = cached_cur_total_moves;

    // item_counter represents the percent progress relative to the base batch time
    // stored precise to 5 decimal places ( e.g. 67.32 percent would be stored as 6732000 )
    const int old_counter = craft.item_counter;
    const int old_moves = crafter.get_moves();

    // Delta progress in moves adjusted for current crafting speed /
    //crafter.exertion_adjusted_move_multiplier( exertion_level() )
    int spent_moves = crafter.get_moves() * crafter.exertion_adjusted_move_multiplier(
                          exertion_level() );
    const double delta_progress = spent_moves * base_total_moves / cur_total_moves;
    // Current progress in moves
    const double current_progress = craft.item_counter * base_total_moves / 10000000.0 +
                                    delta_progress;
    // Current progress as a percent of base_total_moves to 2 decimal places
    craft.item_counter = std::round( current_progress / base_total_moves * 10000000.0 );
    crafter.set_moves( 0 );

    // This is to ensure we don't over count skill steps
    craft.item_counter = std::min( craft.item_counter, 10000000 );

    // Step transitions: accumulate work and advance through step boundaries.
    // Each closing step gets a final non-charged tool sweep before its index
    // is incremented; a missing tool rewinds the whole turn.
    int old_step = 0;
    double old_step_progress = 0.0;
    const auto rewind_turn = [&]() {
        if( rec.has_steps() ) {
            craft.set_current_step( old_step );
            craft.set_step_progress( old_step_progress );
        }
        craft.item_counter = old_counter;
        crafter.set_moves( old_moves );
        craft.erase_var( "crafter" );
        crafter.cancel_activity();
    };
    if( rec.has_steps() ) {
        old_step = craft.get_current_step();
        old_step_progress = craft.get_step_progress();
        craft.mod_step_progress( delta_progress );
        const int last_step_idx = static_cast<int>( rec.steps().size() ) - 1;
        while( craft.get_current_step() < last_step_idx ) {
            const double budget = rec.step_budget_moves( crafter,
                                  craft.get_current_step(), craft.get_making_batch_size(),
                                  cached_cost_ctx );
            if( craft.get_step_progress() < budget ) {
                break;
            }
            if( !crafter.verify_step_tools( craft, craft.get_current_step(),
                                            crafter.pos_bub(), PICKUP_RANGE, /*pin_to_map=*/false ) ) {
                rewind_turn();
                return;
            }
            craft.set_step_progress( craft.get_step_progress() - budget );
            craft.set_current_step( craft.get_current_step() + 1 );
        }
    }
    // Verify before debit so a rejected closure does not burn charges first.
    if( craft.item_counter >= 10000000 ) {
        const int closing_step = rec.has_steps()
                                 ? static_cast<int>( rec.steps().size() ) - 1 : 0;
        if( !crafter.verify_step_tools( craft, closing_step,
                                        crafter.pos_bub(), PICKUP_RANGE, /*pin_to_map=*/false ) ) {
            rewind_turn();
            return;
        }
    }

    // Check `character_resources` before charging tools, then apply the validated debit.
    if( !crafter.craft_consume_character_resources( craft, craft.item_counter, false ) ) {
        rewind_turn();
        return;
    }

    // Charge shortfall rewinds the turn before any skill gain.
    if( !crafter.craft_consume_step_tools( craft, &cached_cost_ctx ) ) {
        rewind_turn();
        return;
    }

    if( !crafter.craft_consume_character_resources( craft, craft.item_counter ) ) {
        rewind_turn();
        return;
    }

    // This nominal craft time is also how many practice ticks to perform
    // spread out evenly across the actual duration.
    const double total_practice_ticks = rec.time_to_craft_moves( crafter, {},
                                        recipe_time_flag::ignore_proficiencies ) / 100.0;

    const int ticks_per_practice = 10000000.0 / total_practice_ticks;
    int num_practice_ticks = craft.item_counter / ticks_per_practice -
                             old_counter / ticks_per_practice;
    bool level_up = false;
    if( num_practice_ticks > 0 ) {
        level_up |= crafter.craft_skill_gain( craft, num_practice_ticks );
    }
    // Proficiencies and tools are gained/consumed after every 5% progress
    int five_percent_steps = craft.item_counter / 500000 - old_counter / 500000;
    if( five_percent_steps > 0 ) {
        // Divide by 100 for seconds, 20 for 5%
        const time_duration pct_time = time_duration::from_seconds( base_total_moves / 2000 );
        level_up |= crafter.craft_proficiency_gain( craft, pct_time * five_percent_steps );
        // Invalidate the crafting time cache because proficiencies may have changed
        cached_crafting_speed = 0;
        // Also reset the multiplier
        use_cached_workbench_multiplier = false;
    }


    // if item_counter has reached 100% or more
    if( craft.item_counter >= 10000000 ) {
        if( rec.is_practice() && !is_long && craft.get_making_batch_size() == 1 ) {
            if( crafter.is_avatar() && query_yn( _( "Keep practicing until proficiency increases?" ) ) ) {
                is_long = true;
                *( crafter.last_craft ) = craft_command( &craft.get_making(), 1, is_long, &crafter, location );
            }
        }
        item craft_copy = craft;
        craft_item.remove_item();
        // We need to cache this before we cancel the activity else we risk Use After Free
        const bool will_continue = is_long;
        crafter.cancel_activity();
        crafter.complete_craft( craft_copy, location );
        if( will_continue ) {
            if( crafter.making_would_work( crafter.lastrecipe, craft_copy.get_making_batch_size() ) ) {
                crafter.last_craft->execute( location );
            }
        }
    } else {
        if( level_up && craft.get_making().is_practice() ) {
            if( crafter.is_avatar() ) {
                if( query_yn( _( "Your proficiency has increased.  Stop practicing?" ) ) ) {
                    crafter.cancel_activity();
                    return;
                }
            } else if( crafter.is_npc() ) {
                add_msg_if_player_sees( crafter, _( "%s stops practicing." ),
                                        crafter.disp_name( true ) );
                crafter.cancel_activity();
                return;
            }
        }

        if( craft.item_counter >= craft.get_next_failure_point() ) {
            bool destroy = craft.handle_craft_failure( crafter );
            // If the craft needs to be destroyed, do it and stop crafting.
            if( destroy ) {
                crafter.add_msg_player_or_npc( _( "There is nothing left of the %s to craft from." ),
                                               _( "There is nothing left of the %s <npcname> was crafting." ), craft.tname() );
                craft_item.remove_item();
                crafter.cancel_activity();
            }
        }
    }
}

void craft_activity_actor::migrate_craft_step( Character &crafter )
{
    const recipe &rec = craft_item->get_making();
    if( rec.has_steps() && craft_item->get_current_step() == 0 &&
        craft_item->get_step_progress() == 0.0 && craft_item->item_counter > 0 ) {
        // Need base_total_moves for conversion; compute it fresh here.
        const crafting_cost_context migration_ctx{ crafter.book_bonuses_nearby(),
                compute_tool_speeds( rec, crafter ) };
        const double migration_base = std::max( 1.0,
                                                static_cast<double>( rec.batch_time( crafter, craft_item->get_making_batch_size(), 1.0f, 0,
                                                        migration_ctx ) ) );
        double accumulated = craft_item->item_counter * migration_base / 10000000.0;
        for( size_t i = 0; i < rec.steps().size(); ++i ) {
            double budget = rec.step_budget_moves( crafter, i,
                                                   craft_item->get_making_batch_size(), migration_ctx );
            if( accumulated < budget || i == rec.steps().size() - 1 ) {
                craft_item->set_current_step( static_cast<int>( i ) );
                craft_item->set_step_progress( accumulated );
                break;
            }
            accumulated -= budget;
        }
    }
}

craft_activity_actor::mode craft_activity_actor::derive_mode() const
{
    const recipe &rec = craft_item->get_making();
    if( !rec.has_steps() ) {
        return mode::active;
    }
    const recipe_step &s = rec.steps()[craft_item->get_current_step()];
    if( s.attention != step_attention::unattended ) {
        return mode::active;
    }
    if( craft_item->get_passive_started_at() == calendar::before_time_starts ) {
        return mode::active;
    }
    const std::vector<attention_plan> &plans = craft_item->get_step_plans();
    const int idx = craft_item->get_current_step();
    if( idx >= static_cast<int>( plans.size() ) ) {
        return mode::waiting;
    }
    return plans[idx].choice == step_choice::do_wait ? mode::waiting : mode::active;
}

bool craft_activity_actor::unattended_craft_step( player_activity &act, Character &crafter )
{
    const recipe &rec = craft_item->get_making();
    if( !rec.has_steps() ) {
        return false;
    }
    if( rec.steps()[craft_item->get_current_step()].attention != step_attention::unattended ) {
        return false;
    }

    // Parked awaiting collection: stop the actor instead of re-stamping a
    // fresh passive entry.  The player collects via an explicit activate.
    if( craft_item->is_awaiting_collection() ) {
        act.set_to_null();
        crafter.set_moves( 0 );
        return true;
    }
    const std::vector<attention_plan> &plans = craft_item->get_step_plans();
    const int idx = craft_item->get_current_step();
    const attention_plan plan = idx < static_cast<int>( plans.size() ) ? plans[idx] :
                                attention_plan{};

    // Past-due wakeup (off-bubble drop or same-turn race): advance inline.
    if( craft_item->get_passive_started_at() != calendar::before_time_starts &&
        craft_item->get_ready_at() != calendar::before_time_starts &&
        calendar::turn >= craft_item->get_ready_at() ) {
        craft_actualize_scheduled( *craft_item, item_wakeup_kind::ready_check,
                                   calendar::turn, craft_item );
        return true;
    }

    if( craft_item->get_passive_started_at() == calendar::before_time_starts ) {
        // Unattended steps cannot draw resources from the crafter over time, so consume
        // the remaining character resource cost before the passive work begins.
        if( !crafter.craft_consume_character_resources( *craft_item, 10000000 ) ) {
            craft_item->erase_var( "crafter" );
            crafter.cancel_activity();
            return true;
        }

        craft_stamp_passive_entry( *craft_item, crafter, calendar::turn, craft_item );
        mode_ = derive_mode();
        // Back-dated entry can leave alarm and/or ready already due.
        // Alarm runs first; the alarm handler elides itself if ready
        // also fires same turn.
        if( craft_item->get_alarm_at() != calendar::before_time_starts &&
            calendar::turn >= craft_item->get_alarm_at() ) {
            craft_actualize_scheduled( *craft_item, item_wakeup_kind::alarm,
                                       calendar::turn, craft_item );
        }
        if( craft_item->get_ready_at() != calendar::before_time_starts &&
            calendar::turn >= craft_item->get_ready_at() ) {
            craft_actualize_scheduled( *craft_item, item_wakeup_kind::ready_check,
                                       calendar::turn, craft_item );
            return true;
        }
    }

    if( plan.choice == step_choice::do_wait ) {
        // Per-turn env check fast-path.  do_something / set_timer
        // rely on the periodic env_check wakeup at 1-minute cadence
        // since no actor runs for those modes.
        craft_actualize_scheduled( *craft_item, item_wakeup_kind::env_check,
                                   calendar::turn, craft_item );
        crafter.set_moves( 0 );
        return true;
    }
    // do_something / set_timer: end activity without backlog.
    act.set_to_null();
    crafter.set_moves( 0 );
    return true;
}

void craft_activity_actor::finish( player_activity &act, Character & )
{
    act.set_to_null();
}

void craft_activity_actor::canceled( player_activity &/*act*/, Character &/*who*/ )
{
    item *craft = craft_item.get_item();
    // item_location::get_item() will return nullptr if the item is lost
    if( !craft ) {
        return;
    }
    const recipe item_recipe = craft->get_making();
    // recipe items with no components and results/result_eocs can be safely removed
    if( item_recipe.result() == itype_id::NULL_ID() && item_recipe.result_eocs.empty() &&
        craft->components.empty() ) {
        craft_item.remove_item();
    }
}

std::string craft_activity_actor::get_progress_message( const player_activity & ) const
{
    if( !craft_item ) {
        //We have somehow lost the craft item.  This will be handled in do_turn in the check_if_craft_is_ok call.
        return "";
    }
    const item *it = craft_item.get_item();
    const recipe &making = it->get_making();
    if( making.has_steps() ) {
        int step_idx = it->get_current_step();
        step_idx = std::clamp( step_idx, 0,
                               static_cast<int>( making.steps().size() ) - 1 );
        const recipe_step &step = making.steps()[step_idx];
        return string_format( "%s - %s", it->tname(), step.name.translated() );
    }
    return it->tname();
}

float craft_activity_actor::exertion_level() const
{
    if( craft_item ) {
        const item *it = craft_item.get_item();
        if( it ) {
            const recipe &rec = it->get_making();
            if( rec.has_steps() ) {
                int step = it->get_current_step();
                step = std::clamp( step, 0,
                                   static_cast<int>( rec.steps().size() ) - 1 );
                return rec.steps()[step].exertion;
            }
        }
    }
    return activity_override;
}

void craft_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "craft_loc", craft_item );
    jsout.member( "long", is_long );
    jsout.member( "activity_override", activity_override );
    if( mode_ == mode::waiting ) {
        jsout.member( "mode", "waiting" );
    }

    jsout.end_object();
}

std::unique_ptr<activity_actor> craft_activity_actor::deserialize( JsonValue &jsin )
{
    JsonObject data = jsin.get_object();

    craft_activity_actor actor = craft_activity_actor();

    data.read( "craft_loc", actor.craft_item );
    data.read( "long", actor.is_long );
    data.read( "activity_override", actor.activity_override );
    std::string mode_str;
    if( data.read( "mode", mode_str ) && mode_str == "waiting" ) {
        actor.mode_ = mode::waiting;
    }

    return actor.clone();
}

std::unique_ptr<activity_actor> multi_craft_activity_actor::deserialize( JsonValue & )
{
    multi_craft_activity_actor actor;
    return actor.clone();
}

void workout_activity_actor::start( player_activity &act, Character &who )
{
    if( who.get_sleepiness() > sleepiness_levels::DEAD_TIRED ) {
        who.add_msg_if_player( _( "You are too tired to exercise." ) );
        act_id = activity_id::NULL_ID();
        act.set_to_null();
        return;
    }
    if( who.get_thirst() > 240 ) {
        who.add_msg_if_player( _( "You are too dehydrated to exercise." ) );
        act_id = activity_id::NULL_ID();
        act.set_to_null();
        return;
    }
    if( who.is_armed() ) {
        who.add_msg_if_player( _( "Empty your hands first." ) );
        act_id = activity_id::NULL_ID();
        act.set_to_null();
        return;
    }
    map &here = get_map();
    // free training requires all limbs intact, but specialized workout machines
    // train upper or lower parts of body only and may permit workout with
    // broken limbs as long as they are not involved by the machine
    bool hand_equipment = here.has_flag_furn( ter_furn_flag::TFLAG_WORKOUT_ARMS, location );
    bool leg_equipment = here.has_flag_furn( ter_furn_flag::TFLAG_WORKOUT_LEGS, location );

    if( hand_equipment && ( who.is_limb_broken( body_part_arm_l ) ||
                            who.is_limb_broken( body_part_arm_r ) ) ) {
        who.add_msg_if_player( _( "You cannot train here with a broken arm." ) );
        act_id = activity_id::NULL_ID();
        act.set_to_null();
        return;
    }
    if( leg_equipment && ( who.is_limb_broken( body_part_leg_l ) ||
                           who.is_limb_broken( body_part_leg_r ) ) ) {
        who.add_msg_if_player( _( "You cannot train here with a broken leg." ) );
        act_id = activity_id::NULL_ID();
        act.set_to_null();
        return;
    }
    if( !hand_equipment && !leg_equipment &&
        ( who.is_limb_broken( body_part_arm_l ) ||
          who.is_limb_broken( body_part_arm_r ) ||
          who.is_limb_broken( body_part_leg_l ) ||
          who.is_limb_broken( body_part_leg_r ) ) ) {
        who.add_msg_if_player( _( "You cannot train freely with a broken limb." ) );
        act_id = activity_id::NULL_ID();
        act.set_to_null();
        return;
    }
    uilist workout_query;
    workout_query.desc_enabled = true;
    workout_query.text =
        _( "Physical effort determines workout efficiency, but also rate of exhaustion." );
    workout_query.title = _( "Choose training intensity:" );
    workout_query.addentry_desc( 1, true, 'l', pgettext( "training intensity", "Light" ),
                                 _( "Light exercise comparable in intensity to walking, but more focused and methodical." ) );
    workout_query.addentry_desc( 2, true, 'm', pgettext( "training intensity", "Moderate" ),
                                 _( "Moderate exercise without excessive exertion, but with enough effort to break a sweat." ) );
    workout_query.addentry_desc( 3, true, 'a', pgettext( "training intensity", "Active" ),
                                 _( "Active exercise with full involvement.  Strenuous, but in a controlled manner." ) );
    workout_query.addentry_desc( 4, true, 'h', pgettext( "training intensity", "High" ),
                                 _( "High intensity exercise with maximum effort and full power.  Exhausting in the long run." ) );
    workout_query.query();
    switch( workout_query.ret ) {
        case UILIST_CANCEL:
            act.set_to_null();
            act_id = activity_id::NULL_ID();
            return;
        case 4:
            act_id = ACT_WORKOUT_HARD;
            intensity_modifier = 4;
            break;
        case 3:
            act_id = ACT_WORKOUT_ACTIVE;
            intensity_modifier = 3;
            break;
        case 2:
            act_id = ACT_WORKOUT_MODERATE;
            intensity_modifier = 2;
            break;
        case 1:
        default:
            act_id = ACT_WORKOUT_LIGHT;
            intensity_modifier = 1;
            break;
    }
    int length = 0;
    query_int( length, false, _( "Train for how long (minutes): " ) );
    if( length > 0 ) {
        duration = length * 1_minutes;
    } else {
        act_id = activity_id::NULL_ID();
        act.set_to_null();
        return;
    }
    act.moves_total = to_moves<int>( duration );
    act.moves_left = act.moves_total;
    if( who.male ) {
        sfx::play_activity_sound( "plmove", "sleepiness_m_med", sfx::get_heard_volume( location ) );
    } else {
        sfx::play_activity_sound( "plmove", "sleepiness_f_med", sfx::get_heard_volume( location ) );
    }
    who.add_msg_if_player( _( "You start your workout session." ) );
}

void workout_activity_actor::do_turn( player_activity &act, Character &who )
{
    if( who.get_sleepiness() > sleepiness_levels::DEAD_TIRED ) {
        who.add_msg_if_player( _( "You are exhausted so you finish your workout early." ) );
        act.set_to_null();
        return;
    }
    if( who.get_thirst() > 240 ) {
        who.add_msg_if_player( _( "You are dehydrated so you finish your workout early." ) );
        act.set_to_null();
        return;
    }
    if( !rest_mode && who.get_stamina() > who.get_stamina_max() / 3 ) {
        who.mod_stamina( -25 - intensity_modifier );
        if( one_in( 180 / intensity_modifier ) ) {
            who.mod_sleepiness( 1 );
            who.mod_thirst( 1 );
        }
        if( calendar::once_every( 16_minutes / intensity_modifier ) ) {
            //~ heavy breathing when exercising
            std::string huff = _( "yourself huffing and puffing!" );
            sounds::sound( location + tripoint::east, 2 * intensity_modifier, sounds::sound_t::speech, huff,
                           true );
        }
        // morale bonus kicks in gradually after 5 minutes of exercise
        if( calendar::once_every( 2_minutes ) &&
            ( ( elapsed + act.moves_total - act.moves_left ) * 1_turns / 100 ) > 5_minutes ) {
            who.add_morale( morale_feeling_good, intensity_modifier, 20, 6_hours, 30_minutes );
        }
        if( calendar::once_every( 2_minutes ) ) {
            add_msg_debug_if( who.is_avatar(), debugmode::DF_ACT_WORKOUT, who.activity_level_str() );
            add_msg_debug_if( who.is_avatar(), debugmode::DF_ACT_WORKOUT, act.id().c_str() );
        }
    } else if( !rest_mode ) {
        rest_mode = true;
        who.add_msg_if_player( _( "You catch your breath for few moments." ) );
    } else if( who.get_stamina() >= who.get_stamina_max() ) {
        rest_mode = false;
        who.add_msg_if_player( _( "You get back to your training." ) );
    }
}

void workout_activity_actor::finish( player_activity &act, Character &who )
{
    if( !query_keep_training( act, who ) ) {
        act.set_to_null();
        who.add_msg_if_player( _( "You finish your workout session." ) );
    }
}

void workout_activity_actor::canceled( player_activity &/*act*/, Character &/*who*/ )
{
    stop_time = calendar::turn;
}

bool workout_activity_actor::query_keep_training( player_activity &act, Character &who )
{
    if( disable_query || !who.is_avatar() ) {
        elapsed += act.moves_total - act.moves_left;
        act.moves_total = to_moves<int>( 60_minutes );
        act.moves_left = act.moves_total;
        return true;
    }
    int length = 0;
    uilist workout_query;
    workout_query.text = _( "You have finished your training cycle, keep training?" );
    workout_query.addentry( 1, true, 'S', _( "Stop training." ) );
    workout_query.addentry( 2, true, 'c', _( "Continue training." ) );
    workout_query.addentry( 3, true, 'C', _( "Continue training and don't ask again." ) );
    workout_query.query();
    switch( workout_query.ret ) {
        case UILIST_CANCEL:
        case 1:
            act_id = activity_id::NULL_ID();
            act.set_to_null();
            return false;
        case 3:
            disable_query = true;
            elapsed += act.moves_total - act.moves_left;
            act.moves_total = to_moves<int>( 60_minutes );
            act.moves_left = act.moves_total;
            return true;
        case 2:
        default:
            query_int( length, false, _( "Train for how long (minutes): " ) );
            elapsed += act.moves_total - act.moves_left;
            duration = 0_minutes;
            if( length > 0 ) {
                duration = length * 1_minutes;
            }
            act.moves_total = to_moves<int>( duration );
            act.moves_left = act.moves_total;
            return true;
    }
}

void workout_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "disable_query", disable_query );
    jsout.member( "act_id", act_id );
    jsout.member( "duration", duration );
    jsout.member( "location", location );
    jsout.member( "stop_time", stop_time );
    jsout.member( "elapsed", elapsed );
    jsout.member( "intensity_modifier", intensity_modifier );
    jsout.member( "rest_mode", rest_mode );

    jsout.end_object();
}

std::unique_ptr<activity_actor> workout_activity_actor::deserialize( JsonValue &jsin )
{
    workout_activity_actor actor{ tripoint_bub_ms::invalid };

    JsonObject data = jsin.get_object();

    data.read( "disable_query", actor.disable_query );
    data.read( "act_id", actor.act_id );
    data.read( "duration", actor.duration );
    data.read( "location", actor.location );
    data.read( "stop_time", actor.stop_time );
    data.read( "elapsed", actor.elapsed );
    data.read( "intensity_modifier", actor.intensity_modifier );
    data.read( "rest_mode", actor.rest_mode );

    return actor.clone();
}

// TODO: Display costs in the multidrop menu
static void debug_drop_list( const std::vector<drop_or_stash_item_info> &items )
{
    if( !debug_mode ) {
        return;
    }

    std::string res( "Items ordered to drop:\n" );
    for( const drop_or_stash_item_info &it : items ) {
        const item_location &loc = it.loc();
        if( !loc ) {
            // some items could have been destroyed by e.g. monster attack
            continue;
        }
        res += string_format( "Drop %d %s\n", it.count(), loc->display_name( it.count() ) );
    }
    popup( res, PF_GET_KEY );
}

static bool is_bulk_unload( const item_location &lhs, const item_location &rhs )
{
    if( lhs.where() == item_location::type::container &&
        rhs.where() == item_location::type::container && lhs.parent_item() == rhs.parent_item() ) {
        return true;
    }
    return false;
}

// Return a list of items to be dropped by the given item-dropping activity in the current turn.
static std::list<item> obtain_activity_items( std::vector<drop_or_stash_item_info> &items,
        contents_change_handler &handler, Character &who, bool &bulk_unload )
{
    std::list<item> res;

    debug_drop_list( items );

    auto it = items.begin();
    for( ; it != items.end(); ++it ) {
        item_location loc = it->loc();
        if( !loc ) {
            // some items could have been destroyed by e.g. monster attack
            continue;
        }

        int consumed_moves;
        if( !bulk_unload ) {
            // Cost to take an item from a container or map
            consumed_moves = loc.obtain_cost( who, it->count() );
        } else {
            // Pure cost to handling item excluding overhead.
            consumed_moves = std::max( who.item_handling_cost( *loc, true, 0, it->count(), true ), 1 );
        }
        if( !who.is_npc() && who.get_moves() <= 0 && consumed_moves > 0 ) {
            break;
        }

        // Check if next is bulk unload before moving item.
        auto it_next = std::next( it );
        if( it_next != items.end() && it_next->loc() ) {
            bulk_unload = is_bulk_unload( loc, it_next->loc() );
        }

        who.mod_moves( -consumed_moves );

        // If item is inside another (container/pocket), unseal it, and update encumbrance
        if( loc.has_parent() ) {
            // Save parent items to be handled when finishing or canceling activity,
            // in case there are still other items to drop from the same container.
            // This assumes that an item and any of its parents/ancestors are not
            // dropped at the same time.
            handler.unseal_pocket_containing( loc );
        } else {
            // when parent's encumbrance cannot be marked as dirty,
            // mark character's encumbrance as dirty instead (correctness over performance)
            who.set_check_encumbrance( true );
        }

        // Take off the item or remove it from where it's been
        if( loc.where_recursive() == item_location::type::map ||
            loc.where_recursive() == item_location::type::vehicle ) {
            item copy( *loc );
            if( loc->count_by_charges() && loc->count() > it->count() ) {
                copy.charges -= it->count();
            }
            loc.remove_item();
            res.push_back( copy );
        } else if( who.is_worn( *loc ) ) {
            who.takeoff( loc, &res );
        } else if( loc->count_by_charges() ) {
            res.push_back( who.reduce_charges( &*loc, it->count() ) );
        } else {
            res.push_back( who.i_rem( &*loc ) );
        }
    }

    // Remove handled items from activity
    items.erase( items.begin(), it );
    return res;
}

void drop_or_stash_item_info::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "loc", _loc );
    jsout.member( "count", _count );
    jsout.end_object();
}

void drop_or_stash_item_info::deserialize( const JsonObject &jsobj )
{
    jsobj.read( "loc", _loc );
    jsobj.read( "count", _count );
}

void drop_activity_actor::do_turn( player_activity &, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms pos = placement + who.pos_bub();
    put_into_vehicle_or_drop( who, item_drop_reason::deliberate,
                              obtain_activity_items( items, handler, who, current_bulk_unload ),
                              &here, pos, force_ground );
    // Cancel activity if items is empty. Otherwise, we modified in place and we will continue
    // to resolve the drop next turn. This is different from the pickup logic which creates
    // a brand new activity every turn and cancels the old activity
    if( items.empty() ) {
        who.cancel_activity();
    }
}

void drop_activity_actor::canceled( player_activity &, Character &who )
{
    handler.handle_by( who );
}

void drop_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "items", items );
    jsout.member( "unhandled_containers", handler );
    jsout.member( "placement", placement );
    jsout.member( "force_ground", force_ground );
    jsout.member( "current_bulk_unload", current_bulk_unload );
    jsout.end_object();
}

std::unique_ptr<activity_actor> drop_activity_actor::deserialize( JsonValue &jsin )
{
    drop_activity_actor actor;

    JsonObject jsobj = jsin.get_object();
    jsobj.read( "items", actor.items );
    jsobj.read( "unhandled_containers", actor.handler );
    jsobj.read( "placement", actor.placement );
    jsobj.read( "force_ground", actor.force_ground );
    jsobj.read( "current_bulk_unload", actor.current_bulk_unload );

    return actor.clone();
}

void harvest_activity_actor::start( player_activity &act, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms pos = here.get_bub( target );

    if( here.has_furn( pos ) ) {
        const furn_id &furn = here.furn( pos );

        if( furn->has_examine( iexamine::harvest_furn ) ) {
            // TODO: Should be generified as a harvest field
            if( furn->has_flag( ter_furn_flag::TFLAG_HARVEST_REQ_CUT1 ) && who.max_quality( qual_CUT ) < 1 ) {
                if( !auto_forage ) {
                    who.add_msg_if_player( m_info,
                                           _( "You'll need a cutting tool to harvest this." ) );
                }
                act.set_to_null();
                return;
            }
            exam_furn = true;
        } else if( furn->has_examine( iexamine::harvest_furn_nectar ) )  {
            exam_furn = true;
            nectar = true;
        }
    }

    const harvest_id harvest = here.get_harvest( pos );
    if( harvest.is_null() || harvest->empty() ) {
        if( !auto_forage ) {
            who.add_msg_if_player( m_info,
                                   _( "Nothing can be harvested from this plant in the current season." ) );
        }

        if( who.manual_examine ) {
            iexamine::none( who, pos );
        }

        act.set_to_null();
        return;
    }

    const time_duration forage_time = rng( 5_seconds, 15_seconds );
    add_msg_debug( debugmode::DF_ACT_HARVEST, "harvest time: %s", to_string_writable( forage_time ) );
    act.moves_total = to_moves<int>( forage_time );
    act.moves_left = act.moves_total;
}

void harvest_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();

    map &here = get_map();
    const tripoint_bub_ms pos = here.get_bub( target );

    // If nothing can be harvested, neither can nectar
    // Incredibly low priority TODO: Allow separating nectar seasons
    if( nectar && iexamine_helper::drink_nectar( who ) ) {
        return;
    }

    const float survival_skill = who.get_skill_level( skill_survival );
    bool got_anything = false;
    for( const harvest_entry &entry : here.get_harvest( pos ).obj() ) {
        const float min_num = entry.scale_num.first * survival_skill + entry.base_num.first;
        const float max_num = entry.scale_num.second * survival_skill + entry.base_num.second;
        const int roll = std::min<int>( entry.max, std::round( rng_float( min_num, max_num ) ) );
        got_anything = roll > 0;
        for( int i = 0; i < roll; i++ ) {
            iexamine_helper::handle_harvest( who, itype_id( entry.drop ), false );
        }
    }

    if( !got_anything ) {
        who.add_msg_if_player( m_bad, _( "You couldn't harvest anything." ) );
        who.add_msg_if_npc( m_bad, _( "<npcname> couldn't harvest anything." ) );
    }

    if( exam_furn ) {
        here.furn_set( pos, furn_str_id::NULL_ID() );
    } else {
        here.ter_set( pos, here.get_ter_transforms_into( pos ) );
    }

    iexamine::practice_survival_while_foraging( who );
}

void harvest_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "target_abs", target );
    jsout.member( "exam_furn", exam_furn );
    jsout.member( "nectar", nectar );
    jsout.member( "auto_forage", auto_forage );
    jsout.end_object();
}

std::unique_ptr<activity_actor> harvest_activity_actor::deserialize( JsonValue &jsin )
{
    harvest_activity_actor actor{ tripoint_abs_ms::invalid };

    JsonObject jsobj = jsin.get_object();
    if( jsobj.has_member( "target_abs" ) ) {
        jsobj.read( "target_abs", actor.target );
    } else {
        // save without target_abs holds a bubble position, read on the map loaded at its origin
        tripoint_bub_ms legacy_target = tripoint_bub_ms::invalid;
        if( jsobj.read( "target", legacy_target ) ) {
            actor.target = get_map().get_abs( legacy_target );
        }
    }
    jsobj.read( "exam_furn", actor.exam_furn );
    jsobj.read( "nectar", actor.nectar );
    jsobj.read( "auto_forage", actor.auto_forage );
    return actor.clone();
}

void plant_seed_activity_actor::start( player_activity &act, Character & )
{
    act.moves_left = to_moves<int>( plant_duration );
}
void plant_seed_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    tripoint_bub_ms examp = here.get_bub( plant_location );
    const itype_id seed_id = seed_type;
    std::list<item> used_seed;
    // Planning picked an instance and passed only its type, so the filter has to be
    // reapplied where the seed is actually taken
    if( item::count_by_charges( seed_id ) ) {
        used_seed = who.use_charges( seed_id, 1, craft_reservation::usable_by_automation );
    } else {
        used_seed = who.use_amount( seed_id, 1, craft_reservation::usable_by_automation );
    }
    if( !used_seed.empty() ) {
        used_seed.front().set_age( 0_turns );
        if( used_seed.front().has_var( "activity_var" ) ) {
            used_seed.front().erase_var( "activity_var" );
        }
        used_seed.front().set_flag( json_flag_HIDDEN_ITEM );
        here.add_item_or_charges( examp, used_seed.front() );
        if( here.has_flag_furn( seed_id->seed->required_terrain_flag, examp ) &&
            here.furn( examp )->plant != nullptr ) {
            here.furn_set( examp, here.furn( examp )->plant->transform );
        } else if( seed_id->seed->required_terrain_flag == ter_furn_flag::TFLAG_PLANTABLE ) {
            if( here.ter( examp ).id() == ter_t_greenhouse_tilled ) {
                here.set( examp, ter_t_greenhouse, furn_f_plant_seed );
            } else {
                here.set( examp, ter_t_dirt, furn_f_plant_seed );
            }
        } else {
            here.furn_set( examp, furn_f_plant_seed );
        }
        who.add_msg_player_or_npc( _( "You plant some %s." ), _( "<npcname> plants some %s." ),
                                   item::nname( seed_id ) );
    }
    act.set_to_null();
}

void plant_seed_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "plant_location", plant_location );
    jsout.member( "seed_type", seed_type );
    jsout.member( "plant_duration", plant_duration );
    jsout.end_object();
}

std::unique_ptr<activity_actor> plant_seed_activity_actor::deserialize( JsonValue &jsin )
{
    plant_seed_activity_actor actor;

    JsonObject jsobj = jsin.get_object();
    jsobj.read( "plant_location", actor.plant_location );
    jsobj.read( "seed_type", actor.seed_type );
    jsobj.read( "plant_duration", actor.plant_duration );
    return actor.clone();
}

static void stash_on_pet( const std::list<item> &items, monster &pet, Character &who )
{
    units::volume remaining_volume = pet.storage_item->get_volume_capacity() - pet.get_carried_volume();
    units::mass remaining_weight = pet.weight_capacity() - pet.get_carried_weight();
    map &here = get_map();

    for( const item &it : items ) {
        if( it.volume() > remaining_volume ) {
            add_msg( m_bad, _( "%1$s did not fit and fell to the %2$s." ), it.display_name(),
                     here.name( pet.pos_bub() ) );
            here.add_item_or_charges( pet.pos_bub(), it );
        } else if( it.weight() > remaining_weight ) {
            add_msg( m_bad, _( "%1$s is too heavy and fell to the %2$s." ), it.display_name(),
                     here.name( pet.pos_bub() ) );
            here.add_item_or_charges( pet.pos_bub(), it );
        } else {
            pet.add_item( it );
            remaining_volume -= it.volume();
            remaining_weight -= it.weight();
        }
        // TODO: if NPCs can have pets or move items onto pets
        // Create a new temporary, handle pickup ownership on it, immediately throw away the temporary??
        item( it ).handle_pickup_ownership( who );
    }
}

void stash_activity_actor::do_turn( player_activity &, Character &who )
{
    const tripoint_bub_ms pos = placement + who.pos_bub();

    monster *pet = get_creature_tracker().creature_at<monster>( pos );
    if( pet != nullptr && pet->has_effect( effect_pet ) ) {
        stash_on_pet( obtain_activity_items( items, handler, who, current_bulk_unload ),
                      *pet, who );
        if( items.empty() ) {
            who.cancel_activity();
        }
    } else {
        who.add_msg_if_player( _( "The pet has moved somewhere else." ) );
        who.cancel_activity();
    }
}

void stash_activity_actor::canceled( player_activity &, Character &who )
{
    handler.handle_by( who );
}

void stash_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "items", items );
    jsout.member( "unhandled_containers", handler );
    jsout.member( "placement", placement );
    jsout.member( "current_bulk_unload", current_bulk_unload );
    jsout.end_object();
}

std::unique_ptr<activity_actor> stash_activity_actor::deserialize( JsonValue &jsin )
{
    stash_activity_actor actor;

    JsonObject jsobj = jsin.get_object();
    jsobj.read( "items", actor.items );
    jsobj.read( "unhandled_containers", actor.handler );
    jsobj.read( "placement", actor.placement );
    jsobj.read( "current_bulk_unload", actor.current_bulk_unload );

    return actor.clone();
}

void disable_activity_actor::start( player_activity &act, Character &/*who*/ )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
    monster &critter = *get_creature_tracker().creature_at<monster>( target );
    critter.add_effect( effect_worked_on, 1_turns );
}

void disable_activity_actor::do_turn( player_activity &, Character &who )
{
    monster *const mon_ptr = get_creature_tracker().creature_at<monster>( target );
    if( !mon_ptr ) {
        who.add_msg_if_player( _( "The robot has moved somewhere else." ) );
        who.cancel_activity();
        return;
    }

    monster &critter = *mon_ptr;
    if( !can_disable_or_reprogram( critter ) ) {
        // I think recovery from stunned is the only reason this could happen
        who.add_msg_if_player( _( "The %s recovers before you can finish." ), critter.name() );
        who.cancel_activity();
        return;
    }

    critter.add_effect( effect_worked_on, 1_turns );
}

void disable_activity_actor::finish( player_activity &act, Character &/*who*/ )
{
    map &here = get_map();

    // Should never be null as we just checked in do_turn
    monster &critter = *get_creature_tracker().creature_at<monster>( target );

    if( reprogram ) {
        if( critter.has_effect( effect_docile ) ) {
            critter.remove_effect( effect_docile );
            if( one_in( 3 ) ) {
                add_msg( _( "The %s hovers momentarily as it surveys the area." ),
                         critter.name() );
            }
        } else {
            critter.add_effect( effect_docile, 1_turns, true );
            if( one_in( 3 ) ) {
                add_msg( _( "The %s lets out a whirring noise and starts to follow you." ),
                         critter.name() );
            }
        }
    } else {
        here.add_item_or_charges( target, critter.to_item() );
        if( !critter.has_flag( mon_flag_INTERIOR_AMMO ) ) {
            for( std::pair<const itype_id, int> &ammodef : critter.ammo ) {
                if( ammodef.second > 0 ) {
                    here.spawn_item( target.xy(), ammodef.first, 1, ammodef.second, calendar::turn );
                }
            }
        }
        g->remove_zombie( critter );
    }

    act.set_to_null();
}

bool disable_activity_actor::can_disable_or_reprogram( const monster &monster )
{
    if( get_avatar().get_knowledge_level( skill_electronics ) + get_avatar().get_knowledge_level(
            skill_mechanics ) <= 0 ) {
        return false;
    }

    return ( ( monster.friendly != 0 || monster.has_effect( effect_sensor_stun ) ) &&
             !monster.has_flag( mon_flag_RIDEABLE_MECH ) &&
             !( monster.has_flag( mon_flag_PAY_BOT ) && monster.has_effect( effect_paid ) ) ) &&
           ( !monster.type->revert_to_itype.is_empty() ) &&
           ( get_avatar().has_identified( itype_robofac_yrax_trifacet_deactivation_manual ) ||
             monster.type->id != mon_yrax_trifacet );
}

int disable_activity_actor::get_disable_turns()
{
    const float elec_skill = get_avatar().get_skill_level( skill_electronics );
    const float mech_skill = get_avatar().get_skill_level( skill_mechanics );
    const float time_scale = std::max( elec_skill + mech_skill, 1.0f );
    return 2000 / time_scale;
}

void disable_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "target", target );
    jsout.member( "reprogram", reprogram );
    jsout.member( "moves_total", moves_total );
    jsout.end_object();
}

std::unique_ptr<activity_actor> disable_activity_actor::deserialize( JsonValue &jsin )
{
    disable_activity_actor actor = disable_activity_actor();

    JsonObject data = jsin.get_object();

    data.read( "target", actor.target );
    data.read( "reprogram", actor.reprogram );
    data.read( "moves_total", actor.moves_total );

    return actor.clone();
}

void robot_control_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void robot_control_activity_actor::do_turn( player_activity &act, Character &who )
{
    if( !controlled_monster_temp_id ) {
        debugmsg( "No monster assigned in ACT_ROBOT_CONTROL" );
        act.set_to_null();
        return;
    }
    const shared_ptr_fast<monster> z = get_creature_tracker().from_temporary_id(
                                           *controlled_monster_temp_id );

    if( !z || !iuse::robotcontrol_can_target( who, *z ) ) {
        who.add_msg_if_player( _( "Target lost.  IFF override failed." ) );
        act.set_to_null();
        return;
    }

    // TODO: Add some kind of chance of getting the target's attention
}

void robot_control_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();

    if( !controlled_monster_temp_id ) {
        debugmsg( "No monster assigned in ACT_ROBOT_CONTROL" );
        return;
    }

    shared_ptr_fast<monster> z = get_creature_tracker().from_temporary_id(
                                     *controlled_monster_temp_id );
    controlled_monster_temp_id.reset();

    if( !z || !iuse::robotcontrol_can_target( who, *z ) ) {
        who.add_msg_if_player( _( "Target lost.  IFF override failed." ) );
        return;
    }

    who.add_msg_if_player( _( "You unleash your override attack on the %s." ), z->name() );

    /** @EFFECT_INT increases chance of successful robot reprogramming, vs difficulty */
    /** @EFFECT_COMPUTER increases chance of successful robot reprogramming, vs difficulty */
    const float computer_skill = who.get_skill_level( skill_computer );
    const float randomized_skill = rng( 2, who.get_int() ) + computer_skill;
    float success = computer_skill - 3 * z->type->get_total_difficulty() / randomized_skill;
    if( z->has_flag( mon_flag_RIDEABLE_MECH ) ) {
        success = randomized_skill - rng( 1, 11 );
    }
    // rideable mechs are not hostile, they have no AI, they do not resist control as much.
    if( success >= 0 ) {
        who.add_msg_if_player( _( "You successfully override the %s's IFF protocols!" ),
                               z->name() );
        z->friendly = -1;
        if( z->has_flag( mon_flag_RIDEABLE_MECH ) ) {
            z->add_effect( effect_pet, 1_turns, true );
        }
    } else if( success >= -2 ) {
        //A near success
        who.add_msg_if_player( _( "The %s short circuits as you attempt to reprogram it!" ), z->name() );
        //damage it a little
        z->apply_damage( &who, bodypart_id( "torso" ), rng( 1, 10 ) );
        if( z->is_dead() ) {
            who.practice( skill_computer, 10 );
            // Do not do the other effects if the robot died
            return;
        }
        if( one_in( 3 ) ) {
            who.add_msg_if_player( _( "…and turns friendly!" ) );
            //did the robot became friendly permanently?
            if( one_in( 3 ) ) {
                //it did
                z->friendly = -1;
            } else {
                // it didn't
                z->friendly = rng( 5, 40 );
            }
        }
    } else {
        who.add_msg_if_player( _( "…but the robot refuses to acknowledge you as an ally!" ) );
    }
    who.practice( skill_computer, 10 );
}

void robot_control_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "controlled_monster_temp_id", controlled_monster_temp_id );
    jsout.end_object();
}

std::unique_ptr<activity_actor> robot_control_activity_actor::deserialize( JsonValue &jsin )
{
    robot_control_activity_actor actor;

    JsonObject data = jsin.get_object();
    data.read( "controlled_monster_temp_id", actor.controlled_monster_temp_id );

    return actor.clone();
}

void move_furniture_on_vehicle_activity_actor::start( player_activity &act, Character &who )
{
    map &here = get_map();
    furn_str_id furn( here.veh_at( who.pos_bub() +
                                   who.grab_point )->part_with_feature( "FURNITURE_TIEDOWN",
                                           true )->part().get_base().get_var( "tied_down_furniture" ) );
    if( !furn.is_valid() ) {
        debugmsg( "Tried dragging invalid furniture %s", furn.str() );
        act.set_to_null();
        return;
    }
    int moves = 50;
    if( furn->move_str_req > who.get_arm_str() ) {
        moves = std::max<int>( 3000, furn->move_str_req * 10 + std::pow( furn->move_str_req, 2.0 ) * 10 );
    }
    act.moves_left = moves;
    act.moves_total = moves;
}

bool move_furniture_on_vehicle_activity_actor::can_move_furn_on_veh_to( map &here,
        const tripoint_bub_ms &dest ) const
{
    if( !here.passable( dest ) ) {
        return false;
    }

    if( get_creature_tracker().creature_at<npc>( dest ) != nullptr ||
        get_creature_tracker().creature_at<monster>( dest ) != nullptr ) {
        return false;
    }

    if( here.veh_at( dest ) && !here.veh_at( dest )->can_load_furniture() ) {
        return false;
    }

    if( !g->can_move_furniture( dest, dp ) ) {
        return false;
    }

    return true;
}

static void transfer_furniture( vpart_position &from, vpart_position &to )
{
    vehicle_part &from_part = from.part_with_feature( "FURNITURE_TIEDOWN", true )->part();
    vehicle_part &to_part = to.part_with_feature( "FURNITURE_TIEDOWN", true )->part();
    item from_base( from_part.get_base() );
    item to_base( to_part.get_base() );
    std::string furn = from_base.get_var( "tied_down_furniture" );
    from_base.remove_var( "tied_down_furniture" );
    to_base.set_var( "tied_down_furniture", furn );
    from_part.set_base( std::move( from_base ) );
    to_part.set_base( std::move( to_base ) );
}

static void stop_grab( Character &who )
{
    if( avatar *a = dynamic_cast<avatar *>( &who ) ) {
        a->grab( object_type::NONE );
    } else {
        debugmsg( "who in grabbing is not an avatar??" );
    }
}

bool move_furniture_on_vehicle_activity_actor::move_furniture( Character &who ) const
{
    map &here = get_map();
    tripoint_bub_ms pos = who.pos_bub() + who.grab_point;

    std::optional<vpart_position> vp = here.veh_at( pos );
    if( !vp.has_value() || !vp->has_loaded_furniture() ) {
        add_msg( m_warning, _( "The grabbed furniture has been lost." ) );
        return true;
    }

    tripoint_bub_ms dest = pos + dp;
    if( !can_move_furn_on_veh_to( here, dest ) ) {
        add_msg( m_warning, _( "Can't drag to there." ) );
        return true;
    }

    bool pulling = dp.xy() == -who.grab_point.xy();
    bool pushing = dp.xy() == who.grab_point.xy();
    bool shifting = !pushing && !pulling;

    std::optional<vpart_position> vp_dest = here.veh_at( dest );
    if( vp_dest ) {
        transfer_furniture( *vp, *vp_dest );
    } else {
        vp->part_with_feature( "FURNITURE_TIEDOWN", true )->part().unload_furniture( here, dest );
        if( avatar *a = dynamic_cast<avatar *>( &who ) ) {
            a->grab( object_type::FURNITURE, who.grab_point );
        }
    }
    if( shifting ) {
        tripoint_rel_ms d_sum = who.grab_point + dp;
        if( std::abs( d_sum.x() ) < 2 && std::abs( d_sum.y() ) < 2 ) {
            who.grab_point = d_sum;
        } else {
            stop_grab( who );
        }
        return true;
    }
    return false;
}

void move_furniture_on_vehicle_activity_actor::finish( player_activity &act, Character &who )
{
    if( !move_furniture( who ) ) {
        g->walk_move( who.pos_bub() + dp, via_ramp, true );
    }
    act.set_to_null();
}

void move_furniture_on_vehicle_activity_actor::canceled( player_activity &, Character & )
{
    add_msg( m_warning, _( "You let go of the grabbed object." ) );
    get_avatar().grab( object_type::NONE );
}

void move_furniture_on_vehicle_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "dp", dp );
    jsout.member( "via_ramp", via_ramp );
    jsout.end_object();
}

std::unique_ptr<activity_actor> move_furniture_on_vehicle_activity_actor::deserialize(
    JsonValue &jsin )
{
    move_furniture_on_vehicle_activity_actor actor( tripoint_rel_ms::zero, false );

    JsonObject data = jsin.get_object();

    data.read( "dp", actor.dp );
    data.read( "via_ramp", actor.via_ramp );

    return actor.clone();
}

void move_furniture_activity_actor::start( player_activity &act, Character & )
{
    int moves = g->grabbed_furn_move_time( dp );
    act.moves_left = moves;
    act.moves_total = moves;
}

void move_furniture_activity_actor::finish( player_activity &act, Character &who )
{
    if( !g->grabbed_furn_move( dp ) ) {
        g->walk_move( who.pos_bub() + dp, via_ramp, true );
    }
    act.set_to_null();
}

void move_furniture_activity_actor::canceled( player_activity &, Character & )
{
    add_msg( m_warning, _( "You let go of the grabbed object." ) );
    get_avatar().grab( object_type::NONE );
}

void move_furniture_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "dp", dp );
    jsout.member( "via_ramp", via_ramp );
    jsout.end_object();
}

std::unique_ptr<activity_actor> move_furniture_activity_actor::deserialize( JsonValue &jsin )
{
    move_furniture_activity_actor actor = move_furniture_activity_actor( tripoint_rel_ms::zero, false );

    JsonObject data = jsin.get_object();

    data.read( "dp", actor.dp );
    data.read( "via_ramp", actor.via_ramp );

    return actor.clone();
}

static int item_move_cost( Character &who, item_location &item, bool bulk_cost )
{
    if( !bulk_cost ) {
        // Cost to take an item from a container or map
        const int obtain_cost = item.obtain_cost( who );
        // Cost to move an item to a container, vehicle or the ground
        const int move_cost = Pickup::cost_to_move_item( who, *item );
        return obtain_cost + move_cost;
    } else {
        // Pure cost to handling item excluding overhead.
        return std::max( who.item_handling_cost( *item, true, 0, -1, true ), 1 );
    }
}

static bool is_bulk_load( const item_location &lhs, const item_location &rhs )
{
    if( lhs.where() == rhs.where() && lhs->stacks_with( *rhs ) ) {
        switch( lhs.where() ) {
            case item_location::type::container:
                return lhs.parent_item() == rhs.parent_item();
                break;
            case item_location::type::map:
            case item_location::type::vehicle:
                return lhs.pos_abs() == rhs.pos_abs();
                break;
            default:
                break;
        }
    }
    return false;
}

void insert_item_activity_actor::start( player_activity &act, Character &who )
{
    if( items.empty() ) {
        debugmsg( "ACT_INSERT_ITEM was passed an empty list" );
        act.set_to_null();
    }

    all_pockets_rigid = holster->all_pockets_rigid();

    const int total_moves = item_move_cost( who, items.front().first, false );
    act.moves_left = total_moves;
    act.moves_total = total_moves;
}

static ret_val<void> try_insert( item_location &holster, drop_location &holstered_item,
                                 int *charges_added, Character *carrier, bool allow_fill_charge_item_nested )
{
    item &it = *holstered_item.first;
    ret_val<void> ret = ret_val<void>::make_failure( _( "item can't be stored there" ) );

    if( holster.get_item()->has_flag( json_flag_NO_RELOAD ) ) {
        return ret_val<void>::make_failure( _( "destination can't be reloaded" ) );
    }

    if( charges_added == nullptr ) {
        if( it.is_bucket_nonempty() ) {
            debugmsg( "ACT_INSERT_ITEM tried to stash a spillable container without spilling its contents first" );
            return ret_val<void>::make_failure( _( "item would spill" ) );
        }
        ret = holster->can_contain_directly( it );
        if( !ret.success() ) {
            return ret;
        }
        ret = holster.parents_can_contain_recursive( &it );
        if( !ret.success() ) {
            if( carrier != nullptr && carrier->is_avatar() && query_yn(
                    _( "The parent container does not have enough space to fit more items.  Would you like to first wield %s to fit more?" ),
                    holster->tname() )
                &&
                // wield the container
                carrier->wield( *holster.get_item() ) ) {
                holster = carrier->get_wielded_item();

                // and recheck if parent can hold (there should be no parent)
                ret = holster.parents_can_contain_recursive( &it );

            }
        }
        if( !ret.success() ) {
            return ret;
        }

        return holster->put_in( it, pocket_type::CONTAINER, /*unseal_pockets=*/true, carrier );
    }

    ret = holster->can_contain_partial_directly( it );
    if( !ret.success() ) {
        return ret;
    }
    ret_val<int> max_parent_charges = holster.max_charges_by_parent_recursive( it );
    if( !max_parent_charges.success() ) {
        return ret_val<void>::make_failure( max_parent_charges.str() );
    } else if( carrier != nullptr && carrier->is_avatar() &&
               max_parent_charges.value() < holstered_item.second ) {
        // if you cannot fit all items because parent container is too small
        if( query_yn(
                _( "The parent container does not have enough space to fit more than %i %s.  Would you like to first wield %s to fit more?" ),
                max_parent_charges.value(), it.tname( max_parent_charges.value() ), holster->tname() )
            &&
            // wield the container
            carrier->wield( *holster.get_item() ) ) {
            holster = carrier->get_wielded_item();

            // and recalc max_parent_charges
            max_parent_charges = holster.max_charges_by_parent_recursive( it );
        }
    }
    int charges_to_insert = std::min( holstered_item.second, max_parent_charges.value() );
    *charges_added = holster->fill_with( it, charges_to_insert, /*unseal_pockets=*/true,
                                         /*allow_sealed=*/true, /*ignore_settings*/true, /*into_bottom*/true, /*allow_nested*/allow_fill_charge_item_nested,
                                         carrier );
    if( *charges_added <= 0 ) {
        return ret_val<void>::make_failure( _( "item can't be stored there" ) );
    }

    return ret;
}

void insert_item_activity_actor::finish( player_activity &act, Character &who )
{
    bool success = false;
    bool bulk_load = false;
    Character *carrier = holster.carrier();
    drop_location &holstered_item = items.front();
    if( holstered_item.first ) {
        success = true;
        item &it = *holstered_item.first;
        // Check if next is bulk load before moving item.
        auto itr = std::next( items.begin() );
        if( itr != items.end() && itr->first ) {
            bulk_load = is_bulk_load( holstered_item.first, itr->first );
        }
        ret_val<void> ret = ret_val<void>::make_failure( _( "item can't be stored there" ) );

        if( !it.count_by_charges() ) {
            ret = try_insert( holster, holstered_item, nullptr, carrier, false );

            if( ret.success() ) {
                //~ %1$s: item to put in the container, %2$s: container to put item in
                who.add_msg_if_player( string_format( _( "You put your %1$s into the %2$s." ),
                                                      holstered_item.first->display_name(), holster->type->nname( 1 ) ) );
                handler.add_unsealed( holster );
                handler.unseal_pocket_containing( holstered_item.first );
                holstered_item.first.remove_item();
            }
        } else {
            int charges_added = 0;
            ret = try_insert( holster, holstered_item, &charges_added, carrier,
                              allow_fill_count_by_charge_item_nested );

            if( ret.success() ) {
                item copy( it );
                copy.charges = charges_added;
                //~ %1$s: item to put in the container, %2$s: container to put item in
                who.add_msg_if_player( string_format( _( "You put your %1$s into the %2$s." ),
                                                      copy.display_name(), holster->type->nname( 1 ) ) );
                handler.add_unsealed( holster );
                handler.unseal_pocket_containing( holstered_item.first );
                it.charges -= charges_added;
                if( it.charges == 0 ) {
                    holstered_item.first.remove_item();
                }
            }
        }

        if( !ret.success() ) {
            success = false;
            std::string error = ret.str().empty() ?
                                //~ %1$s: item we failed to put in the container, %2$s: container to put item in
                                string_format( _( "Could not put %1$s into %2$s." ),
                                               it.tname(), holster->tname() ) :
                                //~ %1$s: item we failed to put in the container, %2$s: container to put item in, %3$s: reason it failed
                                string_format( _( "Could not put %1$s into %2$s, %3$s." ),
                                               it.tname(), holster->tname(), ret.str() );
            who.add_msg_if_player( error );
        }
    } else {
        // item was lost, so just go to next item
        success = true;
    }

    drop_locations items_remain;
    if( who.is_avatar() && reopen_menu && !success ) {
        items_remain.insert( items_remain.end(), items.begin(), items.end() );
    }

    items.pop_front();
    if( success ) {
        // The post-insertion holster: recovering capacity can wield the container and
        // rebind it.  May be map-backed, which is what reaches a container on the ground.
        craft_relocated( holster );
    }
    if( items.empty() || !success || items.front().first == item_location::nowhere ) {
        holster.make_active();
        handler.handle_by( who );
        act.set_to_null();
        if( !items_remain.empty() ) {
            g->insert_item( items_remain );
        }
        return;
    }

    // Restart the activity
    const int total_moves = item_move_cost( who, items.front().first, bulk_load );
    act.moves_left = total_moves;
    act.moves_total = total_moves;
}

void insert_item_activity_actor::canceled( player_activity &/*act*/, Character &who )
{
    handler.handle_by( who );
}

void insert_item_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "holster", holster );
    jsout.member( "items", items );
    jsout.member( "handler", handler );
    jsout.member( "all_pockets_rigid", all_pockets_rigid );
    jsout.member( "reopen_menu", reopen_menu );
    jsout.member( "allow_fill_charge_item_nested", allow_fill_count_by_charge_item_nested );

    jsout.end_object();
}

std::unique_ptr<activity_actor> insert_item_activity_actor::deserialize( JsonValue &jsin )
{
    insert_item_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "holster", actor.holster );
    data.read( "items", actor.items );
    data.read( "handler", actor.handler );
    data.read( "all_pockets_rigid", actor.all_pockets_rigid );
    data.read( "reopen_menu", actor.reopen_menu );
    data.read( "allow_fill_charge_item_nested", actor.allow_fill_count_by_charge_item_nested );

    return actor.clone();
}

reload_activity_actor::reload_activity_actor( item::reload_option &&opt, int extra_moves )
{
    moves_total = opt.moves() + extra_moves;
    quantity = opt.qty();
    pocket_index = opt.pocket_index;
    target_loc = std::move( opt.target );
    ammo_loc = std::move( opt.ammo );
    seconds_per_round = opt.qty() ? std::min( 1, moves_total / quantity ) : 0;
    ammo_id = ammo_loc->type->id;
}

bool reload_activity_actor::can_reload() const
{
    if( quantity <= 0 ) {
        debugmsg( "invalid arguments to ACT_RELOAD" );
        return false;
    }

    if( !target_loc ) {
        return false;
    }

    if( !ammo_loc ) {
        return false;
    }

    return true;
}

void reload_activity_actor::start( player_activity &act, Character &/*who*/ )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void reload_activity_actor::reload_msg( Character &who, bool finished )
{
    // Item may have been dropped from inventory between turns (e.g. pocket
    // overflow after the reload increased its size); the location is then
    // stale and dereferencing it would crash.
    if( !target_loc ) {
        return;
    }
    item &reloadable = *target_loc;
    const std::string reloadable_name = reloadable.tname();

    const int qty = finished ? quantity : already_loaded;
    const std::string ammo_name = ammo_id->nname( qty );

    const bool ammo_uses_speedloader = ammo_id->has_flag( flag_SPEEDLOADER );
    const bool ammo_uses_speedloader_clip = ammo_id->has_flag( flag_SPEEDLOADER_CLIP );

    if( reloadable.is_gun() ) {
        if( reloadable.has_flag( flag_RELOAD_ONE ) && !ammo_uses_speedloader &&
            !ammo_uses_speedloader_clip ) {

            add_msg( m_neutral, _( "You insert %dx %s into the %s." ), qty, ammo_name, reloadable_name );
        }
        make_reload_sound( who, reloadable );
    } else if( reloadable.is_watertight_container() ) {
        add_msg( m_neutral, _( "You refill the %s." ), reloadable_name );
    } else {
        add_msg( m_neutral, _( "You reload the %1$s with %2$s." ), reloadable_name, ammo_name );
    }
}

void reload_activity_actor::reload( player_activity &act, Character &who, int load_qty )
{
    if( load_qty == 0 ) {
        return;
    }

    if( !can_reload() ) {
        act.set_to_null();
        return;
    }

    map &here = get_map();

    item &reloadable = *target_loc;
    item &ammo = *ammo_loc;

    int qty = load_qty ? load_qty : quantity;

    const std::string reloadable_name = reloadable.tname();
    const bool ammo_is_filthy = ammo.is_filthy();

    if( !reloadable.reload( who, ammo_loc, qty, pocket_index ) ) {
        return;
    }

    if( ammo_is_filthy ) {
        reloadable.set_flag( flag_FILTHY );
    }

    if( reloadable.get_var( "dirt", 0 ) > 7800 ) {
        add_msg( m_neutral, _( "You manage to loosen some debris and make your %s somewhat operational." ),
                 reloadable_name );
        reloadable.set_var( "dirt", ( reloadable.get_var( "dirt", 0 ) - rng( 790, 2750 ) ) );
    }

    who.recoil = MAX_RECOIL;

    item_location loc = target_loc;
    // Reload may have caused the item to increase in size more than the pocket/location can contain.
    // We want to avoid this because items will be deleted on a save/load.
    if( loc.check_parent_capacity_recursive() ) {
        return;
    }

    // Attempt to put item in another pocket before prompting
    item_location new_loc = who.try_add( reloadable, nullptr, nullptr, false );
    if( new_loc != item_location::nowhere ) {
        // try_add copied the old item, so remove it now.
        loc.remove_item();
        target_loc = new_loc;
        return;
    }

    // Build prompt
    uilist reload_query;
    const bool wield_check = who.can_wield( reloadable ).success();
    reload_query.text = string_format( _( "The %s no longer fits in your inventory" ),
                                       reloadable_name );
    if( who.has_wield_conflicts( reloadable ) ) {
        reload_query.addentry( 1, wield_check, 'w',
                               _( "Dispose of %s and wield %s" ), who.get_wielded_item()->display_name(),
                               reloadable_name );
    } else {
        reload_query.addentry( 1, wield_check, 'w', _( "Wield %s" ), reloadable_name );
    }
    reload_query.addentry( 2, true, 'd', _( "Drop %s" ), reloadable_name );
    reload_query.query();

    switch( reload_query.ret ) {
        case 1:
            // This case is only reachable if wield_check is true

            who.wield( target_loc );
            add_msg( m_neutral, _( "The %s no longer fits in your inventory so you wield it instead." ),
                     reloadable_name );
            target_loc = who.used_weapon();
            break;
        case 2:
        default:
            // In player inventory and player is wielding something.
            if( loc.carrier() ) {
                loc.carrier()->add_msg_if_player( m_neutral,
                                                  _( "The %s no longer fits in your inventory so you drop it instead." ),
                                                  reloadable_name );
            }
            target_loc = here.add_item_or_charges_ret_loc( loc.pos_bub( here ), reloadable );
            loc.remove_item();
            break;
    }

}

void reload_activity_actor::do_turn( player_activity &act, Character &who )
{
    if( seconds_per_round != 0
        && already_loaded < quantity
        && ( act.moves_left / 100 ) % seconds_per_round == 0 ) {
        reload( act, who );
        already_loaded++;
    }
}

void reload_activity_actor::make_reload_sound( Character &who, item &reloadable )
{
    if( reloadable.type->gun->reload_noise_volume > 0 ) {
        sfx::play_variant_sound( "reload", reloadable.typeId().str(),
                                 sfx::get_heard_volume( who.pos_bub() ) );
        sounds::ambient_sound( who.pos_bub(), reloadable.type->gun->reload_noise_volume,
                               sounds::sound_t::activity, reloadable.type->gun->reload_noise.translated() );
    }
}

void reload_activity_actor::finish( player_activity &act, Character &who )
{
    reload( act, who, quantity - already_loaded );
    already_loaded += quantity - already_loaded;
    reload_msg( who, true );
    act.set_to_null();

    // Auto-chain sibling wells so the player is not prompted once per well.
    // Inventory only - map items were not part of the player's original pick
    // and walking them can surface debugmsgs on unrelated nearby items.
    if( !target_loc || !target_loc->uses_firing_requirements() ) {
        return;
    }
    const std::vector<item_location> candidates =
        who.find_ammo( *target_loc, /*empty=*/false, /*radius=*/ -1 );
    if( candidates.empty() ) {
        return;
    }
    int chain_pocket = -1;
    item_location chain_ammo;
    int idx = 0;
    for( const item_pocket *p : target_loc->get_pockets( []( const item_pocket & ) {
    return true;
} ) ) {
        if( p->is_type( pocket_type::MAGAZINE_WELL ) && p->magazine_current() == nullptr ) {
            item_location match;
            for( const item_location &cand : candidates ) {
                if( p->can_reload_with( *cand, true ) ) {
                    if( match ) {
                        match = item_location();
                        break;
                    }
                    match = cand;
                }
            }
            if( match ) {
                chain_pocket = idx;
                chain_ammo = match;
                break;
            }
        }
        ++idx;
    }
    if( !chain_ammo || chain_pocket < 0 ) {
        return;
    }
    const int extra_moves = target_loc->get_var( "dirt", 0 ) > 7800 ? 2500 : 0;
    item::reload_option chain_opt( &who, target_loc, chain_ammo, chain_pocket );
    who.assign_activity( reload_activity_actor( std::move( chain_opt ), extra_moves ) );
}

void reload_activity_actor::canceled( player_activity &act, Character &who )
{
    who.recoil = MAX_RECOIL;
    act.moves_total = 0;
    act.moves_left = 0;
    reload_msg( who );
}

void reload_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves_total", moves_total );
    jsout.member( "qty", quantity );
    jsout.member( "pocket_index", pocket_index );
    jsout.member( "target_loc", target_loc );
    jsout.member( "ammo_loc", ammo_loc );
    jsout.member( "seconds_per_round", seconds_per_round );
    jsout.member( "already_loaded", already_loaded );

    jsout.end_object();
}

std::unique_ptr<activity_actor> reload_activity_actor::deserialize( JsonValue &jsin )
{
    reload_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "moves_total", actor.moves_total );
    data.read( "qty", actor.quantity );
    // Saves missing the key route through the first-compatible-well path.
    // TODO(multimag): backwards-compat default; remove after a stable release.
    actor.pocket_index = -1;
    data.read( "pocket_index", actor.pocket_index );
    data.read( "target_loc", actor.target_loc );
    data.read( "ammo_loc", actor.ammo_loc );
    data.read( "seconds_per_round", actor.seconds_per_round );
    data.read( "already_loaded", actor.already_loaded );
    if( actor.ammo_loc ) {
        actor.ammo_id = actor.ammo_loc->type->id;
    }

    return actor.clone();
}

void milk_activity_actor::start( player_activity &act, Character &/*who*/ )
{
    act.moves_total = total_moves;
    act.moves_left = total_moves;
    next_unit_move = calendar::turn + time_duration::from_moves( moves_per_unit );
}

void milk_activity_actor::do_turn( player_activity &act, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms source_pos = here.get_bub( monster_coords );
    monster *source_mon = get_creature_tracker().creature_at<monster>( source_pos );
    if( source_mon == nullptr ) {
        // We might end up here if the creature dies while being milked
        who.add_msg_if_player( m_bad, _( "The udders slip out of your hands." ) );
        act.set_to_null();
        return;
    }

    if( target.dest_opt != LD_NULL ) { // Backward compatibility check 2025-04-29.
        if( calendar::turn >= next_unit_move ) {
            // Add one since we've included that in next_unit_move.
            int units = to_moves<int>( calendar::turn - next_unit_move ) / moves_per_unit + 1;
            next_unit_move += time_duration::from_moves( moves_per_unit );

            auto milked_item = source_mon->ammo.find( source_mon->type->starting_ammo.begin()->first );
            units = std::min( units, milked_item->second );
            item milk( milked_item->first, calendar::turn, units );
            milk.set_item_temperature( units::from_celsius( 38.6 ) );

            if( liquid_handler::handle_liquid( milk, target, nullptr, 1, nullptr, nullptr, -1,
                                               source_mon, true ) ) {
                milked_item->second--;
                if( milked_item->second == 0 ) {
                    who.add_msg_if_player( _( "The %s's udders run dry." ), source_mon->get_name() );
                }
            }
        }
    }
}

void milk_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    map &here = get_map();
    const tripoint_bub_ms source_pos = here.get_bub( monster_coords );
    monster *source_mon = get_creature_tracker().creature_at<monster>( source_pos );
    if( source_mon == nullptr ) {
        debugmsg( "could not find source creature for liquid transfer" );
        return;
    }
    auto milked_item = source_mon->ammo.find( source_mon->type->starting_ammo.begin()->first );
    if( milked_item == source_mon->ammo.end() ) {
        debugmsg( "animal has no milkable ammo type" );
        return;
    }
    if( milked_item->second <= 0 ) {
        debugmsg( "started milking but udders are now empty before milking finishes" );
        return;
    }
    item milk( milked_item->first, calendar::turn, milked_item->second );
    milk.set_item_temperature( units::from_celsius( 38.6 ) );
    if( liquid_handler::handle_liquid( milk, target, nullptr, 1, nullptr, nullptr, -1,
                                       source_mon ) ) {
        milked_item->second = 0;
        if( milk.charges > 0 ) {
            milked_item->second = milk.charges;
        } else {
            who.add_msg_if_player( _( "The %s's udders run dry." ), source_mon->get_name() );
        }
    }
    // if the monster was not manually tied up, but needed to be fixed in place temporarily then
    // remove that now.
    if( milking_tie ) {
        source_mon->remove_effect( effect_tied );
    }
}

void milk_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "total_moves", total_moves );
    jsout.member( "monster_coords", monster_coords );
    jsout.member( "milking_tie", milking_tie );
    jsout.member( "targer_dest_opt", static_cast<int>( target.dest_opt ) );

    switch( target.dest_opt ) {
        case LD_ITEM:
            jsout.member( "target_item_loc", target.item_loc );
            break;

        case LD_KEG:
            jsout.member( "target_pos", target.pos );
            break;

        case LD_NULL:
        case LD_CONSUME:
        case LD_GROUND:
        case LD_VEH:
            break;
    }
    jsout.member( "moves_per_unit", moves_per_unit );
    jsout.member( "next_unit_move", next_unit_move );

    jsout.end_object();
}

std::unique_ptr<activity_actor> milk_activity_actor::deserialize( JsonValue &jsin )
{
    milk_activity_actor actor;
    JsonObject data = jsin.get_object();

    data.read( "moves_total", actor.total_moves );
    data.read( "monster_coords", actor.monster_coords );
    // Backward compatibility introduced 2025-04-29.
    // When removing it, there's no need for the 'if' check.
    if( data.read( "milking_tie", actor.milking_tie ) ) {
        int temp;
        data.read( "target_dest_opt", temp );
        actor.target.dest_opt = static_cast<liquid_dest>( temp );

        switch( actor.target.dest_opt ) {
            case LD_ITEM:
                data.read( "target_item_loc", actor.target.item_loc );
                break;

            case LD_KEG:
                data.read( "target_pos", actor.target.pos );
                break;

            case LD_NULL:
            case LD_CONSUME:
            case LD_GROUND:
            case LD_VEH:
                actor.target.dest_opt = LD_NULL;
                break;
        }

        data.read( "moves_per_unit", actor.moves_per_unit );
        data.read( "next_unit_move", actor.next_unit_move );
    } else {
        std::string temp;
        data.read( "string_values", temp );
        actor.milking_tie = !temp.empty();
        actor.target.dest_opt = LD_NULL;
        actor.moves_per_unit = 3000;
        actor.next_unit_move = calendar::turn;
    }

    return actor.clone();
}

void shearing_activity_actor::start( player_activity &act, Character &who )
{
    monster *mon = get_creature_tracker().creature_at<monster>( mon_coords );
    if( !mon ) {
        debugmsg( "shearing lost monster when starting" );
        act.set_to_null();
        return;
    }

    std::string pet_name_capitalized = mon->unique_name.empty() ? mon->disp_name( true ) :
                                       mon->unique_name;

    if( !mon->shearable() ) {
        add_msg( _( "%1$s has nothing %2$s could shear." ), pet_name_capitalized, who.disp_name() );
        if( shearing_tie ) {
            mon->remove_effect( effect_tied );
        }
        act.set_to_null();
        return;
    }

    const int shearing_quality = who.max_quality( qual_SHEAR );
    if( !( shearing_quality > 0 ) ) {
        if( who.is_avatar() ) {
            add_msg( m_info, _( "%1$s don't have a shearing tool." ), who.disp_name( true ) );
        } else { // who.is_npc
            // npcs can't shear monsters yet, this is for when they are able to
            add_msg_if_player_sees( who, _( "%1$s doesn't have a shearing tool." ), who.disp_name(),
                                    mon->disp_name() );
        }
        if( shearing_tie ) {
            mon->remove_effect( effect_tied );
        }
        act.set_to_null();
        return;
    }

    const time_duration shearing_time = 30_minutes / shearing_quality;
    add_msg_debug( debugmode::DF_ACT_SHEARING, "shearing_time time = %s",
                   to_string_writable( shearing_time ) );

    if( who.is_avatar() ) {
        add_msg( m_info,
                 _( "%1$s start shearing %2$s." ), who.disp_name( true ), mon->disp_name() );
    } else { // who.is_npc
        // npcs can't shear monsters yet, this is for when they are able to
        add_msg_if_player_sees( who, _( "%1$s starts shearing %2$s." ), who.disp_name(),
                                mon->disp_name() );
    }

    act.moves_total = to_moves<int>( shearing_time );
    act.moves_left = act.moves_total;
}

void shearing_activity_actor::do_turn( player_activity &, Character &who )
{
    if( !who.has_quality( qual_SHEAR ) ) {
        if( who.is_avatar() ) {
            add_msg(
                m_bad,
                _( "%1$s don't have a shearing tool anymore." ),
                who.disp_name( true ) );
        } else {
            add_msg_if_player_sees(
                who,
                _( "%1$s doesn't have a shearing tool anymore." ),
                who.disp_name() );
        }
        who.cancel_activity();
    }
}

void shearing_activity_actor::finish( player_activity &act, Character &who )
{
    monster *mon = get_creature_tracker().creature_at<monster>( mon_coords );
    if( !mon ) {
        debugmsg( "shearing monster at position disappeared" );
        act.set_to_null();
        return;
    }

    const shearing_data &shear_data = mon->type->shearing;
    if( !shear_data.valid() ) {
        debugmsg( "shearing monster does not have shearing_data" );
        if( shearing_tie ) {
            mon->remove_effect( effect_tied );
        }
        act.set_to_null();
        return;
    }

    map &mp = get_map();

    add_msg_if_player_sees( who,
                            string_format(
                                _( "%1$s finished shearing %2$s and got:" ),
                                who.disp_name( true ),
                                mon->unique_name.empty() ? mon->disp_name() : mon->unique_name ) );

    const std::vector<shearing_roll> shear_roll = shear_data.roll_all( *mon );
    for( const shearing_roll &roll : shear_roll ) {
        if( roll.result->count_by_charges() ) {
            item shear_item( roll.result, calendar::turn, roll.amount );
            mp.add_item_or_charges( who.pos_bub(), shear_item );
            add_msg_if_player_sees( who, shear_item.display_name() );
        } else {
            item shear_item( roll.result, calendar::turn );
            for( int i = 0; i < roll.amount; ++i ) {
                mp.add_item_or_charges( who.pos_bub(), shear_item );
            }
            add_msg_if_player_sees( who,
                                    //~ %1$s - item, %2$d - amount
                                    string_format( _( "%1$s x%2$d" ),
                                                   shear_item.display_name(), roll.amount ) );
        }
    }

    mon->add_effect( effect_sheared, calendar::season_length() );
    if( shearing_tie ) {
        mon->remove_effect( effect_tied );
    }

    act.set_to_null();
}

void shearing_activity_actor::canceled( player_activity &, Character & )
{
    monster *mon = get_creature_tracker().creature_at<monster>( mon_coords );
    if( !mon ) {
        return;
    }

    if( shearing_tie ) {
        // free the poor critter
        mon->remove_effect( effect_tied );
    }
}

void shearing_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "mon_coords", mon_coords );
    jsout.member( "shearing_tie", shearing_tie );
    jsout.end_object();
}

std::unique_ptr<activity_actor> shearing_activity_actor::deserialize( JsonValue &jsin )
{
    shearing_activity_actor actor = shearing_activity_actor( {} );

    JsonObject data = jsin.get_object();
    data.read( "mon_coords", actor.mon_coords );
    data.read( "shearing_tie", actor.shearing_tie );
    return actor.clone();
}

static bool check_if_disassemble_okay( item_location target, Character &who )
{
    item *disassembly = target.get_item();

    // item_location::get_item() will return nullptr if the item is lost
    if( !disassembly ) {
        who.add_msg_player_or_npc(
            _( "You no longer have the in progress disassembly in your possession.  "
               "You stop disassembling.  "
               "Reactivate the in progress disassembly to continue disassembling." ),
            _( "<npcname> no longer has the in progress disassembly in their possession.  "
               "<npcname> stops disassembling." ) );
        return false;
    }
    return true;
}

void disassemble_activity_actor::start( player_activity &act, Character &who )
{
    if( act.targets.empty() ) {
        act.set_to_null();
        return;
    }
    if( act.targets.back()->typeId() == itype_disassembly ) {
        act.position = act.targets.back()->get_making_batch_size();
    }
    target = who.create_in_progress_disassembly( act.targets.back() );
    act.targets.pop_back();

    if( !check_if_disassemble_okay( target, who ) ) {
        act.set_to_null();
        return;
    }

    // Mark the item, not available for other characters
    target->set_var( "activity_var", who.name );

    activity_override = target->get_making().exertion_level();

    cached_workbench_multiplier = 0;
    use_cached_workbench_multiplier = false;
}

void disassemble_activity_actor::do_turn( player_activity &act, Character &who )
{
    map &here = get_map();

    if( !check_if_disassemble_okay( target, who ) ) {
        act.set_to_null();
        return;
    }

    // We already checked if this is nullptr above
    item &craft = *target;

    const std::optional<tripoint_bub_ms> location = target.where() == item_location::type::character
            ? std::optional<tripoint_bub_ms>() : std::optional<tripoint_bub_ms>( target.pos_bub( here ) );
    if( !use_cached_workbench_multiplier ) {
        cached_workbench_multiplier = who.workbench_crafting_speed_multiplier( craft, location );
        use_cached_workbench_multiplier = true;
    }
    const float crafting_speed = who.crafting_speed_multiplier( craft, location,
                                 use_cached_workbench_multiplier, cached_workbench_multiplier );

    if( crafting_speed <= 0.0f ) {
        who.cancel_activity();
        return;
    }

    if( moves_total == 0 ) {
        craft.item_counter = 10000000;
    } else {
        const int spent_moves = who.get_moves() * who.exertion_adjusted_move_multiplier( exertion_level() );
        craft.item_counter += std::round( spent_moves * crafting_speed * 10000000.0 / moves_total );
        craft.item_counter = std::min( craft.item_counter, 10000000 );
        who.set_moves( 0 );
    }

    if( craft.item_counter >= 10000000 ) {
        who.complete_disassemble( target );
    }
}

void disassemble_activity_actor::finish( player_activity &act, Character & )
{
    act.set_to_null();
}

void disassemble_activity_actor::canceled( player_activity &, Character & )
{
    if( target.get_item() ) {
        target->erase_var( "activity_var" );
    }
}

float disassemble_activity_actor::exertion_level() const
{
    return activity_override;
}

std::string disassemble_activity_actor::get_progress_message( const player_activity & ) const
{
    if( !target ) {
        // We have somehow lost the disassembly item.  This will be handled in do_turn in the check_if_disassemble_okay call.
        return "";
    }
    return target->tname();
}

void disassemble_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves_total", moves_total );
    jsout.member( "target", target );
    jsout.member( "activity_override", activity_override );

    jsout.end_object();
}

std::unique_ptr<activity_actor> disassemble_activity_actor::deserialize( JsonValue &jsin )
{
    disassemble_activity_actor actor = disassemble_activity_actor( 0 );

    JsonObject data = jsin.get_object();

    data.read( "target", actor.target );
    data.read( "moves_total", actor.moves_total );
    data.read( "activity_override", actor.activity_override );

    return actor.clone();
}

std::unique_ptr<activity_actor> multi_disassemble_activity_actor::deserialize( JsonValue & )
{
    multi_disassemble_activity_actor actor;
    return actor.clone();
}

void oxytorch_activity_actor::start( player_activity &act, Character &who )
{
    const map &here = get_map();

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->oxytorch->valid() ) {
            if( !testing ) {
                debugmsg( "%s oxytorch is invalid", furn_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        act.moves_total = to_moves<int>( furn_type->oxytorch->duration() );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->oxytorch->valid() ) {
            if( !testing ) {
                debugmsg( "%s oxytorch is invalid", ter_type.id().str() );
            }
            act.set_to_null();
            return;
        }
        act.moves_total = to_moves<int>( ter_type->oxytorch->duration() );
    } else {
        if( !testing ) {
            debugmsg( "oxytorch activity called on invalid terrain" );
        }
        act.set_to_null();
        return;
    }
    if( tool->ammo_sufficient( &who, act.moves_total / 100 ) ||
        query_yn(
            _( "Your %1$s doesn't have enough charges to complete the job.  Continue anyway?" ), tool->tname()
        ) ||
        test_mode // In the tests, we want to check that the activity can be resumed.
      ) {
        add_msg_debug( debugmode::DF_ACTIVITY, "%s moves_total: %d", act.id().str(), act.moves_total );
        act.moves_left = act.moves_total;
    } else {
        act.set_to_null();
        return;
    }
}

void oxytorch_activity_actor::do_turn( player_activity &/*act*/, Character &who )
{
    map &here = get_map();

    if( tool->ammo_sufficient( &who ) ) {
        tool->consume_tool_uses( 1, here, tool.pos_bub( here ), &who );
        sfx::play_activity_sound( "tool", "oxytorch", sfx::get_heard_volume( target ) );
        if( calendar::once_every( 2_turns ) ) {
            sounds::sound( target, 10, sounds::sound_t::destructive_activity, _( "hissssssssss!" ) );
        }
    } else {
        tool_out_of_charges( who, tool->tname() );
    }
}

void oxytorch_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const activity_data_common *data;

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->oxytorch->valid() ) {
            if( !testing ) {
                debugmsg( "%s oxytorch is invalid", furn_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        const furn_str_id new_furn = furn_type->oxytorch->result();
        if( !new_furn.is_valid() ) {
            if( !testing ) {
                debugmsg( "oxytorch furniture: %s invalid furniture", new_furn.str() );
            }
            act.set_to_null();
            return;
        }

        data = static_cast<const activity_data_common *>( &*furn_type->oxytorch );
        here.furn_set( target, new_furn );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->oxytorch->valid() ) {
            if( !testing ) {
                debugmsg( "%s oxytorch is invalid", ter_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        const ter_str_id new_ter = ter_type->oxytorch->result();
        if( !new_ter.is_valid() ) {
            if( !testing ) {
                debugmsg( "oxytorch terrain: %s invalid terrain", new_ter.str() );
            }
            act.set_to_null();
            return;
        }

        data = static_cast<const activity_data_common *>( &*ter_type->oxytorch );
        here.ter_set( target, new_ter );
    } else {
        if( !testing ) {
            debugmsg( "oxytorch activity finished on invalid terrain" );
        }
        act.set_to_null();
        return;
    }

    for( const activity_byproduct &byproduct : data->byproducts() ) {
        const int amount = byproduct.roll();
        if( byproduct.item->count_by_charges() ) {
            item byproduct_item( byproduct.item, calendar::turn, amount );
            here.add_item_or_charges( target, byproduct_item );
        } else {
            item byproduct_item( byproduct.item, calendar::turn );
            for( int i = 0; i < amount; ++i ) {
                here.add_item_or_charges( target, byproduct_item );
            }
        }
    }

    // 50% chance of starting a fire.
    if( one_in( 2 ) && here.flammable_items_at( target ) ) {
        here.add_field( target, fd_fire, 1, 10_minutes );
    }

    if( !data->message().empty() ) {
        who.add_msg_if_player( m_info, data->message().translated() );
    }

    act.set_to_null();
}

void oxytorch_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "target", target );
    jsout.member( "tool", tool );
    jsout.end_object();
}

std::unique_ptr<activity_actor> oxytorch_activity_actor::deserialize( JsonValue &jsin )
{
    oxytorch_activity_actor actor( {}, {} );
    JsonObject data = jsin.get_object();
    data.read( "target", actor.target );
    data.read( "tool", actor.tool );
    return actor.clone();
}

void tent_placement_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void tent_placement_activity_actor::finish( player_activity &act, Character &p )
{
    map &here = get_map();
    const tripoint_bub_ms center = p.pos_bub() + point( ( radius + 1 ) * target.x(),
                                   ( radius + 1 ) * target.y() );

    // Make a square of floor surrounded by wall.
    for( const tripoint_bub_ms &dest : here.points_in_radius( center, radius ) ) {
        here.furn_set( dest, wall );
    }
    for( const tripoint_bub_ms &dest : here.points_in_radius( center, radius - 1 ) ) {
        here.furn_set( dest, floor );
    }
    // Place the center floor and the door.
    if( floor_center ) {
        here.furn_set( center, *floor_center );
    }
    here.furn_set( p.pos_bub() + target, door_closed );

    add_msg( m_info, _( "You set up the %s on the ground." ), it.tname() );
    add_msg( m_info, _( "Examine the center square to pack it up again." ) );
    act.set_to_null();
}

void tent_placement_activity_actor::canceled( player_activity &, Character &p )
{
    map &here = get_map();
    here.add_item_or_charges( p.pos_bub() + target, it, true );
}

void tent_placement_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "moves_total", moves_total );
    jsout.member( "wall", wall );
    jsout.member( "floor", floor );
    jsout.member( "floor_center", floor_center );
    jsout.member( "door_closed", door_closed );
    jsout.member( "radius", radius );
    jsout.member( "it", it );
    jsout.member( "target", target );
    jsout.end_object();
}

std::unique_ptr<activity_actor> tent_placement_activity_actor::deserialize( JsonValue &jsin )
{
    item it;
    tent_placement_activity_actor actor( 0, {}, 0, it, {}, {}, {}, {} );
    JsonObject data = jsin.get_object();
    data.read( "moves_total", actor.moves_total );
    data.read( "wall", actor.wall );
    data.read( "floor", actor.floor );
    data.read( "floor_center", actor.floor_center );
    data.read( "door_closed", actor.door_closed );
    data.read( "radius", actor.radius );
    data.read( "it", actor.it );
    data.read( "target", actor.target );
    return actor.clone();
}

void tent_deconstruct_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void tent_deconstruct_activity_actor::finish( player_activity &act, Character & )
{
    map &here = get_map();
    for( const tripoint_bub_ms &pt : here.points_in_radius( target, radius ) ) {
        here.furn_set( pt, furn_str_id::NULL_ID() );
    }
    here.add_item_or_charges( target, item( tent, calendar::turn ) );
    act.set_to_null();
}

void tent_deconstruct_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "moves_total", moves_total );
    jsout.member( "radius", radius );
    jsout.member( "target", target );
    jsout.member( "tent", tent );
    jsout.end_object();
}

std::unique_ptr<activity_actor> tent_deconstruct_activity_actor::deserialize( JsonValue &jsin )
{
    tent_deconstruct_activity_actor actor( 0, 0, {}, {} );
    JsonObject data = jsin.get_object();
    data.read( "moves_total", actor.moves_total );
    data.read( "radius", actor.radius );
    data.read( "target", actor.target );
    data.read( "tent", actor.tent );

    return actor.clone();
}

// tile shows what the construction makes, so whoever else worked on it completed it
static bool construction_done_at( const construction_id &built, const tripoint_bub_ms &p )
{
    if( !built.is_valid() || built->post_terrain.empty() ) {
        return false;
    }
    const map &here = get_map();
    if( built->post_is_furniture ) {
        return here.furn( p ).id() == furn_str_id( built->post_terrain );
    }
    return here.ter( p ).id() == ter_str_id( built->post_terrain );
}

void build_construction_activity_actor::start( player_activity &act, Character & )
{
    // other builders try the tile a builder's activity is placed on last
    act.placement = construction_location;
    map &here = get_map();
    if( const partial_con *pc = here.partial_con_at( here.get_bub( construction_location ) ) ) {
        building = pc->id;
    }
}

void build_construction_activity_actor::do_turn( player_activity &act, Character &you )
{
    map &here = get_map();
    const tripoint_bub_ms construction_bub = here.get_bub( construction_location );
    partial_con *pc = here.partial_con_at( construction_bub );
    if( !pc && construction_done_at( building, construction_bub ) ) {
        // another builder finished it; a multi-activity in the backlog goes on
        act.set_to_null();
        return;
    }
    // Maybe the player and the NPC are working on the same construction at the same time
    if( !pc ) {
        if( you.is_npc() ) {
            // if player completes the work while NPC still in activity loop
            you.activity = player_activity();
            you.set_moves( 0 );
        } else {
            you.cancel_activity();
        }
        add_msg( m_info, _( "%s did not find an unfinished construction at the activity spot." ),
                 you.disp_name() );
        return;
    }
    building = pc->id;
    you.set_activity_level( pc->id->activity_level );
    // if you ( or NPC ) are finishing someone else's started construction...
    const construction &built = pc->id.obj();
    if( !you.has_trait( trait_DEBUG_HS ) && !you.meets_skill_requirements( built ) ) {
        add_msg( m_info, _( "%s can't work on this construction anymore." ), you.disp_name() );
        you.cancel_activity();
        if( you.is_npc() ) {
            you.activity = player_activity();
            you.set_moves( 0 );
        }
        return;
    }
    // item_counter represents the percent progress relative to the base batch time
    // stored precise to 5 decimal places ( e.g. 67.32 percent would be stored as 6732000 )
    const int old_counter = pc->counter;

    // Base moves for construction with no speed modifier or assistants
    // Clamp to >= 100 to prevent division by 0 or int overflow on characters with high speed;
    const double base_total_moves = std::max( 100, built.time );
    // Current expected total moves, includes construction speed modifiers and assistants
    const double cur_total_moves = std::max( 100, built.adjusted_time() );
    // Delta progress in moves adjusted for current crafting speed
    const double delta_progress = you.get_moves() * base_total_moves / cur_total_moves;
    // Current progress in moves
    const double current_progress = old_counter * base_total_moves / 10000000.0 +
                                    delta_progress;
    you.set_moves( 0 );
    pc->id->do_turn_special( construction_bub, you );
    // Current progress as a percent of base_total_moves to 2 decimal places
    pc->counter = std::round( current_progress / base_total_moves * 10000000.0 );
    pc->counter = std::min( pc->counter, 10000000 );
    // If construction_progress has reached 100% or more
    if( pc->counter >= 10000000 ) {
        // Activity is canceled in complete_construction()
        complete_construction( act, you );
    }
}

std::string build_construction_activity_actor::get_progress_message( const player_activity & )
const
{
    map &here = get_map();

    partial_con *pc =
        here.partial_con_at( here.get_bub( construction_location ) );
    if( pc ) {
        int counter = std::min( pc->counter, 10000000 );
        const int percentage = counter / 100000;

        return string_format( "%d%%", percentage );
    }
    return "";
}

void build_construction_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "construction_location", construction_location );
    jsout.end_object();
}

std::unique_ptr<activity_actor> build_construction_activity_actor::deserialize( JsonValue &jsin )
{
    build_construction_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "construction_location", actor.construction_location );

    return actor.clone();
}

std::unique_ptr<activity_actor> multi_build_construction_activity_actor::deserialize( JsonValue & )
{
    multi_build_construction_activity_actor actor;
    return actor.clone();
}

void reel_cable_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves_total;
    act.moves_left = moves_total;
}

void reel_cable_activity_actor::finish( player_activity &act, Character &who )
{
    cable->reset_link( false, &who, -2 );
    who.add_msg_if_player( m_info, _( "You reel in the %s and wind it up." ), cable->link_name() );
    if( cable->has_flag( flag_NO_DROP ) ) {
        cable.remove_item();
    }
    act.set_to_null();
}

void reel_cable_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "moves_total", moves_total );
    jsout.member( "cable", cable );
    jsout.end_object();
}

std::unique_ptr<activity_actor> reel_cable_activity_actor::deserialize( JsonValue &jsin )
{
    reel_cable_activity_actor actor( 0, {} );
    JsonObject data = jsin.get_object();
    data.read( "moves_total", actor.moves_total );
    data.read( "cable", actor.cable );

    return actor.clone();
}

void outfit_swap_actor::start( player_activity &act, Character &who )
{
    if( !who.is_wielding( *outfit_item ) && !who.wield( *outfit_item ) ) {
        who.add_msg_if_player( m_warning,
                               _( "You'll need the outfit in your hands before you can change outfits." ) );
        act.set_to_null();
        return;
    }
    if( !outfit_item ) { // if we wielded it in the last if, it's invalidated and reacquired here
        outfit_item = who.get_wielded_item();
    }
    item fake_storage( outfit_item->typeId() );
    for( const item_location &worn_item : who.get_visible_worn_items() ) {
        act.moves_total += who.item_handling_cost( *worn_item ); // Cost of taking it off
        act.moves_total += who.item_store_cost( *worn_item, fake_storage ); // And putting it away
    }
    for( const item *clothing : outfit_item->all_items_top() ) {
        auto ret = who.can_wear( *clothing );
        // Note this is checking if we can put something new on, but it might conflict with our current clothing, causing a
        // spurious failure. Maybe we should strip the player first?
        if( ret.success() ) {
            act.moves_total += who.item_wear_cost( *clothing );
        } else {
            act.moves_total += who.item_retrieve_cost( *clothing, *outfit_item );
            // Dropping takes no time? So I guess that's all we need
        }
    }
    act.moves_left = act.moves_total;
}

void outfit_swap_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    // First, make a new outfit and shove all our existing clothes into it.
    item new_outfit( outfit_item->typeId() );
    item_location ground = here.add_item_or_charges_ret_loc( who.pos_bub(), new_outfit, true );
    if( !ground ) {
        debugmsg( "Failed to swap outfits during outfit_swap_actor::finish" );
        act.set_to_null();
        return;
    }
    // Taken-off items are put in this temporary list, then naturally deleted from the world when the function returns.
    std::list<item> it_list;
    for( item_location &worn_item : who.top_items_loc() ) {
        if( !static_cast<bool>( worn_item ) ) {
            //Due to the eoc triggered who.takeoff, the item may become invalid.
            continue;
        }
        // Copy is intentional: who.takeoff below may invalidate worn_item.
        // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
        item outfit_component( *worn_item );
        std::size_t old_it_list_size = it_list.size();
        if( who.takeoff( worn_item, &it_list ) && it_list.size() > old_it_list_size ) {
            ground->force_insert_item( outfit_component, pocket_type::CONTAINER );
        }
    }

    // Now we have to take clothes out of the one we activated
    for( item *component : outfit_item->all_items_top() ) {
        auto ret = who.can_wear( *component );
        if( ret.success() ) {
            item_location new_clothes( who, component );
            who.wear( new_clothes );
        } else {
            // For some reason we couldn't wear this item. Maybe the player mutated in the meanwhile, but
            // drop the item instead of deleting it.
            here.add_item( who.pos_bub(), *component );
        }
    }

    who.i_rem( outfit_item.get_item() );

    // Now we just did a whole bunch of wearing and taking off at once, but we had already paid that movecost by doing the activity
    // So we reset our moves
    who.set_moves( 0 );
    // TODO: Granularize this and allow resumable swapping if you were interrupted during the activity

    act.set_to_null();
}

void outfit_swap_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "outfit_item", outfit_item );
    jsout.end_object();
}

std::unique_ptr<activity_actor> outfit_swap_actor::deserialize( JsonValue &jsin )
{
    outfit_swap_actor actor( {} );

    JsonObject data = jsin.get_object();

    data.read( "outfit_item", actor.outfit_item );
    return actor.clone();
}

void meditate_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( 20_minutes );
    act.moves_left = act.moves_total;
}

void meditate_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( m_good, _( "You pause to engage in spiritual contemplation." ) );
    who.add_morale( morale_feeling_good, 5, 10 );
    act.set_to_null();
}

void meditate_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.write_null();
}

std::unique_ptr<activity_actor> meditate_activity_actor::deserialize( JsonValue & )
{
    return meditate_activity_actor().clone();
}

void tree_communion_activity_actor::do_turn( player_activity &act, Character &who )
{
    // There's an initial rooting process.
    if( root_stage_turns > 0 ) {
        root_stage_turns--;
        if( root_stage_turns == 0 ) {
            if( who.has_trait( trait_id( trait_SPIRITUAL ) ) ) {
                who.add_msg_if_player( m_good, _( "The ancient tree spirits answer your call." ) );
            } else {
                who.add_msg_if_player( m_good, _( "Your communion with the trees has begun." ) );
            }
        }
        return;
    }
    // Information is received every minute.
    if( !calendar::once_every( 1_minutes ) ) {
        return;
    }
    // Breadth-first search forest tiles until one reveals new overmap tiles.
    std::queue<tripoint_abs_omt> q;
    std::unordered_set<tripoint_abs_omt> seen;
    tripoint_abs_omt loc = who.pos_abs_omt();
    q.push( loc );
    seen.insert( loc );
    const std::function<bool( const oter_id & )> filter = []( const oter_id & ter ) {
        // FIXME: this is terrible and should be a property instead of a name check...
        return ter.obj().is_wooded() || ter.obj().get_name( om_vision_level::full ) == _( "field" );
    };
    while( !q.empty() ) {
        tripoint_abs_omt tpt = q.front();
        if( overmap_buffer.reveal( tpt, 3, filter ) ) {
            if( who.has_trait( trait_SPIRITUAL ) ) {
                who.add_morale( morale_tree_communion, 2, 30, 8_hours, 6_hours );
            } else {
                who.add_morale( morale_tree_communion, 1, 15, 2_hours, 1_hours );
            }
            if( one_in( 128 ) ) {
                if( one_in( 256 ) ) {
                    if( who.has_effect( effect_social_dissatisfied ) ) {
                        who.remove_effect( effect_social_dissatisfied );
                    }
                    if( ( who.has_flag( json_flag_SOCIAL1 ) || who.has_flag( json_flag_SOCIAL2 ) ) &&
                        !who.has_effect( effect_social_satisfied ) ) {
                        who.add_effect( effect_social_satisfied, 3_hours, false, 1 );
                    }
                    if( ( who.has_flag( json_flag_ASOCIAL1 ) || who.has_flag( json_flag_ASOCIAL2 ) ) &&
                        !who.has_effect( effect_asocial_dissatisfied ) ) {
                        who.add_effect( effect_asocial_dissatisfied, 3_hours, false, 1 );
                    }
                }
                who.add_msg_if_player( "%s", SNIPPET.random_from_category( "tree_communion" ).value_or(
                                           translation() ) );
            }
            return;
        }
        for( const tripoint_abs_omt &neighbor : points_in_radius( tpt, 1 ) ) {
            if( seen.find( neighbor ) != seen.end() ) {
                continue;
            }
            seen.insert( neighbor );
            if( !overmap_buffer.ter( neighbor ).obj().is_wooded() ) {
                continue;
            }
            q.push( neighbor );
        }
        q.pop();
    }
    who.add_msg_if_player( m_info, _( "The trees have shown you what they will." ) );
    act.set_to_null();
}

void tree_communion_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "root_stage_turns", root_stage_turns );
    jsout.end_object();
}

std::unique_ptr<activity_actor> tree_communion_activity_actor::deserialize( JsonValue &jsin )
{
    tree_communion_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "root_stage_turns", actor.root_stage_turns );
    return actor.clone();
}

void play_with_pet_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = rng( 50, 125 ) * 100;
    act.moves_left = act.moves_total;
}

void play_with_pet_activity_actor::finish( player_activity &act, Character &who )
{
    if( !playstr.empty() ) {
        who.add_msg_if_player( m_good, _( playstr ), pet_name );
    }

    if( !who.has_flag( json_flag_PSYCHOPATH ) && !who.has_flag( json_flag_NUMB ) ) {
        who.add_morale( morale_play_with_pet, rng( 3, 10 ), 10, 5_hours, 25_minutes );
        who.add_msg_if_player( m_good, _( "Playing with your %s has lifted your spirits a bit." ),
                               pet_name );
    } else {
        who.add_msg_if_player( _( "Your %s seems to enjoy the interaction, but you feel nothing." ),
                               pet_name );
    }
    act.set_to_null();
}

void play_with_pet_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "pet_name", pet_name );
    jsout.member( "playstr", playstr );
    jsout.end_object();
}

std::unique_ptr<activity_actor> play_with_pet_activity_actor::deserialize( JsonValue &jsin )
{
    play_with_pet_activity_actor actor = play_with_pet_activity_actor();
    JsonObject data = jsin.get_object();
    data.read( "pet_name", actor.pet_name );
    data.read( "playstr", actor.playstr );
    return actor.clone();
}

time_duration prying_activity_actor::prying_time( const activity_data_common &data,
        const item_location &tool, const Character &who )
{
    const pry_data &pdata = data.prying_data();
    if( data.duration() > 1_seconds ) {
        return data.duration();
    }

    int difficulty = pdata.difficulty;
    difficulty -= tool->get_quality( qual_PRY ) - pdata.prying_level;
    return time_duration::from_seconds(
               /** @ARM_STR speeds up crowbar prying attempts */
               std::max( 5, 2 * ( 4 * difficulty - who.get_arm_str() ) ) );
}

void prying_activity_actor::start( player_activity &act, Character &who )
{
    const map &here = get_map();

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->prying->valid() ) {
            if( !testing ) {
                debugmsg( "%s prying is invalid", furn_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        prying_nails = furn_type->prying->prying_data().prying_nails;
        act.moves_total = to_moves<int>(
                              prying_time( *furn_type->prying, tool, who ) );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->prying->valid() ) {
            if( !testing ) {
                debugmsg( "%s prying is invalid", ter_type.id().str() );
            }
            act.set_to_null();
            return;
        }

        prying_nails = ter_type->prying->prying_data().prying_nails;
        act.moves_total = to_moves<int>(
                              prying_time( *ter_type->prying, tool, who ) );
    } else {
        if( !testing ) {
            debugmsg( "prying activity called on invalid terrain" );
        }
        act.set_to_null();
        return;
    }

    if( prying_nails && !tool.has_quality( qual_PRYING_NAIL ) ) {
        who.add_msg_if_player( _( "You can't use your %1$s to pry up the nails." ), tool->tname() );
        act.set_to_null();
        return;
    }

    add_msg_debug( debugmode::DF_ACTIVITY, "%s moves_total: %d", act.id().str(), act.moves_total );
    act.moves_left = act.moves_total;
}

void prying_activity_actor::do_turn( player_activity &/*act*/, Character &who )
{
    map &here = get_map();

    std::string method = "CROWBAR";

    if( tool->ammo_sufficient( &who, method ) ) {
        std::map<std::string, int>::const_iterator iter = tool->type->ammo_scale.find( method );
        const int uses = iter == tool->type->ammo_scale.end() ? 1 : iter->second;
        tool->consume_tool_uses( uses, here, tool.pos_bub( here ), &who );
        if( prying_nails ) {
            sfx::play_activity_sound( "tool", "hammer", sfx::get_heard_volume( target ) );
        }
    } else {
        tool_out_of_charges( who, tool->tname() );
    }
}

void prying_activity_actor::handle_prying( Character &who )
{
    map &here = get_map();
    const activity_data_common *data;

    // check if Character passed the difficulty check
    auto difficulty_check = [&]( const activity_data_common & data ) -> bool {
        const pry_data &pdata = data.prying_data();

        int difficulty = pdata.difficulty;
        difficulty -= tool->get_quality( qual_PRY ) - pdata.prying_level;

        /** @ARM_STR increases chance of prying success */
        const int dice_str = dice( 4, who.get_arm_str() );

        return dice( 4, difficulty ) < dice_str;
    };

    auto handle_failure = [&]( const pry_data & pdata ) -> void {
        if( pdata.breakable )
        {
            int difficulty = pdata.difficulty;
            difficulty -= tool->get_quality( qual_PRY ) - pdata.prying_level;

            /** @EFFECT_MECHANICS reduces chance of breaking when prying */
            const int dice_mech = dice( 2,
                                        static_cast<int>( round( who.get_skill_level( skill_mechanics ) ) ) );
            /** @ARM_STR reduces chance of breaking when prying */
            const int dice_str = dice( 2, who.get_arm_str() );

            if( dice( 4, difficulty ) > dice_mech + dice_str ) {
                // bash will always succeed
                here.bash( target, 0, false, true );
            }
        }

        if( !data->prying_data().failure.empty() )
        {
            who.add_msg_if_player( m_info, data->prying_data().failure.translated() );
        }
    };

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->prying->valid() ) {
            if( !testing ) {
                debugmsg( "%s prying is invalid", furn_type.id().str() );
            }
            return;
        }

        data = static_cast<const activity_data_common *>( &*furn_type->prying );
        if( !difficulty_check( *furn_type->prying ) ) {
            handle_failure( furn_type->prying->prying_data() );
            return;
        }

        const furn_str_id new_furn = furn_type->prying->result();
        if( !new_furn.is_valid() ) {
            if( !testing ) {
                debugmsg( "prying furniture: %s invalid furniture", new_furn.str() );
            }
            return;
        }

        here.furn_set( target, new_furn );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->prying->valid() ) {
            if( !testing ) {
                debugmsg( "%s prying is invalid", ter_type.id().str() );
            }
            return;
        }

        data = static_cast<const activity_data_common *>( &*ter_type->prying );
        if( !difficulty_check( *ter_type->prying ) ) {
            handle_failure( ter_type->prying->prying_data() );
            return;
        }

        const ter_str_id new_ter = ter_type->prying->result();
        if( !new_ter.is_valid() ) {
            if( !testing ) {
                debugmsg( "prying terrain: %s invalid terrain", new_ter.str() );
            }
            return;
        }

        here.ter_set( target, new_ter );
    } else {
        if( !testing ) {
            debugmsg( "prying activity finished on invalid terrain" );
        }
        return;
    }

    for( const activity_byproduct &byproduct : data->byproducts() ) {
        const int amount = byproduct.roll();
        if( byproduct.item->count_by_charges() ) {
            item byproduct_item( byproduct.item, calendar::turn, amount );
            here.add_item_or_charges( target, byproduct_item );
        } else {
            item byproduct_item( byproduct.item, calendar::turn );
            for( int i = 0; i < amount; ++i ) {
                here.add_item_or_charges( target, byproduct_item );
            }
        }
    }

    const pry_data &pdata = data->prying_data();
    if( pdata.noisy ) {
        sounds::sound( target, 12, sounds::sound_t::combat, _( "crunch!" ), true, "tool", "crowbar" );
    }

    if( pdata.alarm ) {
        get_event_bus().send<event_type::triggers_alarm>( who.getID() );
        sounds::sound( who.pos_bub(), 40, sounds::sound_t::alarm, _( "an alarm sound!" ), true,
                       "environment",
                       "alarm" );
    }

    if( !data->message().empty() ) {
        who.add_msg_if_player( m_info, data->message().translated() );
    }
}

void prying_activity_actor::handle_prying_nails( Character &who )
{
    map &here = get_map();
    const activity_data_common *data;

    if( here.has_furn( target ) ) {
        const furn_id &furn_type = here.furn( target );
        if( !furn_type->prying->valid() ) {
            if( !testing ) {
                debugmsg( "%s prying is invalid", furn_type.id().str() );
            }
            return;
        }

        const furn_str_id new_furn = furn_type->prying->result();
        if( !new_furn.is_valid() ) {
            if( !testing ) {
                debugmsg( "prying furniture: %s invalid furniture", new_furn.str() );
            }
            return;
        }

        data = static_cast<const activity_data_common *>( &*furn_type->prying );
        here.furn_set( target, new_furn );
    } else if( const ter_id &ter_type = here.ter( target ); !ter_type->is_null() ) {
        if( !ter_type->prying->valid() ) {
            if( !testing ) {
                debugmsg( "%s prying is invalid", ter_type.id().str() );
            }
            return;
        }

        const ter_str_id new_ter = ter_type->prying->result();
        if( !new_ter.is_valid() ) {
            if( !testing ) {
                debugmsg( "prying terrain: %s invalid terrain", new_ter.str() );
            }
            return;
        }

        data = static_cast<const activity_data_common *>( &*ter_type->prying );
        here.ter_set( target, new_ter );
    } else {
        if( !testing ) {
            debugmsg( "prying nails activity finished on invalid terrain" );
        }
        return;
    }

    for( const activity_byproduct &byproduct : data->byproducts() ) {
        const int amount = byproduct.roll();
        if( byproduct.item->count_by_charges() ) {
            item byproduct_item( byproduct.item, calendar::turn, amount );
            here.add_item_or_charges( target, byproduct_item );
        } else {
            item byproduct_item( byproduct.item, calendar::turn );
            for( int i = 0; i < amount; ++i ) {
                here.add_item_or_charges( target, byproduct_item );
            }
        }
    }

    if( !data->message().empty() ) {
        who.add_msg_if_player( m_info, data->message().translated() );
    }

    who.practice( skill_fabrication, 1, 1 );
}

void prying_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();

    if( prying_nails ) {
        handle_prying_nails( who );
    } else {
        handle_prying( who );
    }
}

void prying_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "target", target );
    jsout.member( "tool", tool );
    jsout.member( "prying_nails", prying_nails );
    jsout.end_object();
}

std::unique_ptr<activity_actor> prying_activity_actor::deserialize( JsonValue &jsin )
{
    prying_activity_actor actor( {}, {} );
    JsonObject data = jsin.get_object();
    data.read( "target", actor.target );
    data.read( "tool", actor.tool );
    data.read( "prying_nails", actor.prying_nails );
    return actor.clone();
}

void shave_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( 5_minutes );
    act.moves_left = act.moves_total;
}

void shave_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( _( "You open up your kit and shave." ) );
    who.add_morale( morale_shave, 8, 8, 240_minutes, 3_minutes );
    act.set_to_null();
}

void shave_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.write_null();
}

std::unique_ptr<activity_actor> shave_activity_actor::deserialize( JsonValue & )
{
    return shave_activity_actor().clone();
}

void haircut_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( 30_minutes );
    act.moves_left = act.moves_total;
}

void haircut_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( _( "You give your hair a trim." ) );
    who.add_morale( morale_haircut, 3, 3, 480_minutes, 3_minutes );
    if( who.is_avatar() ) {
        uilist amenu;
        amenu.title = _( "Change what?" );
        amenu.addentry( 0, true, MENU_AUTOASSIGN, _( "Change hairstyle" ) );
        amenu.addentry( 1, true, MENU_AUTOASSIGN, _( "Change facial hairstyle" ) );

        amenu.query();
        if( amenu.ret == 0 ) {
            who.customize_appearance( customize_appearance_choice::HAIR );
        } else if( amenu.ret == 1 ) {
            who.customize_appearance( customize_appearance_choice::HAIR_F );
        }
    }
    act.set_to_null();
}

void haircut_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.write_null();
}

std::unique_ptr<activity_actor> haircut_activity_actor::deserialize( JsonValue & )
{
    return haircut_activity_actor().clone();
}

static bool check_stealing( Character &who, item &it )
{
    if( !who.is_avatar() ) {
        return true;
    }
    if( !it.is_owned_by( who, true ) ) {
        const std::string thief_mode = who.get_value( "THIEF_MODE" ).str();
        if( thief_mode == "THIEF_HONEST" ) {
            return false;
        } else if( thief_mode != "THIEF_STEAL" ) {
            // Default (THIEF_ASK) - check faction steal_persist
            faction *owner_fac = g->faction_manager_ptr->get( it.get_owner(), false );
            if( owner_fac && owner_fac->steal_persist.has_value() ) {
                if( !*owner_fac->steal_persist ) {
                    return false; // NEVER
                }
                // ALWAYS
            } else if( !Pickup::query_thief( it ) ) {
                return false;
            }
        }
    }
    return true;
}

bool avatar_action::check_stealing( Character &who, item &weapon )
{
    return ::check_stealing( who, weapon );
}

void wield_activity_actor::do_turn( player_activity &, Character &who )
{
    if( who.get_moves() > 0 ) {
        if( target_item ) {
            // Make copies so the original remains untouched if wielding fails
            item newit = *target_item;
            item leftovers = newit;

            // Handle charges, quantity == 0 means move all
            if( quantity != 0 && newit.count_by_charges() ) {
                leftovers.charges = newit.charges - quantity;
                if( leftovers.charges > 0 ) {
                    newit.charges = quantity;
                }
            } else {
                leftovers.charges = 0;
            }

            if( check_stealing( who, newit ) ) {
                handler.unseal_pocket_containing( target_item );
                if( who.wield( newit ) ) {
                    // If we wielded up a whole stack, remove the original item
                    // Otherwise, replace the item with the leftovers
                    if( leftovers.charges > 0 ) {
                        *target_item = std::move( leftovers );
                    } else {
                        target_item.remove_item();
                    }
                }
                handler.handle_by( who );
            }
        }

        who.cancel_activity();
    }
}

void wield_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "target_items", target_item );
    jsout.member( "quantities", quantity );
    jsout.member( "handler", handler );

    jsout.end_object();
}

std::unique_ptr<activity_actor> wield_activity_actor::deserialize( JsonValue &jsin )
{
    wield_activity_actor actor( {}, {} );

    JsonObject data = jsin.get_object();

    data.read( "target_items", actor.target_item );
    data.read( "quantities", actor.quantity );
    data.read( "handler", actor.handler );

    return actor.clone();
}

void wear_activity_actor::do_turn( player_activity &, Character &who )
{
    // ACT_WEAR has item_location targets, and int quantities
    while( who.get_moves() > 0 && !target_items.empty() ) {
        item_location target = std::move( target_items.back() );
        int quantity = quantities.back();
        target_items.pop_back();
        quantities.pop_back();

        if( !target ) {
            debugmsg( "Lost target item of ACT_WEAR" );
            continue;
        }

        // Make copies so the original remains untouched if wearing fails
        item newit = *target;
        item leftovers = newit;

        // Handle charges, quantity == 0 means move all
        if( quantity != 0 && newit.count_by_charges() ) {
            leftovers.charges = newit.charges - quantity;
            if( leftovers.charges > 0 ) {
                newit.charges = quantity;
            }
        } else {
            leftovers.charges = 0;
        }

        if( check_stealing( who, newit ) ) {
            handler.unseal_pocket_containing( target );
            if( who.wear_item( newit ) ) {
                // If we wore up a whole stack, remove the original item
                // Otherwise, replace the item with the leftovers
                if( leftovers.charges > 0 ) {
                    *target = std::move( leftovers );
                } else {
                    target.remove_item();
                }
            }
        }
    }

    // If there are no items left we are done
    if( target_items.empty() ) {
        handler.handle_by( who );
        who.cancel_activity();
    }
}

void wear_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "target_items", target_items );
    jsout.member( "quantities", quantities );
    jsout.member( "handler", handler );

    jsout.end_object();
}

std::unique_ptr<activity_actor> wear_activity_actor::deserialize( JsonValue &jsin )
{
    wear_activity_actor actor( {}, {} );

    JsonObject data = jsin.get_object();

    data.read( "target_items", actor.target_items );
    data.read( "quantities", actor.quantities );
    data.read( "handler", actor.handler );

    return actor.clone();
}

void invoke_item_activity_actor::do_turn( player_activity &, Character &who )
{
    item_location _item = item;
    std::string _method = method;
    if( method.empty() ) {
        who.cancel_activity();
        who.invoke_item( _item );
        return;
    }
    who.cancel_activity();
    who.invoke_item( _item, _method );
}

void invoke_item_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "item", item );
    jsout.member( "method", method );

    jsout.end_object();
}

std::unique_ptr<activity_actor> invoke_item_activity_actor::deserialize( JsonValue &jsin )
{
    invoke_item_activity_actor actor( {}, {} );

    JsonObject data = jsin.get_object();

    data.read( "item", actor.item );
    data.read( "method", actor.method );

    return actor.clone();
}

static void chop_single_do_turn( player_activity &act )
{
    const map &here = get_map();
    sfx::play_activity_sound( "tool", "axe",
                              sfx::get_heard_volume( here.get_bub( act.placement ) ) );
    if( calendar::once_every( 1_minutes ) ) {
        //~ Sound of a wood chopping tool at work!
        sounds::sound( here.get_bub( act.placement ), 15, sounds::sound_t::activity, _( "CHK!" ) );
    }
}

void chop_logs_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
}

void chop_logs_activity_actor::do_turn( player_activity &act, Character & )
{
    chop_single_do_turn( act );
}

void chop_logs_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms &pos = here.get_bub( act.placement );
    int log_quan;
    int stick_quan;
    int splint_quan;
    const ter_id &t = here.ter( pos );
    if( t == ter_t_trunk ) {
        log_quan = rng( 2, 3 );
        stick_quan = rng( 0, 3 );
        splint_quan = 0;
    } else if( t == ter_t_stump ) {
        log_quan = rng( 0, 2 );
        stick_quan = 0;
        splint_quan = rng( 5, 15 );
    } else {
        log_quan = 0;
        stick_quan = 0;
        splint_quan = 0;
    }
    for( int i = 0; i != log_quan; ++i ) {
        item obj( itype_log, calendar::turn );
        obj.set_var( "activity_var", who.name );
        //The item may exceed the capacity of the pos and move to another coordinate.So get loc.
        item_location loc = here.add_item_or_charges_ret_loc( pos, obj );
        if( loc ) {
            who.may_activity_occupancy_after_end_items_loc.push_back( loc );
        }

    }
    for( int i = 0; i != stick_quan; ++i ) {
        item obj( itype_stick_long, calendar::turn );
        obj.set_var( "activity_var", who.name );
        //The item may exceed the capacity of the pos and move to another coordinate.So get loc.
        item_location loc = here.add_item_or_charges_ret_loc( pos, obj );
        if( loc ) {
            who.may_activity_occupancy_after_end_items_loc.push_back( loc );
        }
    }
    for( int i = 0; i != splint_quan; ++i ) {
        item obj( itype_splinter, calendar::turn );
        obj.set_var( "activity_var", who.name );
        //The item may exceed the capacity of the pos and move to another coordinate.So get loc.
        item_location loc = here.add_item_or_charges_ret_loc( pos, obj );
        if( loc ) {
            who.may_activity_occupancy_after_end_items_loc.push_back( loc );
        }
    }
    here.ter_set( pos, ter_t_dirt );
    who.add_msg_if_player( m_good, _( "You finish chopping wood." ) );

    act.set_to_null();
}

void chop_logs_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );
    jsout.member( "tool", tool );

    jsout.end_object();
}

std::unique_ptr<activity_actor> chop_logs_activity_actor::deserialize( JsonValue &jsin )
{
    chop_logs_activity_actor actor( {}, {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );
    data.read( "tool", actor.tool );

    return actor.clone();
}

void chop_planks_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
}

void chop_planks_activity_actor::do_turn( player_activity &act, Character & )
{
    chop_single_do_turn( act );
}

void chop_planks_activity_actor::finish( player_activity &act, Character &who )
{
    const int max_planks = 10;
    /** @EFFECT_FABRICATION increases number of planks cut from a log */
    int planks = normal_roll( 2 + who.get_skill_level( skill_fabrication ), 1 );
    int wasted_planks = max_planks - planks;
    int scraps = rng( wasted_planks, wasted_planks * 3 );
    planks = std::min( planks, max_planks );

    map &here = get_map();
    if( planks > 0 ) {
        here.spawn_item( here.get_bub( act.placement ), itype_2x4, planks, 0, calendar::turn );
        who.add_msg_if_player( m_good, n_gettext( "You produce %d plank.", "You produce %d planks.",
                               planks ), planks );
    }
    if( scraps > 0 ) {
        here.spawn_item( here.get_bub( act.placement ), itype_splinter, scraps, 0, calendar::turn );
        who.add_msg_if_player( m_good, n_gettext( "You produce %d splinter.", "You produce %d splinters.",
                               scraps ), scraps );
    }
    if( planks < max_planks / 2 ) {
        who.add_msg_if_player( m_bad, _( "You waste a lot of the wood." ) );
    }
    act.set_to_null();
}

void chop_planks_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );

    jsout.end_object();
}

std::unique_ptr<activity_actor> chop_planks_activity_actor::deserialize( JsonValue &jsin )
{
    chop_planks_activity_actor actor( {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );

    return actor.clone();
}

std::unique_ptr<activity_actor> multi_chop_planks_activity_actor::deserialize( JsonValue & )
{
    multi_chop_planks_activity_actor actor;
    return actor.clone();
}

void chop_tree_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
}

void chop_tree_activity_actor::do_turn( player_activity &act, Character & )
{
    chop_single_do_turn( act );
}

void chop_tree_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms &pos = here.get_bub( act.placement );

    tripoint_rel_ms direction;
    if( !who.is_npc() &&
        ( who.backlog.empty() || who.backlog.front().id() != ACT_MULTIPLE_CHOP_TREES ) ) {
        while( true ) {
            if( const std::optional<tripoint_rel_ms> dir = choose_direction(
                        _( "Select a direction for the tree to fall in." ) ) ) {
                direction = *dir;
                break;
            }
            // try again
        }
    } else {
        creature_tracker &creatures = get_creature_tracker();
        const point_rel_ms main_dir = pos.xy() - who.pos_bub().xy();
        static const int circle_size = 8;
        static constexpr const std::array<point, circle_size> circle = {
            point::east, point::south_east, point::south, point::south_west, point::west,
            point::north_west, point::north, point::north_east
        };
        int circle_center = 0;  //  Initialized as the compiler complained
        for( int i = 0; i < circle_size; i++ ) {
            if( main_dir.raw() == circle[i] ) {
                circle_center = i;
                break;
            }
        }
        std::vector<point> candidates;
        candidates = { main_dir.raw(),                                  // Fall straight away
                       circle[( circle_center + circle_size - 1 ) % circle_size], // Fall away to the left. Adding the full circle to ensure modulo gives a non negative result
                       circle[( circle_center + 1 ) % circle_size],              // Fall away to the right
                       circle[( circle_center + circle_size - 2 ) % circle_size], // Fall to the left
                       circle[( circle_center + 2 ) % circle_size],              // Fall to the right
                       circle[( circle_center + circle_size - 3 ) % circle_size], // Fall towards to the left
                       circle[( circle_center + 3 ) % circle_size]
                     };              // Fall towards to the right
        for( const point &direc : candidates ) {
            bool cantuse = false;
            tripoint_bub_ms proposed_to = pos + point( 3 * direc.x, 3 * direc.y );
            std::vector<tripoint_bub_ms> rough_tree_line = line_to( pos, proposed_to );
            for( const tripoint_bub_ms &elem : rough_tree_line ) {
                if( creatures.creature_at( elem ) ) {
                    cantuse = true;
                    break;
                }
            }
            if( !cantuse ) {
                direction = tripoint_rel_ms( { direc, pos.z() } );
                break;
            }
        }
    }

    here.cut_down_tree( pos, direction.xy() );

    who.add_msg_if_player( m_good, _( "You finish chopping down a tree." ) );
    // sound of falling tree
    here.collapse_at( pos, false, true, false );
    sfx::play_variant_sound( "misc", "timber",
                             sfx::get_heard_volume( here.get_bub( act.placement ) ) );
    get_event_bus().send<event_type::cuts_tree>( who.getID() );
    act.set_to_null();
}

void chop_tree_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );
    jsout.member( "tool", tool );

    jsout.end_object();
}

std::unique_ptr<activity_actor> chop_tree_activity_actor::deserialize( JsonValue &jsin )
{
    chop_tree_activity_actor actor( {}, {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );
    data.read( "tool", actor.tool );

    return actor.clone();
}

std::unordered_set<tripoint_abs_ms> multi_chop_trees_activity_actor::multi_activity_locations(
    Character &you )
{
    return multi_activity_actor::no_same_tile_locations( you, get_type() );
}

std::unique_ptr<activity_actor> multi_chop_trees_activity_actor::deserialize( JsonValue & )
{
    multi_chop_trees_activity_actor actor;
    return actor.clone();
}

void churn_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
}

void churn_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    tripoint_bub_ms examp = here.get_bub( act.placement );

    if( here.ter( examp ).id() == ter_t_greenhouse ) {
        here.ter_set( examp, ter_t_greenhouse_tilled );
        who.add_msg_if_player( _( "You finish preparing the greenhouse here." ) );
    } else {
        here.ter_set( examp, ter_t_dirtmound );
        who.add_msg_if_player( _( "You finish churning up the earth here." ) );
    }
    // Go back to what we were doing before
    // could be player zone activity, or could be NPC multi-farming
    act.set_to_null();
}

void churn_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );
    jsout.member( "tool", tool );

    jsout.end_object();
}

std::unique_ptr<activity_actor> churn_activity_actor::deserialize( JsonValue &jsin )
{
    churn_activity_actor actor( {}, {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );
    data.read( "tool", actor.tool );

    return actor.clone();
}

void fertilize_plant_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void fertilize_plant_activity_actor::finish( player_activity &act, Character &who )
{
    if( !fertilizer.is_valid() ) {
        return;
    }

    map &here = get_map();

    std::list<item> planted;
    if( fertilizer->count_by_charges() ) {
        planted = who.use_charges( fertilizer, 1, craft_reservation::usable_by_automation );
    } else {
        planted = who.use_amount( fertilizer, 1, craft_reservation::usable_by_automation );
    }
    if( planted.empty() ) {
        // Every reachable instance is claimed by a live craft
        act.set_to_null();
        return;
    }

    // Reduce the amount of time it takes until the next stage of the plant by
    // 20% of a seasons length. (default 18.2 days).
    const time_duration fertilizerEpoch = calendar::season_length() * 0.2;

    // Can't use item_stack::only_item() since there might be fertilizer
    map_stack items = here.i_at( plant_position );
    const map_stack::iterator seed = std::find_if( items.begin(), items.end(), []( const item & it ) {
        return it.is_seed();
    } );
    if( seed == items.end() ) {
        debugmsg( "Missing seed for plant at %s", plant_position.to_string() );
        here.i_clear( plant_position );
        here.furn_set( plant_position, furn_str_id::NULL_ID() );
        return;
    }

    // TODO: item should probably clamp the value on its own
    seed->set_birthday( seed->birthday() - fertilizerEpoch );
    // The plant furniture has the NOITEM token which prevents adding items on that square,
    // spawned items are moved to an adjacent field instead, but the fertilizer token
    // must be on the square of the plant, therefore this hack:
    const furn_id &old_furn = here.furn( plant_position );
    here.furn_set( plant_position, furn_str_id::NULL_ID() );
    here.spawn_item( plant_position, fertilizer, 1, 1, calendar::turn );
    here.furn_set( plant_position, old_furn );

    //~ %1$s: plant name, %2$s: fertilizer name
    add_msg( m_info, _( "You fertilize the %1$s with the %2$s." ), seed->get_plant_name(),
             planted.front().tname() );

    act.set_to_null();
}

void fertilize_plant_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "plant_position", plant_position );
    jsout.member( "fertilizer", fertilizer );
    jsout.end_object();
}

std::unique_ptr<activity_actor> fertilize_plant_activity_actor::deserialize( JsonValue &jsin )
{
    fertilize_plant_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "plant_position", actor.plant_position );
    data.read( "fertilizer", actor.fertilizer );

    return actor.clone();
}

std::optional<itype_id> multi_farm_activity_actor::query_fertilizer( Character &you )
{
    std::vector<item_location> f_inv = you.cache_get_items_with( flag_FERTILIZER );
    if( f_inv.empty() ) {
        add_msg( m_info, _( "You have no fertilizer." ) );
        return std::nullopt;
    }

    std::vector<itype_id> f_types;
    std::vector<std::string> f_names;
    for( const item_location &f : f_inv ) {
        if( std::find( f_types.begin(), f_types.end(), f->typeId() ) == f_types.end() ) {
            f_types.push_back( f->typeId() );
            f_names.push_back( f->tname() );
        }
    }

    // Choose fertilizer from list
    int f_index = 0;
    if( f_types.size() > 1 ) {
        f_index = uilist( _( "Use which fertilizer?" ), f_names );
    }
    if( f_index < 0 ) {
        return std::nullopt;
    }

    return f_types[f_index];

}

ret_val<void> multi_farm_activity_actor::can_fertilize( Character &,
        const tripoint_bub_ms &tile )
{
    map &here = get_map();
    if( !here.has_flag_furn( ter_furn_flag::TFLAG_PLANT, tile ) ) {
        return ret_val<void>::make_failure( _( "Tile isn't a plant" ) );
    }
    if( here.i_at( tile ).size() > 1 ) {
        return ret_val<void>::make_failure( _( "Tile is already fertilized" ) );
    }
    return ret_val<void>::make_success();
}

std::unique_ptr<activity_actor> multi_farm_activity_actor::deserialize( JsonValue & )
{
    multi_farm_activity_actor actor;
    return actor.clone();
}

void hand_crank_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void hand_crank_activity_actor::do_turn( player_activity &act, Character &who )
{
    // Hand-crank chargers seem to range from 2 watt (very common easily verified)
    // to 10 watt (suspicious claims from some manufacturers) sustained output.
    // It takes 2.4 minutes to produce 1kj at just slightly under 7 watts (25 kj per hour)
    // time-based instead of speed based because it's a sustained activity
    item &hand_crank_item = *hand_crank_tool;

    int time_to_crank = to_seconds<int>( 144_seconds );
    // Modify for weariness
    time_to_crank /= who.exertion_adjusted_move_multiplier( act.exertion_level() );
    if( calendar::once_every( time_duration::from_seconds( time_to_crank ) ) ) {
        if( hand_crank_item.ammo_capacity( ammo_battery ) > hand_crank_item.ammo_remaining() ) {
            hand_crank_item.ammo_set( itype_battery, hand_crank_item.ammo_remaining() + 1 );
        } else {
            act.set_to_null();
            add_msg( m_info, _( "You've charged the battery completely." ) );
        }
    }
    if( who.get_sleepiness() >= sleepiness_levels::DEAD_TIRED ) {
        act.set_to_null();
        add_msg( m_info, _( "You're too exhausted to keep cranking." ) );
    }
}

void hand_crank_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "hand_crank_tool", hand_crank_tool );
    jsout.end_object();
}

std::unique_ptr<activity_actor> hand_crank_activity_actor::deserialize( JsonValue &jsin )
{
    hand_crank_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "hand_crank_tool", actor.hand_crank_tool );
    return actor.clone();
}

void clear_rubble_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
}

void clear_rubble_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms &pos = here.get_bub( act.placement );
    who.add_msg_if_player( m_info, _( "You clear up the %s." ), here.furnname( pos ) );
    here.furn_set( pos, furn_str_id::NULL_ID() );

    act.set_to_null();

    here.maybe_trigger_trap( pos, who, true );
}

void clear_rubble_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );

    jsout.end_object();
}

std::unique_ptr<activity_actor> clear_rubble_activity_actor::deserialize( JsonValue &jsin )
{
    clear_rubble_activity_actor actor( {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );

    return actor.clone();
}

void firstaid_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
    act.name = name;
}

void firstaid_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();

    static const std::string iuse_name_string( "heal" );

    item_location it = act.targets.front();
    if( !it ) {
        debugmsg( "Lost tool used for healing" );
        act.set_to_null();
        return;
    }
    item *used_tool = it->get_usable_item( iuse_name_string );
    if( used_tool == nullptr ) {
        debugmsg( "Lost tool used for healing" );
        act.set_to_null();
        return;
    }

    const use_function *use_fun = used_tool->get_use( iuse_name_string );
    const heal_actor *actor = dynamic_cast<const heal_actor *>( use_fun->get_actor_ptr() );
    if( actor == nullptr ) {
        debugmsg( "iuse_actor type descriptor and actual type mismatch" );
        act.set_to_null();
        return;
    }

    Character *patient = patientID == get_avatar().getID() ? &get_avatar() :
                         dynamic_cast<Character *>( g->find_npc( patientID ) );
    if( !patient ) {
        debugmsg( "Your patient can no longer be found so you stop using the %s.", name );
        act.set_to_null();
        act.values.clear();
        return;
    }
    const bodypart_id healed = bodypart_id( act.str_values[0] );
    int charges_consumed = actor->finish_using( who, *patient,
                           *used_tool, healed );
    std::list<item>used;
    if( used_tool->has_flag( flag_SINGLE_USE ) ) {
        it.remove_item();
    } else if( used_tool->is_medication() ) {
        if( !it->count_by_charges() ||
            it->use_charges( it, it->typeId(), charges_consumed, used, it.pos_bub( here ) ) ) {
            it.remove_item();
        }
    } else if( used_tool->is_tool() ) {
        if( used_tool->needs_charges_to_use() ) {
            it->activation_consume( charges_consumed, it.pos_bub( here ), &who );
        }
    }

    // Erase activity and values.
    act.set_to_null();
    act.values.clear();

    if( who.is_avatar() ) {
        uistate.open_menu = []() {
            avatar_action::eat_or_use( get_avatar(),
                                       game_menus::inv::consume( uistate.consume_uistate.consume_menu_comestype ) );
        };
    }
}

void firstaid_activity_actor::canceled( player_activity &, Character &who )
{
    if( who.is_avatar() ) {
        uistate.consume_uistate.clear();
    }
}

void firstaid_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );
    jsout.member( "name", name );
    jsout.member( "patientID", patientID );

    jsout.end_object();
}

std::unique_ptr<activity_actor> firstaid_activity_actor::deserialize( JsonValue &jsin )
{
    firstaid_activity_actor actor( {},  {}, {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );
    data.read( "name", actor.name );
    data.read( "patientID", actor.patientID );

    return actor.clone();
}

void forage_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
}

void forage_activity_actor::finish( player_activity &act, Character &who )
{
    // Don't forage if we aren't next to the bush - otherwise we get weird bugs
    bool next_to_bush = false;
    map &here = get_map();
    for( const tripoint_bub_ms &pnt : here.points_in_radius( who.pos_bub(), 1 ) ) {
        if( here.get_abs( pnt ) == act.placement ) {
            next_to_bush = true;
            break;
        }
    }

    if( !next_to_bush ) {
        act.set_to_null();
        return;
    }

    const int veggy_chance = rng( 1, 100 );
    bool found_something = false;

    item_group_id group_id;

    switch( season_of_year( calendar::turn ) ) {
        case SPRING:
            group_id = Item_spawn_data_forage_spring;
            break;
        case SUMMER:
            group_id = Item_spawn_data_forage_summer;
            break;
        case AUTUMN:
            group_id = Item_spawn_data_forage_autumn;
            break;
        case WINTER:
            group_id = Item_spawn_data_forage_winter;
            break;
        default:
            debugmsg( "Invalid season" );
    }

    const tripoint_bub_ms bush_pos = here.get_bub( act.placement );
    here.ter_set( bush_pos, here.get_ter_transforms_into( bush_pos ) );

    // Survival gives a bigger boost, and Perception is leveled a bit.
    // Both survival and perception affect time to forage

    ///\EFFECT_PER slightly increases forage success chance
    ///\EFFECT_SURVIVAL increases forage success chance
    if( veggy_chance < round( who.get_skill_level( skill_survival ) * 3 + who.get_per() - 2 ) ) {
        const std::vector<item *> dropped =
            here.put_items_from_loc( group_id, who.pos_bub(), calendar::turn );
        // map::put_items_from_loc can create multiple items and merge them into one stack.
        // That stack will then appear multiple times in the vector.
        // Remember and check the already handled items to prevent rolling
        // poison/hallucinogen multiple times and print misleading messages.
        std::vector<item *> handled;
        for( item *it : dropped ) {
            if( std::find( handled.rbegin(), handled.rend(), it ) != handled.rend() )  {
                continue;
            }
            handled.push_back( it );
            found_something = true;
            if( it->has_flag( flag_FORAGE_POISON ) && one_in( 10 ) ) {
                it->set_flag( flag_HIDDEN_POISON );
                it->poison = rng( 2, 7 );
            } else if( it->has_flag( flag_FORAGE_HALLU ) && one_in( 10 ) ) {
                it->set_flag( flag_HIDDEN_HALLU );
            }
            who.add_msg_if_player( m_good, _( "You found: %s!" ), it->display_name() );
            who.add_msg_if_npc( m_good, _( "<npcname> found: %s!" ), it->display_name() );
        }
    }
    // 10% to drop a item/items from this group.
    if( one_in( 10 ) ) {
        const std::vector<item *> dropped =
            here.put_items_from_loc( Item_spawn_data_SUS_trash_forest_no_manmade, who.pos_bub(),
                                     calendar::turn );
        // same as above
        std::vector<item *> handled;
        for( item * const &it : dropped ) {
            if( std::find( handled.rbegin(), handled.rend(), it ) != handled.rend() ) {
                continue;
            }
            handled.push_back( it );
            who.add_msg_if_player( m_good, _( "You found: %s!" ), it->display_name() );
            who.add_msg_if_npc( m_good, _( "<npcname> found: %s!" ), it->display_name() );
            found_something = true;
        }
    }

    if( !found_something ) {
        who.add_msg_if_player( _( "You didn't find anything." ) );
        who.add_msg_if_npc( _( "<npcname> didn't find anything." ) );
    }

    iexamine::practice_survival_while_foraging( who );

    act.set_to_null();

    here.maybe_trigger_trap( bush_pos, who, true );
}

void forage_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );

    jsout.end_object();
}

std::unique_ptr<activity_actor> forage_activity_actor::deserialize( JsonValue &jsin )
{
    forage_activity_actor actor( {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );

    return actor.clone();
}

void mend_item_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void mend_item_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    if( !mended_item ) {
        debugmsg( "lost item location for ACT_MEND_ITEM" );
        return;
    }
    item &target = *mended_item;
    if( target.faults.count( mended_fault ) == 0 ) {
        debugmsg( "item %s does not have fault %s", target.tname(), mended_fault.str() );
        return;
    }
    if( mending_method.is_empty() ) {
        debugmsg( "missing fault_fix_id for ACT_MEND_ITEM." );
        return;
    }
    if( !mending_method.is_valid() ) {
        debugmsg( "invalid fault_fix_id '%s' for ACT_MEND_ITEM.", mending_method.str() );
        return;
    }
    const fault_fix &fix = *mending_method;
    const requirement_data &reqs = fix.get_requirements();
    const temp_crafting_inventory &inv = who.crafting_inventory();
    if( !reqs.can_make_with_inventory( &who, inv, is_crafting_component ) ) {
        add_msg( m_info, _( "You are currently unable to mend the %s." ), target.tname() );
        return;
    }
    for( const auto &e : reqs.get_components() ) {
        who.consume_items( e );
    }
    for( const auto &e : reqs.get_tools() ) {
        who.consume_tools( e );
    }
    who.invalidate_crafting_inventory();

    int num_faults_removed = 0;
    for( const ::fault_id &id : fix.faults_removed ) {
        if( target.remove_fault( id ) ) {
            num_faults_removed++;
        }
    }
    for( const ::fault_id &id : fix.faults_added ) {
        target.set_fault( id, true, nullptr );
    }
    for( const auto& [var_name, var_value] : fix.set_variables ) {
        target.set_var( var_name, var_value );
    }
    for( const auto& [var_name, var_value] : fix.adjust_variables_multiply ) {
        const double var_value_multiplier = var_value;
        const double var_oldvalue = target.get_var( var_name, 0.0 );
        target.set_var( var_name, std::round( var_oldvalue * var_value_multiplier ) );
    }

    const std::string start_durability = target.durability_indicator( true );

    if( fix.mod_damage ) {
        target.mod_damage( fix.mod_damage * num_faults_removed );
    }
    if( fix.mod_degradation ) {
        target.set_degradation( target.degradation() + ( fix.mod_degradation * num_faults_removed ) );
    }

    for( const auto& [skill_id, level] : fix.skills ) {
        who.practice( skill_id, 10, static_cast<int>( level * 1.25 ) );
    }

    for( const auto& [proficiency_id, mult] : fix.time_save_profs ) {
        who.practice_proficiency( proficiency_id, fix.time );
    }

    add_msg( m_good, fix.success_msg.translated(), target.tname( 1, false ),
             start_durability, target.durability_indicator( true ) );
}

void mend_item_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "mended_item", mended_item );
    jsout.member( "mended_fault", mended_fault );
    jsout.member( "mending_method", mending_method );

    jsout.end_object();
}

std::unique_ptr<activity_actor> mend_item_activity_actor::deserialize( JsonValue &jsin )
{
    mend_item_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "mended_item", actor.mended_item );
    data.read( "mended_fault", actor.mended_fault );
    data.read( "mending_method", actor.mending_method );

    return actor.clone();
}

item *repair_item_activity_actor::get_repair_tool( player_activity &act )
{
    item *main_tool = nullptr;

    if( vp_tool.has_value() ) {
        main_tool = w_hack.init( vp_tool->first, vp_tool->second ) ?
                    w_hack.get_item() : tool_to_repair_with.get_item();
    } else {
        main_tool = tool_to_repair_with.get_item();
    }


    if( main_tool == nullptr ) {
        debugmsg( "Invalid tool for repair_item_activity_actor" );
        act.set_to_null();
        return nullptr;
    }
    item *used_tool = main_tool->get_usable_item( repair_iuse_actor_name );
    if( used_tool == nullptr ) {
        debugmsg( "Lost tool used for repair_item_activity_actor" );
        act.set_to_null();
        return nullptr;
    }
    return used_tool;
}

void repair_item_activity_actor::start( player_activity &act, Character & )
{
    // processing happens in finish()
    act.moves_total = 0;
    act.moves_left = act.moves_total;
}

void repair_item_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "repaired_item", repaired_item );
    jsout.member( "stage", stage );
    jsout.member( "tool_to_repair_with", tool_to_repair_with );
    jsout.member( "no_menu", no_menu );
    jsout.member( "repair_iuse_actor_name", repair_iuse_actor_name );
    jsout.member( "vp_tool", vp_tool );

    jsout.end_object();
}

std::unique_ptr<activity_actor> repair_item_activity_actor::deserialize( JsonValue &jsin )
{
    repair_item_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "repaired_item", actor.repaired_item );
    data.read( "stage", actor.stage );
    data.read( "tool_to_repair_with", actor.tool_to_repair_with );
    data.read( "no_menu", actor.no_menu );
    data.read( "repair_iuse_actor_name", actor.repair_iuse_actor_name );
    data.read( "vp_tool", actor.vp_tool );

    return actor.clone();
}

void fix_wound_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void fix_wound_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();

    bodypart *bp = who.get_part( healed_bp );

    if( !bp->has_wound( mended_wound ) ) {
        // wound naturally disappeared while we tried to treat it
        return;
    }
    if( mending_method.is_empty() ) {
        debugmsg( "missing wound fix for ACT_TREAT_WOUND." );
        return;
    }
    if( !mending_method.is_valid() ) {
        debugmsg( "invalid wound fix '%s' for ACT_TREAT_WOUND.", mending_method.str() );
        return;
    }
    const wound_fix &fix = *mending_method;
    const requirement_data &reqs = fix.get_requirements();
    const temp_crafting_inventory &inv = who.crafting_inventory();
    if( !reqs.can_make_with_inventory( &who, inv, is_crafting_component ) ) {
        add_msg( m_info, _( "You are currently unable to heal the %s." ), healed_bp->name.translated() );
        return;
    }
    for( const auto &e : reqs.get_components() ) {
        who.consume_items( e, amount );
    }
    for( const auto &e : reqs.get_tools() ) {
        who.consume_tools( e, amount );
    }
    who.invalidate_crafting_inventory();

    for( int i = 0; i < amount; i++ ) {
        for( const wound_type_id &id : fix.wounds_added ) {
            const wound *to_be_removed = bp->get_wound( mended_wound );
            bp->add_wound( id, who, to_be_removed->get_hp_damage() );
        }
    }

    if( fix.mod_hp ) {
        bp->mod_hp_cur( fix.mod_hp * amount );
    }

    for( const wound_skill &sk : fix.skills ) {
        who.practice( sk.skill, 10 * amount, static_cast<int>( sk.level * 1.25 ) );
    }

    for( const wound_proficiency &wound_prof : fix.proficiencies ) {
        who.practice_proficiency( wound_prof.prof, fix.time );
    }

    for( int i = 0; i < amount; i++ ) {
        for( const wound_type_id &id : fix.wounds_removed ) {
            bp->remove_wound( id );
        }
    }

    add_msg( m_good, fix.success_msg.translated() );

    if( who.has_wounds( healed_bp.id() ) ) {
        who.pick_wound_fix( healed_bp );
    }
}

void fix_wound_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "healed_bp", healed_bp );
    jsout.member( "mended_wound", mended_wound );
    jsout.member( "mending_method", mending_method );
    jsout.member( "amount", amount );

    jsout.end_object();
}

std::unique_ptr<activity_actor> fix_wound_activity_actor::deserialize( JsonValue &jsin )
{
    fix_wound_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "healed_bp", actor.healed_bp );
    data.read( "mended_wound", actor.mended_wound );
    data.read( "mending_method", actor.mending_method );
    data.read( "amount", actor.amount );

    return actor.clone();
}

void gunmod_add_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
    act.name = name;
}

void gunmod_add_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    // first unpack all of our arguments
    if( act.values.size() != 4 ) {
        debugmsg( "Insufficient arguments to ACT_GUNMOD_ADD" );
        return;
    }

    item &gun = *act.targets.at( 0 );
    item &mod = *act.targets.at( 1 );

    // chance of success (%)
    const int roll = act.values[1];
    // chance of damage (%)
    const int risk = act.values[2];

    // any tool charges used during installation
    const itype_id tool( act.name );
    const int qty = act.values[3];

    if( !gun.is_gunmod_compatible( mod ).success() ) {
        debugmsg( "Invalid arguments in ACT_GUNMOD_ADD" );
        return;
    }

    if( !tool.is_empty() && qty > 0 ) {
        who.use_charges( tool, qty );
    }

    if( rng( 0, 100 ) <= roll ) {
        add_msg( m_good, _( "You successfully attached the %1$s to your %2$s." ), mod.tname(),
                 gun.tname() );
        gun.put_in( who.i_rem( &mod ), pocket_type::MOD );
        gun.on_contents_changed();

    } else if( rng( 0, 100 ) <= risk ) {
        if( gun.inc_damage() ) {
            // Remove irremovable mods prior to destroying the gun
            for( item *mod : gun.gunmods() ) {
                if( mod->is_irremovable() ) {
                    who.remove_item( *mod );
                }
            }
            add_msg( m_bad, _( "You failed at installing the %s and destroyed your %s!" ), mod.tname(),
                     gun.tname() );
            who.i_rem( &gun );
        } else {
            add_msg( m_bad, _( "You failed at installing the %s and damaged your %s!" ), mod.tname(),
                     gun.tname() );
        }

    } else {
        add_msg( m_info, _( "You failed at installing the %s." ), mod.tname() );
    }
}

void gunmod_add_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );
    jsout.member( "name", name );

    jsout.end_object();
}

std::unique_ptr<activity_actor> gunmod_add_activity_actor::deserialize( JsonValue &jsin )
{
    gunmod_add_activity_actor actor( {}, {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );
    data.read( "name", actor.name );

    return actor.clone();
}

void toolmod_add_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void toolmod_add_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    if( !tool_to_mod || !mod_installed ) {
        debugmsg( "toolmod_add_activity_actor lost target tool or toolmod" );
        return;
    }
    who.add_msg_if_player( m_good, _( "You successfully attached the %1$s to your %2$s." ),
                           mod_installed->tname(), tool_to_mod->tname() );
    tool_to_mod->put_in( *mod_installed, pocket_type::MOD );
    tool_to_mod->on_contents_changed();
    mod_installed.remove_item();
}

void toolmod_add_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "tool_to_mod", tool_to_mod );
    jsout.member( "mod_installed", mod_installed );

    jsout.end_object();
}

std::unique_ptr<activity_actor> toolmod_add_activity_actor::deserialize( JsonValue &jsin )
{
    toolmod_add_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "tool_to_mod", actor.tool_to_mod );
    data.read( "mod_installed", actor.mod_installed );

    return actor.clone();
}

void longsalvage_activity_actor::start( player_activity &act, Character & )
{
    //todo: refactor the actor to process items in ::do_turn, then remove setting the moves to 0
    //this currently still can't get interrupted before you get attacked
    act.moves_left = 0;
}

void longsalvage_activity_actor::finish( player_activity &act, Character &who )
{
    if( !salvage_tool.valid() ) {
        debugmsg( "Lost tool used for long salvage" );
        act.set_to_null();
        return;
    }
    static const std::string salvage_string = "salvage";
    map &here = get_map();
    map_stack items = here.i_at( who.pos_bub() );
    item *found_usable_item = salvage_tool->get_usable_item( salvage_string );
    if( found_usable_item == nullptr ) {
        debugmsg( "Lost tool used for long salvage" );
        act.set_to_null();
        return;
    }

    const use_function *use_fun = salvage_tool->get_use( salvage_string );
    const salvage_actor *actor = dynamic_cast<const salvage_actor *>( use_fun->get_actor_ptr() );
    if( actor == nullptr ) {
        debugmsg( "iuse_actor type descriptor and actual type mismatch" );
        act.set_to_null();
        return;
    }

    for( item &it : items ) {
        // Check first and only if possible attempt it with player char
        // This suppresses warnings unless it is an item the player wears
        if( actor->valid_to_cut_up( nullptr, it ) ) {
            item_location item_loc( map_cursor( who.pos_abs() ), &it );
            actor->try_to_cut_up( who, *salvage_tool, item_loc );
            return;
        }
    }

    add_msg( _( "You finish salvaging." ) );
    act.set_to_null();
}

void longsalvage_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "salvage_tool", salvage_tool );

    jsout.end_object();
}

std::unique_ptr<activity_actor> longsalvage_activity_actor::deserialize( JsonValue &jsin )
{
    longsalvage_activity_actor actor;

    JsonObject data = jsin.get_object();

    // REMOVE "index" AFTER 0.K
    if( data.has_member( "index" ) ) {
        int index = 0;
        // don't attempt to find an item, let activity from legacy save fail safely
        data.read( "index", index );
    }
    data.read( "salvage_tool", actor.salvage_tool );

    return actor.clone();
}

void pickaxe_activity_actor::do_turn( player_activity &, Character & )
{
    const tripoint_bub_ms &pos = get_map().get_bub( mined_location );
    sfx::play_activity_sound( "tool", "pickaxe", sfx::get_heard_volume( pos ) );
    // each turn is too much
    if( calendar::once_every( 1_minutes ) ) {
        //~ Sound of a Pickaxe at work!
        sounds::sound( pos, 30, sounds::sound_t::destructive_activity, _( "CHNK!  CHNK!  CHNK!" ) );
    }
}

void jackhammer_activity_actor::do_turn( player_activity &, Character & )
{
    const tripoint_bub_ms &pos = get_map().get_bub( mined_location );
    sfx::play_activity_sound( "tool", "pickaxe", sfx::get_heard_volume( pos ) );
    // each turn is too much
    if( calendar::once_every( 1_minutes ) ) {
        //~ Sound of a Pickaxe at work!
        sounds::sound( pos, 30, sounds::sound_t::destructive_activity, _( "CHNK!  CHNK!  CHNK!" ) );
    }
}

void pickaxe_activity_actor::mining_strain( Character &who )
{
    if( who.is_avatar() ) {
        map &here = get_map();
        const tripoint_bub_ms mined_location_bub = here.get_bub( mined_location );
        const int helpersize = get_player_character().get_num_crafting_helpers( 3 );
        if( here.is_bashable( mined_location_bub ) &&
            here.has_flag( ter_furn_flag::TFLAG_SUPPORTS_ROOF, mined_location_bub ) &&
            here.ter( mined_location_bub ) != ter_t_tree ) {
            // Tunneling through solid rock is sweaty, backbreaking work
            // Betcha wish you'd opted for the J-Hammer
            if( who.has_trait( trait_STOCKY_TROGLO ) ) {
                who.mod_pain( std::max( 0, ( 1 * static_cast<int>( rng( 0, 3 ) ) ) - helpersize ) );
            } else {
                who.mod_pain( std::max( 0, ( 2 * static_cast<int>( rng( 1, 3 ) ) ) - helpersize ) );
            }
        }
    }
}

void mine_activity_actor::start( player_activity &act, Character & )
{
    act.moves_left = to_moves<int>( mining_duration );
}

void mine_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms &pos = here.get_bub( mined_location );

    here.destroy( pos, true );

    who.add_msg_player_or_npc( m_good,
                               _( "You finish digging." ),
                               _( "<npcname> finishes digging." ) );
    mining_strain( who );

    if( mining_tool && mining_tool->needs_charges_to_use() ) {
        mining_tool->consume_tool_uses( 1, get_map(), tripoint_bub_ms::zero, &who );
    }

    act.set_to_null();
    if( !who.backlog.empty() && who.backlog.front().id() == ACT_MULTIPLE_MINE ) {
        for( item &elem : here.i_at( pos ) ) {
            elem.set_var( "activity_var", who.name );
            who.may_activity_occupancy_after_end_items_loc.emplace_back( map_cursor{ here.get_abs( pos ) },
                    &elem );
        }
    }
}

void mine_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "mining_tool", mining_tool );
    jsout.member( "mined_location", mined_location );
    jsout.member( "mining_duration", mining_duration );

    jsout.end_object();
}

JsonObject mine_activity_actor::deserialize_base( JsonValue &jsin )
{
    JsonObject data = jsin.get_object();

    data.read( "mining_tool", mining_tool );
    data.read( "mined_location", mined_location );
    data.read( "mining_duration", mining_duration );

    return data;
}

std::unique_ptr<activity_actor> pickaxe_activity_actor::deserialize( JsonValue &jsin )
{
    pickaxe_activity_actor actor;
    actor.deserialize_base( jsin );
    return actor.clone();
}

std::unique_ptr<activity_actor> jackhammer_activity_actor::deserialize( JsonValue &jsin )
{
    jackhammer_activity_actor actor;
    actor.deserialize_base( jsin );
    return actor.clone();
}

std::unordered_set<tripoint_abs_ms> multi_mine_activity_actor::multi_activity_locations(
    Character &you )
{
    return multi_activity_actor::no_same_tile_locations( you, get_type() );
}

void mop_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
}

void mop_activity_actor::finish( player_activity &act, Character &who )
{
    // Blind character have a 1/3 chance of actually mopping.
    const bool will_mop = one_in( who.is_blind() ? 1 : 3 );
    if( will_mop ) {
        map &here = get_map();
        here.mop_spills( here.get_bub( act.placement ) );
    }
    act.set_to_null();
}

void mop_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );

    jsout.end_object();
}

std::unique_ptr<activity_actor> mop_activity_actor::deserialize( JsonValue &jsin )
{
    mop_activity_actor actor( {} );

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );

    return actor.clone();
}

std::unique_ptr<activity_actor> multi_mop_activity_actor::deserialize( JsonValue & )
{
    multi_mop_activity_actor actor;
    return actor.clone();
}

void zone_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );
    jsout.member( "num_processed", num_processed );
    jsout.member( "stage", stage );
    jsout.member( "coord_set", coord_set );
    jsout.member( "placement", placement );

    jsout.end_object();
}

std::unique_ptr<activity_actor> unload_loot_activity_actor::deserialize( JsonValue &jsin )
{
    unload_loot_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );
    data.read( "num_processed", actor.num_processed );
    data.read( "stage", actor.stage );
    data.read( "coord_set", actor.coord_set );
    data.read( "placement", actor.placement );

    return actor.clone();
}

void zone_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = moves;
    act.moves_left = moves;
}

void unload_loot_activity_actor::stage_init( player_activity &, Character &you )
{

    const zone_manager &mgr = zone_manager::get_manager();
    const faction_id fac_id = you.get_faction_id();
    const tripoint_abs_ms abspos = you.pos_abs();

    coord_set.clear();
    for( const tripoint_abs_ms &p :
         mgr.get_near( zone_type_UNLOAD_ALL, abspos, MAX_VIEW_DISTANCE, nullptr,
                       fac_id ) ) {
        coord_set.insert( p );
    }

    for( const tripoint_abs_ms &p :
         mgr.get_near( zone_type_STRIP_CORPSES, abspos, MAX_VIEW_DISTANCE, nullptr,
                       fac_id ) ) {
        coord_set.insert( p );
    }
    stage = THINK;
}

bool unload_loot_activity_actor::stage_think( player_activity &act, Character &you )
{

    const zone_manager &mgr = zone_manager::get_manager();
    map &here = get_map();
    const faction_id fac_id = you.get_faction_id();
    const tripoint_abs_ms abspos = you.pos_abs();

    // initialize num_processed
    num_processed = 0;
    std::vector<tripoint_abs_ms> src_set;
    src_set.reserve( coord_set.size() );
    for( const tripoint_abs_ms &p : coord_set ) {
        src_set.emplace_back( p );
    }
    // sort source tiles by distance
    const auto &src_sorted = get_sorted_tiles_by_distance( abspos, src_set );

    for( const tripoint_abs_ms &src : src_sorted ) {
        placement = src;
        coord_set.erase( src );

        const tripoint_bub_ms &src_bub = here.get_bub( src );
        if( !here.inbounds( src_bub ) ) {
            if( zone_sorting::sorter_out_of_bounds( you, unload_loot_activity_actor() ) ) {
                return false;
            }
            if( !zone_sorting::route_to_destination( you, act, src_bub, stage ) ) {
                continue;
            }
            return false;
        }

        if( zone_sorting::ignore_zone_position( you, src, mgr.has( zone_type_LOOT_IGNORE, src,
                                                fac_id ) ) ) {
            continue;
        }

        //nothing to sort?
        const std::optional<vpart_reference> ovp = here.veh_at( src_bub ).cargo();
        if( ( !ovp || ovp->items().empty() ) && here.i_at( src_bub ).empty() ) {
            continue;
        }

        bool is_adjacent_or_closer = square_dist( you.pos_bub(), src_bub ) <= 1;
        // before we unload any item, check if player is at or
        // adjacent to the loot source tile
        if( !is_adjacent_or_closer ) {
            if( !zone_sorting::route_to_destination( you, act, src_bub, stage ) ) {
                continue;
            }
            return false;
        }
        stage = DO;
        break;
    }
    return true;
}

void unload_loot_activity_actor::stage_do( player_activity &, Character &you )
{

    const zone_manager &mgr = zone_manager::get_manager();
    const map &here = get_map();
    const tripoint_abs_ms src( placement );
    const tripoint_bub_ms src_bub = here.get_bub( src );
    const faction_id fac_id = you.get_faction_id();

    bool is_adjacent_or_closer = square_dist( you.pos_bub(), src_bub ) <= 1;
    // before we move any item, check if player is at or
    // adjacent to the loot source tile
    if( !is_adjacent_or_closer ) {
        stage = THINK;
        return;
    }

    zone_sorting::zone_items items = zone_sorting::populate_items( src_bub );

    zone_sorting::unload_sort_options zone_unload_options = zone_sorting::set_unload_options( you, src,
            false );

    const std::optional<vpart_reference> vp = here.veh_at( src_bub ).cargo();

    //Skip items that have already been processed
    for( auto it = items.begin() + num_processed; it < items.end(); ++it ) {

        item &thisitem = *it->first;

        // skip unpickable liquid
        if( thisitem.made_of_from_type( phase_id::LIQUID ) ) {
            ++num_processed;
            continue;
        }

        // skip favorite items in ignore favorite zones
        if( thisitem.is_favorite && mgr.has( zone_type_LOOT_IGNORE_FAVORITES, src, fac_id ) ) {
            ++num_processed;
            continue;
        }

        const std::unordered_set<tripoint_abs_ms> dest_set;

        item_location loc;
        if( it->second ) {
            loc = item_location( vehicle_cursor( vp->vehicle(), vp->part_index() ), it->first );
        } else {
            loc = item_location( map_cursor( src ), it->first );
        }
        zone_sorting::unload_item( you, src,
                                   zone_unload_options, it->second ? vp : std::nullopt, loc, dest_set,
                                   num_processed );

        if( you.get_moves() <= 0 ) {
            return;
        }
    }

    //this location is sorted
    stage = THINK;
}

void vehicle_activity_actor::start( player_activity &act, Character & )
{
    act.moves_left = to_moves<int>( vehicle_act_duration );
}

void vehicle_activity_actor::finish( player_activity &act, Character &you )
{
    map &here = get_map();
    //Grab this now, in case the vehicle gets shifted
    const optional_vpart_position vp = here.veh_at( here.get_bub( vp_location ) );
    complete_vehicle( act, you );
    // complete_vehicle set activity type to NULL if the vehicle
    // was completely dismantled, otherwise the vehicle still exist and
    // is to be examined again.
    if( act.is_null() ) {
        if( you.is_npc() ) {
            npc *you_as_npc = you.as_npc();
            you_as_npc->revert_after_activity();
            you_as_npc->set_moves( 0 );
        }
        return;
    }
    act.set_to_null();
    if( !you.is_npc() ) {
        if( vp ) {
            here.invalidate_map_cache( here.get_abs_sub().z() );
            // TODO: Z (and also where the activity is queued)
            // Or not, because the vehicle coordinates are dropped anyway
            if( you.backlog.empty() || !you.backlog.front().is_multi_type() ) {
                const point_rel_ms &mount_loc = vp_mount_location.xy();
                if( vp->vehicle().is_appliance() ) {
                    g->exam_appliance( vp->vehicle(), mount_loc );
                } else {
                    g->exam_vehicle( vp->vehicle(), mount_loc );
                }
            }
            return;
        } else {
            debugmsg( "process_activity ACT_VEHICLE: vehicle not found" );
        }
    }
}

void vehicle_activity_actor::complete_vehicle( player_activity &act, Character &you )
{
    map &here = get_map();
    const tripoint_abs_ms &act_pos = vp_location;
    optional_vpart_position ovp = here.veh_at( act_pos );
    if( !ovp ) {
        // so the vehicle could have lost some of its parts from other NPCS works
        // during this player/NPCs activity.
        // check the vehicle points that were stored at beginning of activity.
        for( const tripoint_abs_ms &pt : vehicle_points ) {
            ovp = here.veh_at( here.get_bub( pt ) );
            if( ovp ) {
                break;
            }
        }
        // check again, to see if it really is a case of vehicle gone missing.
        if( !ovp ) {
            debugmsg( "Activity ACT_VEHICLE: vehicle not found" );
            return;
        }
    }

    vehicle &veh = ovp->vehicle();
    const point_rel_ms &d = vp_mount_location_opp.xy();
    const vpart_id part_id = vp_id;
    const vpart_info &vpinfo = part_id.obj();
    const int vp_ind = vp_index;

    switch( sub_activity ) {
        case VEHICLE_INSTALL: {
            const temp_crafting_inventory &inv = you.crafting_inventory();
            const requirement_data reqs = vpinfo.install_requirements();
            if( !reqs.can_make_with_inventory( &you, inv, is_crafting_component, 1, craft_flags::none,
                                               false ) ) {
                you.add_msg_player_or_npc( m_info,
                                           _( "You don't meet the requirements to install the %s." ),
                                           _( "<npcname> doesn't meet the requirements to install the %s." ),
                                           vpinfo.name() );
                break;
            }

            // consume items extracting a match for the parts base item
            item base;
            std::vector<item> installed_with;
            for( const std::vector<item_comp> &e : reqs.get_components() ) {
                for( item &obj : you.consume_items( e, 1, is_crafting_component, [&vpinfo]( const itype_id & itm ) {
                return itm == vpinfo.base_item;
            }, false, true ) ) {
                    if( obj.typeId() == vpinfo.base_item ) {
                        base = obj;
                    } else {
                        installed_with.push_back( obj );
                    }
                }
            }
            if( base.is_null() ) {
                if( !you.has_trait( trait_DEBUG_HS ) ) {
                    add_msg( m_info, _( "Could not find base part in requirements for %s." ), vpinfo.name() );
                    break;
                } else {
                    base = item( vpinfo.base_item );
                }
            }

            for( const auto &e : reqs.get_tools() ) {
                you.consume_tools( e );
            }

            you.invalidate_crafting_inventory();
            const int partnum = veh.install_part( here, d, part_id, std::move( base ), installed_with );
            if( partnum < 0 ) {
                debugmsg( "complete_vehicle install part fails dx=%d dy=%d id=%s",
                          d.x(), d.y(), part_id.c_str() );
                break;
            }
            ::vehicle_part &vp_new = veh.part( partnum );
            here.add_vehicle_to_cache( &veh );
            if( vp_new.info().variants.size() > 1 ) {
                veh_shape( here, veh ).change_part_shape( vpart_reference( veh, partnum ) );
            }

            // Need map-relative coordinates to compare to output of look_around.
            // Need to call coord_translate() directly since it's a new part.
            const point_rel_ms q = veh.coord_translate( d );

            if( vpinfo.has_flag( VPFLAG_CONE_LIGHT ) ||
                vpinfo.has_flag( VPFLAG_WIDE_CONE_LIGHT ) ||
                vpinfo.has_flag( VPFLAG_HALF_CIRCLE_LIGHT ) ) {
                orient_part( here, &veh, vpinfo, partnum, q );
            }

            const tripoint_bub_ms vehp = veh.pos_bub( here ) + tripoint_rel_ms( q, 0 );
            // TODO: allow boarding for non-players as well.
            Character *const pl = get_creature_tracker().creature_at<Character>( vehp );
            if( vpinfo.has_flag( VPFLAG_BOARDABLE ) && pl ) {
                here.board_vehicle( vehp, pl );
            }

            you.add_msg_if_player( m_good, _( "You install a %1$s into the %2$s." ), vp_new.name(), veh.name );

            for( const auto &sk : vpinfo.install_skills ) {
                you.practice( sk.first, veh_utils::calc_xp_gain( vpinfo, sk.first, you ) );
            }
            here.add_vehicle_to_cache( &veh );
            break;
        }

        case VEHICLE_REPAIR: {
            vehicle_part &vp = veh.part( vp_ind );
            veh_utils::repair_part( here, veh, vp, you );
            break;
        }

        case VEHICLE_REFILL: {
            if( !refill_location ) {
                debugmsg( "Activity ACT_VEHICLE: missing refill source" );
                break;
            }

            item_location &src = refill_location;
            vehicle_part &vp = veh.part( vp_ind );
            if( vp.is_tank() && src->is_container() && !src->empty() ) {
                item_location contained( src, &src->only_item() );
                contained->charges -= vp.base.fill_with( *contained, contained->charges );

                contents_change_handler handler;
                handler.unseal_pocket_containing( contained );

                // if code goes here, we can assume "vp" has already refilled with "contained" something.
                int remaining_ammo_capacity = vp.ammo_capacity( contained->ammo_type() ) - vp.ammo_remaining(
                                              );

                if( remaining_ammo_capacity ) {
                    //~ 1$s vehicle name, 2$s tank name
                    you.add_msg_if_player( m_good, _( "You refill the %1$s's %2$s." ), veh.name, vp.name() );
                } else {
                    //~ 1$s vehicle name, 2$s tank name
                    you.add_msg_if_player( m_good, _( "You completely refill the %1$s's %2$s." ), veh.name, vp.name() );
                }

                if( contained->charges == 0 ) {
                    contained.remove_item();
                } else {
                    you.add_msg_if_player( m_good, _( "There's some left over!" ) );
                }

                handler.handle_by( you );
            } else if( vp.is_fuel_store() ) {
                contents_change_handler handler;
                handler.unseal_pocket_containing( src );

                int qty = src->charges;
                vp.base.reload( you, std::move( src ), qty );

                //~ 1$s vehicle name, 2$s reactor name
                you.add_msg_if_player( m_good, _( "You refuel the %1$s's %2$s." ), veh.name, vp.name() );

                handler.handle_by( you );
            } else {
                debugmsg( "vehicle part is not reloadable" );
                break;
            }

            veh.invalidate_mass();
            break;
        }

        case VEHICLE_REMOVE_APPLIANCE:
        case VEHICLE_REMOVE: {
            int vp_index_copy = vp_ind;
            if( vp_index_copy >= veh.part_count() ) {
                vp_index_copy = veh.get_next_shifted_index( vp_index_copy, you );
                if( vp_index_copy == -1 ) {
                    you.add_msg_if_player( m_info,
                                           //~ 1$s is the vehicle part name
                                           _( "The %1$s has already been removed by someone else." ),
                                           vpinfo.name() );
                    return;
                }
            }
            vehicle_part *vp = &veh.part( vp_index_copy );
            const vpart_info &vpi = vp->info();
            const bool appliance_removal = sub_activity == VEHICLE_REMOVE_APPLIANCE;
            const bool wall_wire_removal = appliance_removal && vpi.id == vpart_ap_wall_wiring;
            const bool broken = vp->is_broken();
            const bool smash_remove = vpi.has_flag( "SMASH_REMOVE" );
            if( get_craft_reservations().vehicle_part_reserved( vp->get_base().uid().get_value() ) ) {
                //~  1$s is the vehicle part name
                add_msg( m_info, _( "The %1$s is in use by an unattended craft." ), vpi.name() );
                break;
            }
            const temp_crafting_inventory &inv = you.crafting_inventory();
            const requirement_data &reqs = vpi.removal_requirements();
            if( !reqs.can_make_with_inventory( &you, inv, is_crafting_component ) ) {
                //~  1$s is the vehicle part name
                add_msg( m_info, _( "You don't meet the requirements to remove the %1$s." ), vpi.name() );
                break;
            }
            for( const auto &e : reqs.get_components() ) {
                you.consume_items( e, 1, is_crafting_component );
            }
            for( const auto &e : reqs.get_tools() ) {
                you.consume_tools( e );
            }

            you.invalidate_crafting_inventory();

            // This will be a list of all the items which arise from this removal.
            std::list<item> resulting_items;

            // First we get all the contents of the part
            vehicle_stack contents = veh.get_items( *vp );
            resulting_items.insert( resulting_items.end(), contents.begin(), contents.end() );
            contents.clear();

            if( broken ) {
                you.add_msg_if_player( _( "You remove the broken %1$s from the %2$s." ), vp->name(), veh.name );
            } else if( smash_remove ) {
                you.add_msg_if_player( _( "You smash the %1$s to bits, removing it from the %2$s." ),
                                       vp->name(), veh.name );
            } else {
                you.add_msg_if_player( _( "You remove the %1$s from the %2$s." ), vp->name(), veh.name );
            }

            if( wall_wire_removal ) {
                veh.part_to_item( here, *vp ); // what's going on here? this line isn't doing anything...
            } else if( vpi.has_flag( "TOW_CABLE" ) ) {
                veh.invalidate_towing( here, true, &you );
            } else if( broken ) {
                item_group::ItemList pieces = vp->pieces_for_broken_part();
                resulting_items.insert( resulting_items.end(), pieces.begin(), pieces.end() );
            } else {
                if( smash_remove ) {
                    item_group::ItemList pieces = vp->pieces_for_broken_part();
                    resulting_items.insert( resulting_items.end(), pieces.begin(), pieces.end() );
                } else {
                    resulting_items.push_back( veh.removed_part( here, *vp ) );

                    // damage reduces chance of success (0.8^damage_level)
                    const double component_success_chance = std::pow( 0.8, vp->damage_level() );
                    const double charges_min = std::clamp( component_success_chance, 0.0, 1.0 );
                    const double charges_max = std::clamp( component_success_chance + 0.1, 0.0, 1.0 );
                    for( item &it : vp->get_salvageable() ) {
                        if( it.count_by_charges() ) {
                            const int charges_befor = it.charges;
                            it.charges *= rng_float( charges_min, charges_max );
                            const int charges_destroyed = charges_befor - it.charges;
                            if( charges_destroyed > 0 ) {
                                you.add_msg_player_or_npc( m_bad,
                                                           _( "You fail to recover %1$d %2$s." ),
                                                           _( "<npcname> fails to recover %1$d %2$s." ),
                                                           charges_destroyed,
                                                           it.type_name( charges_destroyed ) );
                            }
                            if( it.charges > 0 ) {
                                resulting_items.push_back( it );
                            }
                        } else if( component_success_chance > rng_float( 0, 1 ) ) {
                            resulting_items.push_back( it );
                        } else {
                            you.add_msg_player_or_npc( m_bad,
                                                       _( "You fail to recover %1$s." ),
                                                       _( "<npcname> fails to recover %1$s." ),
                                                       it.type_name() );
                        }
                    }
                }
                for( const std::pair<const skill_id, int> &sk : vpi.install_skills ) {
                    // removal is half as educational as installation
                    you.practice( sk.first, veh_utils::calc_xp_gain( vpi, sk.first, you ) / 2 );
                }
            }

            // Power cables must remove parts from the target vehicle, too.
            if( vpi.has_flag( VPFLAG_POWER_TRANSFER ) ) {
                veh.remove_remote_part( here, *vp );
            }

            if( appliance_removal && veh.part_count() > 1 ) {
                // Split up power grids
                veh.find_and_split_vehicles( here, { vp_index } );
                veh.part_removal_cleanup( here );
                // Ensure the position, pivot, and precalc points are up-to-date
                veh.pos -= veh.pivot_anchor[0];
                veh.precalc_mounts( 0, veh.turn_dir, point_rel_ms::zero );
                here.rebuild_vehicle_level_caches();

                if( auto newpart = here.veh_at( act_pos ).part_with_feature( VPFLAG_APPLIANCE, false ) ) {
                    vp = &newpart->part();
                } else {
                    debugmsg( "No appliance part left to remove after splitting vehicle!" );
                    vp = nullptr;
                }
                //always stop after removing an appliance
                act.set_to_null();
            }

            // Save these values now so they aren't lost when parts or vehicles are destroyed.
            const point_rel_ms part_mount = vp->mount;
            const tripoint_bub_ms part_pos = veh.bub_part_pos( here, *vp );

            veh.unlink_cables( here, part_mount, you,
                               false, /* unneeded as items will be unlinked if the connected part is removed */
                               appliance_removal || vpi.location == vpart_location_structure,
                               appliance_removal || vpi.has_flag( VPFLAG_CABLE_PORTS ) || vpi.has_flag( VPFLAG_BATTERY ) );

            if( veh.part_count_real() <= 1 ) {
                you.add_msg_if_player( _( "You completely dismantle the %s." ), veh.name );
                act.set_to_null();
                // destroy vehicle clears the cache
                here.destroy_vehicle( &veh );
            } else if( vp ) {
                veh.remove_part( *vp );
                // part_removal_cleanup calls refresh, so parts_at_relative is valid
                veh.part_removal_cleanup( here );
                if( veh.parts_at_relative( part_mount, true ).empty() ) {
                    here.clear_vehicle_point_from_cache( &veh, part_pos );
                }
            }
            // This will be part of an NPC "job" where they need to clean up the activity
            // items afterwards
            if( you.is_npc() ) {
                for( item &it : resulting_items ) {
                    it.set_var( "activity_var", you.name );
                }
            }
            // Finally, put all the results somewhere (we wanted to wait until this
            // point because we don't want to put them back into the vehicle part
            // that just got removed).
            std::vector<item_location> locs = put_into_vehicle_or_drop_ret_locs( you,
                                              item_drop_reason::deliberate,
                                              resulting_items );
            if( you.is_npc() ) {
                for( const item_location &itl : locs ) {
                    you.may_activity_occupancy_after_end_items_loc.push_back( itl );
                }
            }
            break;
        }
        case VEHICLE_UNPLUG: {
            // Unplug action just sheds loose connections,
            // assuming vehicle::shed_loose_parts was already called so that
            // the removed parts have had time to be processed
            you.add_msg_if_player( _( "You disconnect the %s's power connection." ), veh.name );
            break;
        }
        default: {
            break;
        }
    }
    you.invalidate_crafting_inventory();
    you.invalidate_weight_carried_cache();
}

void vehicle_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "sub_activity", sub_activity );
    jsout.member( "vehicle_act_duration", vehicle_act_duration );
    jsout.member( "vehicle_points", vehicle_points );
    jsout.member( "vp_location", vp_location );
    jsout.member( "vp_mount_location", vp_mount_location );
    jsout.member( "vp_mount_location_opp", vp_mount_location_opp );
    jsout.member( "vp_index", vp_index );
    jsout.member( "vp_id", vp_id );
    jsout.member( "refill_location", refill_location );
    jsout.end_object();
}

std::unique_ptr<activity_actor> vehicle_activity_actor::deserialize( JsonValue &jsin )
{
    vehicle_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "sub_activity", actor.sub_activity );
    data.read( "vehicle_act_duration", actor.vehicle_act_duration );
    data.read( "vehicle_points", actor.vehicle_points );
    data.read( "vp_location", actor.vp_location );
    data.read( "vp_mount_location", actor.vp_mount_location );
    data.read( "vp_mount_location_opp", actor.vp_mount_location_opp );
    data.read( "vp_index", actor.vp_index );
    data.read( "vp_id", actor.vp_id );
    data.read( "refill_location", actor.refill_location );

    return actor.clone();
}

std::optional<requirement_id> multi_vehicle_deconstruct_activity_actor::multi_activity_requirements(
    Character &you,
    activity_reason_info &act_info, const tripoint_bub_ms &src_loc, const zone_data * )
{
    return multi_activity_actor::vehicle_work_requirements( you, act_info, src_loc );
}

std::unique_ptr<activity_actor> multi_vehicle_deconstruct_activity_actor::deserialize( JsonValue & )
{
    multi_vehicle_deconstruct_activity_actor actor;
    return actor.clone();
}

std::optional<requirement_id> multi_vehicle_repair_activity_actor::multi_activity_requirements(
    Character &you,
    activity_reason_info &act_info, const tripoint_bub_ms &src_loc, const zone_data * )
{
    return multi_activity_actor::vehicle_work_requirements( you, act_info, src_loc );
}

std::unique_ptr<activity_actor> multi_vehicle_repair_activity_actor::deserialize( JsonValue & )
{
    multi_vehicle_repair_activity_actor actor;
    return actor.clone();
}


bool vehicle_folding_activity_actor::fold_vehicle( Character &p, bool check_only ) const
{
    map &here = get_map();
    const optional_vpart_position vp = here.veh_at( target_pos );
    if( !vp ) {
        debugmsg( "Lost ACT_VEHICLE_FOLD target vehicle" );
        return false;
    }
    vehicle &veh = vp->vehicle();

    if( !veh.is_foldable() ) {
        p.add_msg_if_player( m_warning, _( "%s cannot be folded." ), veh.name );
        return false;
    }

    const temp_crafting_inventory &inv = p.crafting_inventory();
    for( const vpart_reference &vp : veh.get_all_parts() ) {
        for( const itype_id &tool : vp.info().get_folding_tools() ) {
            if( !inv.has_tools( tool, 1 ) ) {
                p.add_msg_if_player( _( "You need %s to do it!" ), item::nname( tool ) );
                return false;
            }
        }
    }

    if( veh.velocity != 0 ) {
        p.add_msg_if_player( m_warning, _( "You can't fold the %s while it's in motion." ), veh.name );
        return false;
    }

    if( check_only ) {
        return true; // bail out early if we're just checking
    }

    // Drop cargo to ground
    // TODO: make cargo shuffling add time to activity
    for( const vpart_reference &vpr : veh.get_any_parts( VPFLAG_CARGO ) ) {
        vehicle_stack cargo = vpr.items();
        for( const item &elem : cargo ) {
            here.add_item_or_charges( veh.pos_bub( here ), elem );
        }
        cargo.clear();
    }

    veh.unboard_all( here );
    p.add_msg_if_player( _( "You fold the %s." ), veh.name );
    here.add_item_or_charges( veh.pos_bub( here ), veh.get_folded_item( here ) );
    here.destroy_vehicle( &veh );

    return true;
}

vehicle_folding_activity_actor::vehicle_folding_activity_actor( const vehicle &target )
{
    map &here = get_map();
    folding_time = target.folding_time();
    target_pos = target.bub_part_pos( here,  0 );
}

void vehicle_folding_activity_actor::start( player_activity &act, Character &p )
{
    avatar *pc = p.as_avatar();
    if( pc && pc->get_grab_type() == object_type::VEHICLE ) {
        optional_vpart_position grabbed_veh = get_map().veh_at( pc->pos_bub() + pc->grab_point );
        optional_vpart_position target_veh = get_map().veh_at( target_pos );
        if( grabbed_veh && target_veh && ( &grabbed_veh->vehicle() == &target_veh->vehicle() ) ) {
            pc->grab( object_type::NONE );
            pc->add_msg_if_player( _( "You let go of %s." ), grabbed_veh->vehicle().name );
        }
    }

    act.moves_total = to_moves<int>( folding_time );
    act.moves_left = to_moves<int>( folding_time );

    if( !fold_vehicle( p, /* check_only = */ true ) ) {
        act.set_to_null();
    }
}

void vehicle_folding_activity_actor::do_turn( player_activity &act, Character &p )
{
    if( calendar::once_every( 30_seconds ) ) {
        if( !fold_vehicle( p, /* check_only = */ true ) ) {
            act.set_to_null();
        }
    }
}

void vehicle_folding_activity_actor::finish( player_activity &act, Character &p )
{
    fold_vehicle( p, /* check_only = */ false );
    act.set_to_null();
}

void vehicle_folding_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "target_pos", target_pos );
    jsout.member( "folding_time", folding_time );
    jsout.end_object();
}

std::unique_ptr<activity_actor> vehicle_folding_activity_actor::deserialize( JsonValue &jsin )
{
    vehicle_folding_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "target_pos", actor.target_pos );
    data.read( "folding_time", actor.folding_time );
    return actor.clone();
}

bool vehicle_unfolding_activity_actor::unfold_vehicle( Character &p, bool check_only ) const
{
    if( p.cant_do_underwater() ) {
        return false;
    }
    if( p.cant_do_mounted() ) {
        return false;
    }
    map &here = get_map();
    vehicle *veh = here.add_vehicle( vehicle_prototype_none, p.pos_bub(), 0_degrees, 0,
                                     veh_spawn_status::UNDAMAGED, false );
    if( veh == nullptr ) {
        p.add_msg_if_player( m_info, _( "There's no room to unfold the %s." ), it.tname() );
        return false;
    }
    if( !veh->restore_folded_parts( it ) ) {
        here.destroy_vehicle( veh );
        return false;
    }
    const bool cant_float = !veh->can_float( here );
    const auto invalid_pos = [&here, &cant_float]( const tripoint_bub_ms & p ) {
        return ( cant_float && here.has_flag_ter( ter_furn_flag::TFLAG_DEEP_WATER, p ) )
               || here.veh_at( p )
               || here.impassable( p );
    };

    const temp_crafting_inventory &inv = p.crafting_inventory();
    for( const vpart_reference &vp : veh->get_all_parts() ) {
        if( vp.info().location != vpart_location_structure ) {
            continue;
        }
        if( invalid_pos( vp.pos_bub( here ) ) ) {
            p.add_msg_if_player( m_info, _( "There's no room to unfold the %s." ), it.tname() );
            here.destroy_vehicle( veh );
            return false;
        }
        for( const itype_id &tool : vp.info().get_unfolding_tools() ) {
            if( !inv.has_tools( tool, 1 ) ) {
                p.add_msg_if_player( _( "You need %s to do it!" ), item::nname( tool ) );
                here.destroy_vehicle( veh );
                return false;
            }
        }
    }
    if( check_only ) { // if we're just checking bail out at this point - this is a valid location.
        here.destroy_vehicle( veh );
        return true;
    }
    veh->name = it.get_var( "vehicle_name" );
    veh->set_owner( p );
    here.add_vehicle_to_cache( veh );
    if( here.veh_at( p.pos_bub() ).part_with_feature( "BOARDABLE", true ) ) {
        here.board_vehicle( p.pos_bub(), &p ); // if boardable unbroken part is present -> get on it
    }
    if( p.is_avatar() && it.get_var( "tracking", 0 ) == 1 ) {
        veh->toggle_tracking(); // restore position tracking state
    }

    std::string unfold_msg = it.get_var( "unfold_msg" );
    if( unfold_msg.empty() ) {
        unfold_msg = _( "You unfold the %s." );
    } else {
        unfold_msg = _( unfold_msg );
    }
    p.add_msg_if_player( m_neutral, unfold_msg, veh->name );

    return true;
}

vehicle_unfolding_activity_actor::vehicle_unfolding_activity_actor( const item &it )
    : it( it )
{
    constexpr int legacy_unfold_moves = 500;
    unfolding_time = time_duration::from_moves( it.get_var( "unfolding_time", legacy_unfold_moves ) );
}

void vehicle_unfolding_activity_actor::start( player_activity &act, Character &p )
{
    act.moves_total = to_moves<int>( unfolding_time );
    act.moves_left = to_moves<int>( unfolding_time );
    if( !unfold_vehicle( p, /* check_only = */ true ) ) {
        act.canceled( p );
    }
}

void vehicle_unfolding_activity_actor::do_turn( player_activity &act, Character &p )
{
    if( calendar::once_every( 30_seconds ) ) {
        if( !unfold_vehicle( p, /* check_only = */ true ) ) {
            act.canceled( p );
        }
    }
}

void vehicle_unfolding_activity_actor::finish( player_activity &act, Character &p )
{
    if( !unfold_vehicle( p, /* check_only = */ false ) ) {
        debugmsg( "failed unfolding %s", it.display_name() );
        act.canceled( p );
    }
    act.set_to_null();
}

void vehicle_unfolding_activity_actor::canceled( player_activity &act, Character &p )
{
    get_map().add_item_or_charges( p.pos_bub(), it, true );
    act.set_to_null();
}

void vehicle_unfolding_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "it", it );
    jsout.member( "unfolding_time", unfolding_time );
    jsout.end_object();
}

std::unique_ptr<activity_actor> vehicle_unfolding_activity_actor::deserialize( JsonValue &jsin )
{
    vehicle_unfolding_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "it", actor.it );
    data.read( "unfolding_time", actor.unfolding_time );
    return actor.clone();
}

void start_engines_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void start_engines_activity_actor::finish( player_activity &act, Character &who )
{
    act.set_to_null();
    // Find the vehicle by looking for a remote vehicle first, then at
    // engine_position away from avatar
    vehicle *veh = g->remoteveh();
    map &here = get_map();
    if( !veh ) {
        const tripoint_bub_ms pos = get_player_character().pos_bub() + engine_position;
        veh = veh_pointer_or_null( here.veh_at( pos ) );
        if( !veh ) {
            return;
        }
    }

    int attempted = 0;
    int non_muscle_attempted = 0;
    int started = 0;
    int non_muscle_started = 0;
    int non_combustion_started = 0;

    for( const int p : veh->engines ) {
        vehicle_part &vp = veh->part( p );
        if( veh->is_engine_on( vp ) ) {
            attempted++;
            if( !veh->is_engine_type( vp, itype_muscle ) &&
                !veh->is_engine_type( vp, itype_animal ) ) {
                non_muscle_attempted++;
            }
            if( veh->start_engine( here, vp ) ) {
                started++;
                if( !veh->is_engine_type( vp, itype_muscle ) &&
                    !veh->is_engine_type( vp, itype_animal ) ) {
                    non_muscle_started++;
                } else {
                    non_combustion_started++;
                }
            }
        }
    }

    //Did any engines start?
    veh->engine_on = started;
    //init working engine noise
    sfx::do_vehicle_engine_sfx();

    const std::string veh_name = veh->name;
    if( attempted == 0 ) {
        who.add_msg_if_player( m_info, _( "The %s doesn't have an engine!" ), veh_name );
    } else if( non_muscle_attempted > 0 ) {
        const tripoint_bub_ms &character_position = who.pos_bub();

        //Some non-muscle engines tried to start
        if( non_muscle_attempted == non_muscle_started ) {
            //All of the non-muscle engines started
            add_msg_if_player_sees( character_position, n_gettext( "The %s's engine starts up.",
                                    "The %s's engines start up.", non_muscle_started ), veh_name );
        } else if( non_muscle_started > 0 ) {
            //Only some of the non-muscle engines started
            add_msg_if_player_sees( character_position, n_gettext( "One of the %s's engines start up.",
                                    "Some of the %s's engines start up.", non_muscle_started ), veh_name );
        } else if( non_combustion_started > 0 ) {
            //Non-combustions "engines" started
            who.add_msg_if_player( _( "The %s is ready for movement." ), veh_name );
        } else {
            //All of the non-muscle engines failed
            if( who.is_avatar() ) {
                add_msg( m_bad, n_gettext( "The %s's engine fails to start.",
                                           "The %s's engines fail to start.", non_muscle_attempted ), veh_name );
            } else {
                add_msg_if_player_sees( character_position, n_gettext( "The %s's engine fails to start.",
                                        "The %s's engines fail to start.", non_muscle_attempted ), veh_name );
            }
        }
    }

    if( take_control && !veh->engine_on && !veh->velocity ) {
        who.controlling_vehicle = false;
        who.add_msg_if_player( _( "You let go of the controls." ) );
    }
}

void start_engines_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "engine_position", engine_position );
    jsout.member( "take_control", take_control );
    jsout.end_object();
}

std::unique_ptr<activity_actor> start_engines_activity_actor::deserialize( JsonValue &jsin )
{
    start_engines_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "engine_position", actor.engine_position );
    data.read( "take_control", actor.take_control );
    return actor.clone();
}

int heat_activity_actor::get_available_heater( Character &p, item_location &loc ) const
{
    const map &here = get_map();

    int available_heater = 0;
    if( !loc->has_no_links() ) {
        available_heater = loc->link().t_veh->connected_battery_power_level( here ).first;
    } else if( !loc->has_flag( flag_USE_UPS ) ) {
        available_heater = loc->ammo_remaining( );
    } else if( loc->has_flag( flag_USE_UPS ) ) {
        available_heater = units::to_kilojoule( p.available_ups() );
    }
    return available_heater;
}

void heat_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = requirements.time;
    act.moves_left = requirements.time;
}

void heat_activity_actor::do_turn( player_activity &act, Character &p )
{
    map &here = get_map();

    // use a hack in use_vehicle_tool vehicle_use.cpp
    // this is to update the heater vehicle part position per-turn
    if( !act.coords.empty() ) {
        heater_data.vpt = act.coords[0];
    }
    std::optional<vpart_position> vp = here.veh_at( heater_data.vpt );
    if( heater_data.pseudo_flag ) {
        if( !vp ) {
            p.add_msg_if_player( _( "You can't find the appliance any more." ) );
            act.set_to_null();
            return;
        }
        if( vp.value().vehicle().connected_battery_power_level( here ).first < requirements.ammo *
            heater_data.heating_effect ) {
            p.add_msg_if_player( _( "You need more energy to heat these items." ) );
            act.set_to_null();
            return;
        }
    } else {
        if( !heater_data.loc ) {
            p.add_msg_if_player( _( "You can't find the heater any more." ) );
            act.set_to_null();
            return;
        }
        if( get_available_heater( p, heater_data.loc ) < requirements.ammo * heater_data.heating_effect ) {
            p.add_msg_if_player( _( "You need more energy to heat these items." ) );
            act.set_to_null();
            return;
        }
    }
    for( drop_location &ait : to_heat ) {
        if( !ait.first ) {
            p.add_msg_if_player( _( "Some of the food you selected is gone." ) );
            act.set_to_null();
            return;
        }
    }
}

void heat_activity_actor::finish( player_activity &act, Character &p )
{
    map &here = get_map();

    for( drop_location &ait : to_heat ) {
        item_location cold_item = ait.first;
        if( cold_item->count_by_charges() ) {
            item copy( *cold_item );
            copy.charges = ait.second;
            copy.heat_up();
            cold_item->charges -= ait.second;
            if( cold_item->charges <= 0 ) {
                cold_item.remove_item();
            }
            if( copy.made_of( phase_id::LIQUID ) ) {
                liquid_handler::handle_liquid( liquid_wrapper( copy ), std::nullopt, PICKUP_RANGE );
            } else {
                p.i_add_or_drop( copy );
            }
        } else {
            cold_item->heat_up();
            if( cold_item.get_item()->made_of( phase_id::LIQUID ) ) {
                liquid_handler::handle_liquid( liquid_wrapper( *cold_item ), std::nullopt, PICKUP_RANGE );
            } else {
                p.i_add_or_drop( *cold_item );
                cold_item.remove_item();
            }
        }
    }
    if( heater_data.consume_flag ) {
        if( heater_data.pseudo_flag ) {
            here.veh_at( heater_data.vpt ).value().vehicle().discharge_battery( here, requirements.ammo *
                    heater_data.heating_effect );
        } else {
            heater_data.loc->activation_consume( requirements.ammo, heater_data.loc.pos_bub( here ), &p );
        }
    }
    p.add_msg_if_player( m_good, _( "You heated your items." ) );

    p.invalidate_crafting_inventory();

    act.set_to_null();
}

void heat_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "to_heat", to_heat );
    jsout.member( "time", requirements.time );
    jsout.member( "ammo", requirements.ammo );
    jsout.member( "heater_data", heater_data );
    jsout.end_object();
}

std::unique_ptr<activity_actor> heat_activity_actor::deserialize( JsonValue &jsin )
{
    heat_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "to_heat", actor.to_heat );
    data.read( "time", actor.requirements.time );
    data.read( "ammo", actor.requirements.ammo );


    if( data.has_member( "heater_data" ) ) {
        data.read( "heater_data", actor.heater_data );
    } else {
        // Remove after 0.J, migration for heater_data struct
        heater legacy_heater_data;
        data.read( "heating_effect", legacy_heater_data.heating_effect );
        data.read( "loc", legacy_heater_data.loc );
        data.read( "consume_flag", legacy_heater_data.consume_flag );
        data.read( "pseudo_flag", legacy_heater_data.pseudo_flag );
        data.read( "vpt", legacy_heater_data.vpt );
        actor.heater_data = legacy_heater_data;
    }
    return actor.clone();
}

void fire_start_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = initial_moves;
    act.moves_left = initial_moves;
}

void fire_start_activity_actor::do_turn( player_activity &act, Character &who )
{
    map &here = get_map();
    tripoint_bub_ms where = here.get_bub( fire_placement );
    if( !here.is_flammable( where ) ) {
        try_fuel_fire( who, where );
        if( !here.is_flammable( where ) ) {
            if( here.has_flag_ter( ter_furn_flag::TFLAG_DEEP_WATER, where ) ||
                here.has_flag_ter( ter_furn_flag::TFLAG_SHALLOW_WATER, where ) ) {
                who.add_msg_if_player( m_info, _( "You can't light a fire on water." ) );
            } else {
                who.add_msg_if_player( m_info, _( "There's nothing to light there." ) );
            }
            who.cancel_activity();
            return;
        }
    }

    // Sometimes when an item is dropped it causes the whole item* to get set to null.
    // This null pointer gets cast to a reference at some point, causing UB and
    // segfaults. It looks like something is supposed to catch this, maybe
    // get_safe_reference in item.cpp, but it's not working so we check for a
    // null pointer here.
    //
    if( !fire_starter ) {
        add_msg( m_bad, _( "You have lost the item you were using to start the fire." ) );
        who.cancel_activity();
        return;
    }

    item &firestarter = *fire_starter;

    if( firestarter.has_flag( flag_REQUIRES_TINDER ) ) {
        if( !used_tinder ) {
            inventory_filter_preset preset( []( const item_location & loc ) {
                return loc->has_flag( flag_TINDER );
            } );
            inventory_pick_selector inv_s( who, preset );
            inv_s.add_nearby_items( PICKUP_RANGE );
            inv_s.add_character_items( who );

            inv_s.set_title( _( "Select tinder to use for lighting a fire" ) );

            item_location tinder;
            if( inv_s.empty() || !( tinder = inv_s.execute() ) ) {
                who.add_msg_if_player( m_info, _( "This item requires tinder to light." ) );
                who.cancel_activity();
                return;
            }

            bool count_by_charges = tinder->count_by_charges();
            if( count_by_charges ) {
                tinder->charges--;
            }
            if( !count_by_charges || tinder->charges <= 0 ) {
                tinder.remove_item();
            }
            used_tinder = true;
        }
    }

    const use_function *usef = firestarter.type->get_use( "firestarter" );
    if( usef == nullptr || usef->get_actor_ptr() == nullptr ) {
        add_msg( m_bad, _( "You have lost the item you were using to start the fire." ) );
        who.cancel_activity();
        return;
    }

    who.mod_moves( -who.get_moves() );
    const firestarter_actor *actor = dynamic_cast<const firestarter_actor *>( usef->get_actor_ptr() );
    const float light = actor->light_mod( &here, who.pos_bub( here ) );
    act.moves_left -= light * 100;
    if( light < 0.1 ) {
        add_msg( m_bad, _( "There is not enough sunlight to start a fire now.  You stop trying." ) );
        who.cancel_activity();
    }
}

void fire_start_activity_actor::finish( player_activity &act, Character &who )
{
    map &here = get_map();

    static const std::string iuse_name_string( "firestarter" );

    item &it = *fire_starter;
    item *used_tool = it.get_usable_item( iuse_name_string );
    if( used_tool == nullptr ) {
        debugmsg( "Lost tool used for starting fire" );
        act.set_to_null();
        return;
    }

    const use_function *use_fun = used_tool->get_use( iuse_name_string );
    const firestarter_actor *actor = dynamic_cast<const firestarter_actor *>
                                     ( use_fun->get_actor_ptr() );
    if( actor == nullptr ) {
        debugmsg( "iuse_actor type descriptor and actual type mismatch" );
        act.set_to_null();
        return;
    }

    // hearth may have changed during lighting
    const npc *guy = who.as_npc();
    if( guy != nullptr && !guy->check_fire_spot( here.get_bub( fire_placement ) ).usable() ) {
        //~ %s: NPC name
        add_msg_if_player_sees( who, m_info, _( "%s can't light a fire there." ), who.get_name() );
        act.set_to_null();
        return;
    }

    who.practice( skill_survival, potential_skill_gain, 5 );

    const furn_id &f_id = here.furn( here.get_bub( fire_placement ) );
    const bool is_smoking_rack = f_id == furn_f_metal_smoking_rack ||
                                 f_id == furn_f_smoking_rack;
    const bool is_kiln = f_id == furn_f_kiln_empty ||
                         f_id == furn_f_kiln_metal_empty || f_id == furn_f_kiln_portable_empty;

    firestarter_actor::start_type st = firestarter_actor::start_type::FIRE;

    if( is_smoking_rack ) {
        st = firestarter_actor::start_type::SMOKER;
    } else if( is_kiln ) {
        st = firestarter_actor::start_type::KILN;
    }

    it.activation_consume( 1, who.pos_bub(), &who );

    firestarter_actor::resolve_firestarter_use( &who, &here, here.get_bub( fire_placement ),
            st );

    act.set_to_null();
}

void fire_start_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "fire_placement", fire_placement );
    jsout.member( "fire_starter", fire_starter );
    jsout.member( "potential_skill_gain", potential_skill_gain );
    jsout.member( "used_tinder", used_tinder );
    jsout.end_object();
}

std::unique_ptr<activity_actor> fire_start_activity_actor::deserialize( JsonValue &jsin )
{
    fire_start_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "fire_placement", actor.fire_placement );
    data.read( "fire_starter", actor.fire_starter );
    data.read( "potential_skill_gain", actor.potential_skill_gain );
    data.read( "used_tinder", actor.used_tinder );
    return actor.clone();
}

void socialize_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void socialize_activity_actor::finish( player_activity &act, Character &who )
{
    if( who.is_avatar() ) {
        npc *valid_socialize_partner = g->critter_by_id<npc>( socialize_partner );
        if( valid_socialize_partner ) {
            if( one_in( 3 ) ) {
                valid_socialize_partner->say( SNIPPET.random_from_category( "npc_socialize" ).value_or(
                                                  translation() ).translated() );
            }
            add_msg( m_good, _( "That was a pleasant conversation with %s." ),
                     valid_socialize_partner->disp_name() );
            // 50% chance of increasing 1 npc opinion value each social chat after 6hr
            if( !valid_socialize_partner->has_effect( effect_socialized_recently ) &&
                valid_socialize_partner->opinion_values_raised <= 10 ) {
                int value_change = 0;
                switch( rng( 1, 3 ) ) {
                    case 1:
                        value_change = rng( 0, 1 );
                        valid_socialize_partner->op_of_u.trust += value_change;
                        break;
                    case 2:
                        value_change = rng( 0, 1 );
                        valid_socialize_partner->op_of_u.value += value_change;
                        break;
                    case 3:
                        if( valid_socialize_partner->op_of_u.anger > 0 ) {
                            value_change = rng( -1, 0 );
                            valid_socialize_partner->op_of_u.anger += value_change;
                        }
                        break;
                }
                // we need to check for any non-zero value, e.g. anger change might be negative
                if( value_change != 0 ) {
                    valid_socialize_partner->opinion_values_raised++;
                }
                valid_socialize_partner->add_effect( effect_socialized_recently, 6_hours );
            }
            who.add_msg_if_player( _( "%s finishes chatting with you." ),
                                   valid_socialize_partner->disp_name() );
        }
        who.add_morale( morale_chat, rng( 3, 10 ), 10, 200_minutes, 5_minutes / 2 );
    }
    act.set_to_null();
}

void socialize_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "socialize_partner", socialize_partner );
    jsout.end_object();
}

std::unique_ptr<activity_actor> socialize_activity_actor::deserialize( JsonValue &jsin )
{
    socialize_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "socialize_partner", actor.socialize_partner );
    return actor.clone();
}

void training_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_moves );
    act.moves_left = act.moves_total;
}

void training_activity_actor::train_skill( Character &who, skill_id trained_skill )
{
    const Skill &skill = trained_skill.obj();
    std::string skill_name = skill.name();
    int old_skill_level = who.get_knowledge_level( trained_skill );
    who.practice( trained_skill, 100, old_skill_level + 2 );
    int new_skill_level = who.get_knowledge_level( trained_skill );
    if( old_skill_level != new_skill_level ) {
        if( who.is_avatar() ) {
            add_msg( m_good, _( "You finish training %s to level %d." ),
                     skill_name, new_skill_level );
        }
        get_event_bus().send<event_type::gains_skill_level>( who.getID(), trained_skill, new_skill_level );
    } else if( who.is_avatar() ) {
        add_msg( m_good, _( "You get some training in %s." ), skill_name );
    }
}

void training_activity_actor::train_proficiency( Character &who,
        proficiency_id trained_proficiency )
{
    who.practice_proficiency( trained_proficiency, 15_minutes );
    if( who.is_avatar() ) {
        add_msg( m_good, _( "You get some training in %s." ), trained_proficiency->name() );
    }
}

void training_activity_actor::train_martial_art( Character &who, matype_id trained_martial_art )
{
    get_event_bus().send<event_type::learns_martial_art>( who.getID(), trained_martial_art );
    who.martial_arts_data->learn_style( trained_martial_art, who.is_avatar() );
}

void training_activity_actor::train_spell( Character &who, spell_id trained_spell )
{

    const spell_id &sp_id = trained_spell;
    const bool knows = who.magic->knows_spell( sp_id );
    if( knows ) {
        spell &studying = who.magic->get_spell( sp_id );

        Character *teacher_valid = g->critter_by_id<Character>( teacher );
        int expert_multiplier = 0;
        if( teacher_valid ) {
            const spell &temp_spell = teacher_valid->magic->get_spell( sp_id );
            expert_multiplier = knows ? temp_spell.get_level() -
                                who.magic->get_spell( sp_id ).get_level() : 1;
        }
        const int xp = roll_remainder( studying.exp_modifier( who ) * expert_multiplier );
        studying.gain_exp( who, xp );
        who.add_msg_player_or_npc( m_good, _( "You learn a little about the spell: %s" ),
                                   _( "<npcname> learns a little about the spell: %s" ), sp_id->name );
    } else {
        who.magic->learn_spell( trained_spell, who );
        // the learned spell from the above line may be cancelled, as it may lock you out of other magic.
        // therefore, re-evaluate knows_spell
        if( who.magic->knows_spell( sp_id ) ) {
            who.add_msg_player_or_npc( m_good, _( "You learn %s." ),
                                       _( "<npcname> learns %s." ), sp_id->name.translated() );
        }
    }
}

void training_activity_actor::canceled( player_activity &act, Character & )
{
    if( teaching ) {
        for( const character_id trainee : trainees ) {
            Character *trainee_valid = g->critter_by_id<Character>( trainee );
            if( trainee_valid && trainee_valid->activity.id() == ACT_TRAIN ) {
                trainee_valid->cancel_activity();
            }
        }
    }
    act.set_to_null();
}

void training_activity_actor::do_turn( player_activity &, Character &who )
{
    if( teaching ) {
        bool all_students_done = true;
        for( const character_id trainee : trainees ) {
            Character *trainee_valid = g->critter_by_id<Character>( trainee );
            /*
            because activities handled by NPCs are not continuous like the avatar's,
            this activity check isn't useful for an avatar teaching.
            The NPC may still have ACT_TRAIN but could be e.g. running away from a monster.
            */
            if( trainee_valid && trainee_valid->activity.id() == ACT_TRAIN ) {
                all_students_done = false;
                break;
            }
        }

        if( all_students_done ) {
            who.cancel_activity();
            return;
        }
    }
}

void training_activity_actor::finish( player_activity &act, Character &who )
{
    if( !teaching ) {

        if( subject.skill.is_valid() ) {
            train_skill( who, subject.skill );
        } else if( subject.prof.is_valid() ) {
            train_proficiency( who, subject.prof );
        } else if( subject.style.is_valid() ) {
            train_martial_art( who, subject.style );
        } else if( subject.spell.is_valid() ) {
            train_spell( who, subject.spell );
        }
    } else {
        const std::string subject_name = subject.to_string();
        if( who.is_avatar() ) {
            add_msg( m_good, _( "You finish teaching %s." ), subject_name );
        } else {
            add_msg( m_good, _( "%s finishes teaching %s." ), who.disp_name(), subject_name );
        }
    }
    act.set_to_null();
}

void training_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "subject", subject );
    jsout.member( "teaching", teaching );
    jsout.member( "teacher", teacher );
    jsout.member( "trainees", trainees );
    jsout.end_object();
}

std::unique_ptr<activity_actor> training_activity_actor::deserialize( JsonValue &jsin )
{
    training_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "subject", actor.subject );
    data.read( "teaching", actor.teaching );
    data.read( "teacher", actor.teacher );
    data.read( "trainees", actor.trainees );
    return actor.clone();
}

void generic_entertainment_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( entertain_duration );
    act.moves_left = act.moves_total;
}

void generic_entertainment_activity_actor::do_turn( player_activity &act, Character &who )
{
    // Consume battery charges for every minute spent playing
    if( calendar::once_every( 1_minutes ) ) {
        if( !!entertain_item ) {
            item &game_item = *entertain_item;
            const bool needs_power = game_item.needs_charges_to_use();
            const bool fail = needs_power
                              && game_item.consume_tool_uses( 1, get_map(),
                                      tripoint_bub_ms::zero, &who ) == 0;
            if( fail ) {
                act.moves_left = 0;
                if( who.is_avatar() ) {
                    add_msg( m_info, _( "The %s runs out of batteries." ), game_item.tname() );
                }
                return;
            }
        }

        int morale_bonus = get_morale_bonus();
        int morale_bonus_max = get_morale_bonus_max();
        const int entertain_player_count = entertain_players.size();
        if( entertain_player_count > 1 ) {
            // 1 friend -> x1.2,  2 friends -> x1.4,  3 friends -> x1.6  ...
            float mod = std::sqrt( ( entertain_player_count * 0.5f ) + 0.5f ) + 0.2f;
            morale_bonus = std::ceil( morale_bonus * mod );
            // half mult for max bonus
            mod = 1.f + ( mod - 1.f ) * 0.5f;
            morale_bonus_max *= mod;
        }
        // Playing alone - 1 points/min, almost 2 hours to fill
        who.add_morale( morale_game, morale_bonus, morale_bonus_max );
    }
}

void generic_entertainment_activity_actor::finish( player_activity &act, Character &who )
{
    if( winner_index > -1 ) {

        const Character *winner_character = g->critter_by_id<Character>( entertain_players[winner_index] );
        const int entertain_player_count = entertain_players.size();
        // Apply small morale bonus with diminishing returns for playing with friends
        float mod = 1.f;
        float acc = 0.4f;
        for( int i = entertain_player_count; i > 0; i-- ) {
            mod += acc;
            acc *= acc;
        }
        if( winner_character != nullptr ) {
            if( who.is_avatar() ) {
                add_msg( m_good, _( "%s won!" ), winner_character->disp_name() );
            }
            // Extra for the winning player
            if( winner_character->getID() == who.getID() ) {
                mod *= 1.5f;
            }
        }

        who.add_morale( morale_game, 4 * mod );
    }
    act.set_to_null();
}

void generic_entertainment_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "entertain_duration", entertain_duration );
    jsout.member( "entertain_players", entertain_players );
    jsout.member( "entertain_item", entertain_item );
    jsout.member( "winner_index", winner_index );
    jsout.end_object();
}


JsonObject generic_entertainment_activity_actor::deserialize_base( JsonValue &jsin )
{
    JsonObject data = jsin.get_object();
    data.read( "entertain_duration", entertain_duration );
    data.read( "entertain_players", entertain_players );
    data.read( "entertain_item", entertain_item );
    data.read( "winner_index", winner_index );
    return data;
}

std::unique_ptr<activity_actor> tabletop_game_activity_actor::deserialize( JsonValue &jsin )
{
    tabletop_game_activity_actor actor;
    actor.deserialize_base( jsin );
    return actor.clone();
}

std::unique_ptr<activity_actor> portable_game_activity_actor::deserialize( JsonValue &jsin )
{
    portable_game_activity_actor actor;
    actor.deserialize_base( jsin );
    return actor.clone();
}

std::string generic_entertainment_activity_actor::get_name() const
{
    if( entertain_players.size() > 1 ) {
        return "gaming with friends";
    }
    return "gaming";
}

void vibe_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( vibe_duration );
    act.moves_left = act.moves_total;
}

void vibe_activity_actor::do_turn( player_activity &act, Character &who )
{
    //Using a vibrator takes time (10 minutes), not speed
    //Linear increase in morale during action with a small boost at end
    //Deduct 1 battery charge for every minute in use, or vibrator is much less effective
    item &vibrator_item = *vibe_item;
    Character *who_ptr = &who;

    if( who.encumb( bodypart_id( "mouth" ) ) >= 30 ) {
        act.moves_left = 0;
        add_msg( m_bad, _( "You have trouble breathing, and stop." ) );
    }

    if( calendar::once_every( 1_minutes ) ) {
        if( vibrator_item.ammo_remaining( who_ptr ) > 0 ) {
            vibrator_item.consume_tool_uses( 1, get_map(), who.pos_bub(), who_ptr );
            who.add_morale( morale_feeling_good, 3, 40 );
            if( vibrator_item.ammo_remaining( who_ptr ) == 0 ) {
                add_msg( m_info, _( "The %s runs out of batteries." ), vibrator_item.tname() );
            }
        } else {
            //twenty minutes to fill
            who.add_morale( morale_feeling_good, 1, 40 );
        }
    }
    // Dead Tired: different kind of relaxation needed
    if( who.get_sleepiness() >= sleepiness_levels::DEAD_TIRED ) {
        act.moves_left = 0;
        add_msg( m_info, _( "You're too tired to continue." ) );
    }

    // Vibrator requires that you be able to move around, stretch, etc, so doesn't play
    // well with roots.  Sorry.  :-(
}

void vibe_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( m_good, _( "You feel much better." ) );
    who.add_morale( morale_feeling_good, 10, 40 );
    act.set_to_null();
}

void vibe_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "vibe_item", vibe_item );
    jsout.end_object();
}

std::unique_ptr<activity_actor> vibe_activity_actor::deserialize( JsonValue &jsin )
{
    vibe_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "vibe_item", actor.vibe_item );
    return actor.clone();
}

void wash_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = requirements.time;
    act.moves_left = requirements.time;
}

void wash_activity_actor::finish( player_activity &act, Character &p )
{
    const auto is_liquid_crafting_component = []( const item & it ) {
        return is_crafting_component( it ) && ( !it.count_by_charges() || it.made_of( phase_id::LIQUID ) );
    };
    const temp_crafting_inventory &crafting_inv = p.crafting_inventory();
    if( !crafting_inv.has_charges( itype_water, requirements.water, is_liquid_crafting_component ) &&
        !crafting_inv.has_charges( itype_water_clean, requirements.water, is_liquid_crafting_component ) ) {
        p.add_msg_if_player( _( "You need %1$i charges of water or clean water to wash these items." ),
                             requirements.water );
        act.set_to_null();
        return;
    } else if( !crafting_inv.has_charges( itype_soap, requirements.cleanser ) &&
               !crafting_inv.has_amount( itype_detergent, requirements.cleanser ) &&
               !crafting_inv.has_charges( itype_liquid_soap, requirements.cleanser,
                                          is_liquid_crafting_component ) ) {
        p.add_msg_if_player( _( "You need %1$i charges of cleansing agent to wash these items." ),
                             requirements.cleanser );
        act.set_to_null();
        return;
    }

    for( drop_location &ait : to_wash ) {
        item_location filthy_item = ait.first;
        if( filthy_item->count_by_charges() ) {
            item copy( *filthy_item );
            copy.charges = ait.second;
            copy.unset_flag( flag_FILTHY );
            filthy_item->charges -= ait.second;
            if( filthy_item->charges <= 0 ) {
                filthy_item.remove_item();
            }
            p.i_add_or_drop( copy );
        } else {
            filthy_item->unset_flag( flag_FILTHY );
            // Also clean attached pockets
            for( item *pocket : filthy_item->get_contents().get_added_pockets_mutable() ) {
                if( pocket->has_flag( flag_FILTHY ) ) {
                    pocket->unset_flag( flag_FILTHY );
                }
            }
            p.on_worn_item_washed( *filthy_item );
        }
    }

    std::vector<item_comp> comps;
    comps.reserve( 2 );
    comps.emplace_back( itype_water, requirements.water );
    comps.emplace_back( itype_water_clean, requirements.water );
    p.consume_items( comps, 1, is_liquid_crafting_component );

    std::vector<item_comp> comps1;
    comps1.reserve( 3 );
    comps1.emplace_back( itype_soap, requirements.cleanser );
    comps1.emplace_back( itype_detergent, requirements.cleanser );
    comps1.emplace_back( itype_liquid_soap, requirements.cleanser );
    p.consume_items( comps1 );

    p.add_msg_if_player( m_good, _( "You washed your items." ) );

    // Make sure newly washed components show up as available if player attempts to craft immediately
    p.invalidate_crafting_inventory();

    act.set_to_null();
}

void wash_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "to_wash", to_wash );
    jsout.member( "time", requirements.time );
    jsout.member( "water", requirements.water );
    jsout.member( "cleanser", requirements.cleanser );
    jsout.end_object();
}

std::unique_ptr<activity_actor> wash_activity_actor::deserialize( JsonValue &jsin )
{
    wash_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "to_wash", actor.to_wash );
    data.read( "time", actor.requirements.time );
    data.read( "water", actor.requirements.water );
    data.read( "cleanser", actor.requirements.cleanser );
    return actor.clone();
}

void pulp_activity_actor::start( player_activity &act, Character &you )
{
    // indefinitely long so activity won't end until we pulp all the corpses
    // we then end the activity manually
    act.moves_total = calendar::INDEFINITELY_LONG;
    act.moves_left = calendar::INDEFINITELY_LONG;
    you.recoil = MAX_RECOIL;

    map &here = get_map();

    if( !placement.empty() ) {
        for( const tripoint_abs_ms &pos_abs : placement ) {
            tripoint_bub_ms pos = here.get_bub( pos_abs );
            map_stack corpse_pile = here.i_at( pos );
            for( item &corpse : corpse_pile ) {
                if( !corpse.is_corpse() || !corpse.can_revive() ) {
                    // Don't smash non-rezing corpses or random items
                    continue;
                }
                if( corpse.can_revive() ) {
                    item_location corpse_loc( map_cursor( here.get_bub( pos_abs ) ), &corpse );
                    corpses.push_back( corpse_loc );
                }
            }
        }
    }
    pd = g->calculate_character_ability_to_pulp( you );
}

void pulp_activity_actor::do_turn( player_activity &act, Character &you )
{
    map &here = get_map();

    // inverse loop, so we can pop the last element cheaply
    for( int i = corpses.size() - 1; i >= 0; --i ) {
        item *corpse = corpses[i].get_item();
        if( corpse != nullptr && corpse->damage() < corpse->max_damage() ) {
            bool can_pulp = punch_corpse_once( *corpse, you, corpses[i].pos_bub( here ), here );
            if( !can_pulp ) {
                ++unpulped_corpses_qty;
                corpses.pop_back();
                continue;
            }
            return; // pulp at most one corpse per turn
        } else {
            corpses.pop_back();
            if( !corpses.empty() ) {
                continue;
            }
        }
    }

    // If nothing to pulp, stop the activity.
    if( corpses.empty() ) {
        act.moves_total = 0;
        act.moves_left = 0;
    }
}

bool pulp_activity_actor::can_pulp( item &corpse, Character &you )
{

    if( !corpse.can_revive() ) {
        return false;
    }

    const mtype *corpse_mtype = corpse.get_mtype();
    if( corpse_mtype == nullptr ) {
        debugmsg( string_format( "Tried to pulp not-a-corpse (id %s)", corpse.typeId().c_str() ) );
        return false;
    }

    if( !g->can_pulp_acid_corpse( you, *corpse_mtype ) ) {
        acid_corpse = true;
        return false;
    }

    pd = g->calculate_pulpability( you, *corpse_mtype, pd );

    if( !g->can_pulp_corpse( pd ) ) {
        way_too_long_to_pulp = true;
        return false;
    }

    add_msg_debug( debugmode::DF_ACTIVITY, "corpse: %s\ntime to pulp: %s", corpse.get_corpse_name(),
                   to_string_writable( time_duration::from_seconds( pd.time_to_pulp ) ) );

    // 10 minutes
    if( pd.time_to_pulp > 600 && !too_long_to_pulp ) {
        if( you.query_yn(
                _( "Pulping one or more corpses in this pile would take too much time.  Continue?" ) ) ) {
            too_long_to_pulp = true;
        } else {
            too_long_to_pulp_interrupted = true;
            return false;
        }
    }
    return true;
}

bool pulp_activity_actor::punch_corpse_once( item &corpse, Character &you,
        tripoint_bub_ms pos, map &here )
{
    if( !can_pulp( corpse, you ) ) {
        return false;
    }

    // how much damage you need to deal each second to match expected pulp time
    const float corpse_damage = 4000.0 / pd.time_to_pulp + float_corpse_damage_accum;
    float_corpse_damage_accum = corpse_damage - static_cast<int>( corpse_damage ) ;

    // Increase damage as we keep smashing ensuring we eventually smash the target.
    corpse.mod_damage( static_cast<int>( corpse_damage ) );
    if( corpse.damage() == corpse.max_damage() ) {
        ++num_corpses;
        corpse.set_flag( flag_PULPED );
    }

    // Magic number to adjust splatter density to subjective balance.
    if( one_in( 15000 / pd.pulp_power ) ) {
        // Splatter some blood around
        // Splatter a bit more randomly, so that it looks cooler
        const int radius = pd.mess_radius + x_in_y( pd.pulp_power, 500 ) + x_in_y( pd.pulp_power, 1000 );
        const tripoint_bub_ms dest( pos + point( rng( -radius, radius ), rng( -radius, radius ) ) );
        const field_type_id type_blood = ( pd.mess_radius > 1 && x_in_y( pd.pulp_power, 10000 ) ) ?
                                         corpse.get_mtype()->gibType() :
                                         corpse.get_mtype()->bloodType();
        here.add_splatter_trail( type_blood, pos, dest );
    }

    if( pd.stomps_only ) {
        you.burn_energy_legs( -pd.pulp_effort );
    } else if( pd.weapon_only ) {
        you.burn_energy_arms( -pd.pulp_effort );
    } else {
        you.burn_energy_all( -pd.pulp_effort );
    }

    if( one_in( 128 ) ) {
        you.practice( skill_survival, 1, 2, true );
        you.practice( skill_swimming, 1, 5, true );
        if( pd.unknown_prof.has_value() ) {
            you.practice_proficiency( pd.unknown_prof.value(), 5_seconds );
        }
    }

    return true;
}

void pulp_activity_actor::finish( player_activity &act, Character &you )
{
    act.moves_left = 0;

    send_final_message( you );

    if( you.is_npc() ) {
        you.as_npc()->revert_after_activity();
        you.as_npc()->pulp_location.reset();
    } else {
        act.set_to_null();
    }
}

void pulp_activity_actor::send_final_message( Character &you ) const
{

    if( acid_corpse ) {
        you.add_msg_if_player( m_bad,
                               _( "You cannot pulp acid-filled corpses, they need to be slowly dismembered to prevent acid spraying on your skin." ) );
        return;
    }

    if( way_too_long_to_pulp && num_corpses == 0 ) {
        you.add_msg_player_or_npc( n_gettext(
                                       "You cannot pulp this corpse, for you have no tool heavy enough to deal with it quickly.",
                                       "You cannot pulp these corpses, for you have no tool heavy enough to deal with it quickly.",
                                       unpulped_corpses_qty ),
                                   n_gettext(
                                       "<npcname> cannot pulp this corpse without a heavier tool.",
                                       "<npcname> cannot pulp these corpses without a heavier tool.",
                                       unpulped_corpses_qty ) );
        return;
    }

    if( too_long_to_pulp_interrupted && num_corpses == 0 ) {
        you.add_msg_if_player( n_gettext(
                                   "You interrupted pulping of this corpse, for you have no tool heavy enough to deal with it quickly.",
                                   "You interrupted pulping of these corpses, for you have no tool heavy enough to deal with it quickly.",
                                   unpulped_corpses_qty ) );
        return;
    }

    if( you.is_npc() ) {
        you.add_msg_if_npc( n_gettext( "<npcname> finished pulping the corpse.",
                                       "<npcname> finished pulping the corpses.",
                                       unpulped_corpses_qty ) );
        if( way_too_long_to_pulp ) {
            you.add_msg_if_npc(
                n_gettext( "<npcname> left one corpse unpulped, for %1$s has no tool heavy enough to deal with it.",
                           "<npcname> left some corpses unpulped, for %1$s has no tool heavy enough to deal with it.",
                           unpulped_corpses_qty ),
                you.male ? pgettext( "npc", "he" ) : pgettext( "npc", "she" )
            );
        }
        return;
    }

    std::string msg = _( n_gettext( "You finished pulping the corpse.",
                                    "You finished pulping the corpses.",
                                    unpulped_corpses_qty ) );

    std::string tools;
    if( pd.can_cut_precisely ) {
        if( pd.cut_tool == pd.bash_tool ) {
            tools = string_format( _( "It took you some time, messing corpses with your trusty %1$s." ),
                                   pd.bash_tool );
        } else if( pd.stomps_only ) {
            tools = string_format(
                        _( "It took you some time, stomping corpses with nothing but your %1$s, and occasionally cutting it with a %2$s." ),
                        you.get_random_body_part_of_type( bp_type::leg )->accusative_multiple, pd.cut_tool );
        } else if( pd.weapon_only ) {
            tools = string_format(
                        _( "It took you some time, bashing corpses with your %1$s, with occasional cuts with a %2$s." ),
                        pd.bash_tool, pd.cut_tool );
        } else {
            tools = string_format(
                        _( "It took you some time, mixing your %1$s with powerful stomps, and occasional cuts with a %2$s." ),
                        pd.bash_tool, pd.cut_tool );
        }
    } else {
        if( pd.stomps_only ) {
            tools = string_format( _( "It took you some time, stomping corpses with nothing but your %1$s." ),
                                   you.get_random_body_part_of_type( bp_type::leg )->accusative_multiple );
        } else if( pd.weapon_only ) {
            tools = string_format( _( "It took you some time, bashing corpses with just your %1$s." ),
                                   pd.bash_tool );
        }
    }

    std::string skill;
    if( you.get_skill_level( skill_swimming ) < 2 ) {
        skill = _( "Heavy breathing, you think your form is far from perfect for such activities." );
    }

    std::string pry;
    if( pd.pry_tool == pd.bash_tool ) {
        // bail out
    } else if( pd.used_pry ) {
        pry = string_format(
                  _( "You praise yourself for bringing %1$s, it helped a lot with more armoured bits." ),
                  pd.pry_tool );
    } else if( pd.couldnt_use_pry ) {
        pry = _( "You also consider finding something like a crowbar, you had a really hard time without it." );
    }

    std::string final_message;

    final_message += msg;
    final_message += tools.empty() ? "" : "  " + tools;
    final_message += skill.empty() ? "" : "  " + skill;
    final_message += pry.empty() ? "" : "  " + pry;

    you.add_msg_if_player( final_message );

    if( way_too_long_to_pulp ) {
        you.add_msg_if_player(
            n_gettext( "You left one corpse unpulped, for you have no tool heavy enough to deal with it.",
                       "You left some corpses unpulped, for you have no tool heavy enough to deal with it.",
                       unpulped_corpses_qty )
        );
    }
}

void pulp_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "num_corpses", num_corpses );
    jsout.member( "corpses", corpses );
    jsout.member( "nominal_pulp_power", pd.nominal_pulp_power );
    jsout.member( "pulp_power", pd.pulp_power );
    jsout.member( "pulp_effort", pd.pulp_effort );
    jsout.member( "mess_radius", pd.mess_radius );
    jsout.member( "unpulped_corpses_qty", unpulped_corpses_qty );
    jsout.member( "can_pry_armor", pd.can_pry_armor );
    jsout.member( "too_long_to_pulp", too_long_to_pulp );
    jsout.member( "too_long_to_pulp_interrupted", too_long_to_pulp_interrupted );
    jsout.member( "way_too_long_to_pulp", way_too_long_to_pulp );
    jsout.member( "acid_corpse", acid_corpse );
    jsout.member( "stomps_only", pd.stomps_only );
    jsout.member( "weapon_only", pd.weapon_only );
    jsout.member( "can_cut_precisely", pd.can_cut_precisely );
    jsout.member( "used_pry", pd.used_pry );
    jsout.member( "couldnt_use_pry", pd.couldnt_use_pry );
    jsout.member( "bash_tool", pd.bash_tool );
    jsout.member( "cut_tool", pd.cut_tool );
    jsout.member( "pry_tool", pd.pry_tool );

    jsout.end_object();
}

std::unique_ptr<activity_actor> pulp_activity_actor::deserialize( JsonValue &jsin )
{
    pulp_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "num_corpses", actor.num_corpses );
    data.read( "corpses", actor.corpses );
    data.read( "pulp_power", actor.pd.pulp_power );
    // Backward compatibility introduced 2025-04-09
    if( !data.read( "nominal_pulp_power", actor.pd.nominal_pulp_power ) ) {
        actor.pd.nominal_pulp_power = actor.pd.pulp_power;
    }
    data.read( "pulp_effort", actor.pd.pulp_effort );
    data.read( "mess_radius", actor.pd.mess_radius );
    data.read( "unpulped_corpses_qty", actor.unpulped_corpses_qty );
    data.read( "can_pry_armor", actor.pd.can_pry_armor );
    data.read( "too_long_to_pulp", actor.too_long_to_pulp );
    data.read( "too_long_to_pulp_interrupted", actor.too_long_to_pulp_interrupted );
    data.read( "way_too_long_to_pulp", actor.way_too_long_to_pulp );
    data.read( "acid_corpse", actor.acid_corpse );
    data.read( "stomps_only", actor.pd.stomps_only );
    data.read( "weapon_only", actor.pd.weapon_only );
    data.read( "can_cut_precisely", actor.pd.can_cut_precisely );
    data.read( "used_pry", actor.pd.used_pry );
    data.read( "couldnt_use_pry", actor.pd.couldnt_use_pry );
    data.read( "bash_tool", actor.pd.bash_tool );
    data.read( "cut_tool", actor.pd.cut_tool );
    data.read( "pry_tool", actor.pd.pry_tool );

    return actor.clone();
}

void butchery_activity_actor::calculate_butchery_data( Character &you, butchery_data &this_bd )
{
    item_location &target = this_bd.corpse;
    item &corpse_item = *target;
    const mtype &corpse = *target.get_item()->get_mtype();

    std::pair<float, requirement_id> butchery_reqs =
        corpse.harvest->get_butchery_requirements().get_fastest_requirements( &you,
                you.crafting_inventory(),
                corpse.size, this_bd.b_type );
    this_bd.req_speed_bonus = butchery_reqs.first;
    this_bd.req = butchery_reqs.second;
    this_bd.time_to_butcher = time_duration::from_moves( butcher_time_to_cut( you,
                              *this_bd.corpse.get_item(),
                              this_bd.b_type ) * this_bd.req_speed_bonus );
    this_bd.progress = time_duration::from_seconds(
                           corpse_item.get_var( butcher_progress_var( this_bd.b_type ), 0 ) * this_bd.time_to_butcher );

}

bool butchery_activity_actor::initiate_butchery( player_activity &act, Character &you,
        butchery_data &this_bd )
{
    calculate_butchery_data( you, this_bd );

    map *here = &get_map();

    // spend time to actually strip the corpse?
    this_bd.corpse->spill_contents( *&here, this_bd.corpse.pos_bub( *here ) );

    if( !set_up_butchery( act, you, this_bd ) ) {
        return false;
    }
    act.moves_total = to_moves<int>( this_bd.time_to_butcher );
    act.moves_left = to_moves<int>( this_bd.time_to_butcher - this_bd.progress );
    return true;
}

const activity_id &butchery_activity_actor::get_type() const
{
    if( bd.empty() ) {
        return ACT_BUTCHER;
    }
    switch( bd.back().b_type ) {
        case butcher_type::BLEED: {
            return ACT_BLEED;
            break;
        }
        case butcher_type::QUICK: {
            return ACT_BUTCHER;
            break;
        }
        case butcher_type::FULL: {
            return ACT_BUTCHER_FULL;
            break;
        }
        case butcher_type::FIELD_DRESS: {
            return ACT_FIELD_DRESS;
            break;
        }
        case butcher_type::SKIN: {
            return ACT_SKIN;
            break;
        }
        case butcher_type::QUARTER: {
            return ACT_QUARTER;
            break;
        }
        case butcher_type::DISMEMBER: {
            return ACT_DISMEMBER;
            break;
        }
        case butcher_type::DISSECT: {
            return ACT_DISSECT;
            break;
        }
        default : {
            return ACT_BUTCHER;
            break;
        }
    }
}

void butchery_activity_actor::do_turn( player_activity &act, Character &you )
{
    if( bd.empty() ) {
        act.moves_left = 0;
        return;
    }

    butchery_data *this_bd = &bd.back();

    if( this_bd->progress == 0_seconds ) {
        if( !initiate_butchery( act, you, *this_bd ) ) {
            bd.pop_back();
            if( bd.empty() ) {
                act.moves_left = 0;
                return;
            }
        }
    }

    const item_location &target = this_bd->corpse;

    // Corpses can disappear (rezzing!), so check for that
    if( !target || !target->is_corpse() ) {
        you.add_msg_if_player( m_info, _( "There's no corpse to butcher!" ) );
        act.moves_left = 0;
        return;
    }

    if( this_bd->progress >= this_bd->time_to_butcher ) {
        const butchery_data bd_copy = *this_bd;
        bd.pop_back();
        // prevent activity from stopping if there are more corpses to process
        if( !bd.empty() ) {
            act.moves_left = 1;
        }
        // this corpse is done
        destroy_the_carcass( bd_copy, you );
        // WARNING: destroy_the_carcass might spill acid, which gives the player the option to cancel this activity.
        // If so, then `this` might be invalidated, along with all `butchery_data` elements.
        // So here we need to be sure to not use either of those after this call.
    } else {
        this_bd->progress += 1_seconds;
        // Uses max(1, ..) to prevent it going all the way to zero, which would stop the activity by the general `activity_actor` handling.
        // Instead, the checks for `bd.empty()` will make sure to stop the activity by explicitly setting it to zero.
        act.moves_left = std::max( 1, to_moves<int>( this_bd->time_to_butcher - this_bd->progress ) );

        item &corpse_item = *this_bd->corpse;
        corpse_item.set_var( butcher_progress_time_var(),
                             to_turns<double>( calendar::turn - calendar::start_of_cataclysm ) );
        corpse_item.set_var( butcher_progress_var( this_bd->b_type ),
                             this_bd->progress / this_bd->time_to_butcher );
    }
}

void butchery_activity_actor::finish( player_activity &act, Character & /* you */ )
{
    act.set_to_null();
}

void butchery_activity_actor::canceled( player_activity &, Character & )
{
    if( bd.empty() ) {
        return;
    }
    butchery_data *this_bd = &bd.back();
    item_location &target = this_bd->corpse;
    item &corpse_item = *target;

    if( target ) {
        corpse_item.set_var( butcher_progress_var( this_bd->b_type ),
                             this_bd->progress / this_bd->time_to_butcher );
    }
}

void butchery_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    // activity de/serialization is not designed to store raw vectors, so we store vector in it's own key
    jsout.member( "butchery_vector" );
    jsout.start_array();
    for( const butchery_data &bd_instance : bd ) {
        jsout.start_object();
        jsout.member( "b_type", bd_instance.b_type );
        jsout.member( "corpse", bd_instance.corpse );
        jsout.member( "progress", bd_instance.progress );
        jsout.member( "req", bd_instance.req );
        jsout.member( "req_speed_bonus", bd_instance.req_speed_bonus );
        jsout.member( "time_to_butcher", bd_instance.time_to_butcher );
        jsout.end_object();
    }
    jsout.end_array();
    jsout.end_object();
}

std::unique_ptr<activity_actor> butchery_activity_actor::deserialize( JsonValue &jsin )
{
    butchery_activity_actor actor;
    std::vector<butchery_data> new_bd;
    JsonObject data = jsin.get_object();

    const JsonArray jo_vector = data.get_array( "butchery_vector" );
    for( const JsonObject jo : jo_vector ) {
        butchery_data bd_instance;
        bd_instance.b_type = static_cast<butcher_type>( jo.get_int( "b_type" ) );
        bd_instance.corpse.deserialize( jo.get_object( "corpse" ) );
        bd_instance.progress = time_duration::from_seconds<int>( jo.get_int( "progress" ) );
        bd_instance.req = requirement_id( jo.get_string( "req" ) );
        bd_instance.req_speed_bonus = jo.get_float( "req_speed_bonus" );
        bd_instance.time_to_butcher = time_duration::from_seconds<int>( jo.get_int( "time_to_butcher" ) );
        new_bd.emplace_back( bd_instance );
    }

    actor.bd = new_bd;
    return actor.clone();
}

std::unique_ptr<activity_actor> multi_butchery_activity_actor::deserialize( JsonValue & )
{
    multi_butchery_activity_actor actor;
    return actor.clone();
}

std::unique_ptr<activity_actor> multi_dissection_activity_actor::deserialize( JsonValue & )
{
    multi_dissection_activity_actor actor;
    return actor.clone();
}

void find_mount_activity_actor::do_turn( player_activity &act, Character &who )
{
    //npc only activity
    if( who.is_avatar() ) {
        act.set_to_null();
        return;
    }
    npc &guy = dynamic_cast<npc &>( who );
    auto strong_monster = guy.chosen_mount.lock();
    monster *mon = strong_monster.get();
    if( !mon ) {
        act.set_to_null();
        guy.revert_after_activity();
        return;
    }
    if( rl_dist( guy.pos_bub(), mon->pos_bub() ) <= 1 ) {
        if( mon->has_effect( effect_controlled ) ) {
            mon->remove_effect( effect_controlled );
        }
        act.set_to_null();
        if( who.can_mount( *mon ) ) {
            guy.revert_after_activity();
            guy.chosen_mount = weak_ptr_fast<monster>();
            who.mount_creature( *mon );
        } else {
            guy.revert_after_activity();
            return;
        }
    } else {
        const std::vector<tripoint_bub_ms> route =
            route_adjacent( who, guy.chosen_mount.lock()->pos_bub() );
        if( route.empty() ) {
            act.set_to_null();
            guy.revert_after_activity();
            mon->remove_effect( effect_controlled );
            return;
        } else {
            who.activity = player_activity();
            mon->add_effect( effect_controlled, 40_turns );
            who.set_destination( route, player_activity( find_mount_activity_actor() ) );
        }
    }
}

void find_mount_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.end_object();
}

std::unique_ptr<activity_actor> find_mount_activity_actor::deserialize( JsonValue & )
{
    return find_mount_activity_actor().clone();
}

void wait_activity_actor::start( player_activity &act, Character & )
{
    act.moves_total = to_moves<int>( initial_wait_time );
    act.moves_left = act.moves_total;
}

void wait_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( _( "You finish waiting." ) );
    act.set_to_null();
}

void wait_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.end_object();
}

std::unique_ptr<activity_actor> wait_activity_actor::deserialize( JsonValue & )
{
    return wait_activity_actor().clone();
}

void wait_stamina_activity_actor::do_turn( player_activity &act, Character &you )
{
    if( stamina_threshold != -1 ) {
        // Record intial stamina only when waiting until a given threshold.
        initial_stamina = you.get_stamina();
    }

    int stamina_max = stamina_threshold == -1 ? you.get_stamina_max() : stamina_threshold;
    if( you.get_stamina() >= stamina_max ) {
        finish( act, you );
    }
}

void wait_stamina_activity_actor::finish( player_activity &act, Character &you )
{
    if( stamina_threshold != -1 ) {
        const int stamina_initial = initial_stamina != -1 ? initial_stamina : you.get_stamina();
        if( you.get_stamina() < stamina_threshold && you.get_stamina() <= stamina_initial ) {
            debugmsg( "Failed to wait until stamina threshold %d reached, only at %d. You may not be regaining stamina.",
                      act.values.front(), you.get_stamina() );
        }
    } else if( you.get_stamina() < you.get_stamina_max() ) {
        you.add_msg_if_player( _( "You are bored of waiting, so you stop." ) );
    } else {
        you.add_msg_if_player( _( "You finish waiting and feel refreshed." ) );
    }
    act.set_to_null();
}

std::unique_ptr<activity_actor> wait_stamina_activity_actor::deserialize( JsonValue & )
{
    return wait_stamina_activity_actor().clone();
}

void wait_weather_activity_actor::do_turn( player_activity &act, Character &who )
{
    if( get_weather().weather_changed ) {
        finish( act, who );
    }
}

void wait_weather_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( string_format( _( "The weather changed to %s!" ),
                                          get_weather().weather_id->name ) );
    wait_activity_actor::finish( act, who );
}

std::unique_ptr<activity_actor> wait_weather_activity_actor::deserialize( JsonValue & )
{
    return wait_weather_activity_actor().clone();
}

std::vector<npc *> wait_followers_activity_actor::get_absent_followers( Character &you )
{
    return g->get_npcs_if( [&you]( const npc & n ) -> bool {
        const npc_attitude att = n.get_attitude();
        return ( att == NPCATT_FOLLOW || att == NPCATT_ACTIVITY ) && rl_dist( n.pos_bub(), you.pos_bub() ) > n.follow_distance();
    } );
}

void wait_followers_activity_actor::do_turn( player_activity &act, Character &you )
{
    if( get_absent_followers( you ).empty() ) {
        finish( act, you );
    }
}

void wait_followers_activity_actor::finish( player_activity &act, Character &you )
{
    if( !get_absent_followers( you ).empty() ) {
        you.add_msg_if_player( _( "You are bored of waiting, so you stop." ) );
    } else {
        you.add_msg_if_player( _( "All present and accounted for." ) );
    }
    act.set_to_null();
}

std::unique_ptr<activity_actor> wait_followers_activity_actor::deserialize( JsonValue & )
{
    return wait_followers_activity_actor().clone();
}

void wait_npc_activity_actor::finish( player_activity &act, Character &who )
{
    who.add_msg_if_player( _( "%s finishes with you…" ), waiting_for_npc_name );
    act.set_to_null();
}

void wait_npc_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "waiting_for_npc_name", waiting_for_npc_name );
    jsout.end_object();
}

std::unique_ptr<activity_actor> wait_npc_activity_actor::deserialize( JsonValue &jsin )
{
    wait_npc_activity_actor actor;
    JsonObject data = jsin.get_object();
    data.read( "waiting_for_npc_name", actor.waiting_for_npc_name );
    return actor.clone();
}

void zone_activity_actor::do_turn( player_activity &act, Character &you )
{
    update_vehicle_zone_cache();

    //Prepare activity stage
    if( stage == UNINIT ) {
        stage = INIT;
    }
    if( stage == INIT ) {
        stage_init( act, you );
    }
    if( stage == THINK ) {
        add_msg_debug( debugmode::DF_ACTIVITY,
                       "zone_sort do_turn: THINK pos=(%d,%d) has_dest=%d coords=%zu",
                       you.pos_bub().x(), you.pos_bub().y(),
                       you.has_destination() ? 1 : 0,
                       coord_set.size() );
        if( !stage_think( act, you ) ) {
            return;
        }
    }
    if( stage == DO ) {
        //to end this activity, THINK stage must resolve all zone tiles
        if( zero_move_turn != calendar::turn ) {
            zero_move_turn = calendar::turn;
            zero_move_dispatches = 0;
        }
        const int moves_before = you.get_moves();
        const activity_actor *const dispatched = act.actor.get();
        stage_do( act, you );
        // stage_do can null this activity (routing) or swap in another one
        // (gunmod removal); either destroys this actor, so read no member
        // unless the activity still holds the dispatched actor
        if( act.is_null() || act.actor.get() != dispatched ) {
            return;
        }
        if( you.get_moves() != moves_before ) {
            zero_move_dispatches = 0;
            return;
        }
        if( stage == DO && ++zero_move_dispatches > zero_move_budget() ) {
            // passes that spend nothing are normal; an unbroken run of them in one
            // turn is not, and the caller re-enters while moves remain
            add_msg_debug( debugmode::DF_ACTIVITY,
                           "zone activity: %d zero-move DO dispatches in one turn, forcing THINK",
                           zero_move_dispatches );
            zero_move_dispatches = 0;
            on_no_progress( you );
            stage = THINK;
            you.mod_moves( -1 );
        }
        return;
    }
    // If we got here without restarting the activity, it means we're done
    add_msg( m_info, _( "%s sorted out every item possible." ), you.disp_name( true ) );
    if( you.is_npc() ) {
        npc *guy = dynamic_cast<npc *>( &you );
        guy->revert_after_activity();
    }
    act.set_to_null();
}

void zone_activity_actor::finish( player_activity &, Character & )
{
    //unused, zone activities do not have precalculated moves
}

void zone_activity_actor::update_vehicle_zone_cache()
{
    map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();

    if( here.check_vehicle_zones( here.get_abs_sub().z() ) ) {
        mgr.cache_vzones();
    }
}

void zone_sort_activity_actor::update_other_activity_items()
{
    other_activity_items.clear();

    //store other activity items so they aren't sorted later
    for( const npc &guy : g->all_npcs() ) {
        if( !guy.activity.targets.empty() ) {
            for( const item_location &target : guy.activity.targets ) {
                other_activity_items.push_back( target );
            }
        }
    }
    for( const item_location &target : get_player_character().activity.targets ) {
        other_activity_items.push_back( target );
    }
}

void zone_sort_activity_actor::do_turn( player_activity &act, Character &you )
{
    update_other_activity_items();
    // Save viewport state before base call. For NPCs, revert_after_activity()
    // replaces the activity and destroys this actor before returning.
    const bool had_viewport = viewport_was_active;
    const int saved_zoom = viewport_saved_zoom;
    zone_activity_actor::do_turn( act, you );

    // True completion: activity nulled AND no auto-move destination pending.
    // route_to_destination sets destination before nulling; true end does not.
    // vp_active catches same-turn completion where had_viewport is stale.
    avatar *const av = you.as_avatar();
    const bool vp_active = av != nullptr && av->zone_sort_viewport.active;
    if( act.is_null() && !you.has_destination() && ( had_viewport || vp_active ) ) {
        if( !test_mode ) {
            const int restore_zoom = vp_active ?
                                     av->zone_sort_viewport.saved_zoom : saved_zoom;
            g->set_zoom( restore_zoom );
            g->mark_main_ui_adaptor_resize();
        }
        if( vp_active ) {
            av->zone_sort_viewport = {};
        }
    }
}

void zone_sort_activity_actor::canceled( player_activity &, Character &you )
{
    restore_viewport( you );
}

void zone_sort_activity_actor::restore_viewport( Character &you )
{
    if( !viewport_was_active || !you.is_avatar() ) {
        return;
    }
    if( !test_mode ) {
        g->set_zoom( viewport_saved_zoom );
        g->mark_main_ui_adaptor_resize();
    }
    you.as_avatar()->zone_sort_viewport = {};
    viewport_was_active = false;
}

void zone_sort_activity_actor::stage_init( player_activity &, Character &you )
{
    zone_manager &mgr = zone_manager::get_manager();
    mgr.cache_avatar_location();
    coord_set.clear();
    unreachable_sources.clear();
    const faction_id fac = you.get_faction_id();
    const bool skip_personal = !you.is_avatar() && mgr.has_personal_zones();
    for( const tripoint_abs_ms &p :
         mgr.get_near( zone_type_LOOT_UNSORTED, you.pos_abs(), MAX_VIEW_DISTANCE, nullptr, fac ) ) {
        if( skip_personal && !mgr.has_nonpersonal( zone_type_LOOT_UNSORTED, p, fac ) ) {
            continue;
        }
        coord_set.insert( p );
    }

    if( you.is_avatar() && !coord_set.empty() ) {
        viewport_was_active = true;
        viewport_saved_zoom = g->get_zoom();

        zone_sorting::viewport_bbox bbox = zone_sorting::calc_zone_bbox( coord_set );
        int target = zone_sorting::calc_target_zoom(
                         bbox.width(), bbox.height(),
                         TERRAIN_WINDOW_WIDTH, TERRAIN_WINDOW_HEIGHT,
                         viewport_saved_zoom, viewport_saved_zoom );

        avatar::zone_sort_viewport_t &vp = you.as_avatar()->zone_sort_viewport;
        vp.active = true;
        vp.center = bbox.centroid;
        vp.target_zoom = target;
        vp.saved_zoom = viewport_saved_zoom;
        vp.bbox_min = bbox.min_corner;
        vp.bbox_max = bbox.max_corner;
        if( !test_mode ) {
            g->set_zoom( target );
            g->mark_main_ui_adaptor_resize();
        }
    }

    stage = THINK;
}

bool zone_sort_activity_actor::stage_think( player_activity &act, Character &you )
{
    const map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();
    mgr.cache_avatar_location();

    num_processed = 0;
    virtual_pickup_active = false;
    picked_up_this_pass = false;
    // Clear stale state from previous source. Fresh destinations are computed
    // in stage_do when items are picked up from the new source.
    dropoff_coords.clear();
    picked_up_stuff.clear();
    drag_worst_tile.reset();

    // Clear unreachable_sources when position or grab state changed -
    // both affect which tiles are reachable. force_clear_unreachable handles
    // fresh construction and deserialization (default values could match state).
    const object_type cur_grab_type = you.is_avatar() ?
                                      you.as_avatar()->get_grab_type() : object_type::NONE;
    const tripoint_rel_ms cur_grab_point = you.is_avatar() ?
                                           you.as_avatar()->grab_point : tripoint_rel_ms::zero;
    if( force_clear_unreachable ||
        you.pos_abs() != last_think_position ||
        cur_grab_type != last_think_grab_type ||
        cur_grab_point != last_think_grab_point ) {
        unreachable_sources.clear();
        force_clear_unreachable = false;
    }
    last_think_position = you.pos_abs();
    last_think_grab_type = cur_grab_type;
    last_think_grab_point = cur_grab_point;

    // Sort sources by A* route distance. Pre-sort by Chebyshev (lower bound),
    // compute A* lazily, stop when chebyshev > best_route + 1.
    // Tiles past the cutoff are appended in Chebyshev order as fallback.
    std::vector<std::pair<int, tripoint_abs_ms>> candidates;
    candidates.reserve( coord_set.size() );
    for( const tripoint_abs_ms &p : coord_set ) {
        if( unreachable_sources.count( p ) ) {
            continue;
        }
        candidates.emplace_back( square_dist( you.pos_abs(), p ), p );
    }
    std::sort( candidates.begin(), candidates.end(),
    []( const std::pair<int, tripoint_abs_ms> &a, const std::pair<int, tripoint_abs_ms> &b ) {
        return a.first < b.first;
    } );

    std::vector<std::pair<int, tripoint_abs_ms>> computed;
    computed.reserve( candidates.size() );
    std::vector<tripoint_abs_ms> oob_tiles; // out-of-bounds, handled by iteration loop
    int best_route = INT_MAX;
    size_t cutoff = candidates.size();

    for( size_t i = 0; i < candidates.size(); i++ ) {
        const int cheb = candidates[i].first;
        if( best_route != INT_MAX && cheb > best_route + 1 ) {
            cutoff = i;
            break;
        }
        const tripoint_bub_ms p_bub = here.get_bub( candidates[i].second );
        if( !here.inbounds( p_bub ) ) {
            // Skip OOB tiles here - route_with_grab can't clip them.
            // The iteration loop's !inbounds() handler will route closer.
            oob_tiles.emplace_back( candidates[i].second );
            continue;
        }
        if( cheb <= 1 ) {
            // Already adjacent - no pathfinding needed
            computed.emplace_back( 0, candidates[i].second );
            best_route = 0;
        } else {
            const int dist = zone_sorting::route_length( you, p_bub );
            // Budget: each route probe costs 1 move to prevent unbounded
            // A* work in a single frame. Charged before the INT_MAX check
            // because unreachable probes explore the full search space.
            you.mod_moves( -1 );
            if( you.get_moves() <= 0 ) {
                if( dist != INT_MAX ) {
                    computed.emplace_back( dist, candidates[i].second );
                } else {
                    unreachable_sources.emplace( candidates[i].second );
                }
                cutoff = i + 1;
                break;
            }
            if( dist == INT_MAX ) {
                unreachable_sources.emplace( candidates[i].second );
                continue;
            }
            computed.emplace_back( dist, candidates[i].second );
            best_route = std::min( best_route, dist );
        }
    }

    // Sort the computed portion by actual route distance
    std::sort( computed.begin(), computed.end(),
    []( const std::pair<int, tripoint_abs_ms> &a, const std::pair<int, tripoint_abs_ms> &b ) {
        return a.first < b.first;
    } );

    // Build final list: route-sorted, then remaining in Chebyshev order, then OOB tiles
    std::vector<tripoint_abs_ms> src_sorted;
    src_sorted.reserve( candidates.size() );
    for( const auto &entry : computed ) {
        src_sorted.emplace_back( entry.second );
    }
    for( size_t i = cutoff; i < candidates.size(); i++ ) {
        if( !unreachable_sources.count( candidates[i].second ) ) {
            src_sorted.emplace_back( candidates[i].second );
        }
    }
    for( const tripoint_abs_ms &p : oob_tiles ) {
        src_sorted.emplace_back( p );
    }

    // iterate over zone positions and look for items to move
    for( const tripoint_abs_ms &src : src_sorted ) {
        placement = src;

        const tripoint_bub_ms src_bub = here.get_bub( src );
        if( !here.inbounds( src_bub ) ) {
            if( zone_sorting::sorter_out_of_bounds( you, zone_sort_activity_actor() ) ) {
                return false;
            }
            if( !zone_sorting::route_to_destination( you, act, src_bub, stage ) ) {
                unreachable_sources.emplace( src );
                continue;
            }
            return false;
        }

        bool ignore_contents = zone_sorting::ignore_contents( you, src );

        if( zone_sorting::ignore_zone_position( you, src, ignore_contents ) ) {
            coord_set.erase( src );
            continue;
        }

        zone_sorting::unload_sort_options zone_unload_options = zone_sorting::set_unload_options( you, src,
                true );

        const zone_sorting::zone_items items = zone_sorting::populate_items( src_bub );

        // check if there is valid destination for any item of the tile
        bool pickup_failure;
        bool spillable_skipped = false;
        bool has_items_to_work_on = zone_sorting::has_items_to_sort( you, src, zone_unload_options,
                                    other_activity_items, items, &pickup_failure, &spillable_skipped );

        if( pickup_failure && !pickup_failure_reported ) {
            pickup_failure_reported = true;
            add_msg_if_player_sees( you,
                                    _( "At least one item to be sorted is too large/heavy for %s to sort.  "
                                       "Emptying the inventory and freeing up the hands will allow for more efficient sorting." ),
                                    you.disp_name() );
        }

        if( spillable_skipped && !spillable_skip_reported ) {
            spillable_skip_reported = true;
            you.add_msg_if_player( m_info,
                                   _( "Some open containers were not sorted to avoid spilling." ) );
        }

        if( !has_items_to_work_on ) {
            coord_set.erase( src );
            continue;
        }

        bool is_adjacent_or_closer = square_dist( you.pos_bub(), src_bub ) <= 1;
        if( !is_adjacent_or_closer ) {
            add_msg_debug( debugmode::DF_ACTIVITY,
                           "zone_sort THINK: routing to source (%d,%d,%d) from (%d,%d)",
                           src.x(), src.y(), src.z(),
                           you.pos_bub().x(), you.pos_bub().y() );
            // Route to source. Can't skip: post-cutoff fallback tiles weren't pre-evaluated by route_length.
            if( !zone_sorting::route_to_destination( you, act, src_bub, stage ) ) {
                add_msg_debug( debugmode::DF_ACTIVITY,
                               "zone_sort THINK: route to source FAILED, trying next" );
                continue;
            }
            return false;
        }
        add_msg_debug( debugmode::DF_ACTIVITY,
                       "zone_sort THINK: adjacent to source (%d,%d,%d), entering DO",
                       src.x(), src.y(), src.z() );
        stage = DO;
        break;
    }
    if( stage != DO && !coord_set.empty() ) {
        // Remaining entries are filtered by unreachable_sources, have
        // full destinations, or were past the route probe cutoff.
        // Clear so the activity ends cleanly instead of re-scanning.
        coord_set.clear();
    }
    return true;
}

void zone_sort_activity_actor::on_no_progress( Character &you )
{
    // stage_think clears picked_up_stuff and dropoff_coords, so a staged batch
    // has to go back to its source tile or it rides along untracked
    if( !picked_up_stuff.empty() ) {
        return_items_to_source( you, get_map().get_bub( placement ) );
    }
    unreachable_sources.emplace( placement );
}

void zone_sort_activity_actor::return_items_to_source( Character &you,
        const tripoint_bub_ms &src_bub )
{
    // Purge stale item_locations (can expire if items merged during multi-turn pickup)
    auto stale = std::remove_if( picked_up_stuff.begin(), picked_up_stuff.end(),
    []( const item_location & loc ) {
        return !loc.get_item();
    } );
    if( stale != picked_up_stuff.end() ) {
        add_msg_debug( debugmode::DF_ACTIVITY,
                       "zone_sort return_items: purged %zu stale item_locations",
                       static_cast<size_t>( std::distance( stale, picked_up_stuff.end() ) ) );
        picked_up_stuff.erase( stale, picked_up_stuff.end() );
    }
    // Carrier removal can trigger restacking, invalidating later item_locations.
    // The get_item() check catches this - items are likely merged on the carrier
    // rather than lost, but are skipped by return logic.
    // Fixing this requires reworking item_location lifetime guarantees.
    int return_failures = 0;
    for( item_location &item : picked_up_stuff ) {
        if( item.get_item() ) {
            // Skip virtual pickup items still at source - they were never moved.
            if( const vehicle_cursor *vc = item.veh_cursor() ) {
                if( vc->veh.abs_part_pos( vc->part ) == get_map().get_abs( src_bub ) ) {
                    continue;
                }
            }
            // Place the item back at the source tile
            std::vector<item_location> returned = put_into_vehicle_or_drop_ret_locs(
                    you, item_drop_reason::deliberate, { *item }, src_bub );
            if( returned.empty() ) {
                // Placement failed - keep item on carrier rather than silently destroying it.
                add_msg_debug( debugmode::DF_ACTIVITY,
                               "zone_sort return_items: failed to place '%s' at source, keeping on carrier",
                               item->tname() );
                return_failures++;
                continue;
            }
            // Remove from carrier (inventory or grabbed vehicle)
            if( const vehicle_cursor *veh_curs = item.veh_cursor() ) {
                vehicle &cart = veh_curs->veh;
                cart.remove_item( cart.part( veh_curs->part ), item.get_item() );
            } else if( item.carrier() ) {
                item.carrier()->i_rem( item.get_item() );
            }
        }
    }
    if( return_failures > 0 ) {
        add_msg_if_player_sees( you, m_warning,
                                _( "%s couldn't return %d item(s) to source during sorting." ),
                                you.disp_name(), return_failures );
        DebugLog( D_WARNING, DC_ALL ) << "zone_sort return_items: " << return_failures
                                      << " items could not be placed at source, kept on carrier";
    }
    picked_up_stuff.clear();
    dropoff_coords.clear();
}

void zone_sort_activity_actor::stage_do( player_activity &act, Character &you )
{
    map &here = get_map();
    const zone_manager &mgr = zone_manager::get_manager();

    const faction_id fac_id = you.get_faction_id();
    const bool skip_personal = !you.is_avatar() && mgr.has_personal_zones();
    const tripoint_abs_ms src( placement );
    const tripoint_bub_ms src_bub = here.get_bub( src );
    const tripoint_abs_ms abspos = you.pos_abs();

    add_msg_debug( debugmode::DF_ACTIVITY,
                   "zone_sort DO: pos=(%d,%d) src=(%d,%d,%d) has_dest=%d picked=%zu dropoffs=%zu",
                   you.pos_bub().x(), you.pos_bub().y(),
                   src.x(), src.y(), src.z(),
                   you.has_destination() ? 1 : 0,
                   picked_up_stuff.size(), dropoff_coords.size() );

    // Dropping off
    if( !dropoff_coords.empty() && !picked_up_stuff.empty() ) {
        auto dest_iter = dropoff_coords.begin();
        while( dest_iter != dropoff_coords.end() ) {
            const tripoint_abs_ms drop_dest = *dest_iter;
            // Sometimes we loop back to here while still picking stuff up (because we spent all our moves picking up)
            // Don't start trying to teleport-undrop at the destination until we're actually adjacent.
            const bool is_adjacent_or_closer_to_dest = square_dist( abspos, drop_dest ) <= 1;

            if( is_adjacent_or_closer_to_dest ) {
                auto iter = picked_up_stuff.begin();
                // ensure validity of all item_locations before we start this - if any have been invalidated there's a bug somewhere earlier
                for( item_location itm_loc : picked_up_stuff ) {
                    if( !itm_loc.get_item() ) {
                        debugmsg( "Lost item_location during sorting" );
                        stage = LAST;
                        return;
                    }
                }
                while( iter != picked_up_stuff.end() ) {
                    if( you.get_moves() <= 0 ) { // Ran out of moves dropping stuff
                        return;
                    }

                    // Place item at destination directly. Zone binding
                    // determines the fallback chain: vehicle-only zones skip
                    // ground, everything else tries cargo then ground.
                    const zone_type_id drop_zt = mgr.get_near_zone_type_for_item( **iter,
                                                 drop_dest, 0, fac_id );
                    const bool vehicle_only = drop_zt != zone_type_id::NULL_ID() &&
                                              mgr.has_vehicle( drop_zt, drop_dest, fac_id ) &&
                                              !mgr.has_terrain( drop_zt, drop_dest, fac_id );
                    bool placed = false;
                    const tripoint_bub_ms drop_bub = here.get_bub( drop_dest );
                    if( std::optional<vpart_reference> ovp = here.veh_at( drop_bub ).cargo() ) {
                        item copy( **iter );
                        if( ovp->vehicle().add_item( here, ovp->part(), copy ) ) {
                            placed = true;
                        }
                    }
                    if( !placed && !vehicle_only ) {
                        item copy( **iter );
                        item_location ground = here.add_item_or_charges_ret_loc(
                                                   drop_bub, copy, false );
                        placed = ground.get_item() != nullptr;
                    }
                    if( placed ) {
                        you.mod_moves( -you.item_handling_cost( **iter ) );
                        if( const vehicle_cursor *veh_curs = iter->veh_cursor() ) {
                            vehicle &cart_with_items = veh_curs->veh;
                            cart_with_items.remove_item( cart_with_items.part( veh_curs->part ), iter->get_item() );
                        } else if( iter->carrier() ) {
                            iter->carrier()->i_rem( iter->get_item() );
                        }
                        iter = picked_up_stuff.erase( iter );
                        // dumb. Go through and clear our any now-invalidated item_locations. Then reset iter to the start, to *make sure* we iterate everything.
                        // Definitely wasteful, but I am not paid enough to figure out a better way.
                        auto cleanup_iter = picked_up_stuff.begin();
                        while( cleanup_iter != picked_up_stuff.end() ) {
                            if( !cleanup_iter->get_item() ) {
                                cleanup_iter = picked_up_stuff.erase( cleanup_iter );
                            } else {
                                cleanup_iter++;
                            }
                        }
                        // Again: Always reset to the start if we dropped stuff.
                        iter = picked_up_stuff.begin();
                    } else {
                        iter++; // Failed to drop for some reason?!
                    }
                }
                dest_iter = dropoff_coords.erase( dest_iter ); // Done dropping stuff here.
            } else {
                dest_iter++; // Evaluate next dropoff
            }
        }

        // Items remain but no adjacent destinations. Route to nearest reachable
        // dropoff, trying closest-first. Skip if still at source (keep picking up).
        if( !picked_up_stuff.empty() && !dropoff_coords.empty() &&
            !you.has_destination() && square_dist( you.pos_bub(), src_bub ) > 1 ) {
            std::sort( dropoff_coords.begin(), dropoff_coords.end(),
            [&abspos]( const tripoint_abs_ms & a, const tripoint_abs_ms & b ) {
                return square_dist( abspos, a ) < square_dist( abspos, b );
            } );

            bool routed = false;
            auto dest_it = dropoff_coords.begin();
            // routing copies the activity, so the stall counter has to be clear
            // before the copy is taken, not after this call returns
            note_progress();
            while( dest_it != dropoff_coords.end() ) {
                if( zone_sorting::route_to_destination( you, act, here.get_bub( *dest_it ), stage ) ) {
                    routed = true;
                    break;
                }
                dest_it = dropoff_coords.erase( dest_it );
            }

            if( !routed ) {
                // All dropoff destinations unreachable after player left source.
                // Defensive: route_length populated dropoff_coords earlier, but
                // route_to_destination failed from the player's current position.
                // Both use the same A* in a single turn, so this can't fire normally.
                return_items_to_source( you, src_bub );
                unreachable_sources.emplace( src );
                stage = THINK;
                you.mod_moves( -1 );
            }
            return;
        }
    }

    // Reset iteration state when a batch has been fully delivered.
    // Must happen before items.begin() + num_processed arithmetic below.
    if( picked_up_stuff.empty() ) {
        virtual_pickup_active = false;
        num_processed = 0;
    }

    bool is_adjacent_or_closer = square_dist( you.pos_bub(), src_bub ) <= 1;
    // before we move any item, check if player is at or
    // adjacent to the loot source tile
    if( !is_adjacent_or_closer ) {
        add_msg_debug( debugmode::DF_ACTIVITY,
                       "zone_sort DO: NOT adjacent to src (dist=%d), back to THINK",
                       square_dist( you.pos_bub(), src_bub ) );
        stage = THINK;
        you.mod_moves( -1 );
        return;
    }

    zone_sorting::zone_items items = zone_sorting::populate_items( src_bub );

    zone_sorting::unload_sort_options zone_unload_options = zone_sorting::set_unload_options( you, src,
            false );

    const std::optional<vpart_reference> vp = here.veh_at( src_bub ).cargo();

    // When the grabbed cart is at a terrain-only unsorted zone (no vehicle
    // zone), it's being used for transport - don't re-sort its cargo.
    // If there IS a vehicle zone on the cart, the user explicitly wants
    // the cart's cargo sorted.
    const bool src_has_vehicle_unsorted = mgr.has_vehicle( zone_type_LOOT_UNSORTED, src, fac_id );
    bool skip_cart_cargo = false;
    if( !src_has_vehicle_unsorted && you.is_avatar() &&
        you.as_avatar()->get_grab_type() == object_type::VEHICLE ) {
        const tripoint_bub_ms cart_pos = you.pos_bub() + you.as_avatar()->grab_point;
        skip_cart_cargo = ( cart_pos == src_bub );
    }

    // Track whether any sortable item failed pickup due to carry/cart capacity.
    bool cart_or_carry_blocked = false;
    // Track whether the drag gate specifically blocked any item (no first-item
    // exception, so items can be permanently unsortable via cart).
    bool drag_gate_fired = false;
    // Track whether the knock-down gate blocked any item (item so heavy it
    // would cause the character to collapse under its weight).
    bool knockdown_gate_fired = false;
    // whether this call took anything or only staged state
    bool picked_anything_this_call = false;
    // picked_up_this_pass is a member variable that persists across do_turn
    // calls so batching still fires when move exhaustion splits pickup and
    // batching into separate turns. Reset after the batching check evaluates.
    //Skip items that have already been processed
    for( zone_sorting::zone_items::iterator it = items.begin() + num_processed; it < items.end();
         ++it ) {
        ++num_processed;
        item &thisitem = *it->first;

        if( it->second && skip_cart_cargo ) {
            continue;
        }

        if( zone_sorting::sort_skip_item( you, it->first, other_activity_items,
                                          mgr.has( zone_type_LOOT_IGNORE_FAVORITES, src, fac_id ), src ) ) {
            continue;
        }

        const zone_type_id zt_id = mgr.get_near_zone_type_for_item( thisitem, abspos,
                                   MAX_VIEW_DISTANCE, fac_id );

        std::unordered_set<tripoint_abs_ms> dest_set =
            mgr.get_near( zt_id, abspos, MAX_VIEW_DISTANCE, &thisitem, fac_id );
        if( skip_personal ) {
            for( auto dit = dest_set.begin(); dit != dest_set.end(); ) {
                if( !mgr.has_nonpersonal( zt_id, *dit, fac_id ) ) {
                    dit = dest_set.erase( dit );
                } else {
                    ++dit;
                }
            }
        }
        // Drop count-full destinations so pickup does not bounce.
        for( auto dit = dest_set.begin(); dit != dest_set.end(); ) {
            if( zt_id != zone_type_id::NULL_ID() &&
                !zone_sorting::dest_has_capacity( *dit, zt_id, thisitem, fac_id ) ) {
                dit = dest_set.erase( dit );
            } else {
                ++dit;
            }
        }


        item_location loc;
        if( it->second ) {
            loc = item_location( vehicle_cursor( vp->vehicle(), vp->part_index() ), it->first );
        } else {
            loc = item_location( map_cursor( src ), it->first );
        }
        std::optional<bool> move_and_reset = zone_sorting::unload_item( you, src,
                                             zone_unload_options, it->second ? vp : std::nullopt, loc, dest_set, num_processed );
        // out of moves, or unloaded item container was destroyed or prompted an activity restart
        if( !move_and_reset ) {
            return;
        }

        if( zt_id == zone_type_id::NULL_ID() ) {
            // After unloading, this item isn't going anywhere else.
            continue;
        }

        // Adjacent delivery: if any destination is adjacent to the player,
        // place items directly without the full pickup-route-dropoff cycle.
        {
            bool delivered = false;
            for( const tripoint_abs_ms &dest : dest_set ) {
                if( dest == src ) {
                    continue;
                }
                if( square_dist( abspos, dest ) > 1 ) {
                    continue;
                }
                const tripoint_bub_ms dest_bub = here.get_bub( dest );
                if( !here.inbounds( dest_bub ) || here.is_open_air( dest_bub ) ) {
                    continue;
                }
                item copy_thisitem( thisitem );
                // Vehicle-only zones don't fall back to ground placement.
                // All other zones (terrain, dual-bound) try cargo first, then ground.
                // No overflow to adjacent tiles in either case.
                const bool vehicle_only = mgr.has_vehicle( zt_id, dest, fac_id ) &&
                                          !mgr.has_terrain( zt_id, dest, fac_id );
                bool placed = false;
                if( std::optional<vpart_reference> ovp = here.veh_at( dest_bub ).cargo() ) {
                    if( ovp->vehicle().add_item( here, ovp->part(), copy_thisitem ) ) {
                        placed = true;
                    }
                }
                if( !placed && !vehicle_only ) {
                    item_location ground = here.add_item_or_charges_ret_loc( dest_bub, copy_thisitem,
                                           false );
                    placed = ground.get_item() != nullptr;
                }
                if( !placed ) {
                    continue;
                }
                you.mod_moves( -you.item_handling_cost( copy_thisitem ) );
                if( it->second ) {
                    vp->vehicle().remove_item( vp->part(), &thisitem );
                } else {
                    here.i_rem( src_bub, &thisitem );
                }
                num_processed--;
                delivered = true;
                note_progress();
                break;
            }
            if( delivered ) {
                if( you.get_moves() <= 0 || *move_and_reset ) {
                    return;
                }
                continue;
            }
        }

        // Picking up

        if( !picked_up_stuff.empty() ) {
            bool thisitem_shares_existing_dest = false;
            for( const tripoint_abs_ms &possible_dest : dropoff_coords ) {
                zone_type_id zt_dest = mgr.get_near_zone_type_for_item( thisitem, possible_dest, 0, fac_id );
                if( zt_dest == zt_id ) {
                    // Found a valid destination.
                    thisitem_shares_existing_dest = true;
                    break;
                }
            }
            if( !thisitem_shares_existing_dest ) {
                // Skip evaluating this item. If we picked it up, we would have two separate destinations. This loop only works with *one* (set of) destination.
                // Everything we're must holding for dropoff must be valid for the existing destination.
                continue;
            }
        }

        // For first item: build dropoff_coords with route probing before pickup.
        // Always rebuild - previous item may have failed pickup and left stale coords.
        // Sort by Chebyshev distance first so nearby destinations are probed
        // first (populates route cache for later route_to_destination calls).
        if( picked_up_stuff.empty() ) {
            dropoff_coords.clear();
            std::vector<std::pair<int, tripoint_abs_ms>> dest_candidates;
            dest_candidates.reserve( dest_set.size() );
            for( const tripoint_abs_ms &possible_dest : dest_set ) {
                const tripoint_bub_ms dest_bub = here.get_bub( possible_dest );
                if( !here.inbounds( dest_bub ) || here.is_open_air( dest_bub ) ) {
                    continue;
                }
                dest_candidates.emplace_back( square_dist( abspos, possible_dest ), possible_dest );
            }
            std::sort( dest_candidates.begin(), dest_candidates.end(),
            []( const std::pair<int, tripoint_abs_ms> &a, const std::pair<int, tripoint_abs_ms> &b ) {
                return a.first < b.first;
            } );
            for( const auto &[cheb, possible_dest] : dest_candidates ) {
                if( cheb <= 1 ) {
                    // Adjacent - always reachable, skip A* probe
                    dropoff_coords.emplace_back( possible_dest );
                    continue;
                }
                const tripoint_bub_ms dest_bub = here.get_bub( possible_dest );
                const int dist = zone_sorting::route_length( you, dest_bub );
                if( dist == INT_MAX ) {
                    continue;
                }
                dropoff_coords.emplace_back( possible_dest );
            }
            if( dropoff_coords.empty() ) {
                add_msg_debug( debugmode::DF_ACTIVITY,
                               "zone_sort DO: item '%s' has no routable dests (%zu checked), skip",
                               thisitem.tname(), dest_set.size() );
                continue;
            }
            if( !drag_worst_tile ) {
                drag_worst_tile = zone_sorting::worst_drag_tile_on_route( you, dropoff_coords );
            }
            // Expand viewport bbox to include newly discovered destinations.
            if( you.is_avatar() && you.as_avatar()->zone_sort_viewport.active ) {
                avatar::zone_sort_viewport_t &vp = you.as_avatar()->zone_sort_viewport;
                bool grew = false;
                for( const tripoint_abs_ms &d : dropoff_coords ) {
                    grew |= zone_sorting::expand_bbox_raw( vp.bbox_min, vp.bbox_max, d );
                }
                if( grew ) {
                    const int bbox_w = vp.bbox_max.x() - vp.bbox_min.x();
                    const int bbox_h = vp.bbox_max.y() - vp.bbox_min.y();
                    vp.center.x() = ( vp.bbox_min.x() + vp.bbox_max.x() ) / 2;
                    vp.center.y() = ( vp.bbox_min.y() + vp.bbox_max.y() ) / 2;
                    vp.target_zoom = zone_sorting::calc_target_zoom(
                                         bbox_w, bbox_h,
                                         TERRAIN_WINDOW_WIDTH, TERRAIN_WINDOW_HEIGHT,
                                         g->get_zoom(), viewport_saved_zoom );
                    if( !test_mode ) {
                        g->set_zoom( vp.target_zoom );
                        g->mark_main_ui_adaptor_resize();
                    }
                }
            }
        }

        item_location thisitem_loc;
        bool cart_at_source = false;
        if( you.is_avatar() && you.as_avatar()->get_grab_type() == object_type::VEHICLE ) {
            const tripoint_bub_ms cart_position = you.pos_bub() + you.as_avatar()->grab_point;
            cart_at_source = ( cart_position == src_bub );
        }

        if( cart_at_source && it->second ) {
            // Virtual pickup: cart IS the transport. Leave item in cart cargo,
            // just create an item_location pointing at the original.
            thisitem_loc = item_location( vehicle_cursor( vp->vehicle(), vp->part_index() ),
                                          &thisitem );
            virtual_pickup_active = true;
            you.mod_moves( -you.item_handling_cost( thisitem ) );
        } else {
            // Physical pickup: copy item to cart or inventory, remove from source.
            item copy_thisitem( thisitem );
            if( you.is_avatar() && you.as_avatar()->get_grab_type() == object_type::VEHICLE ) {
                const tripoint_bub_ms cart_position = you.pos_bub() + you.as_avatar()->grab_point;
                if( std::optional<vpart_reference> ovp = get_map().veh_at( cart_position ).cargo() ) {
                    vehicle &veh = ovp->vehicle();
                    bool drag_ok = true;
                    if( drag_worst_tile ) {
                        units::mass projected = veh.total_mass( here ) + copy_thisitem.weight();
                        if( veh.drag_str_req_at( here, *drag_worst_tile, projected ) >
                            you.get_arm_str() ) {
                            drag_ok = false;
                        }
                    }
                    if( drag_ok ) {
                        std::optional<vehicle_stack::iterator> vehstack = veh.add_item( here, ovp->part(),
                                copy_thisitem );
                        if( vehstack ) {
                            thisitem_loc = item_location( vehicle_cursor( veh, ovp->part_index() ),
                                                          &*vehstack.value() );
                        }
                    } else {
                        // cart is at its drag limit, so carry the item instead of
                        // leaving it
                        cart_or_carry_blocked = true;
                        drag_gate_fired = true;
                    }
                }
            }
            if( !thisitem_loc ) {
                // every way into the inventory goes through the same gate: cart
                // refused the item, cargo was full, or there is no cart
                const zone_sorting::carry_gate_result gate =
                    zone_sorting::carry_gate_check( you, copy_thisitem, !picked_up_stuff.empty() );
                if( gate != zone_sorting::carry_gate_result::ok ) {
                    cart_or_carry_blocked = true;
                    if( gate == zone_sorting::carry_gate_result::knockdown ) {
                        knockdown_gate_fired = true;
                    }
                    continue;
                }
                thisitem_loc = you.try_add( copy_thisitem );
            }
            if( !thisitem_loc ) {
                cart_or_carry_blocked = true;
                continue;
            }
            you.mod_moves( -you.item_handling_cost( copy_thisitem ) );
            // Remove the item we just copy-teleported
            if( it->second ) {
                vp->vehicle().remove_item( vp->part(), &thisitem );
            } else {
                here.i_rem( src_bub, &thisitem );
            }
            num_processed--;
        }

        if( dropoff_coords.empty() ) {
            // Defensive fallback - 4a normally handles this. Probe fresh.
            // Sort by Chebyshev so nearby destinations are probed first.
            std::vector<std::pair<int, tripoint_abs_ms>> fallback_dests;
            for( const tripoint_abs_ms &possible_dest : dest_set ) {
                const tripoint_bub_ms dest_bub = here.get_bub( possible_dest );
                if( !here.inbounds( dest_bub ) || here.is_open_air( dest_bub ) ) {
                    continue;
                }
                fallback_dests.emplace_back( square_dist( abspos, possible_dest ), possible_dest );
            }
            std::sort( fallback_dests.begin(), fallback_dests.end(),
            []( const std::pair<int, tripoint_abs_ms> &a, const std::pair<int, tripoint_abs_ms> &b ) {
                return a.first < b.first;
            } );
            for( const auto &[cheb, possible_dest] : fallback_dests ) {
                if( cheb <= 1 ) {
                    dropoff_coords.emplace_back( possible_dest );
                    continue;
                }
                const tripoint_bub_ms dest_bub = here.get_bub( possible_dest );
                const int dist = zone_sorting::route_length( you, dest_bub );
                if( dist == INT_MAX ) {
                    continue;
                }
                dropoff_coords.emplace_back( possible_dest );
            }
        }

        if( dropoff_coords.empty() ) {
            you.add_msg_if_player( m_info,
                                   _( "You have items to sort.  However, there are no valid locations to sort to." ) );
            stage = LAST;
            return;
        }

        // OK, we can sort this!
        picked_up_stuff.emplace_back( thisitem_loc );
        picked_up_this_pass = true;
        picked_anything_this_call = true;
        note_progress();
        // out of moves or item was unloaded
        if( you.get_moves() <= 0 || *move_and_reset ) {
            return;
        }
    }

    if( !picked_anything_this_call && drag_gate_fired ) {
        // cart is at its drag limit and nothing here fits the character, so
        // this tile stays unusable until the load or the position changes.
        // stage_think clears unreachable_sources on either
        unreachable_sources.emplace( src );
    }

    if( picked_up_stuff.empty() ) {
        if( drag_gate_fired ) {
            you.add_msg_if_player( m_info,
                                   _( "Could not sort some items: the cart would be too heavy to drag." ) );
        }
        if( knockdown_gate_fired ) {
            you.add_msg_if_player( m_info,
                                   _( "Could not sort some items: too heavy to carry." ) );
        }
        bool cart_at_source = false;
        if( you.is_avatar() && you.as_avatar()->get_grab_type() == object_type::VEHICLE ) {
            const tripoint_bub_ms cart_pos = you.pos_bub() + you.as_avatar()->grab_point;
            cart_at_source = ( cart_pos == src_bub );
        }
        if( cart_or_carry_blocked && cart_at_source ) {
            // Items exist and are sortable, but cart is on source tile blocking
            // vehicle pickup and inventory couldn't hold them. Don't erase -
            // mark unreachable so THINK skips until state changes.
            add_msg_debug( debugmode::DF_ACTIVITY,
                           "zone_sort DO: cart on source blocked sortable items" );
            unreachable_sources.emplace( src );
        } else {
            // No items picked up - remove source to prevent infinite THINK/DO loop.
            add_msg_debug( debugmode::DF_ACTIVITY,
                           "zone_sort DO: no items picked up at src, erasing src, back to THINK" );
            coord_set.erase( src );
        }
        stage = THINK;
        you.mod_moves( -1 );
        dropoff_coords.clear();
    } else if( !dropoff_coords.empty() && !you.has_destination() )  {
        // Purge item_locations invalidated by inventory restacking.
        auto stale = std::remove_if( picked_up_stuff.begin(), picked_up_stuff.end(),
        []( const item_location & loc ) {
            return !loc.get_item();
        } );
        if( stale != picked_up_stuff.end() ) {
            add_msg_debug( debugmode::DF_ACTIVITY,
                           "zone_sort DO: purged %zu stale item_locations from picked_up_stuff",
                           static_cast<size_t>( std::distance( stale, picked_up_stuff.end() ) ) );
            picked_up_stuff.erase( stale, picked_up_stuff.end() );
        }
        if( picked_up_stuff.empty() ) {
            // All items merged into stacks, nothing to deliver.
            add_msg_debug( debugmode::DF_ACTIVITY,
                           "zone_sort DO: all picked items lost (merged?), back to THINK" );
            coord_set.erase( src );
            stage = THINK;
            you.mod_moves( -1 );
            dropoff_coords.clear();
            return;
        }

        // Batching: check if any unvisited source is strictly closer than
        // the nearest destination and has compatible items we can carry.
        // If so, detour there first to batch pickups into one delivery trip.
        // Only attempt if we actually picked something up this call (freeze gate).
        if( picked_up_this_pass ) {
            // No-grab weight gate: skip batching if already over capacity
            if( !you.is_avatar() || you.as_avatar()->get_grab_type() != object_type::VEHICLE ) {
                if( you.weight_carried() > you.weight_capacity() ) {
                    picked_up_this_pass = false;
                }
            }
        }
        int dest_dist = INT_MAX;
        if( picked_up_this_pass ) {
            for( const tripoint_abs_ms &dest : dropoff_coords ) {
                if( square_dist( abspos, dest ) <= 1 ) {
                    dest_dist = 0;
                    break;
                }
                const tripoint_bub_ms dest_bub = here.get_bub( dest );
                if( !here.inbounds( dest_bub ) ) {
                    continue;
                }
                const int rd = zone_sorting::route_length( you, dest_bub );
                dest_dist = std::min( dest_dist, rd );
            }

            // Skip entire batch candidate scan when all destinations are
            // unreachable -- the Chebyshev filter (cheb >= dest_dist) would
            // pass everything through, causing O(N) unfiltered A* probes.
            if( dest_dist == INT_MAX ) {
                picked_up_this_pass = false;
            }
        }
        if( picked_up_this_pass ) {
            // evaluate batching at most once per pickup pass. every exit below
            // (including early returns) must leave this false: a pass returning
            // with it true re-enters DO without spending a move, and the caller
            // keeps re-entering while moves remain.
            picked_up_this_pass = false;
            // Pre-fetch cart cargo for per-item volume check
            std::optional<vpart_reference> batch_cart_vp;
            if( you.is_avatar() && you.as_avatar()->get_grab_type() == object_type::VEHICLE ) {
                const tripoint_bub_ms cart_pos = you.pos_bub() + you.as_avatar()->grab_point;
                batch_cart_vp = here.veh_at( cart_pos ).cargo();
            }

            // Build distance-sorted candidates using A* route distances.
            // Pre-sort by Chebyshev (lower bound on route distance) and use it
            // as a cheap filter before expensive A* calls.
            std::vector<std::pair<int, tripoint_abs_ms>> batch_presorted;
            for( const tripoint_abs_ms &candidate : coord_set ) {
                if( candidate == src ) {
                    continue;
                }
                if( unreachable_sources.count( candidate ) ) {
                    continue;
                }
                const tripoint_bub_ms cand_bub = here.get_bub( candidate );
                if( !here.inbounds( cand_bub ) ) {
                    continue;
                }
                if( zone_sorting::ignore_zone_position( you, candidate,
                                                        zone_sorting::ignore_contents( you, candidate ) ) ) {
                    continue;
                }
                const int cheb = square_dist( abspos, candidate );
                if( cheb >= dest_dist ) {
                    // Chebyshev is a lower bound on route distance, so this
                    // candidate can't possibly be closer than the destination.
                    continue;
                }
                batch_presorted.emplace_back( cheb, candidate );
            }
            std::sort( batch_presorted.begin(), batch_presorted.end(),
                       []( const std::pair<int, tripoint_abs_ms> &a,
            const std::pair<int, tripoint_abs_ms> &b ) {
                return a.first < b.first;
            } );

            // Compute actual A* route distances for survivors.
            std::vector<std::pair<int, tripoint_abs_ms>> batch_candidates;
            for( const auto &[cheb, candidate] : batch_presorted ) {
                if( cheb <= 1 ) {
                    // Adjacent -- no pathfinding needed.
                    batch_candidates.emplace_back( 0, candidate );
                    continue;
                }
                const tripoint_bub_ms cand_bub = here.get_bub( candidate );
                const int rdist = zone_sorting::route_length( you, cand_bub );
                if( rdist == INT_MAX ) {
                    unreachable_sources.emplace( candidate );
                    continue;
                }
                if( rdist >= dest_dist ) {
                    // Closer by Chebyshev but not by actual route distance.
                    continue;
                }
                batch_candidates.emplace_back( rdist, candidate );
            }
            std::sort( batch_candidates.begin(), batch_candidates.end(),
                       []( const std::pair<int, tripoint_abs_ms> &a,
            const std::pair<int, tripoint_abs_ms> &b ) {
                return a.first < b.first;
            } );

            bool should_batch = false;
            tripoint_abs_ms batch_target;
            for( const auto &[cand_dist, candidate] : batch_candidates ) {
                const tripoint_bub_ms cand_bub = here.get_bub( candidate );
                const bool cand_has_terrain_unsorted =
                    mgr.has_terrain( zone_type_LOOT_UNSORTED, candidate, fac_id );
                const bool cand_has_vehicle_unsorted =
                    mgr.has_vehicle( zone_type_LOOT_UNSORTED, candidate, fac_id );

                for( const auto &[it, from_veh] : zone_sorting::populate_items( cand_bub ) ) {
                    // Source binding filter (mirrors DO item loop)
                    if( from_veh && !cand_has_vehicle_unsorted ) {
                        continue;
                    }
                    if( !from_veh && !cand_has_terrain_unsorted ) {
                        continue;
                    }
                    if( zone_sorting::sort_skip_item( you, it, other_activity_items,
                                                      mgr.has( zone_type_LOOT_IGNORE_FAVORITES, candidate, fac_id ),
                                                      candidate ) ) {
                        continue;
                    }
                    // Destination compatibility: exact zone-type match
                    const zone_type_id cand_zt = mgr.get_near_zone_type_for_item(
                                                     *it, abspos, MAX_VIEW_DISTANCE, fac_id );
                    if( cand_zt == zone_type_id::NULL_ID() ) {
                        continue;
                    }
                    bool shares_dest = false;
                    for( const tripoint_abs_ms &possible_dest : dropoff_coords ) {
                        if( mgr.get_near_zone_type_for_item( *it, possible_dest, 0,
                                                             fac_id ) == cand_zt ) {
                            shares_dest = true;
                            break;
                        }
                    }
                    if( !shares_dest ) {
                        continue;
                    }
                    // Per-item capacity check with weight gates
                    bool fits = false;
                    if( batch_cart_vp &&
                        batch_cart_vp->items().free_volume() >= it->volume() ) {
                        if( drag_worst_tile ) {
                            const vehicle &bv = batch_cart_vp->vehicle();
                            units::mass projected = bv.total_mass( here ) + it->weight();
                            fits = ( bv.drag_str_req_at( here, *drag_worst_tile, projected ) <=
                                     you.get_arm_str() );
                        } else {
                            fits = true;
                        }
                    }
                    if( !fits ) {
                        // same gate the pickup path uses. a looser predicate picks
                        // targets nothing can be taken from
                        fits = zone_sorting::carry_gate_check( you, *it, !picked_up_stuff.empty() ) ==
                               zone_sorting::carry_gate_result::ok;
                    }
                    if( fits ) {
                        should_batch = true;
                        batch_target = candidate;
                        break;
                    }
                }
                if( should_batch ) {
                    break;
                }
            }

            if( should_batch ) {
                add_msg_debug( debugmode::DF_ACTIVITY,
                               "zone_sort DO: batching - detour to (%d,%d,%d) before delivery",
                               batch_target.x(), batch_target.y(), batch_target.z() );
                placement = batch_target;
                num_processed = 0;
                if( square_dist( abspos, batch_target ) <= 1 ) {
                    // Already adjacent, re-enter DO to process batch target
                    return;
                }
                note_progress();
                if( zone_sorting::route_to_destination( you, act,
                                                        here.get_bub( batch_target ), stage ) ) {
                    return;
                }
                // Can't reach batch target, mark unreachable and fall through to delivery
                unreachable_sources.emplace( batch_target );
            }
        }

        bool match = false;
        tripoint_abs_ms destination;

        // Non-destructive capacity check. The old probe-and-undo approach
        // (place items then remove them) destroyed count_by_charges items at
        // the destination via merge_charges. This volume check is conservative
        // but safe; the actual dropoff loop handles edge cases if we're wrong.
        auto dest_free_volume = [&here]( const tripoint_bub_ms & dest_bub ) -> units::volume {
            units::volume avail = 0_ml;
            if( const std::optional<vpart_reference> vp_dest = here.veh_at( dest_bub ).cargo() )
            {
                avail += vp_dest->items().free_volume();
            }
            avail += here.free_volume( dest_bub );
            return avail;
        };

        // Find a dropoff location that can take all the items picked up.
        units::volume batch_volume = 0_ml;
        for( const item_location &loc : picked_up_stuff ) {
            if( loc.get_item() ) {
                batch_volume += loc->volume();
            }
        }
        for( const tripoint_abs_ms &dest : dropoff_coords ) {
            if( batch_volume <= dest_free_volume( here.get_bub( dest ) ) ) {
                match = true;
                destination = dest;
                break;
            }
        }

        if( !match ) {
            // No single destination can hold everything. Fallback: find one
            // that can accept at least the first item. The dropoff loop handles
            // partial delivery and tries remaining destinations for leftovers.
            units::volume first_vol = 0_ml;
            for( const item_location &loc : picked_up_stuff ) {
                if( loc.get_item() ) {
                    first_vol = loc->volume();
                    break;
                }
            }
            for( const tripoint_abs_ms &dest : dropoff_coords ) {
                if( first_vol <= dest_free_volume( here.get_bub( dest ) ) ) {
                    match = true;
                    destination = dest;
                    break;
                }
            }
        }

        if( !match ) {
            add_msg( m_bad, _( "None of the items picked up can be sorted because they won't fit anywhere." ) );
            return_items_to_source( you, src_bub );
            unreachable_sources.emplace( src );
            stage = THINK;
            you.mod_moves( -1 );
            return;
        }

        add_msg_debug( debugmode::DF_ACTIVITY,
                       "zone_sort DO: routing to dest (%d,%d,%d) with %zu items",
                       destination.x(), destination.y(), destination.z(),
                       picked_up_stuff.size() );
        // Already adjacent to destination - next do_turn enters the dropoff section directly.
        if( square_dist( abspos, destination ) <= 1 ) {
            return;
        }
        note_progress();
        if( !zone_sorting::route_to_destination( you, act, here.get_bub( destination ), stage ) ) {
            // Defensive: route_length passed (destination was in dropoff_coords)
            // but route_to_destination failed. Both use the same A* in a single
            // turn, so this shouldn't happen normally.
            add_msg_debug( debugmode::DF_ACTIVITY,
                           "zone_sort DO: route to dest FAILED, returning items, back to THINK" );
            return_items_to_source( you, src_bub );
            stage = THINK;
            you.mod_moves( -1 );
        }

    } else if( !you.has_destination() ) {
        // This can happen legitimately when all destination zones are full
        // (e.g. vehicle-only dest with full cargo). Return items and move on.
        return_items_to_source( you, src_bub );
        unreachable_sources.emplace( src );
        stage = THINK;
        you.mod_moves( -1 );
    }
}

void zone_sort_activity_actor::serialize( JsonOut &jsout ) const
{
    jsout.start_object();

    jsout.member( "moves", moves );
    jsout.member( "num_processed", num_processed );
    jsout.member( "stage", stage );
    jsout.member( "coord_set", coord_set );
    jsout.member( "placement", placement );
    jsout.member( "other_activity_items", other_activity_items );
    // Purge stale item_locations before serializing - items on vehicles that
    // are no longer on the map would trigger debugmsg during serialization.
    std::vector<item_location> valid_picked;
    const VehicleList &vehicles = get_map().get_vehicles();
    for( const item_location &loc : picked_up_stuff ) {
        if( !loc.get_item() ) {
            continue;
        }
        if( const vehicle_cursor *vc = loc.veh_cursor() ) {
            bool on_map = std::any_of( vehicles.begin(), vehicles.end(),
            [vc]( const wrapped_vehicle & wv ) {
                return wv.v == &vc->veh;
            } );
            if( !on_map ) {
                continue;
            }
        }
        valid_picked.push_back( loc );
    }
    jsout.member( "picked_up_stuff", valid_picked );
    jsout.member( "dropoff_coords", dropoff_coords );
    jsout.member( "pickup_failure_reported", pickup_failure_reported );
    jsout.member( "virtual_pickup_active", virtual_pickup_active );
    jsout.member( "viewport_was_active", viewport_was_active );
    jsout.member( "viewport_saved_zoom", viewport_saved_zoom );

    jsout.end_object();
}

std::unique_ptr<activity_actor> zone_sort_activity_actor::deserialize( JsonValue &jsin )
{
    zone_sort_activity_actor actor;

    JsonObject data = jsin.get_object();

    data.read( "moves", actor.moves );
    data.read( "num_processed", actor.num_processed );
    data.read( "stage", actor.stage );
    data.read( "coord_set", actor.coord_set );
    data.read( "placement", actor.placement );
    data.read( "other_activity_items", actor.other_activity_items );
    data.read( "picked_up_stuff", actor.picked_up_stuff );
    data.read( "dropoff_coords", actor.dropoff_coords );
    // Element introduced 2026-01-26. Existence check to be removed when support for older saves is dropped.
    if( data.has_bool( "pickup_failure_reported" ) ) {
        data.read( "pickup_failure_reported", actor.pickup_failure_reported );
    }
    if( data.has_member( "virtual_pickup_active" ) ) {
        data.read( "virtual_pickup_active", actor.virtual_pickup_active );
    }
    if( data.has_member( "viewport_was_active" ) ) {
        data.read( "viewport_was_active", actor.viewport_was_active );
    }
    if( data.has_member( "viewport_saved_zoom" ) ) {
        data.read( "viewport_saved_zoom", actor.viewport_saved_zoom );
    }
    return actor.clone();
}

namespace activity_actors
{

// Please keep this alphabetically sorted
const std::unordered_map<activity_id, std::unique_ptr<activity_actor>( * )( JsonValue & )>
deserialize_functions = {
    { ACT_AIM, &aim_activity_actor::deserialize },
    { ACT_ATM, &atm_activity_actor::deserialize },
    { ACT_AUTODRIVE, &autodrive_activity_actor::deserialize },
    { ACT_BASH, &bash_activity_actor::deserialize },
    { ACT_BIKERACK_RACKING, &bikerack_racking_activity_actor::deserialize },
    { ACT_BIKERACK_UNRACKING, &bikerack_unracking_activity_actor::deserialize },
    { ACT_BINDER_COPY_RECIPE, &bookbinder_copy_activity_actor::deserialize },
    { ACT_BLEED, &butchery_activity_actor::deserialize },
    { ACT_BOLTCUTTING, &boltcutting_activity_actor::deserialize },
    { ACT_BUILD, &build_construction_activity_actor::deserialize },
    { ACT_BUTCHER, &butchery_activity_actor::deserialize },
    { ACT_BUTCHER_FULL, &butchery_activity_actor::deserialize },
    { ACT_CAMP_MEAL, &camp_meal_activity_actor::deserialize },
    { ACT_CHOP_LOGS, &chop_logs_activity_actor::deserialize },
    { ACT_CHOP_PLANKS, &chop_planks_activity_actor::deserialize },
    { ACT_CHOP_TREE, &chop_tree_activity_actor::deserialize },
    { ACT_CHURN, &churn_activity_actor::deserialize },
    { ACT_CLEAR_RUBBLE, &clear_rubble_activity_actor::deserialize },
    { ACT_CLOSE_TILE, &close_tile_activity_actor::deserialize },
    { ACT_CONSUME, &consume_activity_actor::deserialize },
    { ACT_CRACKING, &safecracking_activity_actor::deserialize },
    { ACT_CRAFT, &craft_activity_actor::deserialize },
    { ACT_CRAFT_WAIT, &craft_activity_actor::deserialize },
    { ACT_DISABLE, &disable_activity_actor::deserialize },
    { ACT_DISASSEMBLE, &disassemble_activity_actor::deserialize },
    { ACT_DISMEMBER, &butchery_activity_actor::deserialize },
    { ACT_DISSECT, &butchery_activity_actor::deserialize },
    { ACT_DROP, &drop_activity_actor::deserialize },
    { ACT_E_FILE, &efile_activity_actor::deserialize },
    { ACT_EBOOKSAVE, &ebooksave_activity_actor::deserialize },
    { ACT_FERTILIZE_PLANT, &fertilize_plant_activity_actor::deserialize },
    { ACT_FETCH_REQUIRED, &fetch_required_activity_actor::deserialize },
    { ACT_FIELD_DRESS, &butchery_activity_actor::deserialize },
    { ACT_FILL_LIQUID, &fill_liquid_activity_actor::deserialize },
    { ACT_FIND_MOUNT, &find_mount_activity_actor::deserialize },
    { ACT_FIRSTAID, &firstaid_activity_actor::deserialize },
    { ACT_FISH, &fish_activity_actor::deserialize },
    { ACT_FORAGE, &forage_activity_actor::deserialize },
    { ACT_FURNITURE_MOVE, &move_furniture_activity_actor::deserialize },
    { ACT_GAME, &portable_game_activity_actor::deserialize },
    { ACT_GENERIC_GAME, &tabletop_game_activity_actor::deserialize },
    { ACT_GLIDE, &glide_activity_actor::deserialize },
    { ACT_GUNMOD_ADD, &gunmod_add_activity_actor::deserialize },
    { ACT_GUNMOD_REMOVE, &gunmod_remove_activity_actor::deserialize },
    { ACT_HACKING, &hacking_activity_actor::deserialize },
    { ACT_HACKSAW, &hacksaw_activity_actor::deserialize },
    { ACT_HAIRCUT, &haircut_activity_actor::deserialize },
    { ACT_HAND_CRANK, &hand_crank_activity_actor::deserialize },
    { ACT_HARVEST, &harvest_activity_actor::deserialize},
    { ACT_HEATING, &heat_activity_actor::deserialize },
    { ACT_HOTWIRE_CAR, &hotwire_car_activity_actor::deserialize },
    { ACT_INSERT_ITEM, &insert_item_activity_actor::deserialize },
    { ACT_INVOKE_ITEM, &invoke_item_activity_actor::deserialize },
    { ACT_JACKHAMMER, &jackhammer_activity_actor::deserialize },
    { ACT_LOCKPICK, &lockpick_activity_actor::deserialize },
    { ACT_LONGSALVAGE, &longsalvage_activity_actor::deserialize },
    { ACT_MEDITATE, &meditate_activity_actor::deserialize },
    { ACT_MEND_ITEM, &mend_item_activity_actor::deserialize },
    { ACT_MIGRATION_CANCEL, &migration_cancel_activity_actor::deserialize },
    { ACT_MILK, &milk_activity_actor::deserialize },
    { ACT_MOP, &mop_activity_actor::deserialize },
    { ACT_MOVE_ITEMS, &move_items_activity_actor::deserialize },
    { ACT_MOVE_LOOT, &zone_sort_activity_actor::deserialize },
    { ACT_MULTIPLE_BUTCHER, &multi_butchery_activity_actor::deserialize },
    { ACT_MULTIPLE_CHOP_PLANKS, &multi_chop_planks_activity_actor::deserialize },
    { ACT_MULTIPLE_CHOP_TREES, &multi_chop_trees_activity_actor::deserialize },
    { ACT_MULTIPLE_CONSTRUCTION, &multi_build_construction_activity_actor::deserialize },
    { ACT_MULTIPLE_CRAFT, &multi_craft_activity_actor::deserialize },
    { ACT_MULTIPLE_DIS, &multi_disassemble_activity_actor::deserialize },
    { ACT_MULTIPLE_DISSECT, &multi_dissection_activity_actor::deserialize },
    { ACT_MULTIPLE_FARM, &multi_farm_activity_actor::deserialize },
    { ACT_MULTIPLE_FISH, &multi_fish_activity_actor::deserialize },
    { ACT_MULTIPLE_MINE, &multi_mine_activity_actor::deserialize },
    { ACT_MULTIPLE_MOP, &multi_mop_activity_actor::deserialize },
    { ACT_MULTIPLE_READ, &multi_read_activity_actor::deserialize },
    { ACT_MULTIPLE_STUDY, &multi_study_activity_actor::deserialize },
    { ACT_OPEN_GATE, &open_gate_activity_actor::deserialize },
    { ACT_OPEN_TILE, &open_tile_activity_actor::deserialize },
    { ACT_OPERATION, &bionic_operation_activity_actor::deserialize },
    { ACT_OXYTORCH, &oxytorch_activity_actor::deserialize },
    { ACT_PICKAXE, &pickaxe_activity_actor::deserialize },
    { ACT_PICKUP, &pickup_activity_actor::deserialize },
    { ACT_PLANT_SEED, &plant_seed_activity_actor::deserialize },
    { ACT_PLAY_WITH_PET, &play_with_pet_activity_actor::deserialize },
    { ACT_PRYING, &prying_activity_actor::deserialize },
    { ACT_PULL_CREATURE, &pull_creature_activity_actor::deserialize },
    { ACT_PULP, &pulp_activity_actor::deserialize },
    { ACT_QUARTER, &butchery_activity_actor::deserialize },
    { ACT_READ, &read_activity_actor::deserialize },
    { ACT_REEL_CABLE, &reel_cable_activity_actor::deserialize },
    { ACT_RELOAD, &reload_activity_actor::deserialize },
    { ACT_REPAIR_ITEM, &repair_item_activity_actor::deserialize },
    { ACT_ROBOT_CONTROL, &robot_control_activity_actor::deserialize },
    { ACT_SHAVE, &shave_activity_actor::deserialize },
    { ACT_SHEARING, &shearing_activity_actor::deserialize },
    { ACT_SKIN, &butchery_activity_actor::deserialize },
    { ACT_SOCIALIZE, &socialize_activity_actor::deserialize },
    { ACT_SPELLCASTING, &spellcasting_activity_actor::deserialize },
    { ACT_START_ENGINES, &start_engines_activity_actor::deserialize },
    { ACT_START_FIRE, &fire_start_activity_actor::deserialize },
    { ACT_STASH, &stash_activity_actor::deserialize },
    { ACT_STUDY_SPELL, &study_spell_activity_actor::deserialize },
    { ACT_TARGET_PRACTICE, &target_practice_activity_actor::deserialize },
    { ACT_TENT_DECONSTRUCT, &tent_deconstruct_activity_actor::deserialize },
    { ACT_TENT_PLACE, &tent_placement_activity_actor::deserialize },
    { ACT_TOOLMOD_ADD, &toolmod_add_activity_actor::deserialize },
    { ACT_TRAIN, &training_activity_actor::deserialize },
    { ACT_TREE_COMMUNION, &tree_communion_activity_actor::deserialize },
    { ACT_TRY_SLEEP, &try_sleep_activity_actor::deserialize },
    { ACT_UNLOAD, &unload_activity_actor::deserialize },
    { ACT_UNLOAD_LOOT, &unload_loot_activity_actor::deserialize },
    { ACT_VEHICLE, &vehicle_activity_actor::deserialize },
    { ACT_VEHICLE_DECONSTRUCTION, &multi_vehicle_deconstruct_activity_actor::deserialize },
    { ACT_VEHICLE_FOLD, &vehicle_folding_activity_actor::deserialize },
    { ACT_VEHICLE_REPAIR, &multi_vehicle_repair_activity_actor::deserialize },
    { ACT_VEHICLE_UNFOLD, &vehicle_unfolding_activity_actor::deserialize },
    { ACT_VIBE, &vibe_activity_actor::deserialize },
    { ACT_WAIT, &wait_activity_actor::deserialize },
    { ACT_WAIT_FOLLOWERS, &wait_followers_activity_actor::deserialize },
    { ACT_WAIT_NPC, &wait_npc_activity_actor::deserialize },
    { ACT_WAIT_STAMINA, &wait_stamina_activity_actor::deserialize },
    { ACT_WAIT_WEATHER, &wait_weather_activity_actor::deserialize },
    { ACT_WASH, &wash_activity_actor::deserialize },
    { ACT_WEAR, &wear_activity_actor::deserialize },
    { ACT_WIELD, &wield_activity_actor::deserialize},
    { ACT_WORKOUT_ACTIVE, &workout_activity_actor::deserialize },
    { ACT_WORKOUT_HARD, &workout_activity_actor::deserialize },
    { ACT_WORKOUT_LIGHT, &workout_activity_actor::deserialize },
    { ACT_WORKOUT_MODERATE, &workout_activity_actor::deserialize },
};
} // namespace activity_actors

void serialize( const cata::clone_ptr<activity_actor> &actor, JsonOut &jsout )
{
    if( !actor ) {
        jsout.write_null();
    } else {
        jsout.start_object();

        jsout.member( "actor_type", actor->get_type() );
        jsout.member( "actor_data", *actor );

        jsout.end_object();
    }
}

void deserialize( cata::clone_ptr<activity_actor> &actor, const JsonValue &jsin )
{
    if( jsin.test_null() ) {
        actor = nullptr;
    } else {
        JsonObject data = jsin.get_object();
        if( data.has_member( "actor_data" ) ) {
            activity_id actor_type;
            data.read( "actor_type", actor_type );
            auto deserializer = activity_actors::deserialize_functions.find( actor_type );
            if( deserializer != activity_actors::deserialize_functions.end() ) {
                JsonValue jv = data.get_member( "actor_data" );
                actor = deserializer->second( jv );
            } else {
                debugmsg( "Failed to find activity actor deserializer for type \"%s\"", actor_type.c_str() );
                actor = nullptr;
            }
        } else {
            debugmsg( "Failed to load activity actor" );
            actor = nullptr;
        }
    }
}
