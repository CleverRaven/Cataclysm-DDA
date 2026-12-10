#include "iexamine.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include "activity_actor_definitions.h"
#include "ammo.h"
#include "avatar.h"
#include "basecamp.h"
#include "bionics.h"
#include "bodypart.h"
#include "calendar.h"
#include "cata_utility.h"
#include "character.h"
#include "color.h"
#include "construction.h"
#include "coordinates.h"
#include "craft_command.h"
#include "crafting.h"
#include "crafting_enums.h"
#include "creature.h"
#include "creature_tracker.h"
#include "damage.h"
#include "cursesdef.h"
#include "debug.h"
#include "effect.h"
#include "enums.h"
#include "event.h"
#include "event_bus.h"
#include "faction.h"
#include "field_type.h"
#include "flag.h"
#include "flat_set.h" // IWYU pragma: keep
#include "fungal_effects.h"
#include "game.h"
#include "game_constants.h"
#include "game_inventory.h"
#include "handle_liquid.h"
#include "harvest.h"
#include "input_context.h"
#include "input_enums.h"
#include "input_popup.h"
#include "inventory.h"
#include "item.h"
#include "item_components.h"
#include "item_location.h"
#include "itype.h"
#include "iuse.h"
#include "iuse_actor.h"
#include "magic_teleporter_list.h"
#include "map.h"
#include "map_iterator.h"
#include "map_scale_constants.h"
#include "map_selector.h"
#include "mapdata.h"
#include "memory_fast.h"
#include "messages.h"
#include "mission_companion.h"
#include "mtype.h"
#include "mutation.h"
#include "npc.h"
#include "npc_class.h"
#include "omdata.h"
#include "options.h"
#include "output.h"
#include "overmap.h"
#include "overmapbuffer.h"
#include "pimpl.h"
#include "player_activity.h"
#include "point.h"
#include "recipe.h"
#include "requirements.h"
#include "rng.h"
#include "sounds.h"
#include "string_formatter.h"
#include "talker.h"  // IWYU pragma: keep
#include "temp_crafting_inventory.h"
#include "tileray.h"
#include "timed_event.h"
#include "translation.h"
#include "translations.h"
#include "trap.h"
#include "try_parse_integer.h"
#include "uilist.h"
#include "ui_manager.h"
#include "uistate.h"
#include "units.h"
#include "units_utility.h"
#include "value_ptr.h"
#include "vehicle.h"
#include "vehicle_selector.h"
#include "visitable.h"
#include "vpart_position.h"
#include "vpart_range.h"
#include "weather.h"

static const activity_id ACT_HARVEST( "ACT_HARVEST" );
static const activity_id ACT_OPERATION( "ACT_OPERATION" );

static const addiction_id addiction_opiate( "opiate" );

static const bionic_id bio_lighter( "bio_lighter" );
static const bionic_id bio_lockpick( "bio_lockpick" );
static const bionic_id bio_painkiller( "bio_painkiller" );

static const character_modifier_id character_modifier_obstacle_climb_mod( "obstacle_climb_mod" );

static const climbing_aid_id climbing_aid_furn_CLIMBABLE( "furn_CLIMBABLE" );

static const damage_type_id damage_bash( "bash" );

static const efftype_id effect_antibiotic( "antibiotic" );
static const efftype_id effect_bite( "bite" );
static const efftype_id effect_bleed( "bleed" );
static const efftype_id effect_bouldering( "bouldering" );
static const efftype_id effect_disinfected( "disinfected" );
static const efftype_id effect_earphones( "earphones" );
static const efftype_id effect_gliding( "gliding" );
static const efftype_id effect_incorporeal( "incorporeal" );
static const efftype_id effect_infected( "infected" );
static const efftype_id effect_mending( "mending" );
static const efftype_id effect_pblue( "pblue" );
static const efftype_id effect_pkill2( "pkill2" );
static const efftype_id effect_sleep( "sleep" );
static const efftype_id effect_slow_descent( "slow_descent" );
static const efftype_id effect_strong_antibiotic( "strong_antibiotic" );
static const efftype_id effect_strong_antibiotic_visible( "strong_antibiotic_visible" );
static const efftype_id effect_teleglow( "teleglow" );
static const efftype_id effect_tetanus( "tetanus" );
static const efftype_id effect_weak_antibiotic( "weak_antibiotic" );

static const faction_id faction_robofac( "robofac" );

static const furn_str_id furn_f_arcfurnace_empty( "f_arcfurnace_empty" );
static const furn_str_id furn_f_arcfurnace_full( "f_arcfurnace_full" );
static const furn_str_id furn_f_compost_empty( "f_compost_empty" );
static const furn_str_id furn_f_compost_full( "f_compost_full" );
static const furn_str_id furn_f_diesel_tank( "f_diesel_tank" );
static const furn_str_id furn_f_flower_fungal( "f_flower_fungal" );
static const furn_str_id furn_f_flower_marloss( "f_flower_marloss" );
static const furn_str_id furn_f_fvat_empty( "f_fvat_empty" );
static const furn_str_id furn_f_fvat_full( "f_fvat_full" );
static const furn_str_id furn_f_fvat_wood_empty( "f_fvat_wood_empty" );
static const furn_str_id furn_f_fvat_wood_full( "f_fvat_wood_full" );
static const furn_str_id furn_f_gas_tank( "f_gas_tank" );
static const furn_str_id furn_f_kiln_empty( "f_kiln_empty" );
static const furn_str_id furn_f_kiln_full( "f_kiln_full" );
static const furn_str_id furn_f_kiln_metal_empty( "f_kiln_metal_empty" );
static const furn_str_id furn_f_kiln_metal_full( "f_kiln_metal_full" );
static const furn_str_id furn_f_kiln_portable_empty( "f_kiln_portable_empty" );
static const furn_str_id furn_f_kiln_portable_full( "f_kiln_portable_full" );
static const furn_str_id furn_f_metal_smoking_rack( "f_metal_smoking_rack" );
static const furn_str_id furn_f_metal_smoking_rack_active( "f_metal_smoking_rack_active" );
static const furn_str_id furn_f_safe_o( "f_safe_o" );
static const furn_str_id furn_f_smoking_rack( "f_smoking_rack" );
static const furn_str_id furn_f_smoking_rack_active( "f_smoking_rack_active" );
static const furn_str_id furn_f_stook_empty( "f_stook_empty" );
static const furn_str_id furn_f_stook_full( "f_stook_full" );
static const furn_str_id furn_f_water_mill( "f_water_mill" );
static const furn_str_id furn_f_water_mill_active( "f_water_mill_active" );
static const furn_str_id furn_f_wind_mill( "f_wind_mill" );
static const furn_str_id furn_f_wind_mill_active( "f_wind_mill_active" );

static const itype_id itype_2x4( "2x4" );
static const itype_id itype_arm_splint( "arm_splint" );
static const itype_id itype_bot_broken_cyborg( "bot_broken_cyborg" );
static const itype_id itype_bot_prototype_cyborg( "bot_prototype_cyborg" );
static const itype_id itype_cactus_pad( "cactus_pad" );
static const itype_id itype_cash_card( "cash_card" );
static const itype_id itype_charcoal( "charcoal" );
static const itype_id itype_chem_carbide( "chem_carbide" );
static const itype_id itype_corpse( "corpse" );
static const itype_id itype_dahlia_root( "dahlia_root" );
static const itype_id itype_disassembly( "disassembly" );
static const itype_id itype_fake_milling_item( "fake_milling_item" );
static const itype_id itype_fake_smoke_plume( "fake_smoke_plume" );
static const itype_id itype_fire( "fire" );
static const itype_id itype_foodperson_mask( "foodperson_mask" );
static const itype_id itype_foodperson_mask_on( "foodperson_mask_on" );
static const itype_id itype_fungal_seeds( "fungal_seeds" );
static const itype_id itype_hickory_root( "hickory_root" );
static const itype_id itype_id_science( "id_science" );
static const itype_id itype_iso_material_disc_ammo( "iso_material_disc_ammo" );
static const itype_id itype_iso_material_disc_basic( "iso_material_disc_basic" );
static const itype_id itype_iso_material_disc_quality( "iso_material_disc_quality" );
static const itype_id itype_leg_splint( "leg_splint" );
static const itype_id itype_maple_sap( "maple_sap" );
static const itype_id itype_marloss_berry( "marloss_berry" );
static const itype_id itype_marloss_seed( "marloss_seed" );
static const itype_id itype_mycus_fruit( "mycus_fruit" );
static const itype_id itype_nail( "nail" );
static const itype_id itype_nanomaterial( "nanomaterial" );
static const itype_id itype_nectar( "nectar" );
static const itype_id itype_petrified_eye( "petrified_eye" );
static const itype_id itype_poppy_bud( "poppy_bud" );
static const itype_id itype_poppy_nectar( "poppy_nectar" );
static const itype_id itype_seed_cactus( "seed_cactus" );
static const itype_id itype_seed_dahlia( "seed_dahlia" );
static const itype_id itype_sheet( "sheet" );
static const itype_id itype_stick( "stick" );
static const itype_id itype_string_36( "string_36" );
static const itype_id itype_unfinished_cac2( "unfinished_cac2" );
static const itype_id itype_unfinished_charcoal( "unfinished_charcoal" );
static const itype_id itype_withered( "withered" );

static const json_character_flag json_flag_GLIDE( "GLIDE" );
static const json_character_flag json_flag_LEVITATION( "LEVITATION" );
static const json_character_flag json_flag_PAIN_IMMUNE( "PAIN_IMMUNE" );
static const json_character_flag json_flag_SAFECRACK_NO_TOOL( "SAFECRACK_NO_TOOL" );
static const json_character_flag
json_flag_TEMPORARY_SHAPESHIFT_NO_HANDS( "TEMPORARY_SHAPESHIFT_NO_HANDS" );
static const json_character_flag json_flag_WING_ARMS( "WING_ARMS" );
static const json_character_flag json_flag_WING_GLIDE( "WING_GLIDE" );

static const material_id material_bone( "bone" );
static const material_id material_cac2powder( "cac2powder" );
static const material_id material_wood( "wood" );

static const mtype_id mon_broken_cyborg( "mon_broken_cyborg" );
static const mtype_id mon_dark_wyrm( "mon_dark_wyrm" );
static const mtype_id mon_fungal_blossom( "mon_fungal_blossom" );
static const mtype_id mon_prototype_cyborg( "mon_prototype_cyborg" );

static const mutation_category_id mutation_category_CHIMERA( "CHIMERA" );

static const npc_class_id NC_BALTHAZAR_INTERCOM( "NC_BALTHAZAR_INTERCOM" );
static const npc_class_id NC_ROBOFAC_INTERCOM( "NC_ROBOFAC_INTERCOM" );

static const proficiency_id proficiency_prof_disarming( "prof_disarming" );
static const proficiency_id proficiency_prof_parkour( "prof_parkour" );
static const proficiency_id proficiency_prof_safecracking( "prof_safecracking" );
static const proficiency_id proficiency_prof_traps( "prof_traps" );
static const proficiency_id proficiency_prof_trapsetting( "prof_trapsetting" );

static const quality_id qual_ANESTHESIA( "ANESTHESIA" );
static const quality_id qual_DIG( "DIG" );
static const quality_id qual_DRILL( "DRILL" );
static const quality_id qual_GRASS_CUT( "GRASS_CUT" );
static const quality_id qual_HACK( "HACK" );
static const quality_id qual_HAMMER( "HAMMER" );
static const quality_id qual_LOCKPICK( "LOCKPICK" );
static const quality_id qual_PRY( "PRY" );
static const quality_id qual_TREE_TAP( "TREE_TAP" );

static const requirement_id requirement_data_anesthetic( "anesthetic" );
static const requirement_id requirement_data_autoclave( "autoclave" );

static const skill_id skill_chemistry( "chemistry" );
static const skill_id skill_cooking( "cooking" );
static const skill_id skill_fabrication( "fabrication" );
static const skill_id skill_survival( "survival" );
static const skill_id skill_traps( "traps" );

static const ter_str_id ter_t_card_reader_broken( "t_card_reader_broken" );
static const ter_str_id ter_t_diesel_pump( "t_diesel_pump" );
static const ter_str_id ter_t_diesel_pump_a( "t_diesel_pump_a" );
static const ter_str_id ter_t_dirt( "t_dirt" );
static const ter_str_id ter_t_door_metal_c( "t_door_metal_c" );
static const ter_str_id ter_t_door_metal_locked( "t_door_metal_locked" );
static const ter_str_id ter_t_door_metal_o( "t_door_metal_o" );
static const ter_str_id ter_t_floor_blue( "t_floor_blue" );
static const ter_str_id ter_t_floor_green( "t_floor_green" );
static const ter_str_id ter_t_floor_red( "t_floor_red" );
static const ter_str_id ter_t_fungus( "t_fungus" );
static const ter_str_id ter_t_gas_pump( "t_gas_pump" );
static const ter_str_id ter_t_gas_pump_a( "t_gas_pump_a" );
static const ter_str_id ter_t_marloss( "t_marloss" );
static const ter_str_id ter_t_marloss_tree( "t_marloss_tree" );
static const ter_str_id ter_t_orifice( "t_orifice" );
static const ter_str_id ter_t_pit( "t_pit" );
static const ter_str_id ter_t_pit_covered( "t_pit_covered" );
static const ter_str_id ter_t_pit_glass( "t_pit_glass" );
static const ter_str_id ter_t_pit_glass_covered( "t_pit_glass_covered" );
static const ter_str_id ter_t_pit_spiked( "t_pit_spiked" );
static const ter_str_id ter_t_pit_spiked_covered( "t_pit_spiked_covered" );
static const ter_str_id ter_t_rock_blue( "t_rock_blue" );
static const ter_str_id ter_t_rock_floor( "t_rock_floor" );
static const ter_str_id ter_t_rock_green( "t_rock_green" );
static const ter_str_id ter_t_rock_red( "t_rock_red" );
static const ter_str_id ter_t_shrub_fungal( "t_shrub_fungal" );
static const ter_str_id ter_t_switch_even( "t_switch_even" );
static const ter_str_id ter_t_switch_gb( "t_switch_gb" );
static const ter_str_id ter_t_switch_rb( "t_switch_rb" );
static const ter_str_id ter_t_switch_rg( "t_switch_rg" );
static const ter_str_id ter_t_tree_fungal( "t_tree_fungal" );
static const ter_str_id ter_t_tree_hickory_dead( "t_tree_hickory_dead" );
static const ter_str_id ter_t_tree_maple( "t_tree_maple" );
static const ter_str_id ter_t_tree_maple_tapped( "t_tree_maple_tapped" );

static const trait_id trait_AMORPHOUS( "AMORPHOUS" );
static const trait_id trait_ARACHNID_ARMS_OK( "ARACHNID_ARMS_OK" );
static const trait_id trait_BADKNEES( "BADKNEES" );
static const trait_id trait_BEAK_HUM( "BEAK_HUM" );
static const trait_id trait_BURROW( "BURROW" );
static const trait_id trait_BURROWLARGE( "BURROWLARGE" );
static const trait_id trait_CANNOT_GAIN_PSIONICS( "CANNOT_GAIN_PSIONICS" );
static const trait_id trait_ESPER_ADVANCEMENT_OKAY( "ESPER_ADVANCEMENT_OKAY" );
static const trait_id trait_ESPER_STARTER_ADVANCEMENT_OKAY( "ESPER_STARTER_ADVANCEMENT_OKAY" );
static const trait_id trait_ILLITERATE( "ILLITERATE" );
static const trait_id trait_INSECT_ARMS_OK( "INSECT_ARMS_OK" );
static const trait_id trait_INTERCOM_OPERATOR( "INTERCOM_OPERATOR" );
static const trait_id trait_M_DEFENDER( "M_DEFENDER" );
static const trait_id trait_M_DEPENDENT( "M_DEPENDENT" );
static const trait_id trait_M_FERTILE( "M_FERTILE" );
static const trait_id trait_M_SPORES( "M_SPORES" );
static const trait_id trait_PROBOSCIS( "PROBOSCIS" );
static const trait_id trait_SHELL2( "SHELL2" );
static const trait_id trait_SHELL3( "SHELL3" );
static const trait_id trait_THRESH_MARLOSS( "THRESH_MARLOSS" );
static const trait_id trait_THRESH_MYCUS( "THRESH_MYCUS" );

static const trap_str_id tr_telepad( "tr_telepad" );

// @TODO maybe make this a property of the item (depend on volume/type)
static const time_duration milling_time = 6_hours;

/**
 * Nothing player can interact with here.
 */
void iexamine::none( Character &/*p*/, const tripoint_bub_ms &examp )
{
    add_msg( _( "That is a %s." ), get_map().name( examp ) );
}

bool iexamine::always_false( const tripoint_bub_ms &/*examp*/ )
{
    return false;
}

bool iexamine::false_and_debugmsg( const tripoint_bub_ms &examp )
{
    debugmsg( "Called false_and_debugmsg on %s - was a terrain with an actor configured incorrectly?",
              get_map().tername( examp ) );
    return false;
}

bool iexamine::always_true( const tripoint_bub_ms &/*examp*/ )
{
    return true;
}

bool iexamine::harvestable_now( const tripoint_bub_ms &examp )
{
    const harvest_id hid = get_map().get_harvest( examp );
    return !hid->is_null() && !hid->empty();
}

/**
 * Change player eye and skin color
 */
void iexamine::change_appearance( Character &you, const tripoint_bub_ms & )
{
    uilist amenu;
    amenu.title = _( "Change what?" );
    amenu.addentry( 0, true, MENU_AUTOASSIGN, _( "Change eye color" ) );
    amenu.addentry( 1, true, MENU_AUTOASSIGN, _( "Change skin color" ) );

    amenu.query();
    if( amenu.ret == 0 ) {
        you.customize_appearance( customize_appearance_choice::EYES );
    } else if( amenu.ret == 1 ) {
        you.customize_appearance( customize_appearance_choice::SKIN );
    }
}

void iexamine::iso_recycler( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    map_cursor cur = map_cursor( examp );
    std::vector<item_location> recyclables;
    units::mass ammo_mass = 0_gram;
    int basic_count = 0;
    int premium_count = 0;
    bool chastize = false;

    cur.visit_items( [&basic_count, &ammo_mass, &premium_count, &chastize,
                  &recyclables ]( const item_location & it ) {

        if( it->is_ammo() ) {
            const damage_instance &dam = it->ammo_data()->ammo->damage;
            dam.total_damage() > 12 ? ammo_mass += it->weight() * 0.6 : ammo_mass += it->weight() * 0.05;
            recyclables.emplace_back( it );
        } else if( it->is_gun() || it->is_magazine() ) {
            //Recycling contained ammo
            if( it->has_ammo() ) {
                const item &ammo = it->first_ammo();
                const damage_instance &dam = ammo.ammo_data()->ammo->damage;
                dam.total_damage() > 12 ? ammo_mass += ammo.weight() * 0.6 : ammo_mass += ammo.weight() * 0.05;

            }
            //Recycling the gun
            if( !it->ammo_default().is_null() ) {
                const damage_instance &damd = it->ammo_default()->ammo->damage;
                if( damd.total_damage() > 30 ) {
                    premium_count++;
                    recyclables.emplace_back( it );

                } else if( damd.total_damage() > 5 ) {
                    basic_count++;
                    recyclables.emplace_back( it );

                }
            } else {
                chastize = true;
            }
        } else {
            chastize = true;

        }
        return VisitResponse::NEXT;
    } );

    if( chastize ) {
        add_msg( _( "Non recyclables detected.  Please clasify residues properly." ) );
    }

    for( item_location it : recyclables ) {
        it.remove_item();
    }

    if( premium_count > 0 ) {
        here.spawn_item( examp, itype_iso_material_disc_quality, premium_count, 0, calendar::turn );
    }
    if( basic_count > 0 ) {
        here.spawn_item( examp, itype_iso_material_disc_basic, basic_count, 0, calendar::turn );
    }
    if( ammo_mass / itype_iso_material_disc_ammo->weight > 1 ) {
        here.spawn_item( examp, itype_iso_material_disc_ammo,
                         ammo_mass / itype_iso_material_disc_ammo->weight, 0, calendar::turn );
    }

}


/**
* Remove the current threshold and devolve all post thresh mutations to their pre threshold level, unless the new threshold is compatible.
*/
static void genemill_remove_thresh( Character &you, mutation_category_id highest_id )
{
    int rc = 0;
    for( const trait_id &mut : you.get_mutations( false, true ) ) {
        if( !mut->threshreq.empty() || mut->threshold ) {
            trait_id lastrevert = mut;
            you.remove_mutation( mut );
            do {
                for( const trait_id &c : you.get_mutations( false, true ) ) {
                    if( std::find( c->replacements.begin(), c->replacements.end(),
                                   lastrevert ) != c->replacements.end() && ( !c->threshreq.empty() ||
                                           std::find( c->category.begin(), c->category.end(), highest_id ) != c->category.end() ) ) {
                        lastrevert = c;
                        you.remove_mutation( c );
                    } else {
                        break;
                    }
                }
                rc++;
            } while( rc < 10 );
        }
    }
}

/**
 * GENEMILL: Like a Nanofab, but for your genes.
 * Used in aftershock, and maybe in other mods.
 */
void iexamine::genemill( Character &you, const tripoint_bub_ms & )
{
    uilist genemenu;
    genemenu.title = _( "Select Genetic Treatment" );

    std::vector<trait_id>available_traits;
    std::vector<item_location> genetech;

    you.visit_items( [&genetech]( const item_location & loc ) {
        if( loc->has_flag( flag_GENE_TECH ) ) {
            genetech.push_back( loc );
        }
        return VisitResponse::NEXT;
    } );


    if( genetech.empty() ) {
        popup( _( "You aren't carrying any genetic treatments." ) );
        return;
    }
    std::map<int, item_location> item_map;
    int i = 0;
    for( const item_location &it : genetech ) {
        for( trait_id trait : it->template_traits ) {
            item_map[i] = it;
            available_traits.push_back( trait );
            bool can_select = true;
            std::string context_string;

            //if you have the trait we can abort this early since the only thing we can do is remove it
            if( you.has_permanent_trait( trait ) ) {
                context_string = _( "Trait will be reverted to base human morphology." );
                context_string = string_format( "    <color_green>%s</color>", context_string );
                genemenu.addentry_col( i, can_select, input_event(), trait->name(), context_string );
                i++;
                continue;
            }

            const mutation_branch &mut = trait.obj();
            std::vector<trait_id> cancel = mut.cancels;
            std::vector<trait_id> threshreq = mut.threshreq;
            bool c_has_threshreq = threshreq.empty() ? true : false;

            //Bionic Incompatibility
            std::vector<std::string> bionics;
            for( const bionic_id &bid : you.get_bionics() ) {
                if( bid->mutation_conflicts.count( trait ) != 0 ) {
                    bionics.push_back( bid->name.translated() );
                }
            }
            if( !bionics.empty() ) {
                context_string = string_format( "    <color_red>%s %s</color>", _( "Conflicts with installed:" ),
                                                string_join( bionics, ", " ) );
                can_select = false;
                genemenu.addentry_col( i, can_select, input_event(), mut.name(), context_string );
                i++;
                continue;
            }

            //Threshold requirement
            for( const trait_id &c : threshreq ) {
                if( you.has_permanent_trait( c ) ) {
                    c_has_threshreq = true;
                    break;
                }
            }
            if( !c_has_threshreq ) {
                context_string = string_format( "    <color_red>%s ",
                                                _( "Requires any of the following traits:" ) );
                for( size_t i = 0; i < threshreq.size() - 1; i++ ) {
                    context_string += threshreq[i]->name();
                    context_string += ", ";
                }
                context_string += threshreq[threshreq.size() - 1]->name();
                context_string += "</color>";
                can_select = false;
            }

            genemenu.addentry_col( i, can_select, input_event(), mut.name(), context_string );
            i++;
        }
    }

    genemenu.query();

    if( genemenu.ret < 0 ) {
        return;
    }

    //Grant the selected mutation.
    trait_id treatment = available_traits.at( genemenu.ret );
    int rc = 0;
    if( you.has_permanent_trait( treatment ) ) {
        trait_id lastrevert = treatment;
        you.remove_mutation( treatment );
        do {
            for( const trait_id &c : you.get_mutations( false, true ) ) {
                if( std::find( c->replacements.begin(), c->replacements.end(),
                               lastrevert ) != c->replacements.end() ) {
                    lastrevert = c;
                    you.remove_mutation( c );
                }
            }
            rc++;
        } while( rc < 10 );

    } else {
        do {
            you.mutate_towards( treatment );
            rc++;
        } while( !you.has_permanent_trait( treatment ) && rc < 10 );
    }

    // Remove esper potential
    if( you.has_permanent_trait( trait_ESPER_ADVANCEMENT_OKAY ) ) {
        you.remove_mutation( trait_ESPER_ADVANCEMENT_OKAY );
    }
    if( you.has_permanent_trait( trait_ESPER_STARTER_ADVANCEMENT_OKAY ) ) {
        you.remove_mutation( trait_ESPER_STARTER_ADVANCEMENT_OKAY );
    }

    // Add a trait to prevent later esper enkindling
    you.set_mutation( trait_CANNOT_GAIN_PSIONICS );

    //Handle Thesholds changing/removal.
    auto highest_id = std::max_element( you.mutation_category_level.begin(),
                                        you.mutation_category_level.end(),
                                        []( const std::pair<mutation_category_id, int> &p1,
    const std::pair<mutation_category_id, int> &p2 ) {
        return p1.second < p2.second;
    } );
    const mutation_category_trait &highest_mct = mutation_category_trait::get_category(
                highest_id->first );

    //Since chimera grants access to most post thresh traits with little inconvenience, we prevent the player from getting it through genemill.
    if( highest_id->first != mutation_category_CHIMERA &&
        you.get_threshold_category() != mutation_category_CHIMERA ) {
        if( highest_id->second > 30 && !you.has_permanent_trait( highest_mct.threshold_mut ) ) {
            genemill_remove_thresh( you, highest_id->first );
            you.set_mutation( highest_mct.threshold_mut );
            you.add_msg_if_player(
                _( "As you wake, you find yourself much more attuned to your new form than before." ) );

        } else if( highest_id->second < 30 && you.crossed_threshold() ) {
            genemill_remove_thresh( you, mutation_category_id::NULL_ID() );
            you.add_msg_if_player(
                _( "As you wake, you feel like if you have lost a once important part of yourself." ) );
        }
    }
    //Consume the template if its single use.
    item_location selected = item_map[genemenu.ret];
    if( selected->has_flag( flag_NANOFAB_TEMPLATE_SINGLE_USE ) ) {
        selected.remove_item();
    }
}

/**
 * TEMPLATE FABRICATORS
 * Generate items from found blueprints.
 */
void iexamine::nanofab( Character &you, const tripoint_bub_ms &examp )
{
    bool table_exists = false;
    std::list<item_location> on_table;
    item_location nanofab_template;
    tripoint_bub_ms spawn_point;
    map &here = get_map();
    std::set<itype_id> allowed_template = here.ter( examp )->allowed_template_id;
    for( const tripoint_bub_ms &valid_location : here.points_in_radius( examp, 1 ) ) {
        if( here.has_flag( ter_furn_flag::TFLAG_NANOFAB_TABLE, valid_location ) ) {
            spawn_point = valid_location;
            table_exists = true;
            on_table = here.items_with( valid_location, [&]( const item & it ) {
                return it.has_flag( flag_NANOFAB_REPAIR );
            } );
            break;
        }
    }
    if( !table_exists ) {
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    item new_item;
    requirement_data reqs;

    // If there is something on the table that can be repaired suggest to repair that instead of printing something new
    if( !on_table.empty() ) {
        new_item = item( on_table.front()->typeId(), calendar::turn );
        int damage = on_table.front()->damage_level();
        if( damage <= 0 ) {
            popup( _( "FABRICATOR COMPLIANT ITEM %s DETECTED, BUT NOT DAMAGED REMOVE WORKING ITEM FROM FABRICATOR" ),
                   new_item.display_name() );
            sounds::sound( spawn_point, 10, sounds::sound_t::speech,
                           _( "REMOVE WORKING ITEM FROM FABRICATOR." ), true );
            return;
        }

        if( !on_table.front()->empty() ) {
            popup( _( "ITEM %s DETECTED, CONTENTS OF ITEM WILL BE DESTROYED BY FABRICATOR PLEASE EMPTY ITEM AND RETURN" ),
                   new_item.display_name() );
            sounds::sound( spawn_point, 10, sounds::sound_t::speech,
                           _( "PLEASE EMPTY ITEM AND RETURN." ), true );
            return;
        }

        sounds::sound( spawn_point, 10, sounds::sound_t::speech,
                       _( "REPAIR INTEGRITY DAMAGE?" ), true );
        if( !query_yn( _( "FABRICATOR COMPLIANT ITEM %s DETECTED, REPAIR INTEGRITY DAMAGE?" ),
                       new_item.display_name() ) ) {
            return;
        }

        // multiplier for the item being not completely destroyed
        float dam_mult = .05f * damage;

        int qty = std::max( 1, static_cast<int>( dam_mult * new_item.volume() / 250_ml ) );
        std::vector<std::vector<item_comp>> requirement_comp_vector;
        std::vector<std::vector<quality_requirement>> quality_comp_vector;
        std::vector<std::vector<tool_comp>> tool_comp_vector;
        std::vector<item_comp> nano_req = { item_comp( itype_nanomaterial, 5 * qty ) };
        requirement_comp_vector.push_back( nano_req );
        std::vector<item_comp> item_req = { item_comp( on_table.front()->typeId(), 1 ) };
        requirement_comp_vector.push_back( item_req );
        reqs = requirement_data( tool_comp_vector, quality_comp_vector, requirement_comp_vector );
    } else {
        //Create a list of the names of all acceptable templates.
        std::set<std::string> templatenames;
        for( const itype_id &id : allowed_template ) {
            templatenames.insert( id->nname( 1 ) );
        }
        std::string name_list = enumerate_as_string( templatenames );

        //Template selection
        nanofab_template = g->inv_map_splice( [&]( const item & e ) {
            return  std::any_of( allowed_template.begin(), allowed_template.end(),
            [&e]( const itype_id itid ) {
                return e.typeId() == itid;
            } );
        }, _( "Introduce a compatible template." ), PICKUP_RANGE,
        _( "You don't have any usable templates.\n\nCompatible templates are: " ) + name_list );

        if( !nanofab_template ) {
            return;
        }

        //TODO: Allow variables to be cata_variant ids
        new_item = item( itype_id( nanofab_template->get_var( "NANOFAB_ITEM_ID" ) ), calendar::turn );
        int qty = std::max( 1, new_item.volume() / 250_ml );
        reqs = *nanofab_template->type->template_requirements * qty;
    }

    // either way the new item should have the nanofabricator flag
    if( !new_item.has_flag( flag_NANOFAB_REPAIR ) ) {
        new_item.set_flag( flag_NANOFAB_REPAIR );
    }

    if( !reqs.can_make_with_inventory( &you, you.crafting_inventory(), is_crafting_component ) ) {
        popup( "%s", reqs.list_missing() );
        return;
    }

    // Consume materials
    for( const auto &e : reqs.get_components() ) {
        you.consume_items( e, 1, is_crafting_component );
    }
    for( const auto &e : reqs.get_tools() ) {
        you.consume_tools( e );
    }
    you.invalidate_crafting_inventory();

    if( new_item.is_armor() && new_item.has_flag( flag_VARSIZE ) ) {
        new_item.set_flag( flag_FIT );
    }

    here.add_item_or_charges( spawn_point, new_item );

    // if this template is single use
    // also check if the template exists at all
    if( nanofab_template && nanofab_template->has_flag( flag_NANOFAB_TEMPLATE_SINGLE_USE ) ) {
        nanofab_template.remove_item();
    }
}

/// @brief Use "gas pump."
/// @details Will pump any liquids on tile.
void iexamine::gaspump( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    if( !query_yn( _( "Use the %s?" ), here.tername( examp ) ) ) {
        none( you, examp );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    map_stack items = here.i_at( examp );
    for( auto item_it = items.begin(); item_it != items.end(); ++item_it ) {
        if( item_it->made_of( phase_id::LIQUID ) ) {
            /// @note \EFFECT_DEX decreases chance of spilling gas from a pump
            if( one_in( 10 + you.get_dex() ) ) {
                add_msg( m_bad, _( "You accidentally spill the %s." ), item_it->type_name() );
                static const auto max_spill_volume = units::from_liter( 1 );
                const int max_spill_charges = std::max( 1, item_it->charges_per_volume( max_spill_volume ) );
                /// @note \EFFECT_DEX decreases amount of gas spilled, if gas is spilled from pump
                const int qty = rng( 1, max_spill_charges * 8.0 / std::max( 1, you.get_dex() ) );

                item spill = item_it->split( qty );
                if( spill.is_null() ) {
                    here.add_item_or_charges( you.pos_bub(), *item_it );
                    items.erase( item_it );
                } else {
                    here.add_item_or_charges( you.pos_bub(), spill );
                }

            } else {
                item_location loc( map_cursor( examp ), &*item_it );
                liquid_handler::handle_liquid( loc, nullptr, 1 );
            }
            return;
        }
    }
    add_msg( m_info, _( "Out of order." ) );
}

void iexamine::translocator( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    const tripoint_abs_omt omt_loc( coords::project_to<coords::omt>( here.get_abs( examp ) ) );
    avatar &player_character = get_avatar();
    const bool activated = player_character.translocators.knows_translocator( omt_loc );

    if( here.has_flag_furn( ter_furn_flag::TFLAG_TRANSLOCATOR_GREATER, examp ) ) {

        enum options {
            ADJUST_ACTIVATION,
            TELEPORT,
        };

        uilist menu;
        menu.addentry( TELEPORT, true, 't', _( "Translocate" ) );
        menu.addentry( ADJUST_ACTIVATION, true, 'a', _( "Adjust activation status" ) );
        menu.query();

        if( menu.ret >= 0 && !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }

        switch( menu.ret ) {
            case TELEPORT: {
                avatar *av = you.as_avatar();
                if( av == nullptr ) {
                    return;
                }
                av->translocators.translocate( { you.pos_bub() } );
                break;
            }
            case ADJUST_ACTIVATION: {
                if( !activated ) {
                    player_character.translocators.activate_teleporter( omt_loc, examp );
                    add_msg( m_info, _( "Translocator gate active." ) );
                } else {
                    player_character.translocators.deactivate_teleporter( omt_loc, examp );
                    add_msg( m_info, _( "Translocator gate inactive." ) );
                }
                break;
            }
            default: {
                return;
            }
        }

    } else {
        if( !activated ) {
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }

            player_character.translocators.activate_teleporter( omt_loc, examp );
            add_msg( m_info, _( "Translocator gate active." ) );
        } else {
            if( query_yn( _( "Do you want to deactivate this active Translocator?" ) ) ) {
                if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                    return;
                }
                player_character.translocators.deactivate_teleporter( omt_loc, examp );
            }
        }
    }
}

namespace
{
//--------------------------------------------------------------------------------------------------
//! Implements iexamine::atm(...)
//--------------------------------------------------------------------------------------------------
class atm_menu
{
    public:
        // menu choices

        atm_menu()                           = delete;
        atm_menu( atm_menu const & )            = delete;
        atm_menu( atm_menu && )                 = delete;
        atm_menu &operator=( atm_menu const & ) = delete;
        atm_menu &operator=( atm_menu && )      = delete;

        explicit atm_menu( Character &you ) : you( you ) {
            reset( false );
        }

        void start() {
            switch( choose_option() ) {
                case purchase_card:
                    do_purchase_card();
                    break;
                case deposit_money:
                    do_deposit_money();
                    break;
                case withdraw_money:
                    do_withdraw_money();
                    break;
                case exchange_cash:
                    do_exchange_cash();
                    break;
                case transfer_all_money:
                    do_transfer_all_money();
                    break;
                default:
                    return;
            }
        }
    private:
        void add_choice( const int i, const char *const title ) {
            amenu.addentry( i, true, -1, title );
        }
        void add_info( const int i, const char *const title ) {
            amenu.addentry( i, false, -1, title );
        }

        atm_options choose_option() {
            amenu.query();
            uistate.iexamine_atm_selected = amenu.selected;
            return amenu.ret < 0 ? cancel : static_cast<atm_options>( amenu.ret );
        }

        //! Reset and repopulate the menu; with a fair bit of work this could be more efficient.
        void reset( const bool clear = true ) {
            const int card_count   = you.amount_of( itype_cash_card );
            const int charge_count = card_count ? you.charges_of( itype_cash_card ) : 0;

            if( clear ) {
                amenu.reset();
            }

            amenu.selected = uistate.iexamine_atm_selected;
            amenu.text = string_format( _( "Welcome to the C.C.B.o.t.T. ATM.  What would you like to do?\n"
                                           "Your current balance is: %s" ),
                                        format_money( you.cash ) );

            if( you.cash >= 1000 ) {
                add_choice( purchase_card, _( "Purchase cash card?" ) );
            } else {
                add_info( purchase_card, _( "You need $10.00 in your account to purchase a card." ) );
            }

            if( card_count && you.cash > 0 ) {
                add_choice( withdraw_money, _( "Withdraw Money" ) );
            } else if( you.cash > 0 ) {
                add_info( withdraw_money, _( "You need a cash card before you can withdraw money!" ) );
            } else if( you.cash < 0 ) {
                add_info( withdraw_money,
                          _( "You need to pay down your debt first!" ) );
            } else {
                add_info( withdraw_money,
                          _( "You need money in your account before you can withdraw money!" ) );
            }

            if( charge_count ) {
                add_choice( deposit_money, _( "Deposit Money" ) );
            } else {
                add_info( deposit_money,
                          _( "You need a charged cash card before you can deposit money!" ) );
            }

            if( card_count >= 1 && you.cache_has_item_with( flag_OLD_CURRENCY ) ) {
                add_choice( exchange_cash, _( "Exchange Cash for eCash (1%% fee)" ) );
            }

            if( card_count >= 2 && charge_count ) {
                add_choice( transfer_all_money, _( "Transfer All Money" ) );
            }
        }

        //! Prompt for an integral value clamped to [0, max].
        static int prompt_for_amount( const char *const msg, const int max ) {
            int amount = max;
            query_int( amount, true, msg, max );
            return clamp( amount, 0, max );
        }

        //!Get a new cash card. $10.00 fine.
        bool do_purchase_card() {
            const char *prompt =
                _( "This will automatically deduct $10.00 from your bank account.  Continue?" );

            if( !query_yn( prompt ) ) {
                return false;
            }

            you.assign_activity( atm_activity_actor( purchase_card ) );
            return true;
        }

        //!Deposit money from cash card into bank account.
        bool do_deposit_money() {
            int money = you.charges_of( itype_cash_card );

            if( !money ) {
                popup( _( "You can only deposit money from charged cash cards!" ) );
                return false;
            }

            const int amount = prompt_for_amount( n_gettext(
                    "Deposit how much?  Max: %d cent.  (0 to cancel) ",
                    "Deposit how much?  Max: %d cents.  (0 to cancel) ", money ), money );

            if( !amount ) {
                return false;
            }

            you.assign_activity( atm_activity_actor( deposit_money, amount ) );
            return true;
        }

        //!Move money from bank account onto cash card.
        bool do_withdraw_money() {
            const int amount = prompt_for_amount( n_gettext(
                    "Withdraw how much?  Max: %d cent.  (0 to cancel) ",
                    "Withdraw how much?  Max: %d cents.  (0 to cancel) ", you.cash ), you.cash );

            if( !amount ) {
                return false;
            }

            you.assign_activity( atm_activity_actor( withdraw_money, amount ) );
            return true;
        }

        //!Deposit pre-Cataclysm currency and receive equivalent amount minus fees on a card.
        bool do_exchange_cash() {

            if( !query_yn( _( "Exchange all paper bills and coins in inventory?" ) ) ) {
                return false;
            }
            you.assign_activity( atm_activity_actor( exchange_cash ) );
            return true;
        }

        //!Move the money from all the cash cards in inventory to a single card.
        bool do_transfer_all_money() {
            you.assign_activity( atm_activity_actor( transfer_all_money ) );
            return true;
        }

        Character &you;
        uilist amenu;
};
} //namespace

/**
 * launches the atm menu class which then handles all the atm interactions.
 */
void iexamine::atm( Character &you, const tripoint_bub_ms &examp )
{
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    atm_menu {you}.start();
}

/**
 * Generates vending machine UI and allows players to purchase contained items with a cash card.
 */
void iexamine::vending( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    constexpr int moves_cost = to_moves<int>( 5_seconds );
    int money = you.charges_of( itype_cash_card );
    map_stack vend_items = here.i_at( examp );

    bool use_bank = here.has_flag_furn( "BANK_NETWORKED", examp );

    if( use_bank ) {
        money = you.cash + you.charges_of( itype_cash_card );
    }

    if( vend_items.empty() ) {
        add_msg( m_info, _( "The vending machine is empty." ) );
        return;
    }

    if( !money ) {
        popup( _( "You need some money on a cash card to buy things." ) );
    }

    int w_items_w = 0;
    int w_info_w = 0;
    int list_lines = 0;
    int lines_above = 0;
    int lines_below = 0;
    constexpr int first_item_offset = 3; // header size

    catacurses::window w;
    catacurses::window w_item_info;

    ui_adaptor ui;
    ui.on_screen_resize( [&]( ui_adaptor & ui ) {
        const point padding( std::max( 0, TERMX - FULL_SCREEN_WIDTH ) / 4, std::max( 0,
                             TERMY - FULL_SCREEN_HEIGHT ) / 6 );
        const int window_h   = FULL_SCREEN_HEIGHT + std::max( 0, TERMY - FULL_SCREEN_HEIGHT ) * 2 / 3;
        const int window_w   = FULL_SCREEN_WIDTH + std::max( 0, TERMX - FULL_SCREEN_WIDTH ) / 2;
        w_items_w  = window_w / 2;
        w_info_w   = window_w - w_items_w;
        list_lines = window_h - 4; // minus for header and footer

        lines_above = list_lines / 2;                  // lines above the selector
        lines_below = list_lines / 2 + list_lines % 2; // lines below the selector

        w = catacurses::newwin( window_h, w_items_w,
                                padding );
        w_item_info = catacurses::newwin( window_h, w_info_w,
                                          padding + point( w_items_w, 0 ) );

        ui.position( padding, point( window_w, window_h ) );
    } );
    ui.mark_resize();

    bool used_machine = false;
    input_context ctxt( "VENDING_MACHINE" );
    ctxt.register_navigate_ui_list();
    ctxt.register_action( "SCROLL_ITEM_INFO_UP" );
    ctxt.register_action( "SCROLL_ITEM_INFO_DOWN" );
    ctxt.register_action( "CONFIRM" );
    ctxt.register_action( "QUIT" );
    ctxt.register_action( "HELP_KEYBINDINGS" );

    // Collate identical items.
    // First, build a map {item::tname} => {item_it, item_it, item_it...}
    using iterator_t = decltype( std::begin( vend_items ) ); // map_stack::iterator doesn't exist.

    std::map<std::string, std::vector<iterator_t>> item_map;
    for( auto it = std::begin( vend_items ); it != std::end( vend_items ); ++it ) {
        // |# {name}|
        // 123      4
        std::string suffix = it->count() > 1 ? string_format( " (%d)", it->count() ) : "";
        item_map[it->tname() + suffix].push_back( it );
    }

    // Next, put pointers to the pairs in the map in a vector to allow indexing.
    std::vector<std::map<std::string, std::vector<iterator_t>>::value_type *> item_list;
    item_list.reserve( item_map.size() );
    for( auto &pair : item_map ) {
        item_list.emplace_back( &pair );
    }

    int cur_pos = 0;
    int item_info_scroll_pos = 0;
    const int &item_info_scroll_delta = list_lines;

    ui.on_redraw( [&]( const ui_adaptor & ) {
        const int num_items = item_list.size();
        const int page_size = std::min( num_items, list_lines );

        werase( w );
        draw_border( w );
        wattron( w, BORDER_COLOR );
        mvwhline( w, point( 1, first_item_offset - 1 ), LINE_OXOX, w_items_w - 2 );
        mvwaddch( w, point( 0, first_item_offset - 1 ), LINE_XXXO ); // |-
        mvwaddch( w, point( w_items_w - 1, first_item_offset - 1 ), LINE_XOXX ); // -|
        wattroff( w, BORDER_COLOR );

        trim_and_print( w, point( 2, 1 ), w_items_w - 3, c_light_gray,
                        _( "Money left: %s" ), format_money( money ) );

        // Keep the item selector centered in the page.
        int page_beg;
        if( cur_pos < num_items - cur_pos ) {
            page_beg = std::max( 0, cur_pos - lines_above );
        } else {
            int page_end = std::min( num_items, cur_pos + lines_below );
            page_beg = std::max( 0, page_end - list_lines );
        }

        for( int line = 0; line < page_size; ++line ) {
            const int i = page_beg + line;
            const nc_color color = ( i == cur_pos ) ? h_light_gray : c_light_gray;
            const auto &elem = item_list[i];
            const int count = elem->second.size();
            const char c = ( count < 10 ) ? ( '0' + count ) : '*';
            trim_and_print( w, point( 1, first_item_offset + line ), w_items_w - 3, color, "%c %s", c,
                            elem->first.c_str() );
        }

        draw_scrollbar( w, cur_pos, list_lines, num_items, point( 0, first_item_offset ) );
        wnoutrefresh( w );

        // Item info
        auto &cur_items = item_list[static_cast<size_t>( cur_pos )]->second;
        auto &cur_item  = cur_items.back();

        std::vector<iteminfo> cur_item_info;
        cur_item->info( true, cur_item_info );

        item_info_data data( cur_item->display_name(), "", cur_item_info, {}, item_info_scroll_pos );
        data.without_getch = true;
        draw_item_info( w_item_info, data );
    } );

    for( ;; ) {
        ui_manager::redraw();

        const int num_items = item_list.size();

        // Item info
        auto &cur_items = item_list[static_cast<size_t>( cur_pos )]->second;
        auto &cur_item  = cur_items.back();

        const std::string &action = ctxt.handle_input();
        if( navigate_ui_list( action, cur_pos, 3, num_items, true ) ) {
            item_info_scroll_pos = 0;
        } else if( action == "SCROLL_ITEM_INFO_UP" ) {
            // clamping to min/max is done in draw_item_info
            item_info_scroll_pos -= item_info_scroll_delta;
        } else if( action == "SCROLL_ITEM_INFO_DOWN" ) {
            item_info_scroll_pos += item_info_scroll_delta;
        } else if( action == "CONFIRM" ) {
            const int iprice = cur_item->price( false );

            if( iprice > money ) {
                popup( _( "You can't afford that item." ) );
                continue;
            }

            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }

            if( !used_machine ) {
                used_machine = true;
                you.mod_moves( -moves_cost );
            }

            money -= iprice;

            if( iprice < you.charges_of( itype_cash_card ) ) {
                // necessary to check just your cash card charges here because aftershock charges your cards first then your bank
                you.use_charges( itype_cash_card, iprice );
            } else if( use_bank ) {
                you.cash -= iprice;
            }
            you.i_add_or_drop( *cur_item );

            vend_items.erase( cur_item );
            cur_items.pop_back();
            if( !cur_items.empty() ) {
                continue;
            }

            item_info_scroll_pos = 0;
            item_list.erase( std::begin( item_list ) + cur_pos );
            if( item_list.empty() ) {
                add_msg( _( "With a beep, the empty vending machine shuts down." ) );
                return;
            } else if( cur_pos == num_items - 1 ) {
                cur_pos--;
            }
        } else if( action == "QUIT" ) {
            break;
        }
    }
}

namespace
{
int _get_rot_delta( tripoint_abs_omt const &this_omt, tripoint_abs_omt const &that_omt )
{
    om_direction::type const this_dir = overmap_buffer.ter( that_omt )->get_dir();
    om_direction::type const that_dir = overmap_buffer.ter( this_omt )->get_dir();
    int const diff = static_cast<int>( this_dir ) - static_cast<int>( that_dir );
    return diff >= 0 ? diff : 4 + diff;
}

tripoint_bub_ms _rotate_point_sm( tripoint_bub_ms const &p, int erot, tripoint_bub_ms const &orig )
{
    tripoint_rel_ms const p_sm( p - orig.xy() );
    tripoint_rel_ms const rd = p_sm.rotate( erot, {SEEX * 2, SEEY * 2} );
    return rd + orig.xy();
}

constexpr int uilist_positive = 10000; // workaround for uilist retval autoassign when retval == -1

int _choose_elevator_destz( tripoint_bub_ms const &examp, tripoint_abs_omt const &this_omt,
                            tripoint_bub_ms const &sm_orig )
{
    map &here = get_map();
    uilist choice;
    choice.title = _( "Select destination floor" );
    for( int z = OVERMAP_HEIGHT; z >= -OVERMAP_DEPTH; z-- ) {
        tripoint_abs_omt const that_omt( this_omt.xy(), z );
        tripoint_bub_ms const zp =
            _rotate_point_sm( { examp.xy(), z}, _get_rot_delta( this_omt, that_omt ),
                              sm_orig );

        if( here.ter( zp )->has_examine( iexamine::elevator ) ) {
            std::string const omt_name = overmap_buffer.ter_existing( that_omt )->get_name(
                                             om_vision_level::full );
            std::string const name = string_format(
                                         "%i %s%s", z, omt_name, z == examp.z() ? _( " (this floor)" ) : std::string() );
            choice.addentry( z + uilist_positive, z != examp.z(), MENU_AUTOASSIGN, name );
        }
    }
    choice.query();
    return choice.ret;
}

struct elevator_vehicles {
    bool blocking = false;
    std::vector<vehicle *> v;
};

elevator_vehicles _get_vehicles_on_elevator( std::vector<tripoint_bub_ms> const &elevator )
{
    std::vector<vehicle *> ret;
    VehicleList const vehs = get_map().get_vehicles();
    for( wrapped_vehicle const &v : vehs ) {
        bool inbounds = true;
        bool can_block = false;
        for( const vpart_reference &vp : v.v->get_all_parts() ) {
            tripoint_bub_ms const p = tripoint_bub_ms( v.pos ) + vp.part().precalc[0];
            auto const eit = std::find( elevator.cbegin(), elevator.cend(), p );
            inbounds &= eit != elevator.cend();
            if( !inbounds ) {
                break;
            }
            can_block = true;
        }
        if( inbounds ) {
            ret.emplace_back( v.v );
        } else if( can_block ) {
            return { true, { v.v } };
        }
    }

    return { false, ret };
}
} // namespace

void iexamine::elevator( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    tripoint_abs_ms const old_abs_pos = you.pos_abs();
    tripoint_abs_omt const this_omt = project_to<coords::omt>( here.get_abs( examp ) );
    tripoint_bub_ms const sm_orig = here.get_bub( project_to<coords::ms>( this_omt ) );
    std::vector<tripoint_bub_ms> this_elevator;

    for( tripoint_bub_ms const &pos : closest_points_first( examp, SEEX - 1 ) ) {
        if( here.has_flag( ter_furn_flag::TFLAG_ELEVATOR, pos ) ) {
            this_elevator.emplace_back( pos );
        }
    }

    auto const uit = std::find( this_elevator.cbegin(), this_elevator.cend(), you.pos_bub() );
    if( uit == this_elevator.cend() ) {
        popup( _( "You must stand inside the elevator to use it." ) );
        return;
    }

    elevator_vehicles const vehs = _get_vehicles_on_elevator( this_elevator );
    if( vehs.blocking ) {
        popup( string_format( _( "The %s is blocking the elevator" ), vehs.v.front()->name ) );
        return;
    }

    int const movez = _choose_elevator_destz( examp, this_omt, sm_orig ) - uilist_positive;
    if( movez < -OVERMAP_DEPTH ) {
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp, std::nullopt, true ) ) {
        return;
    }

    tripoint_abs_omt const that_omt( this_omt.xy(), movez );
    int const erot = _get_rot_delta( this_omt, that_omt );
    std::vector<tripoint_bub_ms> that_elevator;
    std::transform( this_elevator.begin(), this_elevator.end(), std::back_inserter( that_elevator ),
    [&erot, &sm_orig, &movez]( tripoint_bub_ms const & p ) {
        return _rotate_point_sm( { p.xy(), movez}, erot, sm_orig );
    } );

    creature_tracker &creatures = get_creature_tracker();
    // first find critters in the destination elevator and move them out of the way
    for( Creature &critter : g->all_creatures() ) {
        tripoint_bub_ms const cr_pos = critter.pos_bub();
        auto const eit = std::find( that_elevator.cbegin(), that_elevator.cend(), cr_pos );
        if( eit != that_elevator.cend() ) {
            for( const tripoint_bub_ms &candidate : closest_points_first( *eit, 10 ) ) {
                if( !here.has_flag( ter_furn_flag::TFLAG_ELEVATOR, candidate ) &&
                    here.passable_through( candidate ) &&
                    creatures.creature_at( candidate ) == nullptr ) {
                    critter.setpos( here, candidate );
                    break;
                }
            }
        }
    }

    const auto move_item = [&]( map_stack & items, const tripoint_bub_ms & src,
    const tripoint_bub_ms & dest ) {
        for( auto it = items.begin(); it != items.end(); ) {
            here.add_item_or_charges( dest, *it );
            it = here.i_rem( src, it );
        }
    };

    // move along every item in the elevator
    for( decltype( this_elevator )::size_type i = 0; i < this_elevator.size(); i++ ) {
        tripoint_bub_ms const &src = tripoint_bub_ms( this_elevator[i] );
        map_stack items = here.i_at( src );
        move_item( items, src, tripoint_bub_ms( that_elevator[i] ) );
    }

    // move along all creatures on the elevator
    for( Creature &critter : g->all_creatures() ) {
        auto const eit = std::find( this_elevator.cbegin(), this_elevator.cend(), critter.pos_bub() );
        if( eit != this_elevator.cend() ) {
            critter.setpos( here, that_elevator[ std::distance( this_elevator.cbegin(), eit ) ] );
        }
    }

    for( vehicle *v : vehs.v ) {
        tripoint_bub_ms const p = _rotate_point_sm( { v->pos_bub( here ).xy(), movez},
                                  erot,
                                  sm_orig );
        here.displace_vehicle( *v, p - v->pos_bub( here ) );
        v->turn( erot * 90_degrees );
        v->face = tileray( v->turn_dir );
        v->precalc_mounts( 0, v->turn_dir, v->pivot_anchor[0] );
    }
    here.rebuild_vehicle_level_caches();
    if( you.is_avatar() ) {
        g->vertical_shift( movez );
        g->update_map( you, true );
        cata_event_dispatch::avatar_moves( old_abs_pos, *you.as_avatar(), here );
    }
}

/**
 * Open gate.
 */
void iexamine::controls_gate( Character &you, const tripoint_bub_ms &examp )
{
    if( !query_yn( _( "Use the %s?" ), get_map().tername( examp ) ) ) {
        none( you, examp );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    g->open_gate( examp );
}

bool iexamine::can_hack( Character &you )
{
    if( you.has_trait( trait_ILLITERATE ) ) {
        add_msg( _( "You cannot read!" ) );
        return false;
    }
    item &best_hacking = you.best_item_with_quality( qual_HACK );
    if( best_hacking.is_null() || !item_location{you, &best_hacking}->ammo_sufficient( &you ) ) {
        add_msg( _( "You don't have a hacking tool with enough charges!" ) );
        return false;
    }
    return true;
}

bool iexamine::try_start_hacking( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    if( !can_hack( you ) ) {
        return false;
    } else {
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return false;
        }
        item_location hacking_tool = item_location{you, &you.best_item_with_quality( qual_HACK )};
        hacking_tool->consume_tool_uses( 1, here, hacking_tool.pos_bub( here ), &you );
        you.assign_activity( hacking_activity_actor( hacking_tool ) );
        you.activity.placement = here.get_abs( examp );
        return true;
    }
}

void iexamine::cardreader_robofac( Character &you, const tripoint_bub_ms &examp )
{
    itype_id card_type = itype_id_science;
    if( you.has_amount( card_type, 1 ) && query_yn( _( "Swipe your ID card?" ) ) ) {
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }
        you.mod_moves( -100 );
        you.use_amount( card_type, 1 );
        add_msg( m_bad, _( "The card reader short circuits!" ) );
        get_map().ter_set( examp, ter_t_card_reader_broken );
        intercom( you, examp );
    } else {
        add_msg( _( "You have never seen this card reader model before.  Hacking it seems impossible." ) );
    }
}

void iexamine::cardreader_foodplace( Character &you, const tripoint_bub_ms &examp )
{
    bool open = false;
    if( ( you.is_wearing( itype_foodperson_mask ) ||
          you.is_wearing( itype_foodperson_mask_on ) ) &&
        query_yn( _( "Press mask on the reader?" ) ) ) {
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }
        you.mod_moves( -100 );
        map &here = get_map();
        for( const tripoint_bub_ms &tmp : here.points_in_radius( tripoint_bub_ms( examp ), 3 ) ) {
            if( here.ter( tmp ) == ter_t_door_metal_locked ) {
                here.ter_set( tmp, ter_t_door_metal_c );
                open = true;
            }
        }
        if( open ) {
            add_msg( _( "You press your face on the reader." ) );
            add_msg( m_good, _( "The nearby doors are unlocked." ) );
            sounds::sound( examp, 6, sounds::sound_t::electronic_speech,
                           _( "\"Hello Foodperson.  Welcome home.\"" ), true, "speech", "welcome" );
        } else {
            add_msg( _( "The nearby doors are already unlocked." ) );
            if( query_yn( _( "Lock doors?" ) ) ) {
                for( const tripoint_bub_ms &tmp : here.points_in_radius( tripoint_bub_ms( examp ), 3 ) ) {
                    const ter_id &t = here.ter( tmp );
                    if( t == ter_t_door_metal_o || t == ter_t_door_metal_c ) {
                        if( you.pos_bub() == tmp ) {
                            you.add_msg_if_player( m_bad, _( "You are in the way of the door, move before trying again." ) );
                        } else {
                            here.ter_set( tmp, ter_t_door_metal_locked );
                        }
                    }
                }
            }
        }
    } else if( you.has_amount( itype_foodperson_mask, 1 ) ||
               you.has_amount( itype_foodperson_mask_on, 1 ) ) {
        sounds::sound( examp, 6, sounds::sound_t::electronic_speech,
                       _( "\"FOODPERSON DETECTED.  Please make yourself presentable.\"" ), true,
                       "speech", "welcome" );
    } else {
        sounds::sound( examp, 6, sounds::sound_t::electronic_speech,
                       _( "\"Your face is inadequate.  Please go away.\"" ), true,
                       "speech", "welcome" );
        if( can_hack( you ) && query_yn( _( "Attempt to hack this card-reader?" ) ) ) {
            try_start_hacking( you, tripoint_bub_ms( examp ) );
        }
    }
}

void iexamine::intercom_balthazar( Character &you, const tripoint_bub_ms &examp )
{
    const std::vector<npc *> intercom_npcs = g->get_npcs_if( [examp]( const npc & guy ) {
        return guy.myclass == NC_BALTHAZAR_INTERCOM && rl_dist( guy.pos_bub(), examp ) < 10;
    } );
    if( intercom_npcs.empty() ) {
        you.add_msg_if_player( m_info, _( "No one responds." ) );
    } else {
        // TODO: This needs to be converted a talker_console or something
        get_avatar().talk_to( get_talker_for( *intercom_npcs.front() ), false );
    }
}

npc *find_intercom_operator( const trait_id &marker_trait,
                             const faction_id &fac_id )
{
    npc *fallback = nullptr;
    for( npc *guy : g->get_npcs_if( [&marker_trait, &fac_id]( const npc & n ) {
    return n.has_trait( marker_trait ) &&
               n.get_faction() && n.get_faction()->id == fac_id &&
               !n.in_sleep_state();
    } ) ) {
        if( !guy->myclass.is_null() ) {
            const auto &[start, end] = guy->myclass.obj().get_work_hours();
            const int hour = to_hours<int>( time_past_midnight( calendar::turn ) );
            if( is_within_work_hours( hour, start, end ) ) {
                return guy;
            }
        }
        if( !fallback ) {
            fallback = guy;
        }
    }
    return fallback;
}

void iexamine::intercom( Character &you, const tripoint_bub_ms &examp )
{
    // Prefer trait-based operators (new worlds with shift rotation)
    npc *op = find_intercom_operator( trait_INTERCOM_OPERATOR, faction_robofac );
    if( !op ) {
        // Legacy fallback: old class-based NPC (existing saves).
        // Preserves original 10-tile distance check.
        const std::vector<npc *> legacy = g->get_npcs_if( [examp]( const npc & n ) {
            return n.myclass == NC_ROBOFAC_INTERCOM && rl_dist( n.pos_bub(), examp ) < 10;
        } );
        if( !legacy.empty() ) {
            op = legacy.front();
        }
    }
    if( !op ) {
        you.add_msg_if_player( m_info, _( "No one responds." ) );
    } else {
        get_avatar().talk_to( get_talker_for( *op ), false, false, false, "",
                              _( "the intercom" ) );
    }
}

/**
 * Prompt removal of rubble. Select best shovel and invoke "CLEAR_RUBBLE" on tile.
 */
void iexamine::rubble( Character &you, const tripoint_bub_ms &examp )
{
    int moves;
    if( you.has_quality( qual_DIG, 3 ) || you.has_trait( trait_BURROW ) ||
        you.has_trait( trait_BURROWLARGE ) ) {
        moves = to_moves<int>( 1_minutes );
    } else if( you.has_quality( qual_DIG, 2 ) ) {
        moves = to_moves<int>( 2_minutes );
    } else {
        add_msg( m_info, _( "If only you had a shovel…" ) );
        return;
    }
    map &here = get_map();
    if( ( here.veh_at( examp ) || here.can_see_trap_at( examp, you ) ||
          get_creature_tracker().creature_at( examp ) != nullptr ) &&
        !query_yn( _( "Clear up that %s?" ), here.furnname( examp ) ) ) {
        return;
    }
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    you.assign_activity( clear_rubble_activity_actor( moves ) );
    you.activity.placement = here.get_abs( examp );
}

/**
 * Prompt climbing over fence. Calculates move cost, applies it to player and moves them.
 */
void iexamine::chainfence( Character &you, const tripoint_bub_ms &examp )
{
    // If player is grabbed, trapped, or somehow otherwise movement-impeded, first try to break free
    if( !you.move_effects( false ) ) {
        you.mod_moves( -to_moves<int>( 1_seconds ) );
        return;
    }

    if( you.get_working_arm_count() < 1 ) {
        add_msg( m_info, _( "You can't climb because your arms are too damaged or encumbered." ) );
        return;
    }

    const item_location weapon = you.get_wielded_item();
    if( weapon && weapon->is_two_handed( you ) ) {
        if( query_yn(
                _( "You can't climb because you have to wield a %s with both hands.\n\nPut it away?" ),
                weapon->tname() ) ) {
            if( !you.unwield() ) {
                return;
            }
        } else {
            return;
        }
    }

    // We're not going to do anything if we're already on that point.
    // Also prompt the player before taking an action.
    if( you.pos_bub() == examp || !query_yn( _( "Climb obstacle?" ) ) ) {
        none( you, examp );
        return;
    }

    map &here = get_map();
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    int move_cost = 400;
    // TODO: Remove hardcoded trait checks when new arthropod bits happen
    if( here.has_flag( ter_furn_flag::TFLAG_CLIMB_SIMPLE, examp ) ) {

        if( you.has_proficiency( proficiency_prof_parkour ) ) {
            add_msg( _( "You vault over the obstacle with ease." ) );
            move_cost = 100; // Not tall enough to warrant spider-climbing, so only relevant trait.
        } else {
            add_msg( _( "You vault over the obstacle." ) );
            move_cost = 300; // Most common move cost for barricades pre-change.
        }
    } else if( you.has_trait( trait_ARACHNID_ARMS_OK ) &&
               !you.wearing_fitting_on( bodypart_id( "torso" ) ) ) {
        add_msg( _( "Climbing this obstacle is trivial for one such as you." ) );
        move_cost = 75; // Yes, faster than walking.  6-8 limbs are impressive.
    } else if( you.has_trait( trait_INSECT_ARMS_OK ) &&
               !you.wearing_fitting_on( bodypart_id( "torso" ) ) ) {
        add_msg( _( "You quickly scale the fence." ) );
        move_cost = 90;
    } else if( you.has_proficiency( proficiency_prof_parkour ) ) {
        add_msg( _( "This obstacle is no match for your freerunning abilities." ) );
        move_cost = 100;
    } else {
        move_cost = you.has_trait( trait_BADKNEES ) ? 800 : 400;
        if( g->slip_down( game::climb_maneuver::over_obstacle, climbing_aid_furn_CLIMBABLE ) ) {
            you.mod_moves( -move_cost );
            return;
        }
    }
    Character &player_character = get_player_character();
    sfx::play_variant_sound( "plmove", "clear_obstacle",
                             sfx::get_heard_volume( player_character.pos_bub() ) );
    add_msg_debug( debugmode::DF_IEXAMINE,
                   "Move cost to vault: %d, limb score modifier %.1f", move_cost,
                   you.get_modifier( character_modifier_obstacle_climb_mod ) );
    move_cost /= you.get_modifier( character_modifier_obstacle_climb_mod );
    add_msg_debug( debugmode::DF_IEXAMINE,
                   "Final move cost %d", move_cost );
    you.mod_moves( -move_cost );
    if( you.in_vehicle ) {
        here.unboard_vehicle( you.pos_bub() );
    }
    you.setpos( here, examp );
    if( examp.x() < HALF_MAPSIZE_X || examp.y() < HALF_MAPSIZE_Y ||
        examp.x() >= HALF_MAPSIZE_X + SEEX || examp.y() >= HALF_MAPSIZE_Y + SEEY ) {
        if( you.is_avatar() ) {
            g->update_map( you );
        }
    }
}

/**
 * If player has amorphous trait, slip through the bars.
 */
void iexamine::bars( Character &you, const tripoint_bub_ms &examp )
{
    if( !you.has_trait( trait_AMORPHOUS ) ) {
        none( you, examp );
        return;
    }
    map &here = get_map();
    for( const bodypart_id &bp : you.get_all_body_parts() ) {
        if( you.encumb( bp ) >= 10 ) {
            add_msg( m_info,
                     _( "Your amorphous body could slip though the %s, but your cumbersome gear can't." ),
                     here.tername( examp ) );
            return;
        }
    }
    if( !query_yn( _( "Slip through the %s?" ), here.tername( examp ) ) ) {
        none( you, examp );
        return;
    }
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    you.mod_moves( -to_moves<int>( 2_seconds ) );
    add_msg( _( "You slide right between the bars." ) );
    you.setpos( here, examp );
}

void iexamine::deployed_furniture( Character &you, const tripoint_bub_ms &pos )
{
    map &here = get_map();

    tripoint_bub_ms drop_pos = pos;

    const furn_t &fo = here.furn( pos ).obj();
    const std::string &name = fo.name();
    if( you.posz() != pos.z() ) {
        drop_pos = you.pos_bub();
        if( !you.query_yn( _( "Pull up the %s?" ), name ) ) {
            return;
        }

        if( !g->examine_ter_furn_faction_anger_check( pos ) ) {
            return;
        }

        you.add_msg_if_player( m_info, _( "You pull up the %s." ),
                               name );
    } else {
        if( !you.query_yn( _( "Take down the %s?" ), name ) ) {
            return;
        }

        if( !g->examine_ter_furn_faction_anger_check( pos ) ) {
            return;
        }

        you.add_msg_if_player( m_info, _( "You take down the %s." ),
                               name );
    }

    const itype_id &furn_item = fo.deployed_item;
    here.add_item_or_charges( drop_pos, item( furn_item, calendar::turn ) );
    here.furn_set( pos, furn_str_id::NULL_ID() );
}

static std::pair<itype_id, const deploy_tent_actor *> find_tent_itype( const furn_str_id &id )
{
    const itype_id &iid = id->deployed_item;
    if( item::type_is_defined( iid ) ) {
        const itype &type = *item::find_type( iid );
        for( const auto &pair : type.use_methods ) {
            const deploy_tent_actor *actor = dynamic_cast<const deploy_tent_actor *>
                                             ( pair.second.get_actor_ptr() );
            if( !actor ) {
                continue;
            }
            if( ( actor->floor_center && *actor->floor_center == id ) || ( !actor->floor_center &&
                    actor->floor == id ) ) {
                return std::make_pair( iid, actor );
            }
        }
    }
    return std::make_pair( iid, nullptr );
}

/**
 * Determine structure's type and prompts its removal.
 */
void iexamine::portable_structure( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_str_id fid = here.furn( examp ).id();
    const std::pair<itype_id, const deploy_tent_actor *> tent_item_type = find_tent_itype( fid );
    if( tent_item_type.first.is_null() ) {
        debugmsg( "unknown furniture %s: don't know how to transform it into an item", fid.str() );
        return;
    }

    itype_id dropped = tent_item_type.first;
    std::string name = item::nname( dropped );
    int radius;

    if( tent_item_type.second ) {
        const deploy_tent_actor &actor = *tent_item_type.second;
        if( !actor.check_intact( examp ) ) {
            if( !actor.broken_type ) {
                add_msg( _( "The %s is broken and can not be picked up." ), name );
                none( you, examp );
                return;
            }
            dropped = *actor.broken_type;
            name = string_format( _( "damaged %s" ), name );
        }
        radius = actor.radius;
    } else {
        const std::optional<map_furn_bash_info> &furn_bash = fid.obj().bash;
        radius = std::max( 1, furn_bash ? furn_bash->collapse_radius : 0 );
    }

    if( !query_yn( _( "Take down the %s?" ), name ) ) {
        none( you, examp );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    tent_deconstruct_activity_actor actor( to_moves<int>( 20_minutes ), radius, examp, dropped );
    you.assign_activity( actor );
}

/**
 * If there is a 2x4 around, prompt placing it across pit.
 */
void iexamine::pit( Character &you, const tripoint_bub_ms &examp )
{
    const temp_crafting_inventory &crafting_inv = you.crafting_inventory();
    if( !crafting_inv.has_amount( itype_2x4, 1 ) ) {
        none( you, examp );
        return;
    }
    std::vector<item_comp> planks;
    planks.emplace_back( itype_2x4, 1 );

    map &here = get_map();
    if( query_yn( _( "Place a plank over the pit?" ) ) ) {
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }

        you.consume_items( planks, 1, is_crafting_component );
        const ter_id &ter_pit = here.ter( examp );
        if( ter_pit == ter_t_pit ) {
            here.ter_set( examp, ter_t_pit_covered );
        } else if( ter_pit == ter_t_pit_spiked ) {
            here.ter_set( examp, ter_t_pit_spiked_covered );
        } else if( ter_pit == ter_t_pit_glass ) {
            here.ter_set( examp, ter_t_pit_glass_covered );
        }
        add_msg( _( "You place a plank of wood over the pit." ) );
        you.mod_moves( -to_moves<int>( 1_seconds ) );
    }
}

/**
 * Prompt removing the 2x4 placed across the pit
 */
void iexamine::pit_covered( Character &you, const tripoint_bub_ms &examp )
{
    if( !query_yn( _( "Remove cover?" ) ) ) {
        none( you, examp );
        return;
    }

    map &here = get_map();
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    item plank( itype_2x4, calendar::turn );
    add_msg( _( "You remove the plank." ) );
    here.add_item_or_charges( you.pos_bub(), plank );
    const ter_id &ter_pit = here.ter( examp );
    if( ter_pit == ter_t_pit_covered ) {
        here.ter_set( examp, ter_t_pit );
    } else if( ter_pit == ter_t_pit_spiked_covered ) {
        here.ter_set( examp, ter_t_pit_spiked );
    } else if( ter_pit == ter_t_pit_glass_covered ) {
        here.ter_set( examp, ter_t_pit_glass );
    }
    you.mod_moves( -to_moves<int>( 1_seconds ) );
}

void iexamine::thin_ice( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const trap &tr = here.tr_at( examp );
    if( !you.knows_trap( examp ) ) {
        you.add_msg_if_player( m_warning, _( "The ice looks thin and won't support your weight." ) );
        you.add_known_trap( examp, tr );
    } else {
        you.add_msg_if_player( m_info, _( "The ice here is thin." ) );
    }
}



/**
 * Attempt to crack safe through audio-feedback manual lock manipulation.
 *
 * Try to unlock the safe by moving the dial and listening for the mechanism to "click into place."
 * Time per attempt affected by perception and mechanics. 30 minutes per attempt minimum.
 * Small chance of just guessing the combo without listening device.
 */
void iexamine::safe( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    bool has_cracking_tool = you.has_flag( json_flag_SAFECRACK_NO_TOOL );
    // short-circuit to avoid the more expensive iteration over items
    has_cracking_tool = has_cracking_tool || you.cache_has_item_with( flag_SAFECRACK );

    if( !has_cracking_tool ) {
        if( !g->examine_ter_furn_faction_anger_check( examp, true ) ) {
            return;
        }
        you.mod_moves( -to_moves<int>( 10_seconds ) );
        // Assume a 3 digit 100-number code. Many safes allow adjacent + 1 dial locations to match,
        // so 1/20^3, or 1/8,000 odds.
        // Additionally, safes can be left-handed or right-handed, doubling the problem space.
        // The dialing procedures for safes vary, I'm estimating 5 procedures.
        // See https://hoogerhydesafe.com/resources/combination-lock-dialing-procedures/
        // At the end of the day, that means a 1 / 80,000 chance per attempt.
        // If the player has the safecracking proficiency, they know the procedure.

        // With the proficiency, there's a 50% chance to open after 15.4 hours of attempts.
        // Without the proficiency, there's a 50% chance to open after 154 hours of attempts.
        if( you.has_proficiency( proficiency_prof_safecracking ) ) {
            if( one_in( 8000 ) ) {
                you.add_msg_if_player( m_good, _( "You carefully dial a combination… and it opens!" ) );
                here.furn_set( examp, furn_f_safe_o );
                return;
            } else {
                you.add_msg_if_player( m_info, _( "You carefully dial a combination." ) );
                return;
            }
        } else {
            if( one_in( 80000 ) ) {
                you.add_msg_if_player( m_good, _( "You mess with the dial for a little bit… and it opens!" ) );
                here.furn_set( examp, furn_f_safe_o );
                return;
            } else {
                you.add_msg_if_player( m_info, _( "You mess with the dial for a little bit." ) );
                return;
            }
        }
    }

    if( you.is_deaf() ) {
        add_msg( m_info, _( "You can't crack a safe while deaf!" ) );
        return;
    } else if( you.has_effect( effect_earphones ) ) {
        add_msg( m_info, _( "You can't crack a safe while listening to music!" ) );
        return;
    } else if( query_yn( _( "Attempt to crack the safe?" ) ) ) {
        if( !g->examine_ter_furn_faction_anger_check( examp, true ) ) {
            return;
        }
        you.assign_activity( safecracking_activity_actor( examp ) );
    }
}

/**
 * Attempt to "hack" the gunsafe's electronic lock and open it.
 */
void iexamine::gunsafe_el( Character &you, const tripoint_bub_ms &examp )
{
    if( query_yn( _( "Attempt to hack this safe?" ) ) ) {
        try_start_hacking( you, examp );
    }
}

/**
 * Checks whether PC has a crowbar then calls iuse.crowbar.
 */
void iexamine::locked_object( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    item &best_prying = you.best_item_with_quality( qual_PRY );
    item &best_lockpick = you.best_item_with_quality( qual_LOCKPICK );
    optional_vpart_position veh = here.veh_at( examp );
    int locked_part = -1;

    // Check if the locked thing is a lockable door part.
    if( veh ) {
        std::vector<vehicle_part *> parts_at_target = veh->vehicle().get_parts_at(
                    &here, examp, "LOCKABLE_DOOR", part_status_flag::available );
        if( !parts_at_target.empty() ) {
            locked_part = veh->vehicle().next_part_to_unlock(
                              veh->vehicle().index_of_part( parts_at_target.front() ) );
        }
    }

    const std::string target_name = here.has_furn( examp ) ? here.furnname( examp ) :
                                    locked_part >= 0 ? veh->vehicle().part( locked_part ).name() :
                                    here.tername( examp );
    const bool has_prying = !best_prying.is_null();
    const bool can_pick = ( here.has_flag( ter_furn_flag::TFLAG_PICKABLE, examp ) ||
                            locked_part >= 0 ) &&
                          ( !best_lockpick.is_null() || you.has_bionic( bio_lockpick ) );
    enum act {
        pick = 0,
        pry = 1,
        none = 2
    };
    int action = act::none;

    if( has_prying && can_pick ) {
        const int pry_has = best_prying.get_quality( qual_PRY );
        const int pry_req = here.has_furn( examp ) ?
                            here.furn( examp )->prying->prying_data().prying_level :
                            here.ter( examp )->prying->prying_data().prying_level;
        if( pry_has < pry_req ) {
            action = act::pick;
        } else {
            uilist amenu;
            amenu.text = string_format( _( "What to do with the %s?" ),
                                        target_name );
            amenu.addentry( 0, true, 'l', _( "Pick the lock" ) );
            amenu.addentry( 1, true, 'p', _( "Pry open" ) );
            amenu.query();
            if( amenu.ret < act::pick || amenu.ret > act::pry ) {
                return;
            }
            action = amenu.ret;
        }
    } else {
        action = has_prying ? act::pry : can_pick ? act::pick : act::none;
    }

    if( action == act::none ) {
        add_msg( m_info, _( "The %s is locked.  You could pry it open with the right tool…" ),
                 target_name );
        return;
    } else if( action == act::pry ) {
        if( !g->examine_ter_furn_faction_anger_check( examp, true ) ) {
            return;
        }
        //~ %1$s: terrain/furniture name, %2$s: prying tool name
        you.add_msg_if_player( _( "You attempt to pry open the %1$s using your %2$s…" ),
                               target_name, best_prying.tname() );

        item_location prying_tool_loc;
        you.visit_items( [&prying_tool_loc, &best_prying]( const item_location & node ) {

            if( node.get_item()->type->id == best_prying.type->id ) {
                prying_tool_loc = node;
                return VisitResponse::ABORT;
            }

            return VisitResponse::NEXT;
        } );

        iuse::crowbar( &you, prying_tool_loc, examp );
    } else if( action == act::pick ) {
        locked_object_pickable( you, examp );
    }
}

/**
* Checks whether PC has picklocks then calls pick_lock iuse function OR assigns ACT_LOCKPICK
*/
void iexamine::locked_object_pickable( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const optional_vpart_position veh = here.veh_at( examp );
    int locked_part = -1;

    if( veh ) {
        const std::vector<vehicle_part *> parts_at_target = veh->vehicle().get_parts_at(
                    &here, examp, "LOCKABLE_DOOR", part_status_flag::available );
        if( !parts_at_target.empty() ) {
            locked_part = veh->vehicle().next_part_to_unlock(
                              veh->vehicle().index_of_part( parts_at_target.front() ) );
        }
    }

    const std::string target_name = here.has_furn( examp ) ? here.furnname( examp ) :
                                    locked_part >= 0 ? veh->vehicle().part( locked_part ).name() : here.tername( examp );

    if( you.has_bionic( bio_lockpick ) ) {
        if( you.get_power_level() >= bio_lockpick->power_activate ) {
            if( !g->examine_ter_furn_faction_anger_check( examp, true ) ) {
                return;
            }
            you.mod_power_level( -bio_lockpick->power_activate );
            you.add_msg_if_player( m_info, _( "You activate your %s." ), bio_lockpick->name );
            you.assign_activity( lockpick_activity_actor::use_bionic( here.get_abs( examp ) ) );
            return;
        } else {
            you.add_msg_if_player( m_info, _( "You don't have enough power to activate your %s." ),
                                   bio_lockpick->name );
        }
    }

    std::vector<item_location> picklocks;
    you.visit_items( [&picklocks, &you]( const item_location & node ) {

        // Don't include worn items such as hairpins
        if( !you.is_worn( *node ) ) {
            return VisitResponse::NEXT;
        }

        if( node->type->get_use( "PICK_LOCK" ) == nullptr ) {
            return VisitResponse::NEXT;
        }

        picklocks.emplace_back( node );

        return VisitResponse::NEXT;
    } );

    if( picklocks.empty() ) {
        add_msg( m_info, _( "The %s is locked.  If only you had something to pick its lock with…" ),
                 target_name );
        return;
    }

    // Sort by their picklock level.
    std::sort( picklocks.begin(), picklocks.end(), [&]
    ( const item_location & a, const item_location & b ) {
        int a_quality = a->get_quality( qual_LOCKPICK );
        int b_quality = b->get_quality( qual_LOCKPICK );
        // Sort by durability to spend most broken item
        if( a_quality == b_quality ) {
            return a->damage() > b->damage();
        }
        return a_quality > b_quality;
    } );

    for( item_location it : picklocks ) {
        int required_moves = lockpick_activity_actor::lockpicking_moves( it, you );
        time_duration required_time = time_duration::from_turns( required_moves / you.get_speed() );
        const std::string time_string = colorize( to_string( required_time, true ), c_light_gray );
        std::string query = string_format( _( "Pick the lock of %1$s using your %2$s?" ),
                                           target_name, it->tname() );
        query += "\n";
        query += _( "Time to attempt: " );
        query += time_string;
        if( !query_yn( query ) ) {
            return;
        }

        if( !g->examine_ter_furn_faction_anger_check( examp, true ) ) {
            return;
        }
        const use_function *iuse_fn = it->type->get_use( "PICK_LOCK" );
        you.add_msg_if_player( _( "You attempt to pick the lock of %1$s using your %2$s…" ),
                               target_name, it->tname() );
        const ret_val<void> can_use = iuse_fn->can_call( you, it, examp );
        if( can_use.success() ) {
            iuse_fn->call( &you, it, examp );
            return;
        } else {
            you.add_msg_if_player( m_bad, can_use.str() );
        }
    }
}

void iexamine::bulletin_board( Character &you, const tripoint_bub_ms &examp )
{
    g->validate_camps();
    map &here = get_map();
    point_abs_omt omt( coords::project_to<coords::omt>( here.get_abs( examp ) ).xy() );
    std::optional<basecamp *> bcp = overmap_buffer.find_camp( omt );
    if( bcp ) {
        basecamp *temp_camp = *bcp;
        if( !temp_camp->allowed_access_by( you ) ) {
            if( !you.is_avatar() ) {
                return; // One day, NPCs may be able to use bulletin boards
            }
            // Checks the reality bubble for NPCs
            std::vector<shared_ptr_fast<npc>> nearby_npcs = overmap_buffer.get_npcs_near_player( HALF_MAPSIZE );
            bool unoccupied_camp = true;
            for( npc_ptr &some_guy : nearby_npcs ) {
                if( !some_guy ) {
                    continue;
                } else if( some_guy->get_faction()->id == temp_camp->get_owner() ) {
                    unoccupied_camp = false;
                }
            }
            if( unoccupied_camp &&
                query_yn( _( "There's nobody here to protect %s.  Do you want to claim ownership?" ),
                          temp_camp->camp_name() ) ) {
                bool plunder = query_yn(
                                   _( "Take whatever you can find from the stores?  This may anger %s and their allies." ),
                                   temp_camp->get_owner()->get_name() );
                temp_camp->handle_takeover_by( you.get_faction()->id, plunder );
                return;
            }
            you.add_msg_if_player( _( "You don't run this camp, the board is useless to you." ) );
            return;
        }

        temp_camp->validate_bb_pos( here.get_abs( examp ) );
        temp_camp->validate_assignees();
        temp_camp->validate_sort_points();
        temp_camp->scan_pseudo_items();

        const std::string title = "Base Missions";
        mission_data mission_key;
        temp_camp->set_by_radio( false );
        temp_camp->get_available_missions( mission_key, here );
        if( talk_function::display_and_choose_opts( mission_key, temp_camp->camp_omt_pos(),
                "FACTION_CAMP", title ) ) {
            temp_camp->handle_mission( mission_key.cur_key.id );
        }
    } else {
        you.add_msg_if_player( _( "This bulletin board is not inside a camp." ) );
    }
}

/**
 * Spawn 1d4 wyrms and sink pedestal into ground.
 */
void iexamine::pedestal_wyrm( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    map_stack items = here.i_at( examp );
    if( !items.empty() ) {
        if( items.only_item().typeId() == itype_petrified_eye &&
            query_yn( _( "Remove the petrified eye from the pedestal?" ) ) ) {
            here.i_clear( examp );

            item eye( itype_petrified_eye );
            you.i_add_or_drop( eye );

            // Send in a few wyrms to start things off.
            get_event_bus().send<event_type::awakes_dark_wyrms>();
            for( const tripoint_bub_ms &p : here.points_on_zlevel() ) {
                if( here.ter( p ) == ter_t_orifice ) {
                    g->place_critter_around( mon_dark_wyrm, p, 1 );
                }
            }

            sounds::sound( examp, 80, sounds::sound_t::combat, _( "an ominous grinding noise…" ), true,
                           "misc", "stones_grinding" );
            add_msg( _( "The pedestal sinks into the ground…" ) );
            here.ter_set( examp, ter_t_rock_floor );
            get_timed_events().add( timed_event_type::SPAWN_WYRMS,
                                    calendar::turn + rng( 30_seconds, 60_seconds ) );
        } else {
            none( you, examp );
            add_msg( _( "You decided to leave the petrified eye on the pedestal…" ) );
            return;
        }
    }
}

/**
 * Put petrified eye on pedestal causing it to sink into ground and open temple.
 */
void iexamine::pedestal_temple( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    map_stack items = here.i_at( examp );
    if( !items.empty() && items.only_item().typeId() == itype_petrified_eye ) {
        add_msg( _( "The pedestal sinks into the ground…" ) );
        here.ter_set( examp, ter_t_dirt );
        here.i_clear( examp );
        get_timed_events().add( timed_event_type::TEMPLE_OPEN, calendar::turn + 10_seconds );
    } else if( you.has_amount( itype_petrified_eye, 1 ) &&
               query_yn( _( "Place your petrified eye on the pedestal?" ) ) ) {
        you.use_amount( itype_petrified_eye, 1 );
        add_msg( _( "The pedestal sinks into the ground…" ) );
        here.ter_set( examp, ter_t_dirt );
        get_timed_events().add( timed_event_type::TEMPLE_OPEN, calendar::turn + 10_seconds );
    } else {
        add_msg( _( "This pedestal is engraved in eye-shaped diagrams, and has a "
                    "large semi-spherical indentation at the top." ) );
    }
}

/**
 * Unlock/open door or attempt to peek through peephole.
 */
void iexamine::door_peephole( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    if( here.is_outside( you.pos_bub() ) ) {
        // if door is a locked type attempt to open
        if( here.has_flag( ter_furn_flag::TFLAG_OPENCLOSE_INSIDE, examp ) ) {
            locked_object( you, examp );
        } else {
            you.add_msg_if_player( _( "You cannot look through the peephole from the outside." ) );
        }

        return;
    }

    // Peek through the peephole, or open the door.
    const int choice = uilist( _( "Do what with the door?" ), {
        _( "Peek through peephole." ),
        _( "Open door." )
    } );
    if( choice == 0 ) {
        // Peek
        g->peek( examp );
        you.add_msg_if_player( _( "You peek through the peephole." ) );
    } else if( choice == 1 ) {
        here.open_door( you, examp, true, false );
        you.add_msg_if_player( _( "You open the door." ) );
    } else {
        you.add_msg_if_player( _( "Never mind." ) );
    }
}

void iexamine::fswitch( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    if( !query_yn( _( "Flip the %s?" ), here.tername( examp ) ) ) {
        none( you, examp );
        return;
    }
    const ter_id &terid = here.ter( examp );
    you.mod_moves( -to_moves<int>( 1_seconds ) );
    tripoint_bub_ms tmp;
    tmp.z() = examp.z();
    for( tmp.y() = examp.y(); tmp.y() <= examp.y() + 5; tmp.y()++ ) {
        for( tmp.x() = 0; tmp.x() < MAPSIZE_X; tmp.x()++ ) {
            const ter_id &nearby_ter = here.ter( tmp );
            if( terid == ter_t_switch_rg ) {
                if( nearby_ter == ter_t_rock_red ) {
                    here.ter_set( tmp, ter_t_floor_red );
                } else if( nearby_ter == ter_t_floor_red ) {
                    here.ter_set( tmp, ter_t_rock_red );
                } else if( nearby_ter == ter_t_rock_green ) {
                    here.ter_set( tmp, ter_t_floor_green );
                } else if( nearby_ter == ter_t_floor_green ) {
                    here.ter_set( tmp, ter_t_rock_green );
                }
            } else if( terid == ter_t_switch_gb ) {
                if( nearby_ter == ter_t_rock_blue ) {
                    here.ter_set( tmp, ter_t_floor_blue );
                } else if( nearby_ter == ter_t_floor_blue ) {
                    here.ter_set( tmp, ter_t_rock_blue );
                } else if( nearby_ter == ter_t_rock_green ) {
                    here.ter_set( tmp, ter_t_floor_green );
                } else if( nearby_ter == ter_t_floor_green ) {
                    here.ter_set( tmp, ter_t_rock_green );
                }
            } else if( terid == ter_t_switch_rb ) {
                if( nearby_ter == ter_t_rock_blue ) {
                    here.ter_set( tmp, ter_t_floor_blue );
                } else if( nearby_ter == ter_t_floor_blue ) {
                    here.ter_set( tmp, ter_t_rock_blue );
                } else if( nearby_ter == ter_t_rock_red ) {
                    here.ter_set( tmp, ter_t_floor_red );
                } else if( nearby_ter == ter_t_floor_red ) {
                    here.ter_set( tmp, ter_t_rock_red );
                }
            } else if( terid == ter_t_switch_even ) {
                if( ( tmp.y() - examp.y() ) % 2 == 1 ) {
                    if( nearby_ter == ter_t_rock_red ) {
                        here.ter_set( tmp, ter_t_floor_red );
                    } else if( nearby_ter == ter_t_floor_red ) {
                        here.ter_set( tmp, ter_t_rock_red );
                    } else if( nearby_ter == ter_t_rock_green ) {
                        here.ter_set( tmp, ter_t_floor_green );
                    } else if( nearby_ter == ter_t_floor_green ) {
                        here.ter_set( tmp, ter_t_rock_green );
                    } else if( nearby_ter == ter_t_rock_blue ) {
                        here.ter_set( tmp, ter_t_floor_blue );
                    } else if( nearby_ter == ter_t_floor_blue ) {
                        here.ter_set( tmp, ter_t_rock_blue );
                    }
                }
            }
        }
    }
    add_msg( m_warning, _( "You hear the rumble of rock shifting." ) );
    get_timed_events().add( timed_event_type::TEMPLE_SPAWN, calendar::turn + 3_turns );
}

/**
 * If it's winter: show msg and return true. Otherwise return false
 */
static bool dead_plant( bool flower, Character &you, const tripoint_bub_ms &examp )
{
    if( season_of_year( calendar::turn ) == WINTER ) {
        if( flower ) {
            add_msg( m_info, _( "This flower is dead.  You can't get it." ) );
        } else {
            add_msg( m_info, _( "This plant is dead.  You can't get it." ) );
        }

        iexamine::none( you, examp );
        return true;
    }

    return false;
}

/**
 * Helper method to see if player has traits, hunger and mouthwear for drinking nectar.
 */
static bool can_drink_nectar( const Character &you )
{
    return ( you.has_active_mutation( trait_PROBOSCIS )  ||
             you.has_active_mutation( trait_BEAK_HUM ) ) &&
           ( you.get_hunger() > 0 ) && ( !you.wearing_something_on( bodypart_id( "mouth" ) ) );
}

/**
 * Consume Nectar. -15 hunger.
 */
bool iexamine_helper::drink_nectar( Character &you )
{
    if( can_drink_nectar( you ) ) {
        add_msg( _( "You drink some nectar." ) );
        item nectar( itype_nectar, calendar::turn, 1 );
        you.assign_activity( consume_activity_actor( nectar ) );
        return true;
    }

    return false;
}

/**
 * Spawn an item after harvesting the plant
 */
void iexamine_helper::handle_harvest( Character &you, const itype_id &itemid, bool force_drop )
{
    item harvest( itemid );
    if( harvest.has_temperature() ) {
        harvest.set_item_temperature( get_weather().get_temperature( you.pos_bub() ) );
    }
    // harvest is kept; NPC eats it later like any carried food
    if( !force_drop && you.can_pickVolume( harvest, true ) &&
        you.can_pickWeight( harvest, false ) ) {
        you.i_add( harvest );
        you.add_msg_if_player( _( "You harvest: %s." ), harvest.tname() );
        you.add_msg_if_npc( _( "<npcname> harvests: %s." ), harvest.tname() );
    } else {
        get_map().add_item_or_charges( you.pos_bub(), harvest );
        you.add_msg_if_player( _( "You harvest and drop: %s." ), harvest.tname() );
        you.add_msg_if_npc( _( "<npcname> harvests and drops: %s." ), harvest.tname() );
    }
}

/**
 * Prompt pick (or drink nectar if able) poppy bud. Not safe for player.
 *
 * Drinking causes: -25 hunger, +20 sleepiness, pkill2-70 effect and, 1 in 20 pkiller-1 addiction.
 * Picking w/ env_resist < 5 causes 1 in 3  sleep for 12 min and 4 dmg to each leg
 */
void iexamine::flower_poppy( Character &you, const tripoint_bub_ms &examp )
{
    if( dead_plant( true, you, examp ) ) {
        return;
    }
    map &here = get_map();
    // TODO: Get rid of this section and move it to eating
    // Two y/n prompts is just too much
    if( can_drink_nectar( you ) ) {
        if( !query_yn( _( "You feel woozy as you explore the %s. Drink?" ),
                       here.furnname( examp ) ) ) {
            return;
        }
        add_msg( _( "You slowly suck up the nectar." ) );
        item poppy( itype_poppy_nectar, calendar::turn, 1 );
        you.assign_activity( consume_activity_actor( poppy ) );
        you.mod_sleepiness( 20 );
        you.add_effect( effect_pkill2, 7_minutes );
        // Please drink poppy nectar responsibly.
        if( one_in( 20 ) ) {
            you.add_addiction( addiction_opiate, 1 );
        }
    }
    if( !query_yn( _( "Pick %s?" ), here.furnname( examp ) ) ) {
        none( you, examp );
        return;
    }
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    int resist = you.get_env_resist( bodypart_id( "mouth" ) );

    if( resist < 10 ) {
        // Can't smell the flowers with a gas mask on!
        add_msg( m_warning, _( "This flower has a heady aroma." ) );
    }

    weather_sum recentWeather = sum_conditions( calendar::turn - 10_minutes, calendar::turn,
                                you.pos_abs() );

    // If it has been raining recently, then this event is twice less likely.
    if( ( ( recentWeather.rain_amount > 1 ) ? one_in( 6 ) : one_in( 3 ) ) && resist < 5 ) {
        // Should user player::infect, but can't!
        // player::infect needs to be restructured to return a bool indicating success.
        add_msg( m_bad, _( "The flower's fragrance makes you extremely drowsy…" ) );
        you.fall_asleep( 2_hours );
        add_msg( m_bad, _( "Your legs are covered in the poppy's roots!" ) );
        you.apply_damage( nullptr, bodypart_id( "leg_l" ), 4 );
        you.apply_damage( nullptr, bodypart_id( "leg_r" ), 4 );
        you.mod_moves( -to_moves<int>( 1_seconds ) * 0.5 );
    }

    here.furn_set( examp, furn_str_id::NULL_ID() );

    iexamine_helper::handle_harvest( you, itype_poppy_bud, false );
    iexamine_helper::handle_harvest( you, itype_withered, false );
}

/**
 * Prompt pick cactus pad. Not safe for player.
 */
void iexamine::flower_cactus( Character &you, const tripoint_bub_ms &examp )
{
    if( dead_plant( true, you, examp ) ) {
        return;
    }

    map &here = get_map();
    if( !query_yn( _( "Pick %s?" ), here.furnname( examp ) ) ) {
        none( you, examp );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    if( one_in( 6 ) ) {
        add_msg( m_bad, _( "The cactus' nettles sting you!" ) );
        you.apply_damage( nullptr, bodypart_id( "arm_l" ), 4 );
        you.apply_damage( nullptr, bodypart_id( "arm_r" ), 4 );
    }

    here.furn_set( examp, furn_str_id::NULL_ID() );

    iexamine_helper::handle_harvest( you, itype_cactus_pad, false );
    iexamine_helper::handle_harvest( you, itype_seed_cactus, false );
}

/**
 * Dig up its roots or drink its nectar if you can.
 */
void iexamine::flower_dahlia( Character &you, const tripoint_bub_ms &examp )
{
    if( dead_plant( true, you, examp ) ) {
        return;
    }

    if( iexamine_helper::drink_nectar( you ) ) {
        return;
    }

    map &here = get_map();
    bool can_get_root = you.has_quality( qual_DIG ) || you.has_trait( trait_BURROW ) ||
                        you.has_trait( trait_BURROWLARGE );
    if( can_get_root ) {
        if( !query_yn( _( "Pick %s?" ), here.furnname( examp ) ) ) {
            none( you, examp );
            return;
        }
    } else {
        if( !query_yn( _( "You don't have a digging tool to dig up roots.  Pick %s anyway?" ),
                       here.furnname( examp ) ) ) {
            none( you, examp );
            return;
        }
    }
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    here.furn_set( examp, furn_str_id::NULL_ID() );

    if( can_get_root ) {
        iexamine_helper::handle_harvest( you, itype_dahlia_root, false );
    }
    iexamine_helper::handle_harvest( you, itype_seed_dahlia, false );
    iexamine_helper::handle_harvest( you, itype_withered, false );
    // There was a bud and flower spawn here
    // But those were useless, don't re-add until they get useful
}

static bool query_pick( Character &who, const tripoint_bub_ms &target,
                        bool did_we_ask_already = false )
{
    if( !who.is_avatar() ) {
        // NPCs already decided to harvest via address_needs.
        return true;
    }

    map &here = get_map();
    const harvest_id harvest = here.get_harvest( target );
    if( harvest.is_null() || harvest->empty() ) {
        who.add_msg_if_player( m_info,
                               _( "Nothing can be harvested from this plant in current season." ) );
        iexamine::none( who, target );
        return false;
    }

    std::string query_string;
    if( here.has_furn( target ) ) {
        query_string = string_format( _( "Pick %1$s?" ), here.furnname( target ) );
    } else {
        query_string = string_format( _( "Pick %1$s?" ), here.tername( target ) );
    }

    if( who.is_avatar() && !query_yn( query_string ) ) {
        iexamine::none( who, target );
        return false;
    }

    if( !did_we_ask_already && !g->examine_ter_furn_faction_anger_check( target ) ) {
        return false;
    }


    return true;
}

void iexamine::harvest_furn_nectar( Character &you, const tripoint_bub_ms &examp )
{
    bool auto_forage = get_option<bool>( "AUTO_FEATURES" ) &&
                       get_option<std::string>( "AUTO_FORAGING" ) == "all";
    if( !auto_forage && !query_pick( you, examp ) ) {
        return;
    }
    you.assign_activity( harvest_activity_actor( get_map().get_abs( examp ), auto_forage ) );
}

void iexamine::harvest_furn( Character &you, const tripoint_bub_ms &examp )
{
    bool auto_forage = get_option<bool>( "AUTO_FEATURES" ) &&
                       get_option<std::string>( "AUTO_FORAGING" ) == "all";
    if( !auto_forage && !query_pick( you, examp ) ) {
        return;
    }
    you.assign_activity( harvest_activity_actor( get_map().get_abs( examp ), auto_forage ) );
}

void iexamine::harvest_ter_nectar( Character &you, const tripoint_bub_ms &examp )
{
    bool auto_forage = get_option<bool>( "AUTO_FEATURES" ) &&
                       ( get_option<std::string>( "AUTO_FORAGING" ) == "all" ||
                         get_option<std::string>( "AUTO_FORAGING" ) == "bushes" ||
                         get_option<std::string>( "AUTO_FORAGING" ) == "trees" );
    if( !auto_forage && !query_pick( you, examp ) ) {
        return;
    }
    you.assign_activity( harvest_activity_actor( get_map().get_abs( examp ), auto_forage ) );
}

void iexamine::harvest_ter( Character &you, const tripoint_bub_ms &examp )
{
    bool auto_forage = get_option<bool>( "AUTO_FEATURES" ) &&
                       ( get_option<std::string>( "AUTO_FORAGING" ) == "all" ||
                         get_option<std::string>( "AUTO_FORAGING" ) == "trees" );
    if( !auto_forage && !query_pick( you, examp ) ) {
        return;
    }
    you.assign_activity( harvest_activity_actor( get_map().get_abs( examp ), auto_forage ) );
}

/**
 * Only harvest a plant once per season.  Display message and call iexamine::none.
 */
void iexamine::harvested_plant( Character &you, const tripoint_bub_ms &examp )
{
    you.add_msg_if_player( m_info, _( "Nothing can be harvested from this plant in current season." ) );
    iexamine::none( you, examp );
}

void iexamine::flower_marloss( Character &you, const tripoint_bub_ms &examp )
{
    if( season_of_year( calendar::turn ) == WINTER ) {
        add_msg( m_info, _( "This flower is still alive, despite the harsh conditions…" ) );
    }
    map &here = get_map();
    if( can_drink_nectar( you ) ) {
        if( !query_yn( _( "You feel out of place as you explore the %s. Drink?" ),
                       here.furnname( examp ) ) ) {
            return;
        }
        you.mod_moves( -to_moves<int>
                       ( 30_seconds ) ); // Takes 30 seconds, more or less if faster/slower than 100 speed
        add_msg( m_bad, _( "This flower tastes very wrong…" ) );
        // If you can drink flowers, you're post-thresh and the Mycus does not want you.
        you.add_effect( effect_teleglow, 10_minutes );
    }
    if( !query_yn( _( "Pick %s?" ), here.furnname( examp ) ) ) {
        none( you, examp );
        return;
    }
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    here.furn_set( examp, furn_str_id::NULL_ID() );
    here.spawn_item( you.pos_bub(), itype_marloss_seed, 1, 3, calendar::turn );
    iexamine_helper::handle_harvest( you, itype_withered, false );
}

// Need to do this same stuff in iexamine::harvest but need to know if it completes
static bool fungus_helper( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    // Check if avatar here since this is called outside of the iexamine call stack by multi_farm_activity_actor via iexamine::harvest_plant
    if( you.is_avatar() && !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return false;
    }
    add_msg( _( "The %s crumbles into spores!" ), here.furnname( examp ) );
    fungal_effects().create_spores( examp, &you );
    here.furn_set( examp, furn_str_id::NULL_ID() );
    you.mod_moves( -to_moves<int>( 1_seconds ) * 0.5 );
    return true;
}

/**
 * Remove furniture. Add spore effect.
 */
void iexamine::fungus( Character &you, const tripoint_bub_ms &examp )
{
    fungus_helper( you, examp );
}

/**
 *  Make lists of unique seed types and names for the menu(no multiple hemp seeds etc)
 */
std::vector<seed_tuple> iexamine::get_seed_entries( const std::vector<item_location> &seed_inv )
{
    std::map<itype_id, int> seed_map;
    for( const item_location &seed : seed_inv ) {
        seed_map[seed->typeId()] += ( seed->charges > 0 ? seed->charges : 1 );
    }

    std::vector<seed_tuple> seed_entries;
    seed_entries.reserve( seed_map.size() );
    for( const auto &pr : seed_map ) {
        seed_entries.emplace_back(
            pr.first, item::nname( pr.first, pr.second ), pr.second );
    }

    // Sort by name
    std::sort( seed_entries.begin(), seed_entries.end(),
    []( const seed_tuple & l, const seed_tuple & r ) {
        return std::get<1>( l ).compare( std::get<1>( r ) ) < 0;
    } );

    return seed_entries;
}

/**
 *  Choose seed for planting
 */
int iexamine::query_seed( const std::vector<seed_tuple> &seed_entries )
{
    uilist smenu;

    smenu.text = _( "Use which seed?" );
    int count = 0;
    for( const auto &entry : seed_entries ) {
        const std::string &seed_name = std::get<1>( entry );
        int seed_count = std::get<2>( entry );

        std::string format = seed_count > 0 ? "%s (%d)" : "%s";

        smenu.addentry( count++, true, MENU_AUTOASSIGN, format.c_str(),
                        seed_name, seed_count );
    }

    smenu.query();

    if( smenu.ret >= 0 ) {
        return smenu.ret;
    } else {
        return seed_entries.size();
    }
}

/**
 *  Actual planting of selected seed
 */
void iexamine::plant_seed( Character &you, const tripoint_bub_ms &examp, const itype_id &seed_id )
{
    plant_seed_activity_actor actor( get_map().get_abs( examp ), seed_id, 30_seconds );
    you.assign_activity( actor );
}

/**
 * If it's warm enough, pick one of the player's seeds and plant it.
 */
void iexamine::dirtmound( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    /* ambient_light_at() not working?
    if (here.ambient_light_at(examp) < LIGHT_AMBIENT_LOW) {
        add_msg(m_info, _("It is too dark to plant anything now."));
        return;
    }*/
    std::vector<item_location> seed_inv = you.cache_get_items_with( "is_seed", &item::is_seed );
    if( seed_inv.empty() ) {
        add_msg( m_info, _( "You have no seeds to plant." ) );
        return;
    }
    if( !here.i_at( examp ).empty() ) {
        add_msg( _( "Something's lying there…" ) );
        return;
    }

    auto seed_entries = get_seed_entries( seed_inv );

    int seed_index = query_seed( seed_entries );

    // Did we cancel?
    if( seed_index < 0 || seed_index >= static_cast<int>( seed_entries.size() ) ) {
        add_msg( _( "You saved your seeds for later." ) );
        return;
    }
    const itype_id &seed_id = std::get<0>( seed_entries[seed_index] );

    ret_val<void>can_plant = warm_enough_to_plant( examp, seed_id );
    if( !can_plant.success() ) {
        you.add_msg_if_player( m_info, can_plant.c_str() );
        return;
    }

    if( !here.has_flag_ter_or_furn( seed_id->seed->required_terrain_flag, examp ) ) {
        add_msg( _( "This type of seed can not be planted in this location." ) );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    plant_seed( you, examp, seed_id );
}

/**
 * Items that appear when a generic plant is harvested. Seed @ref islot_seed.
 * @param type The seed type, must have a @ref itype::seed slot.
 * @param plant_count Number of fruits to generate. For charge-based items, this
 *     specifies multiples of the default charge.
 * @param seed_count Number of seeds to generate.
 * @param byproducts If true, byproducts (like straw, withered plants, see
 * @ref islot_seed::byproducts) are included.
 */
std::list<item> iexamine::get_harvest_items( const itype &type, const int plant_count,
        const int seed_count, const bool byproducts )
{
    std::list<item> result;
    if( !type.seed ) {
        return result;
    }
    const islot_seed &seed_data = *type.seed;
    // This is a temporary measure, itype should instead provide appropriate accessors
    // to expose data about the seed item to allow harvesting to function.
    const itype_id &seed_type = type.get_id();

    const auto add = [&]( const itype_id & id, const int count ) {
        item new_item( id, calendar::turn );
        if( count > 0 ) {
            result.insert( result.begin(), count, new_item );
        }
    };

    if( seed_data.spawn_seeds ) {
        add( seed_type, seed_count );
    }

    add( seed_data.fruit_id, plant_count );

    if( byproducts ) {
        for( const itype_id &b : seed_data.byproducts ) {
            add( b, 1 );
        }
    }

    return result;
}

// Cleaning up plants that have decayed and overgrown
void iexamine::clear_overgrown( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    if( !here.has_flag_furn( ter_furn_flag::TFLAG_GROWTH_OVERGROWN, examp ) ) {
        debugmsg( "clear_overgrown called on tile which is not an overgrown crop!" );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp, std::nullopt, true ) ) {
        return;
    }

    player_activity act( ACT_HARVEST, to_moves<int>( 60_seconds ) );
    you.assign_activity( act );
    here.i_clear( examp );
    here.furn_set( examp, here.furn( examp )->plant->base );
    you.add_msg_if_player( m_neutral,
                           _( "You pull up what's left of the planted crop and trample the rest." ) );
}

// Only harvest, used for autoforaging
void iexamine::harvest_plant_ex( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    // Can't use item_stack::only_item() since there might be fertilizer
    map_stack items = here.i_at( examp );
    const map_stack::iterator seed = std::find_if( items.begin(), items.end(), []( const item & it ) {
        return it.is_seed();
    } );

    if( seed == items.end() ) {
        debugmsg( "Missing seed for plant at %s", examp.to_string() );
        here.i_clear( examp );
        here.furn_set( examp, furn_str_id::NULL_ID() );
        return;
    }

    if( here.has_flag_furn( ter_furn_flag::TFLAG_GROWTH_HARVEST, examp ) ) {
        harvest_plant( you, examp, false );
    }
}

/**
 * Actual harvesting of selected plant
 */
void iexamine::harvest_plant( Character &you, const tripoint_bub_ms &examp, bool from_activity )
{
    map &here = get_map();
    // Can't use item_stack::only_item() since there might be fertilizer
    map_stack items = here.i_at( examp );
    const map_stack::iterator seed = std::find_if( items.begin(), items.end(), []( const item & it ) {
        return it.is_seed();
    } );

    if( seed == items.end() ) {
        debugmsg( "Missing seed for plant at %s", examp.to_string() );
        here.i_clear( examp );
        here.furn_set( examp, furn_str_id::NULL_ID() );
        return;
    }

    const itype_id &seedType = seed->typeId();
    if( seedType == itype_fungal_seeds ) {
        if( fungus_helper( you, examp ) ) {
            here.i_clear( examp );
        }
    } else if( seedType == itype_marloss_seed ) {
        if( fungus_helper( you, examp ) ) {
            here.i_clear( examp );
            if( you.has_trait( trait_M_DEPENDENT ) && ( you.get_kcal_percent() < 0.8f ||
                    you.get_thirst() > 300 ) ) {
                here.ter_set( examp, ter_t_marloss );
                add_msg( m_info,
                         _( "We have altered this unit's configuration to extract and provide local nutriment.  The Mycus provides." ) );
            } else if( you.has_trait( trait_M_DEFENDER ) || ( ( you.has_trait( trait_M_SPORES ) ||
                       you.has_trait( trait_M_FERTILE ) ) &&
                       one_in( 2 ) ) ) {
                g->place_critter_at( mon_fungal_blossom, examp );
                add_msg( m_info, _( "The seed blooms forth!  We have brought true beauty to this world." ) );
            } else if( you.has_trait( trait_THRESH_MYCUS ) || one_in( 4 ) ) {
                here.furn_set( examp, furn_f_flower_marloss );
                add_msg( m_info, _( "The seed blossoms rather rapidly…" ) );
            } else {
                here.furn_set( examp, furn_f_flower_fungal );
                add_msg( m_info, _( "The seed blossoms into a flower-looking fungus." ) );
            }
        }
    } else { // Generic seed, use the seed item data
        const temp_crafting_inventory &crafting_inv = you.crafting_inventory();
        if( seed->has_flag( flag_CUT_HARVEST ) && !crafting_inv.has_quality( qual_GRASS_CUT ) ) {
            you.add_msg_if_player( m_info, _( "You will need a grass-cutting tool to harvest this plant." ) );
            return;
        } else {
            // Check if NPC here since this is called outside of the iexamine call stack by multi_farm_activity_actor
            if( you.is_avatar() && !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            const itype &type = *seed->type;
            player_activity act( ACT_HARVEST, to_moves<int>( 60_seconds ) );
            you.assign_activity( act );
            here.i_clear( examp );

            int skillLevel = round( you.get_skill_level( skill_survival ) );
            ///\EFFECT_SURVIVAL increases number of plants harvested from a seed
            int plant_count = rng( skillLevel / 2, skillLevel );
            const auto &fp = here.furn( examp )->plant;
            plant_count *= fp->harvest_multiplier;
            plant_count = std::min( std::max( plant_count, 1 ), 12 );
            int seedCount = std::max( 1, rng( plant_count / 4, plant_count / 2 ) );
            for( item &i : get_harvest_items( type, plant_count, seedCount, true ) ) {
                if( from_activity ) {
                    i.set_var( "activity_var", you.name );
                    item_location loc = here.add_item_or_charges_ret_loc( you.pos_bub(), i );
                    if( loc ) {
                        you.may_activity_occupancy_after_end_items_loc.push_back( loc );
                    }
                } else {
                    here.add_item_or_charges( you.pos_bub(), i );
                }
            }
            here.furn_set( examp, furn_str_id( fp->base ) );
            you.add_msg_if_player( m_neutral, _( "You harvest the plant." ) );
        }
    }
}

ret_val<void> iexamine::can_fertilize( Character &you, const tripoint_bub_ms &tile,
                                       const itype_id &fertilizer )
{
    ret_val<void> fertilize_check = multi_farm_activity_actor::can_fertilize( you, tile );
    if( !fertilize_check.success() ) {
        return fertilize_check;
    }
    if( ( fertilizer->count_by_charges() && !you.has_charges( fertilizer, 1 ) ) ||
        !you.has_amount( fertilizer, 1 ) ) {
        return ret_val<void>::make_failure(
                   _( "Tried to fertilize with %s, but player doesn't have any." ),
                   fertilizer.c_str() );
    }

    return ret_val<void>::make_success();
}

void iexamine::fertilize_plant( Character &you, const tripoint_bub_ms &tile,
                                const itype_id &fertilizer )
{
    ret_val<void> can_fert = can_fertilize( you, tile, fertilizer );
    if( !can_fert.success() ) {
        debugmsg( can_fert.str() );
        return;
    }

    you.assign_activity( fertilize_plant_activity_actor( 10_seconds, tile, fertilizer ) );
}

itype_id iexamine::choose_fertilizer( Character &you, const std::string &pname,
                                      bool ask_player )
{
    std::optional<itype_id> fertilizer_selected = multi_farm_activity_actor::query_fertilizer( you );

    std::vector<item_location> f_inv = you.cache_get_items_with( flag_FERTILIZER );
    if( !fertilizer_selected ) {
        return itype_id();
    }

    if( ask_player && !query_yn( _( "Fertilize the %s?" ), pname ) ) {
        return itype_id();
    }

    return *fertilizer_selected;

}
void iexamine::aggie_plant( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    // Can't use item_stack::only_item() since there might be fertilizer
    map_stack items = here.i_at( examp );
    const map_stack::iterator seed = std::find_if( items.begin(), items.end(), []( const item & it ) {
        return it.is_seed();
    } );

    if( seed == items.end() ) {
        debugmsg( "Missing seed for plant at %s", examp.to_string() );
        here.i_clear( examp );
        here.furn_set( examp, furn_str_id::NULL_ID() );
        return;
    }

    const std::string pname = seed->get_plant_name();

    if( here.has_flag_furn( ter_furn_flag::TFLAG_GROWTH_HARVEST, examp ) &&
        query_yn( _( "Harvest the %s?" ), pname ) ) {
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }
        harvest_plant( you, examp, false );
    } else if( !here.has_flag_furn( ter_furn_flag::TFLAG_GROWTH_HARVEST, examp ) ) {
        if( here.i_at( examp ).size() > 1 ) {
            add_msg( m_info, _( "This %s has already been fertilized." ), pname );
            return;
        }
        itype_id fertilizer = choose_fertilizer( you, pname, true /*ask player for confirmation */ );

        if( !fertilizer.is_empty() ) {
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            fertilize_plant( you, examp, fertilizer );
        }
    }
}

static VisitResponse add_firestarter( item_location it,
                                      std::multimap<int, item_location> &firestarters,
                                      Character &you, const tripoint_bub_ms &examp )
{
    if( !it->has_flag( flag_FIRESTARTER ) || !it->has_flag( flag_FIRE ) ) {
        return VisitResponse::NEXT;
    }

    const use_function *usef = it->type->get_use( "firestarter" );
    if( usef != nullptr && usef->get_actor_ptr() != nullptr ) {
        return VisitResponse::NEXT;
    }

    const firestarter_actor *actor = dynamic_cast<const firestarter_actor *>( usef->get_actor_ptr() );
    if( actor->can_use( you, it, &get_map(), examp ).success() ) {
        firestarters.emplace( actor->moves_cost_fast, it );
    }

    return VisitResponse::NEXT;
}

static void pick_firestarter_and_fire( Character &you, const tripoint_bub_ms &examp,
                                       firestarter_actor::start_type st )
{
    map &here = get_map();
    std::string f_name = here.furnname( examp );

    if( !you.has_charges( itype_fire, 1 ) ) {
        add_msg( _( "This %s is ready to be fired, but you have no fire source." ), f_name );
        return;
    } else if( !query_yn( _( "Fire the %s?" ), f_name ) ) {
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    std::multimap<int, item_location> firestarters;

    you.visit_items( [&firestarters, &you, &examp]( const item_location & node ) {
        return add_firestarter( node, firestarters, you, examp );
    } );

    const bool has_bionic_firestarter = you.has_bionic( bio_lighter ) &&
                                        you.enough_power_for( bio_lighter );

    bool use_cbm = false;

    // Query to use a CBM over another firestarter only if the firestarters list isn't empty.
    if( has_bionic_firestarter && !firestarters.empty() ) {
        use_cbm = query_yn( _( "Use a CBM to start a fire" ) );
    } else if( has_bionic_firestarter ) {
        use_cbm = true;
    }

    // Try to start the smoking rack/kiln.
    if( !use_cbm ) {
        for( auto &firestarter : firestarters ) {
            item_location it = firestarter.second;
            const use_function *usef = it->type->get_use( "firestarter" );
            const firestarter_actor *actor = dynamic_cast<const firestarter_actor *>( usef->get_actor_ptr() );
            you.add_msg_if_player( _( "You attempt to start a fire with your %s…" ),
                                   it->tname() );
            const ret_val<void> can_use = actor->can_use( you, it, &get_map(), examp );
            if( can_use.success() ) {
                const int charges = actor->use( &you, it, &get_map(), examp ).value_or( 0 );
                you.use_charges( it->typeId(), charges );
                return;
            } else {
                you.add_msg_if_player( m_bad, can_use.str() );
            }
        }
    } else {
        you.mod_power_level( -bio_lighter->power_activate );
        you.mod_moves( -to_moves<int>( 1_seconds ) );
        firestarter_actor::resolve_firestarter_use( &you, &here, examp,
                st );
    }
}

// Highly modified fermenting vat functions
void iexamine::kiln_empty( Character &you, const tripoint_bub_ms &examp )
{
    if( !kiln_prep( you, examp ) ) {
        return;
    }

    pick_firestarter_and_fire( you, examp, firestarter_actor::start_type::KILN );
}

bool iexamine::kiln_prep( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &cur_kiln_type = here.furn( examp );
    if( cur_kiln_type != furn_f_kiln_empty && cur_kiln_type != furn_f_kiln_metal_empty &&
        cur_kiln_type != furn_f_kiln_portable_empty ) {
        debugmsg( "Examined furniture has action kiln_empty, but is of type %s",
                  cur_kiln_type.id().c_str() );
        return false;
    }

    static const std::set<material_id> kilnable{ material_wood, material_bone };
    bool fuel_present = false;
    map_stack items = here.i_at( examp );
    for( const item &i : items ) {
        if( i.typeId() == itype_charcoal ) {
            add_msg( _( "This kiln already contains charcoal." ) );
            add_msg( _( "Remove it before firing the kiln again." ) );
            return false;
        } else if( i.made_of_any( kilnable ) ) {
            fuel_present = true;
        } else {
            add_msg( m_bad, _( "This kiln contains %s, which can't be made into charcoal!" ), i.tname( 1,
                     false ) );
            return false;
        }
    }

    if( !fuel_present ) {
        add_msg( _( "This kiln is empty.  Fill it with wood or bone and try again." ) );
        return false;
    }

    return true;
}

bool iexamine::kiln_fire( Character &you, const tripoint_bub_ms &examp )
{
    if( !kiln_prep( you, examp ) ) {
        return false;
    }

    map &here = get_map();

    const furn_id &cur_kiln_type = here.furn( examp );
    furn_id next_kiln_type = furn_str_id::NULL_ID();
    if( cur_kiln_type == furn_f_kiln_empty ) {
        next_kiln_type = furn_f_kiln_full;
    } else if( cur_kiln_type == furn_f_kiln_metal_empty ) {
        next_kiln_type = furn_f_kiln_metal_full;
    } else if( cur_kiln_type == furn_f_kiln_portable_empty ) {
        next_kiln_type = furn_f_kiln_portable_full;
    }

    // https://energypedia.info/wiki/Charcoal_Production
    // charcoal has about 25% of the density of wood, and wood pyrolysis produces about 10-15% charcoal by weight for a stone kiln.
    // listed efficiency is for primitive or DIY production, industrial process in a metal kiln is more efficient at 20-25%
    // 100% efficient conversion would be 1kg wood = 0.25kg charcoal, 1:1 volume conversion
    // fabrication should help here as kiln design and how you stack the wood matter to a degree, though the impact is low overall
    // For a cruddy kiln (a pit with a rock chimney) assume 10-15% efficiency, depending on fabrication (40-60% wastage)
    // For a well made kiln (industrial-style metal kiln) assume 20-25% efficiency, depending on fabrication (0-20% wastage)
    ///\EFFECT_FABRICATION decreases loss when firing a kiln
    const float skill = you.get_skill_level( skill_fabrication );
    int loss = 0;
    // if the current kiln is a metal one, use a more efficient conversion rate otherwise default to assuming it is a rock pit kiln
    if( cur_kiln_type == furn_f_kiln_metal_empty ) {
        loss = 20 - 2 * skill;
    } else if( cur_kiln_type == furn_f_kiln_portable_empty ) {
        loss = 25 - 2 * skill;
    } else {
        loss = 60 - 2 * skill;
    }

    // Burn stuff that should get charred, leave out the rest
    map_stack items = here.i_at( examp );
    units::volume total_volume = 0_ml;
    for( const item &i : items ) {
        total_volume += i.volume();
    }

    const itype *char_type = item::find_type( itype_unfinished_charcoal );
    int char_charges = char_type->charges_per_volume( ( 100 - loss ) * total_volume / 100 );
    if( char_charges < 1 ) {
        add_msg( _( "The batch in this kiln is too small to yield any charcoal." ) );
        return false;
    }

    here.i_clear( examp );
    here.furn_set( examp, next_kiln_type );
    item result( itype_unfinished_charcoal, calendar::turn );
    result.charges = char_charges;
    here.add_item( examp, result );

    return true;
}

void iexamine::kiln_full( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    if( !g->examine_ter_furn_faction_anger_check( examp, std::nullopt, true ) ) {
        return;
    }
    furn_id cur_kiln_type = here.furn( examp );
    furn_id next_kiln_type = furn_str_id::NULL_ID();
    if( cur_kiln_type == furn_f_kiln_metal_full ) {
        next_kiln_type = furn_f_kiln_metal_empty;
    } else if( cur_kiln_type == furn_f_kiln_portable_full ) {
        next_kiln_type = furn_f_kiln_portable_empty;
    } else if( cur_kiln_type == furn_f_kiln_full ) {
        next_kiln_type = furn_f_kiln_empty;
    } else {
        debugmsg( "Examined furniture has action kiln_full, but is of type %s",
                  here.furn( examp ).id().c_str() );
        return;
    }
    map_stack items = here.i_at( examp );
    if( items.empty() ) {
        add_msg( _( "This kiln is empty…" ) );
        here.furn_set( examp, next_kiln_type );
        return;
    }
    const itype *char_type = item::find_type( itype_charcoal );
    add_msg( _( "There's a charcoal kiln there." ) );
    const time_duration firing_time =
        24_hours; // internet guides claim about one day for a fairly large pot
    const time_duration time_left = firing_time - items.only_item().age();
    if( time_left > 0_turns ) {
        int hours = to_hours<int>( time_left );
        int minutes = to_minutes<int>( time_left ) + 1;
        if( minutes > 60 ) {
            add_msg( n_gettext( "It will finish burning in about %d hour.",
                                "It will finish burning in about %d hours.",
                                hours ), hours );
        } else if( minutes > 30 ) {
            add_msg( _( "It will finish burning in less than an hour." ) );
        } else {
            add_msg( n_gettext( "It should take about %d minute to finish burning.",
                                "It should take about %d minutes to finish burning.",
                                minutes ), minutes );
        }
        return;
    }

    units::volume total_volume = 0_ml;
    // Burn stuff that should get charred, leave out the rest
    for( auto item_it = items.begin(); item_it != items.end(); ) {
        if( item_it->typeId() == itype_unfinished_charcoal || item_it->typeId() == itype_charcoal ) {
            total_volume += item_it->volume();
            item_it = items.erase( item_it );
        } else {
            ++item_it;
        }
    }

    item result( itype_charcoal, calendar::turn );
    result.charges = char_type->charges_per_volume( total_volume );
    here.add_item( examp, result );
    here.furn_set( examp, next_kiln_type );
    add_msg( _( "It has finished burning, yielding %d charcoal." ), result.charges );

}
//arc furnance start
void iexamine::arcfurnace_empty( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &cur_arcfurnace_type = here.furn( examp );
    furn_id next_arcfurnace_type = furn_str_id::NULL_ID();
    if( cur_arcfurnace_type == furn_f_arcfurnace_empty ) {
        next_arcfurnace_type = furn_f_arcfurnace_full;
    } else {
        debugmsg( "Examined furniture has action arcfurnace_empty, but is of type %s",
                  cur_arcfurnace_type.id().c_str() );
        return;
    }

    static const std::set<material_id> arcfurnaceable{ material_cac2powder };
    bool fuel_present = false;
    map_stack items = here.i_at( examp );
    for( const item &i : items ) {
        if( i.typeId() == itype_chem_carbide ) {
            add_msg( _( "This furnace already contains calcium carbide." ) );
            add_msg( _( "Remove it before activating the arc furnace again." ) );
            return;
        } else if( i.made_of_any( arcfurnaceable ) ) {
            fuel_present = true;
        } else {
            add_msg( m_bad, _( "This furnace contains %s, which can't be made into calcium carbide!" ),
                     i.tname( 1, false ) );
            return;
        }
    }

    if( !fuel_present ) {
        add_msg( _( "This furnace is empty.  Fill it with powdered coke and lime mix, and try again." ) );
        return;
    }

    ///\EFFECT_FABRICATION decreases loss when firing a furnace
    const float skill = you.get_skill_level( skill_fabrication );
    int loss = 60 - 2 *
               skill; // Inefficiency is still fine, coal and limestone is abundant

    // Burn stuff that should get charred, leave out the rest
    units::volume total_volume = 0_ml;
    for( const item &i : items ) {
        total_volume += i.volume();
    }

    const itype *char_type = item::find_type( itype_unfinished_cac2 );
    int char_charges = char_type->charges_per_volume( ( 100 - loss ) * total_volume / 100 );
    if( char_charges < 1 ) {
        add_msg( _( "The batch in this furnace is too small to yield usable calcium carbide." ) );
        return;
    }
    //arc furnaces require a huge amount of current, so 1 full storage battery would work as a stand in
    if( you.available_ups() < 1250_kJ ) {
        add_msg( _( "This furnace is ready to be turned on, but you lack a UPS with sufficient power." ) );
        return;
    } else {
        add_msg( _( "This furnace contains %s %s of material, and is ready to be turned on." ),
                 format_volume( total_volume ), volume_units_abbr() );
        if( !query_yn( _( "Turn on the furnace?" ) ) ) {
            return;
        }
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    you.consume_ups( 1250_kJ );
    here.i_clear( examp );
    here.furn_set( examp, next_arcfurnace_type );
    item result( itype_unfinished_cac2, calendar::turn );
    result.charges = char_charges;
    here.add_item( examp, result );
    add_msg( _( "You turn on the furnace." ) );
}

void iexamine::arcfurnace_full( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &cur_arcfurnace_type = here.furn( examp );
    furn_id next_arcfurnace_type = furn_str_id::NULL_ID();
    if( cur_arcfurnace_type == furn_f_arcfurnace_full ) {
        next_arcfurnace_type = furn_f_arcfurnace_empty;
    } else {
        debugmsg( "Examined furniture has action arcfurnace_full, but is of type %s",
                  cur_arcfurnace_type.id().c_str() );
        return;
    }

    map_stack items = here.i_at( examp );
    if( items.empty() ) {
        add_msg( _( "This furnace is empty…" ) );
        here.furn_set( examp, next_arcfurnace_type );
        return;
    }
    const itype *char_type = item::find_type( itype_chem_carbide );
    add_msg( _( "There's an arc furnace there." ) );
    const time_duration firing_time = 2_hours; // Arc furnaces work really fast in reality
    const time_duration time_left = firing_time - items.only_item().age();
    if( time_left > 0_turns ) {
        int hours = to_hours<int>( time_left );
        int minutes = to_minutes<int>( time_left ) + 1;
        if( minutes > 60 ) {
            add_msg( n_gettext( "It will finish burning in about %d hour.",
                                "It will finish burning in about %d hours.",
                                hours ), hours );
        } else if( minutes > 30 ) {
            add_msg( _( "It will finish burning in less than an hour." ) );
        } else {
            add_msg( n_gettext( "It should take about %d minute to finish burning.",
                                "It should take about %d minutes to finish burning.",
                                minutes ), minutes );
        }
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp, std::nullopt, true ) ) {
        return;
    }

    units::volume total_volume = 0_ml;
    // Burn stuff that should get charred, leave out the rest
    for( auto item_it = items.begin(); item_it != items.end(); ) {
        if( item_it->typeId() == itype_unfinished_cac2 || item_it->typeId() == itype_chem_carbide ) {
            total_volume += item_it->volume();
            item_it = items.erase( item_it );
        } else {
            ++item_it;
        }
    }

    item result( itype_chem_carbide, calendar::turn );
    result.charges = char_type->charges_per_volume( total_volume );
    here.add_item( examp, result );
    here.furn_set( examp, next_arcfurnace_type );
    add_msg( _( "It has finished burning, yielding %d calcium carbide." ), result.charges );
}
//arc furnace end

void iexamine::stook_empty( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &cur_stook_type = here.furn( examp );
    furn_id next_stook_type = furn_str_id::NULL_ID();
    if( cur_stook_type == furn_f_stook_empty ) {
        next_stook_type = furn_f_stook_full;
    } else {
        debugmsg( "Examined furniture has action stook_empty, but is of type %s",
                  cur_stook_type.id().c_str() );
        return;
    }

    bool grain_present = false;
    map_stack items = here.i_at( examp );
    for( const item &i : items ) {
        if( i.has_flag( flag_FRESH_GRAIN ) && !i.rotten() ) {
            grain_present = true;
        } else {
            add_msg( m_bad, _( "This pile contains %s, which can't be dried here!" ), i.tname( 1,
                     false ) );
            return;
        }
    }

    if( !grain_present ) {
        add_msg( _( "Place some fresh grain here and try again." ) );
        return;
    } else if( !here.is_outside( examp ) ) {
        add_msg( _( "The stook will need to be set up outside to dry." ) );
        return;
    } else {
        add_msg( _( "This pile contains grain that is ready to be left out for drying." ) );
        if( !query_yn( _( "Stand the grain up to dry?" ) ) ) {
            return;
        }
    }

    if( !g->examine_ter_furn_faction_anger_check( examp, std::nullopt, true ) ) {
        return;
    }

    here.furn_set( examp, next_stook_type );
    add_msg( _( "You set up the stook and leave it to dry." ) );
}

void iexamine::stook_full( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    if( !g->examine_ter_furn_faction_anger_check( examp, std::nullopt, true ) ) {
        return;
    }
    const furn_id &cur_stook_type = here.furn( examp );
    furn_id next_stook_type = furn_str_id::NULL_ID();
    if( cur_stook_type == furn_f_stook_full ) {
        next_stook_type = furn_str_id::NULL_ID();
    } else {
        debugmsg( "Examined furniture has action stook_full, but is of type %s",
                  cur_stook_type.id().c_str() );
        return;
    }
    map_stack items = here.i_at( examp );
    if( items.empty() ) {
        debugmsg( _( "Examined furniture is stook_full but doesn't contain any grain." ) );
        here.furn_set( examp, next_stook_type );
        return;
    }
    add_msg( _( "There's a grain stook there." ) );
    const item &clock = *items.begin();
    const time_duration drying_time = 336_hours;
    const time_duration time_left = drying_time - clock.age();

    if( time_left > 0_turns ) {
        add_msg( _( "The stook will finish drying in %s." ), to_string( time_left ) );
        return;
    }
    for( item &it : items ) {
        if( it.is_smokable() ) {
            item result( it.get_comestible()->smoking_result, it.birthday() );
            recipe rec;
            result.inherit_flags( it, rec );
            if( !result.has_flag( flag_NUTRIENT_OVERRIDE ) ) {
                // If the item has "cooks_like" it will be replaced by that item as a component.
                if( !it.get_comestible()->cooks_like.is_empty() ) {
                    // Set charges to 1 for stacking purposes.
                    it = item( it.get_comestible()->cooks_like, it.birthday(), 1 );
                }
                result.components.add( it );
            }
            add_msg( _( "You take down the stook as the drying process is now finished." ) );
            it = result;
        }
    }
    here.furn_set( examp, next_stook_type );
}

void iexamine::autoclave_empty( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &cur_autoclave_type = here.furn( examp );
    furn_id next_autoclave_type = furn_str_id::NULL_ID();
    if( cur_autoclave_type == furn_id( "f_autoclave" ) ) {
        next_autoclave_type = furn_id( "f_autoclave_full" );
    } else {
        debugmsg( "Examined furniture has action autoclave_empty, but is of type %s",
                  cur_autoclave_type.id().c_str() );
        return;
    }

    map_stack items = here.i_at( examp );
    bool cbms = std::all_of( items.begin(), items.end(), []( const item & i ) {
        return i.is_bionic();
    } );

    bool filthy_cbms = std::all_of( items.begin(), items.end(), []( const item & i ) {
        return i.is_bionic() && i.has_flag( flag_FILTHY );
    } );

    if( items.empty() ) {
        add_msg( _( "This autoclave is empty…" ) );
        return;
    }
    if( !cbms ) {
        add_msg( m_bad,
                 _( "You need to remove all non-CBM items from the autoclave to start the program." ) );
        return;
    }
    if( filthy_cbms ) {
        add_msg( m_bad,
                 _( "Some of those CBMs are filthy, you should wash them first for the sterilization process to work properly." ) );
        return;
    }
    requirement_data reqs = *requirement_data_autoclave;

    if( !reqs.can_make_with_inventory( &you, you.crafting_inventory(), is_crafting_component ) ) {
        popup( "%s", reqs.list_missing() );
        return;
    }

    if( query_yn( _( "Start the autoclave?" ) ) ) {
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }

        for( const auto &e : reqs.get_components() ) {
            you.consume_items( e, 1, is_crafting_component );
        }
        for( const auto &e : reqs.get_tools() ) {
            you.consume_tools( e );
        }
        you.invalidate_crafting_inventory();
        for( item &it : items ) {
            it.set_birthday( calendar::turn );
        }
        here.furn_set( examp, next_autoclave_type );
        add_msg( _( "You start the autoclave." ) );
    }
}

void iexamine::autoclave_full( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &cur_autoclave_type = here.furn( examp );
    furn_id next_autoclave_type = furn_str_id::NULL_ID();
    if( cur_autoclave_type == furn_id( "f_autoclave_full" ) ) {
        next_autoclave_type = furn_id( "f_autoclave" );
    } else {
        debugmsg( "Examined furniture has action autoclave_full, but is of type %s",
                  cur_autoclave_type.id().c_str() );
        return;
    }

    map_stack items = here.i_at( examp );
    bool cbms = std::all_of( items.begin(), items.end(), []( const item & i ) {
        return i.is_bionic();
    } );

    bool cbms_not_packed = std::all_of( items.begin(), items.end(), []( const item & i ) {
        return i.is_bionic() && i.has_flag( flag_NO_PACKED );
    } );

    if( items.empty() ) {
        add_msg( _( "This autoclave is empty…" ) );
        here.furn_set( examp, next_autoclave_type );
        return;
    }
    if( !cbms ) {
        add_msg( m_bad,
                 _( "ERROR Autoclave can't process non CBM items." ) );
        return;
    }
    add_msg( _( "The autoclave is running." ) );

    const item &clock = *items.begin();
    const time_duration Cycle_time = 90_minutes;
    const time_duration time_left = Cycle_time - clock.age();

    if( time_left > 0_turns ) {
        add_msg( _( "The cycle will be complete in %s." ), to_string( time_left ) );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    here.furn_set( examp, next_autoclave_type );
    for( item &it : items ) {
        if( !it.has_flag( flag_NO_PACKED ) ) {
            it.unset_flag( flag_NO_STERILE );
        }
    }
    add_msg( m_good, _( "The cycle is complete, the CBMs are now sterile." ) );

    if( cbms_not_packed ) {
        add_msg( m_info,
                 _( "CBMs in direct contact with the environment will almost immediately become contaminated." ) );
    }
    here.furn_set( examp, next_autoclave_type );
}

void iexamine::fireplace( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const bool already_on_fire = here.has_nearby_fire( examp, 0 );
    const bool furn_is_deployed = !here.furn( examp ).obj().deployed_item.is_empty();

    auto is_firequencher = []( const item & it ) {
        return it.damage_melee( damage_bash );
    };


    std::multimap<int, item_location> firestarters;
    // TODO: this doesn't work and needs fixing
    std::vector<item *> firequenchers = you.items_with( is_firequencher );

    you.visit_items( [&firestarters, &you, &examp]( const item_location & node ) {
        return add_firestarter( node, firestarters, you, examp );
    } );

    for( const tripoint_bub_ms &pos : closest_points_first( you.pos_bub(), PICKUP_RANGE ) ) {
        if( pos == examp ) {
            // stuff in the fireplace can't light or quench itself
            continue;
        }

        const std::optional<vpart_reference> ovp = here.veh_at( pos ).cargo();
        if( ovp.has_value() ) {
            vehicle_cursor veh_cursor( ovp->vehicle(), ovp->part_index() );
            veh_cursor.visit_items( [&firestarters, &you, &examp]( const item_location & node ) {
                return add_firestarter( node, firestarters, you, examp );
            } );
        }

        map_cursor m_cursor( examp );
        m_cursor.visit_items( [&firestarters, &you, &examp]( const item_location & node ) {
            return add_firestarter( node, firestarters, you, examp );
        } );


        // anything is fine, so only check if we got nothing yet
        if( firequenchers.empty() ) {
            for( item_location &it : here.items_with( pos, is_firequencher ) ) {
                firequenchers.push_back( &*it );
            }
        }
    }

    const bool has_firestarter = !firestarters.empty();
    const bool has_bionic_firestarter = you.has_bionic( bio_lighter ) &&
                                        you.enough_power_for( bio_lighter );

    uilist selection_menu;
    selection_menu.text = _( "Select an action" );
    if( here.has_items( examp ) ) {
        // Note: This is displayed regardless of whether "examine with pickup" was used
        selection_menu.addentry( 0, true, 'g', _( "Get items" ) );
    }
    if( !already_on_fire ) {
        selection_menu.addentry( 1, has_firestarter, 'f',
                                 has_firestarter ? _( "Start a fire" ) : _( "Start a fire… you'll need a fire source." ) );
        if( has_bionic_firestarter ) {
            selection_menu.addentry( 2, true, 'b', _( "Use a CBM to start a fire" ) );
        }
    } else if( !firequenchers.empty() ) {
        selection_menu.addentry( 4, true, 'e', _( "Extinguish fire" ) );
    } else {
        selection_menu.addentry( 4, false, 'e', _( "Extinguish fire (bashing item required)" ) );
    }
    if( furn_is_deployed ) {
        selection_menu.addentry( 3, true, 't', _( "Take down the %s" ), here.furnname( examp ) );
    }
    selection_menu.query();

    switch( selection_menu.ret ) {
        case 0:
            none( you, examp );
            g->pickup( examp );
            return;
        case 1: {
            for( auto &firestarter : firestarters ) {
                item_location it = firestarter.second;
                const use_function *usef = it->type->get_use( "firestarter" );
                const firestarter_actor *actor = dynamic_cast<const firestarter_actor *>( usef->get_actor_ptr() );
                you.add_msg_if_player( _( "You attempt to start a fire with your %s…" ), it->tname() );
                const ret_val<void> can_use = actor->can_use( you, it, &get_map(), examp );
                if( can_use.success() ) {
                    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                        return;
                    }
                    const int charges = actor->use( &you, it, &get_map(), examp ).value_or( 0 );
                    you.use_charges( it->typeId(), charges );
                    return;
                } else {
                    you.add_msg_if_player( m_bad, can_use.str() );
                }
            }
            you.add_msg_if_player( _( "You weren't able to start a fire." ) );
            return;
        }
        case 2: {
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            if( !here.get_field( examp, fd_fire ) && here.add_field( examp, fd_fire, 1 ) ) {
                you.mod_power_level( -bio_lighter->power_activate );
                you.mod_moves( -to_moves<int>( 1_seconds ) );
            } else {
                you.add_msg_if_player( m_info, _( "You can't light a fire there." ) );
            }
            return;
        }
        case 3: {
            if( already_on_fire ) {
                if( !query_yn( _( "Really take down the %s while it's on fire?" ), here.furnname( examp ) ) ) {
                    return;
                }
            }
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            you.add_msg_if_player( m_info, _( "You take down the %s." ),
                                   here.furnname( examp ) );
            const itype_id furn_item = here.furn( examp ).obj().deployed_item;
            here.add_item_or_charges( examp, item( furn_item, calendar::turn ) );
            here.furn_set( examp, furn_str_id::NULL_ID() );
            return;
        }
        case 4: {
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            here.remove_field( examp, fd_fire );
            you.mod_moves( -200 );
            you.add_msg_if_player( m_info, _( "With a few determined moves you put out the fire in the %s." ),
                                   here.furnname( examp ) );
            return;
        }
        default:
            none( you, examp );
            return;
    }
}

static void fvat_set_empty( const tripoint_bub_ms &pos )
{
    map &here = get_map();
    const furn_id &furn = here.furn( pos );
    if( furn == furn_f_fvat_wood_empty || furn == furn_f_fvat_wood_full ) {
        here.furn_set( pos, furn_f_fvat_wood_empty );
    } else {
        here.furn_set( pos, furn_f_fvat_empty );
    }
}

static void fvat_set_full( const tripoint_bub_ms &pos )
{
    map &here = get_map();
    const furn_id &furn = here.furn( pos );
    if( furn == furn_f_fvat_wood_empty || furn == furn_f_fvat_wood_full ) {
        here.furn_set( pos, furn_f_fvat_wood_full );
    } else {
        here.furn_set( pos, furn_f_fvat_full );
    }
}

void iexamine::fvat_empty( Character &you, const tripoint_bub_ms &examp )
{
    itype_id brew_type;
    std::string brew_nname;
    bool to_deposit = false;
    static const auto vat_volume = units::from_liter( 50 );
    bool vat_full = false;
    bool ferment = false;
    bool brew_present = false;
    int charges_on_ground = 0;
    map &here = get_map();
    map_stack items = here.i_at( examp );
    for( auto item_it = items.begin(); item_it != items.end(); ) {
        if( !item_it->is_brewable() || brew_present ) {
            // This isn't a brew or there was already another kind of brew inside,
            // so this has to be moved.
            items.insert( *item_it );
            // This will add items to a space near the vat, because it's flagged as NOITEM.
            item_it = items.erase( item_it );
        } else {
            ++item_it;
            brew_present = true;
        }
    }
    if( !brew_present ) {
        add_msg( _( "This keg is empty." ) );
        // TODO: Allow using brews from crafting inventory
        const auto b_inv = you.cache_get_items_with( "is_brewable", &item::is_brewable );
        if( b_inv.empty() ) {
            add_msg( m_info, _( "You have no brew to ferment." ) );
            return;
        }
        // Make lists of unique typeids and names for the menu
        // Code shamelessly stolen from the crop planting function!
        std::vector<itype_id> b_types;
        std::vector<std::string> b_names;
        for( const item_location &b : b_inv ) {
            if( std::find( b_types.begin(), b_types.end(), b->typeId() ) == b_types.end() ) {
                b_types.push_back( b->typeId() );
                b_names.push_back( item::nname( b->typeId() ) );
            }
        }
        // Choose brew from list
        int b_index = 0;
        if( b_types.size() > 1 ) {
            b_index = uilist( _( "Use which brew?" ), b_names );
        } else { //Only one brew type was in inventory, so it's automatically used
            if( !query_yn( _( "Set %s in the vat?" ), b_names[0] ) ) {
                b_index = -1;
            }
        }
        if( b_index < 0 ) {
            return;
        }
        to_deposit = true;
        brew_type = b_types[b_index];
        brew_nname = item::nname( brew_type );
    } else {
        item &brew = here.i_at( examp ).only_item();
        brew_type = brew.typeId();
        brew_nname = item::nname( brew_type );
        charges_on_ground = brew.charges;
        add_msg( _( "This keg contains %s (%d), %0.f%% full." ),
                 brew.tname(), brew.charges, brew.volume() * 100.0 / vat_volume );
        enum options { ADD_BREW, REMOVE_BREW, START_FERMENT };
        uilist selectmenu;
        selectmenu.text = _( "Select an action" );
        selectmenu.addentry( ADD_BREW, ( you.charges_of( brew_type ) > 0 ), MENU_AUTOASSIGN,
                             _( "Add more %s to the vat" ), brew_nname );
        selectmenu.addentry( REMOVE_BREW, brew.made_of( phase_id::LIQUID ), MENU_AUTOASSIGN,
                             _( "Remove %s from the vat" ), brew.tname() );
        selectmenu.addentry( START_FERMENT, true, MENU_AUTOASSIGN, _( "Start fermenting cycle" ) );
        selectmenu.query();
        switch( selectmenu.ret ) {
            case ADD_BREW: {
                to_deposit = true;
                break;
            }
            case REMOVE_BREW: {
                item_location loc( map_cursor( examp ), &*here.i_at( examp ).begin() );
                liquid_handler::handle_liquid( loc );
                return;
            }
            case START_FERMENT: {
                ferment = true;
                break;
            }
            default:
                add_msg( _( "Never mind." ) );
                return;
        }
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    if( to_deposit ) {
        item brew( brew_type, calendar::turn_zero );
        int charges_held = you.charges_of( brew_type );
        brew.charges = charges_on_ground;
        for( int i = 0; i < charges_held && !vat_full; i++ ) {
            you.use_charges( brew_type, 1 );
            brew.charges++;
            if( brew.volume() >= vat_volume ) {
                vat_full = true;
            }
        }
        add_msg( _( "Set %s in the vat." ), brew_nname );
        add_msg( _( "The keg now contains %s (%d), %0.f%% full." ),
                 brew.tname(), brew.charges, brew.volume() * 100.0 / vat_volume );
        here.i_clear( examp );
        //This is needed to bypass NOITEM
        here.add_item( examp, brew );
        you.mod_moves( -to_moves<int>( 20_seconds ) );
        if( !vat_full ) {
            ferment = query_yn( _( "Start fermenting cycle?" ) );
        }
    }
    if( vat_full || ferment ) {
        here.i_at( examp ).only_item().set_age( 0_turns );
        fvat_set_full( examp );
        if( vat_full ) {
            add_msg( _( "The vat is full, so you close the lid and start the fermenting cycle." ) );
        } else {
            add_msg( _( "You close the lid and start the fermenting cycle." ) );
        }
    }
}

void iexamine::fvat_full( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    map_stack items_here = here.i_at( examp );
    if( items_here.empty() ) {
        debugmsg( "fvat_full was empty!" );
        fvat_set_empty( examp );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    for( item &it : items_here ) {
        if( !it.made_of_from_type( phase_id::LIQUID ) ) {
            add_msg( _( "You remove %s from the vat." ), it.tname() );
            here.add_item_or_charges( you.pos_bub(), it );
            here.i_rem( examp, &it );
        }
    }

    if( items_here.empty() ) {
        fvat_set_empty( examp );
        return;
    }

    item &brew_i = *items_here.begin();
    // Does the vat contain unfermented brew, or already fermented booze?
    // TODO: Allow "recursive brewing" to continue without player having to check on it
    if( brew_i.is_brewable() ) {
        add_msg( _( "There's a vat of %s set to ferment there." ), brew_i.tname() );

        // TODO: change brew_time to return time_duration
        const time_duration brew_time = brew_i.brewing_time();
        const time_duration progress = brew_i.age();
        if( progress < brew_time ) {
            int hours = to_hours<int>( brew_time - progress );
            if( hours < 1 ) {
                add_msg( _( "It will finish brewing in less than an hour." ) );
            } else {
                add_msg( n_gettext( "It will finish brewing in about %d hour.",
                                    "It will finish brewing in about %d hours.",
                                    hours ), hours );
            }
            return;
        }

        if( query_yn( _( "Finish brewing?" ) ) ) {
            const std::map<std::pair<itype_id, std::string>, int> &results = brew_i.brewing_results();
            const int count = brew_i.count();
            const time_point birthday = brew_i.birthday();

            here.i_clear( examp );
            for( const std::pair<const std::pair<itype_id, std::string>, int> &result : results ) {
                int amount = result.second * count;
                const itype_id &item_type = result.first.first;
                // TODO: Different age based on settings
                item booze( item_type, birthday );
                booze.set_itype_variant( result.first.second );
                if( item_type->phase == phase_id::LIQUID ) {
                    booze.charges = amount;
                    here.add_item( examp, booze );
                    add_msg( _( "The %s is now ready for bottling." ), item_type->nname( amount ) );
                } else {
                    you.i_add_or_drop( booze, amount );
                    add_msg( _( "You remove the %s from the vat." ), item_type->nname( amount ) );
                }
            }

            you.mod_moves( -to_moves<int>( 5_seconds ) );
            you.practice( skill_cooking, std::min( to_minutes<int>( brew_time ) / 10, 100 ) );
        }

        if( here.i_at( examp ).empty() ) {
            fvat_set_empty( examp );
        }

        return;
    } else {
        add_msg( _( "There's a vat of fermented %s there." ), brew_i.tname() );
    }

    const std::string booze_name = brew_i.tname();
    item_location loc( map_cursor( examp ), &*items_here.begin() );
    if( liquid_handler::handle_liquid( loc ) && loc->charges == 0 ) {
        fvat_set_empty( examp );
        add_msg( _( "You squeeze the last drops of %s from the vat." ), booze_name );
    }
}

// Borrowed and modified fermenting vat functions
static void compost_set_empty( const tripoint_bub_ms &pos )
{
    map &here = get_map();
    const furn_id &furn = here.furn( pos );
    if( furn == furn_f_compost_empty || furn == furn_f_compost_full ) {
        here.furn_set( pos, furn_f_compost_empty );
    }
}

static void compost_set_full( const tripoint_bub_ms &pos )
{
    map &here = get_map();
    const furn_id &furn = here.furn( pos );
    if( furn == furn_f_compost_empty || furn == furn_f_compost_full ) {
        here.furn_set( pos, furn_f_compost_full );
    }
}

void iexamine::compost_empty( Character &you, const tripoint_bub_ms &examp )
{
    itype_id compost_type;
    std::string compost_nname;
    bool to_deposit = false;
    static const auto tank_volume = units::from_liter( 1000 );
    bool tank_full = false;
    bool ferment = false;
    bool compost_present = false;
    int charges_on_ground = 0;
    map &here = get_map();
    map_stack items = here.i_at( examp );
    for( auto item_it = items.begin(); item_it != items.end(); ) {
        if( !item_it->is_compostable() || compost_present ) {
            // This isn't a biomass or there was already another kind of biomass inside,
            // so this has to be moved.
            items.insert( *item_it );
            // This will add items to a space near the tank, because it's flagged as NOITEM.
            item_it = items.erase( item_it );
        } else {
            ++item_it;
            compost_present = true;
        }
    }
    if( !compost_present ) {
        add_msg( _( "This tank is empty." ) );
        // TODO: Allow using biomass from crafting inventory
        const auto b_inv = you.cache_get_items_with( "is_compostable", &item::is_compostable );
        if( b_inv.empty() ) {
            add_msg( m_info, _( "You have nothing that could be used as biomass to ferment." ) );
            return;
        }
        // Make lists of unique typeids and names for the menu
        // Code shamelessly stolen from the crop planting function!
        std::vector<itype_id> b_types;
        std::vector<std::string> b_names;
        for( const item_location &b : b_inv ) {
            if( std::find( b_types.begin(), b_types.end(), b->typeId() ) == b_types.end() ) {
                b_types.push_back( b->typeId() );
                b_names.push_back( item::nname( b->typeId() ) );
            }
        }
        // Choose biomass from list
        int b_index = 0;
        if( b_types.size() > 1 ) {
            b_index = uilist( _( "What do you want to use as biomass?" ), b_names );
        } else { //Only one biomass type was in inventory, so it's automatically used
            if( !query_yn( _( "Set %s in the tank?" ), b_names[0] ) ) {
                b_index = -1;
            }
        }
        if( b_index < 0 ) {
            return;
        }
        to_deposit = true;
        compost_type = b_types[b_index];
        compost_nname = item::nname( compost_type );
    } else {
        item &compost = here.i_at( examp ).only_item();
        compost_type = compost.typeId();
        compost_nname = item::nname( compost_type );
        charges_on_ground = compost.charges;
        add_msg( _( "This tank contains %s (%d), %0.f%% full." ),
                 compost.tname(), compost.charges, compost.volume() * 100.0 / tank_volume );
        enum options { ADD_COMPOST, REMOVE_COMPOST, START_FERMENT };
        uilist selectmenu;
        selectmenu.text = _( "Select an action" );
        selectmenu.addentry( ADD_COMPOST, ( you.charges_of( compost_type ) > 0 ), MENU_AUTOASSIGN,
                             _( "Add more %s to the tank" ), compost_nname );
        selectmenu.addentry( REMOVE_COMPOST, compost.made_of( phase_id::LIQUID ), MENU_AUTOASSIGN,
                             _( "Remove %s from the tank" ), compost.tname() );
        selectmenu.addentry( START_FERMENT, true, MENU_AUTOASSIGN, _( "Start anaerobic digestion" ) );
        selectmenu.query();
        switch( selectmenu.ret ) {
            case ADD_COMPOST: {
                to_deposit = true;
                break;
            }
            case REMOVE_COMPOST: {
                item_location loc( map_cursor( examp ), &*here.i_at( examp ).begin() );
                liquid_handler::handle_liquid( loc );
                return;
            }
            case START_FERMENT: {
                ferment = true;
                break;
            }
            default:
                add_msg( _( "Never mind." ) );
                return;
        }
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    if( to_deposit ) {
        item compost( compost_type, calendar::turn_zero );
        int charges_held = you.charges_of( compost_type );
        compost.charges = charges_on_ground;
        for( int i = 0; i < charges_held && !tank_full; i++ ) {
            you.use_charges( compost_type, 1 );
            compost.charges++;
            if( compost.volume() >= tank_volume ) {
                tank_full = true;
            }
        }
        add_msg( _( "Set %s in the tank." ), compost_nname );
        add_msg( _( "The tank now contains %s (%d), %0.f%% full." ),
                 compost.tname(), compost.charges, compost.volume() * 100.0 / tank_volume );
        here.i_clear( examp );
        //This is needed to bypass NOITEM
        here.add_item( examp, compost );
        you.mod_moves( -to_moves<int>( 20_seconds ) );
        if( !tank_full ) {
            ferment = query_yn( _( "Start anaerobic digestion?" ) );
        }
    }
    if( tank_full || ferment ) {
        here.i_at( examp ).only_item().set_age( 0_turns );
        compost_set_full( examp );
        if( tank_full ) {
            add_msg( _( "The tank is full, so you close the lid and start anaerobic digestion." ) );
        } else {
            add_msg( _( "You close the lid and start anaerobic digestion." ) );
        }
        // Set timer for biogas production
        map &here = get_map();
        map_stack items_here = here.i_at( examp );
        item &ferm = *items_here.end();
        ferm.set_birthday( calendar::turn );
    }
}

void iexamine::compost_full( Character &you, const tripoint_bub_ms &examp )
{
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    map &here = get_map();
    map_stack items_here = here.i_at( examp );
    if( items_here.empty() ) {
        debugmsg( "biomass_full was empty!" );
        compost_set_empty( examp );
        return;
    }

    for( item &it : items_here ) {
        if( !it.made_of_from_type( phase_id::LIQUID ) ) {
            add_msg( _( "You remove %s from the tank." ), it.tname() );
            here.add_item_or_charges( you.pos_bub(), it );
            here.i_rem( examp, &it );
        }
    }

    if( items_here.empty() ) {
        compost_set_empty( examp );
        return;
    }

    item &compost_i = *items_here.begin();
    item &ferm = *items_here.end();
    const time_duration last_open_time = ferm.age();
    int fermented_days =  to_days<int>( last_open_time );
    // Biogas generating process starts after one month.
    int gas_gatherable =  fermented_days < 30 ? fermented_days : fermented_days - 30 ;
    int max_gas_gatherable = gas_gatherable < 5 ? gas_gatherable : 5 ;
    // Does the tank contain unfermented biomass, or already fermented liquid?
    if( compost_i.is_compostable() ) {
        add_msg( _( "There's a tank of %s set to ferment there." ), compost_i.tname() );

        // TODO: change compost_time to return time_duration
        const time_duration compost_time = compost_i.composting_time();
        const time_duration progress = compost_i.age();
        if( progress < compost_time ) {
            int hours = to_hours<int>( compost_time - progress );
            int days = to_days<int>( compost_time - progress );
            if( hours < 1 ) {
                add_msg( _( "It will finish fermenting in less than an hour." ) );
            } else if( days < 1 ) {
                add_msg( n_gettext( "It will finish fermenting in about %d hour.",
                                    "It will finish fermenting in about %d hours.",
                                    hours ), hours );
            } else {
                add_msg( n_gettext( "It will finish fermenting in about %d day.",
                                    "It will finish fermenting in about %d days.",
                                    days ), days );
            }
            if( to_days<int>( progress ) >= 30 && gas_gatherable >= 1 ) {
                if( query_yn( _( "Gather biogas?  Can't stop once releasing started." ) ) ) {
                    const std::map<std::pair<itype_id, std::string>, int> &results = compost_i.composting_results();
                    const int count = compost_i.count();
                    const time_point gas_birthday = compost_i.birthday();
                    if( !max_gas_gatherable ) {
                        add_msg( _( "No biogas gathered." ) );
                    } else {
                        for( const std::pair<const std::pair<itype_id, std::string>, int> &result : results ) {

                            item biogas( result.first.first, gas_birthday );
                            biogas.set_itype_variant( result.first.second );
                            // 40 L biogas for 1 KG of biomass over the whole anaerobic digestion process.
                            // 1 unit of biomass(0.5 KG) for 80 units(0.25 L for each unit) of biogas.
                            int gas_amount = count * max_gas_gatherable * 80 / 30;
                            if( result.first.first->phase == phase_id::GAS ) {
                                if( !you.can_pickVolume_partial( biogas ) ) {
                                    add_msg( _( "You released some biogas from the tank." ) );
                                } else {
                                    biogas.charges = result.second;
                                    you.i_add_or_drop( biogas, gas_amount );
                                    add_msg( _( "Gathered %s units of biogas." ), gas_amount );
                                }
                            }
                        }
                    }
                    add_msg( n_gettext( "Biogas generating process started for about %d day.",
                                        "Biogas generating process started for about %d days.",
                                        max_gas_gatherable ), max_gas_gatherable );
                    ferm.set_birthday( calendar::turn );
                }
            }
            return;
        }

        if( query_yn( _( "Finish fermenting?" ) ) ) {
            const std::map<std::pair<itype_id, std::string>, int> &results = compost_i.composting_results();
            const int count = compost_i.count();
            const time_point birthday = compost_i.birthday();

            here.i_clear( examp );
            for( const std::pair<const std::pair<itype_id, std::string>, int> &result : results ) {
                int amount = result.second * count;
                // TODO: Different age based on settings
                const itype_id &item_type = result.first.first;
                item compost( item_type, birthday );
                compost.set_itype_variant( result.first.second );
                if( item_type->phase == phase_id::LIQUID ) {
                    compost.charges = amount;
                    here.add_item( examp, compost );
                    add_msg( _( "The %s is now ready for use." ), item_type->nname( amount ) );
                } else if( item_type->phase == phase_id::GAS ) {
                    int gas_amount = count * max_gas_gatherable * 80 / 30;
                    if( !gas_amount || !you.can_pickVolume_partial( compost ) ) {
                        add_msg( _( "You released some biogas from the tank." ) );
                    } else {
                        compost.charges = result.second;
                        you.i_add_or_drop( compost, gas_amount );
                        add_msg( _( "Gathered %s units of biogas." ), gas_amount );
                    }
                } else {
                    you.i_add_or_drop( compost, amount );
                    add_msg( _( "You removed the %s from the tank." ), item_type->nname( amount ) );
                }
            }

            you.mod_moves( -to_moves<int>( 5_seconds ) );
            you.practice( skill_chemistry, std::min( to_minutes<int>( compost_time ) / 10, 100 ) );
        }

        if( here.i_at( examp ).empty() ) {
            compost_set_empty( examp );
        }

        return;
    } else {
        add_msg( _( "There's a tank of %s there." ), compost_i.tname() );
    }

    const std::string compost_name = compost_i.tname();
    item_location loc( map_cursor( examp ), &*items_here.begin() );
    if( liquid_handler::handle_liquid( loc ) && loc->charges == 0 ) {
        compost_set_empty( examp );
        add_msg( _( "You squeeze the last drops of %s from the tank." ), compost_name );
    }
}

static units::volume get_keg_capacity( const tripoint_bub_ms &pos )
{
    const furn_t &furn = get_map().furn( pos ).obj();
    return furn.keg_capacity;
}

/**
 * Check whether there is a keg on the map that can be filled via @ref pour_into_keg.
 */
bool iexamine::has_keg( const tripoint_bub_ms &pos )
{
    return get_keg_capacity( pos ) > 0_ml;
}

static void displace_items_except_one_liquid( const tripoint_bub_ms &examp )
{
    map &here = get_map();
    // Temporarily replace the real furniture with a fake furniture with NOITEM
    const furn_id &previous_furn = here.furn( examp );
    here.furn_set( examp, furn_id( "f_no_item" ) );

    bool liquid_present = false;
    map_stack items = here.i_at( examp );
    for( map_stack::iterator it = items.begin(); it != items.end(); ) {
        if( !it->made_of_from_type( phase_id::LIQUID ) || liquid_present ) {
            // This isn't a liquid or there was already another kind of liquid inside,
            // so this has to be moved.
            // This will add items to a space near the vat, because it's flagged as NOITEM.
            items.insert( *it );
            it = items.erase( it );
        } else {
            ++it;
            liquid_present = true;
        }
    }

    // Replace the real furniture
    here.furn_set( examp, previous_furn );
}

void iexamine::keg( Character &you, const tripoint_bub_ms &examp )
{
    none( you, examp );
    map &here = get_map();
    const std::string keg_name = here.name( examp );
    const units::volume keg_cap = get_keg_capacity( examp );

    const bool has_container_with_liquid = map_cursor( tripoint_bub_ms( examp ) ).has_item_with( [](
    const item & it ) {
        return !it.is_container_empty() && it.can_unload();
    } );
    const bool liquid_present = map_cursor( tripoint_bub_ms( examp ) ).has_item_with( [](
    const item & it ) {
        return it.made_of_from_type( phase_id::LIQUID );
    } );

    if( !liquid_present || has_container_with_liquid ) {
        add_msg( m_info, _( "It is empty." ) );
        // Get list of all drinks
        auto drinks_inv = you.items_with( [&you]( const item & it ) {
            item *parent_item = you.find_parent( it );
            return it.made_of( phase_id::LIQUID ) && ( !parent_item || parent_item->can_unload() ) ;
        } );
        if( drinks_inv.empty() ) {
            add_msg( m_info, _( "You don't have any drinks to fill the %s with." ), keg_name );
            return;
        }
        // Make lists of unique drinks... about third time we do this, maybe we ought to make a function next time
        std::vector<itype_id> drink_types;
        std::vector<std::string> drink_names;
        std::vector<double> drink_rot;
        std::vector<time_point> drink_bday;
        for( item *&drink : drinks_inv ) {
            auto found_drink = std::find( drink_types.begin(), drink_types.end(), drink->typeId() );
            if( found_drink == drink_types.end() ) {
                drink_types.push_back( drink->typeId() );
                drink_names.push_back( item::nname( drink->typeId() ) );
                drink_rot.push_back( drink->get_relative_rot() );
                drink_bday.push_back( drink->birthday() );
            } else {
                auto rot_iter = std::next( drink_rot.begin(), std::distance( drink_types.begin(), found_drink ) );
                // Yep, worst rot wins.
                *rot_iter = std::max( *rot_iter, drink->get_relative_rot() );
            }
        }
        // Choose drink to store in keg from list
        int drink_index = 0;
        if( drink_types.size() > 1 ) {
            drink_index = uilist( _( "Store which drink?" ), drink_names );
            if( drink_index < 0 || static_cast<size_t>( drink_index ) >= drink_types.size() ) {
                drink_index = -1;
            }
        } else { //Only one drink type was in inventory, so it's automatically used
            if( !query_yn( _( "Fill the %1$s with %2$s?" ),
                           keg_name, drink_names[0].c_str() ) ) {
                drink_index = -1;
            }
        }
        if( drink_index < 0 ) {
            return;
        }

        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }

        // First empty the keg of foreign objects
        displace_items_except_one_liquid( examp );

        //Store liquid chosen in the keg
        itype_id drink_type = drink_types[ drink_index ];
        int charges_held = you.charges_of( drink_type );
        item drink( drink_type, drink_bday[ drink_index ] );
        drink.set_relative_rot( drink_rot[ drink_index ] );
        drink.charges = 0;
        bool keg_full = false;
        Character &player_character = get_player_character();
        for( int i = 0; i < charges_held && !keg_full; i++ ) {
            player_character.use_charges( drink.typeId(), 1 );
            drink.charges++;
            keg_full = drink.volume() >= keg_cap;
        }
        if( keg_full ) {
            add_msg( _( "You completely fill the %1$s with %2$s." ),
                     keg_name, item::nname( drink_type ) );
        } else {
            add_msg( _( "You fill the %1$s with %2$s." ),
                     keg_name, item::nname( drink_type ) );
        }
        you.mod_moves( -to_moves<int>( 10_seconds ) );
        here.i_clear( examp );
        here.add_item( examp, drink );
        return;
    } else {
        // First empty the keg of foreign objects
        displace_items_except_one_liquid( examp );

        map_stack items = here.i_at( examp );
        item &drink = items.only_item();
        const std::string drink_tname = drink.tname();
        const std::string drink_nname = item::nname( drink.typeId() );
        enum options {
            DISPENSE,
            HAVE_A_DRINK,
            REFILL,
        };
        uilist selectmenu;
        //~ $1 - furniture name, $2 - liquid name, $3 - liquid charges, $4 - liquid volume, $5 - liquid capacity
        selectmenu.text = string_format( _( "%1$s with %2$s (%3$d)    %4$s / %5$s" ),
                                         uppercase_first_letter( keg_name ), drink_tname, drink.charges,
                                         vol_to_string( drink.volume(), true, true ), vol_to_string( keg_cap, true, true ) );
        selectmenu.addentry( DISPENSE, drink.made_of( phase_id::LIQUID ), MENU_AUTOASSIGN,
                             _( "Dispense or dump %s" ), drink_tname );
        selectmenu.addentry( HAVE_A_DRINK, drink.is_food() && drink.made_of( phase_id::LIQUID ),
                             MENU_AUTOASSIGN, _( "Have a drink" ) );
        selectmenu.addentry( REFILL, true, MENU_AUTOASSIGN, _( "Refill" ) );
        selectmenu.query();

        switch( selectmenu.ret ) {
            case DISPENSE: {
                if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                    return;
                }
                item_location loc( map_cursor( examp ), &*items.begin() );
                liquid_handler::handle_liquid( loc );
                return;
            }
            case HAVE_A_DRINK:
                if( !you.can_consume_as_is( drink ) ) {
                    return; // They didn't actually drink
                }
                if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                    return;
                }
                you.assign_activity( consume_activity_actor( drink ) );
                drink.charges--;
                if( drink.charges == 0 ) {
                    add_msg( _( "You squeeze the last drops of %1$s from the %2$s." ),
                             drink_tname, keg_name );
                    here.i_clear( examp );
                }
                return;

            case REFILL: {
                if( drink.volume() >= keg_cap ) {
                    add_msg( _( "The %s is completely full." ), keg_name );
                    return;
                }
                int charges_held = you.charges_of( drink.typeId() );
                if( charges_held < 1 ) {
                    add_msg( m_info, _( "You don't have any %1$s to fill the %2$s with." ),
                             drink_nname, keg_name );
                    return;
                }
                item tmp( drink.typeId(), calendar::turn, charges_held );
                if( pour_into_keg( examp, tmp, false ) ) {
                    you.use_charges( drink.typeId(), charges_held - tmp.charges );
                    add_msg( _( "You fill the %1$s with %2$s." ), keg_name, drink_nname );
                    you.mod_moves( -to_moves<int>( 10_seconds ) );
                }
                return;
            }

            default:
                return;
        }
    }
}

/**
 * Pour liquid into a keg (furniture) on the map. The transferred charges (if any)
 * will be removed from the liquid item.
 * @return Whether any charges have been transferred at all.
 */
bool iexamine::pour_into_keg( const tripoint_bub_ms &pos, item &liquid, bool silent )
{
    const units::volume keg_cap = get_keg_capacity( pos );
    if( keg_cap <= 0_ml ) {
        return false;
    }
    map &here = get_map();
    const std::string keg_name = here.name( pos );

    map_stack stack = here.i_at( pos );
    if( stack.empty() ) {
        if( !g->examine_ter_furn_faction_anger_check( pos ) ) {
            return false;
        }
        here.add_item( pos, liquid );
        here.i_at( pos ).only_item().charges = 0; // Will be set later
    } else if( stack.only_item().typeId() != liquid.typeId() ) {
        add_msg( _( "The %s already contains some %s, you can't add a different liquid to it." ),
                 keg_name, item::nname( stack.only_item().typeId() ) );
        return false;
    }

    item &drink = stack.only_item();
    if( drink.volume() >= keg_cap ) {
        add_msg( _( "The %s is full." ), keg_name );
        return false;
    }
    if( !g->examine_ter_furn_faction_anger_check( pos ) ) {
        return false;
    }

    if( !silent ) {
        add_msg( _( "You pour %1$s into the %2$s." ), liquid.tname(), keg_name );
    }
    while( liquid.charges > 0 && drink.volume() < keg_cap ) {
        drink.charges++;
        liquid.charges--;
    }
    return true;
}

static bool pick_plant( Character &you, const tripoint_bub_ms &examp,
                        const itype_id &itemType, ter_id new_ter, bool seeds = false )
{
    map &here = get_map();
    bool auto_forage = get_option<bool>( "AUTO_FEATURES" ) &&
                       get_option<std::string>( "AUTO_FORAGING" ) != "off";
    if( you.is_avatar() && !auto_forage &&
        !query_yn( _( "Harvest the %s?" ), here.tername( examp ) ) ) {
        iexamine::none( you, examp );
        return false;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return false;
    }

    const float survival = you.get_skill_level( skill_survival );
    you.practice( skill_survival, 6 );

    int plantBase = rng( 2, 5 );
    ///\EFFECT_SURVIVAL increases number of plants harvested
    int plantCount = rng( plantBase, round( plantBase + survival / 2 ) );
    plantCount = std::min( plantCount, 12 );

    here.spawn_item( you.pos_bub(), itemType, plantCount, 0, calendar::turn );

    if( seeds ) {
        // FIXME: shouldn't derive seed type by string manipulation
        here.spawn_item( you.pos_bub(), itype_id( "seed_" + itemType.str() ), 1,
                         rng( plantCount / 4, plantCount / 2 ), calendar::turn );
    }

    here.ter_set( examp, new_ter );
    return true;
}

void iexamine::tree_hickory( Character &you, const tripoint_bub_ms &examp )
{
    bool auto_forage = get_option<bool>( "AUTO_FEATURES" ) &&
                       ( get_option<std::string>( "AUTO_FORAGING" ) == "all" ||
                         get_option<std::string>( "AUTO_FORAGING" ) == "trees" );

    bool faction_query_asked = false;
    bool digging_up = false;

    map &here = get_map();
    if( !auto_forage && you.is_avatar() && you.has_quality( qual_DIG ) &&
        query_yn( _( "Dig up %s?  This kills the tree!" ), here.tername( examp ) ) ) {
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }
        faction_query_asked = true;
        digging_up = true;
        /** @EFFECT_SURVIVAL increases hickory root number per tree */
        here.spawn_item( you.pos_bub(), itype_hickory_root, rng( 1,
                         round( 3 + you.get_skill_level( skill_survival ) ) ),
                         0,
                         calendar::turn );
        here.ter_set( examp, ter_t_tree_hickory_dead );
        /** @EFFECT_SURVIVAL speeds up hickory root digging */
        you.mod_moves( -to_moves<int>( 20_seconds ) / ( you.get_skill_level( skill_survival ) + 1 ) + 100 );
    }

    if( !auto_forage && !digging_up && you.is_avatar() ) {
        you.add_msg_if_player( _( "You could dig this tree up for roots…" ) );
    }

    if( !auto_forage && !query_pick( you, examp, faction_query_asked ) ) {
        return;
    }

    you.assign_activity( harvest_activity_actor( get_map().get_abs( examp ), auto_forage ) );
}

static item_location maple_tree_sap_container()
{
    const item maple_sap = item( itype_maple_sap, calendar::turn_zero );
    return g->inv_map_splice( [&]( const item & it ) {
        return it.get_remaining_capacity_for_liquid( maple_sap, true ) > 0;
    }, _( "Use which container to collect sap?" ), PICKUP_RANGE,
    _( "You don't have a container at hand." ) );
}

void iexamine::tree_maple( Character &you, const tripoint_bub_ms &examp )
{
    const temp_crafting_inventory &crafting_inv = you.crafting_inventory();
    if( !crafting_inv.has_quality( qual_DRILL ) ) {
        add_msg( m_info, _( "You need a tool to drill the crust to tap this maple tree." ) );
        return;
    }

    if( !crafting_inv.has_quality( qual_HAMMER ) ) {
        add_msg( m_info,
                 _( "You need a tool to hammer the spile into the crust to tap this maple tree." ) );
        return;
    }

    map &here = get_map();
    item_location spile_loc = g->inv_map_splice( [&here]( const item_location & it ) {
        return it->get_quality_nonrecursive( qual_TREE_TAP ) > 0 &&
               !( here.ter( it.pos_bub( here ) ) == ter_t_tree_maple_tapped );
    }, _( "Use which tapping tool?" ), PICKUP_RANGE, _( "You don't have a tapping tool at hand." ) );

    item *spile = spile_loc.get_item();
    if( !spile ) {
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    std::string spile_name = spile->tname();

    you.mod_moves( -to_moves<int>( 20_seconds ) );
    here.ter_set( examp, ter_t_tree_maple_tapped );
    here.add_item_or_charges( examp, *spile, false );
    spile_loc.remove_item();
    add_msg( m_info, _( "You drill the maple tree crust and tap a %s into the prepared hole." ),
             spile_name );

    item_location cont_loc = maple_tree_sap_container();

    item *container = cont_loc.get_item();
    if( container ) {
        here.add_item_or_charges( examp, *container, false );
        add_msg( m_info, _( "You hang the %s under the %s to collect sap." ), container->tname(),
                 spile_name );
        cont_loc.remove_item();
    } else {
        add_msg( m_info, _( "No container added.  The sap will just spill on the ground." ) );
    }
}

void iexamine::tree_maple_tapped( Character &you, const tripoint_bub_ms &examp )
{
    bool has_sap = false;
    item *container = nullptr;
    item *spile = nullptr;
    int charges = 0;

    const std::string maple_sap_name = item::nname( itype_maple_sap );

    map &here = get_map();
    const map_cursor cur( examp );
    map_stack items = here.i_at( examp );
    for( item &it : items ) {
        if( it.will_spill() || it.is_watertight_container() ) {
            container = &it;

            item_location( cur, container ).visit_items( [&charges, &has_sap]( const item_location & it ) {
                if( it->typeId() == itype_maple_sap ) {
                    has_sap = true;
                    charges = it->charges;
                    return VisitResponse::ABORT;
                }
                return VisitResponse::NEXT;
            } );
        }
        if( it.get_quality_nonrecursive( qual_TREE_TAP ) > 0 ) {
            spile = &it;
        }
    }

    if( !spile ) {
        return;
    }

    enum options {
        REMOVE_TAP,
        ADD_CONTAINER,
        HARVEST_SAP,
        REMOVE_CONTAINER,
    };
    uilist selectmenu;
    selectmenu.addentry( REMOVE_TAP, true, MENU_AUTOASSIGN, _( "Remove tap" ) );
    selectmenu.addentry( ADD_CONTAINER, !container, MENU_AUTOASSIGN,
                         _( "Add a container to receive the %s" ), maple_sap_name );
    selectmenu.addentry( HARVEST_SAP, has_sap, MENU_AUTOASSIGN, _( "Harvest current %s (%d)" ),
                         maple_sap_name, charges );
    selectmenu.addentry( REMOVE_CONTAINER, container, MENU_AUTOASSIGN, _( "Remove container" ) );

    selectmenu.text = _( "Select an action" );
    selectmenu.query();

    switch( selectmenu.ret ) {
        case REMOVE_TAP: {
            if( !you.crafting_inventory().has_quality( qual_HAMMER ) ) {
                add_msg( m_info, _( "You need a hammering tool to remove the %s from the crust." ),
                         spile->tname() );
                return;
            }

            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }

            add_msg( _( "You remove the %s." ), spile->tname() );
            here.add_item_or_charges( you.pos_bub(), *spile );

            if( container ) {
                here.add_item_or_charges( you.pos_bub(), *container );
            }
            here.i_clear( examp );

            you.mod_moves( -to_moves<int>( 20_seconds ) );
            here.ter_set( examp, ter_t_tree_maple );

            return;
        }

        case ADD_CONTAINER: {
            item_location cont_loc = maple_tree_sap_container();

            container = cont_loc.get_item();
            if( container ) {
                if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                    return;
                }

                here.add_item_or_charges( examp, *container, false );
                you.mod_moves( -you.item_handling_cost( *container ) );
                add_msg( m_info, _( "You hang the %s under the spile to collect sap." ), container->tname() );
                cont_loc.remove_item();
            } else {
                add_msg( m_info, _( "No container added.  The sap will just spill on the ground." ) );
            }

            return;
        }

        case HARVEST_SAP: {
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }

            item_location loc( map_cursor( examp ), container );
            liquid_handler::handle_all_liquids_from_container( loc, PICKUP_RANGE );
            return;
        }

        case REMOVE_CONTAINER: {
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }

            here.add_item_or_charges( you.pos_bub(), *container );
            you.mod_moves( -you.item_handling_cost( *container ) );
            here.i_rem( examp, container );
            return;
        }

        default:
            return;
    }
}

void iexamine::shrub_marloss( Character &you, const tripoint_bub_ms &examp )
{
    if( you.has_trait( trait_THRESH_MYCUS ) ) {
        pick_plant( you, examp, itype_mycus_fruit, ter_t_shrub_fungal );
    } else if( you.has_trait( trait_THRESH_MARLOSS ) ) {
        map &here = get_map();
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }
        here.spawn_item( you.pos_bub(), itype_mycus_fruit, 1, 0, calendar::turn );
        here.ter_set( examp, ter_t_fungus );
        add_msg( m_info, _( "The shrub offers up a fruit, then crumbles into a fungal bed." ) );
    } else {
        pick_plant( you, examp, itype_marloss_berry, ter_t_shrub_fungal );
    }
}

void iexamine::tree_marloss( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    if( you.has_trait( trait_THRESH_MYCUS ) ) {
        if( pick_plant( you, examp, itype_mycus_fruit, ter_t_tree_fungal ) ) {
            if( you.has_trait( trait_M_DEPENDENT ) && one_in( 3 ) ) {
                // Folks have a better shot at keeping fed.
                add_msg( m_info,
                         _( "We have located a particularly vital nutrient deposit underneath this location." ) );
                add_msg( m_good, _( "Additional nourishment is available." ) );
                here.ter_set( examp, ter_t_marloss_tree );
            }
        }
    } else if( you.has_trait( trait_THRESH_MARLOSS ) ) {
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }

        here.spawn_item( you.pos_bub(), itype_mycus_fruit, 1, 0, calendar::turn );
        here.ter_set( examp, ter_t_tree_fungal );
        add_msg( m_info, _( "The tree offers up a fruit, then shrivels into a fungal tree." ) );
    } else {
        pick_plant( you, examp, itype_marloss_berry, ter_t_tree_fungal );
    }
}

void iexamine::shrub_wildveggies( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    // Ask if there's something possibly more interesting than this shrub here.
    // NPCs skip the prompt - they already decided to forage via address_needs.
    if( !you.is_npc() &&
        ( !here.i_at( examp ).empty() ||
          here.veh_at( examp ) ||
          here.can_see_trap_at( examp, you ) ||
          get_creature_tracker().creature_at( examp ) != nullptr ) &&
        !query_yn( _( "Forage through %s?" ), here.tername( examp ) ) ) {
        none( you, examp );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    you.add_msg_if_player( _( "You forage through the %s." ), here.tername( examp ) );
    you.add_msg_if_npc( _( "<npcname> forages through the %s." ), here.tername( examp ) );
    ///\EFFECT_SURVIVAL speeds up foraging
    int move_cost = 100000 / ( 2 * you.get_skill_level( skill_survival ) + 5 );
    ///\EFFECT_PER randomly speeds up foraging
    move_cost /= rng( std::max( 4, you.get_per() ), 4 + you.get_per() * 2 );
    you.assign_activity( forage_activity_actor( move_cost ) );
    you.activity.placement = here.get_abs( examp );
    you.activity.auto_resume = true;
}

void trap::examine( const tripoint_bub_ms &examp ) const
{
    avatar &player_character = get_avatar();
    map &here = get_map();

    // If the player can't see the trap, they can't interact with it.
    if( !can_see( examp, player_character ) ) {
        return;
    }

    if( player_character.cant_do_mounted() ) {
        return;
    }

    if( can_not_be_disarmed() ) {
        add_msg( m_info, _( "That %s looks too dangerous to mess with.  Best leave it alone." ), name() );
        return;
    }

    // Some traps are not actual traps. Those should get a different query, no skill checks, and the option to grab it right away.
    // If there is a telepad and we are anchored, there is no risk involved in disarming it also.
    if( easy_take_down() || ( id == tr_telepad &&
                              player_character.worn_with_flag(
                                  flag_DIMENSIONAL_ANCHOR ) ) ) { // Separated so saying no doesn't trigger the other query.
        if( !query_yn( _( "There is a %s there.  Take down?" ), name() ) ) {
            return;
        }
        if( g->warn_player_maybe_anger_local_faction( ) ) {
            add_msg( _( "The %s is taken down." ), name() );
            on_disarmed( here, examp );
        }
        return;
    }

    if( query_yn( _( "There is a %s there.  Disarm?" ), name() ) ) {
        // Extra anger for taking down traps that should be there defending the faction
        if( !g->warn_player_maybe_anger_local_faction( true ) ) {
            return;
        }
        const float traps_skill_level = player_character.get_skill_level( skill_traps );
        const float traps_knowledge_level = player_character.get_knowledge_level( skill_traps );
        const float weighted_stat_average = ( 2.0f * player_character.get_per() + 3.0f *
                                              player_character.get_dex() +
                                              player_character.get_int() ) / 6.0f;
        int proficiency_effect = -2;
        // Without at least a basic traps proficiency, your skill level is effectively 2 levels lower.
        if( player_character.has_proficiency( proficiency_prof_traps ) ) {
            proficiency_effect = 0;
            // If you have the basic traps prof, negate the above penalty
        }
        if( player_character.has_proficiency( proficiency_prof_disarming ) ) {
            proficiency_effect = 4;
            // If you have the disarming proficiency, your skill level is effectively 4 levels higher.
        }
        if( player_character.has_proficiency( proficiency_prof_trapsetting ) ) {
            proficiency_effect += 1;
            // Knowing how to set traps does give you a small bonus to disarming them as well, regardless of your other bonuses.
        }
        const float mean_roll = ( ( traps_skill_level + traps_knowledge_level ) / 2 ) +
                                ( weighted_stat_average / 4.0f ) + proficiency_effect;

        int roll = std::round( normal_roll( mean_roll, 3 ) );

        add_msg_debug( debugmode::DF_IEXAMINE, "Rolled %i, mean_roll %g. difficulty %i.", roll,
                       mean_roll, difficulty );

        //Difficulty 0 traps should succeed regardless of proficiencies. (i.e caltrops and nailboards)
        if( roll >= difficulty || difficulty == 0 ) {
            add_msg( _( "You disarm the trap!" ) );
            on_disarmed( here, examp );
            if( difficulty > 1.25 * traps_skill_level ) { // failure might have set off trap
                player_character.practice( skill_traps, 1.5 * ( difficulty - traps_skill_level ) );
            }
        } else if( roll >= ( difficulty * .8 ) ) {
            add_msg( _( "You fail to disarm the trap." ) );
            if( difficulty > 1.25 * traps_skill_level ) {
                player_character.practice( skill_traps, 1.5 * ( difficulty - traps_skill_level ) );
            }
        } else {
            add_msg( m_bad, _( "You fail to disarm the trap, and you set it off!" ) );
            trigger( examp, player_character );
            if( difficulty - roll <= 6 ) {
                // Give xp for failing, but not if we failed terribly (in which
                // case the trap may not be disarmable).
                player_character.practice( skill_traps, 2 * difficulty );
            }
        }
        //Picking up bubble wrap continuously could powerlevel trap proficiencies, with no risk involved.
        if( difficulty != 0 ) {
            player_character.practice_proficiency( proficiency_prof_traps, 5_minutes );
            // Disarming a trap gives you a token bonus to learning to set them properly.
            player_character.practice_proficiency( proficiency_prof_trapsetting, 30_seconds );
            player_character.practice_proficiency( proficiency_prof_disarming, 5_minutes );
        }

        return;
    }
}

void iexamine::part_con( Character &you, tripoint_bub_ms const &examp )
{
    prompt_partial_construction( you, examp );
}

void iexamine::water_source( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    item water = here.liquid_from( examp );
    liquid_dest_opt liquid_target;
    liquid_handler::handle_liquid( water, liquid_target, nullptr, 0, &examp );
}

void iexamine::finite_water_source( Character &, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    map_stack items = here.i_at( examp );
    for( item &it : items ) {
        if( it.made_of( phase_id::LIQUID ) ) {
            item_location loc( map_cursor( examp ), &it );
            liquid_handler::handle_liquid( loc );
            break;
        }
    }
}

const itype *furn_t::crafting_pseudo_item_type() const
{
    if( crafting_pseudo_item.is_empty() ) {
        return nullptr;
    }
    return item::find_type( crafting_pseudo_item );
}

std::vector<const itype *> furn_t::crafting_ammo_item_types() const
{
    const itype *pseudo = crafting_pseudo_item_type();
    std::vector<const itype *> output;
    if( pseudo && pseudo->tool && !pseudo->tool->ammo_id.empty() ) {
        for( const ammotype &atype : pseudo->tool->ammo_id ) {
            const itype *itype = item::find_type( atype->default_ammotype() );
            if( itype != nullptr ) {
                output.push_back( itype );
            }
        }
    }
    return output;
}

static void reload_furniture( Character &you, const tripoint_bub_ms &examp, bool allow_unload )
{
    map &here = get_map();
    const furn_t &f = here.furn( examp ).obj();
    const itype *pseudo_type = f.crafting_pseudo_item_type();
    const std::vector<const itype *> ammo_list = f.crafting_ammo_item_types();
    bool use_ammotype = f.has_flag( ter_furn_flag::TFLAG_AMMOTYPE_RELOAD );
    auto can_be_reloaded = []( const std::vector<const itype *> &lst ) {
        for( const itype *atype : lst ) {
            if( atype != nullptr && atype->ammo ) {
                return true;
            }
        }
        return false;
    };
    if( pseudo_type == nullptr || !can_be_reloaded( ammo_list ) ) {
        add_msg( m_info, _( "This %s can not be reloaded!" ), f.name() );
        return;
    }
    const itype *ammo_loaded = nullptr;
    int amount_in_furn = 0;
    for( const itype *ammo : ammo_list ) {
        itype_id ammo_itypeID( ammo->get_id() );
        int amount_tmp = use_ammotype ?
                         count_charges_in_list( &ammo->ammo->type, here.i_at( examp ), ammo_itypeID ) :
                         count_charges_in_list( ammo, here.i_at( examp ) );
        if( amount_tmp > 0 ) {
            ammo_loaded = ammo;
            amount_in_furn = amount_tmp;
        }
        if( allow_unload && amount_tmp > 0 ) {
            if( you.query_yn( _( "The %1$s contains %2$d %3$s.  Unload?" ), f.name(), amount_in_furn,
                              ammo_itypeID->nname( amount_in_furn ) ) ) {

                if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                    return;
                }
                map_stack items = here.i_at( examp );
                for( map_stack::iterator itm = items.begin(); itm != items.end(); ) {
                    if( itm->typeId() == ammo_itypeID ) {
                        if( you.can_stash( *itm ) ) {
                            std::vector<item_location> target_items{ item_location( map_cursor( tripoint_bub_ms( examp ) ), &*itm ) };
                            you.assign_activity( pickup_activity_actor( target_items, { 0 }, you.pos_bub(), false ) );
                            return;
                        } else {
                            // get handling cost before the item reference is invalidated
                            const int handling_cost = -you.item_handling_cost( *itm );

                            add_msg( _( "You remove %1$s from the %2$s." ), itm->tname(), f.name() );
                            here.add_item_or_charges( you.pos_bub(), *itm );
                            itm = items.erase( itm );
                            you.mod_moves( handling_cost );
                            return;
                        }
                    } else {
                        itm++;
                    }
                }
            }
        }
    }
    if( ammo_loaded ) {
        const int max_amount_in_furn = item( pseudo_type ).ammo_capacity( ammo_loaded->ammo->type );
        if( amount_in_furn >= max_amount_in_furn ) {
            add_msg( m_info, _( "The %s is full, cannot reload." ), f.name() );
            return;
        }
    }
    item pseudo( pseudo_type );
    // maybe at some point we need a pseudo item_location or something
    // but for now this should at least work as intended
    item_location pseudo_loc( map_cursor( tripoint_bub_ms( examp ) ), &pseudo );

    // used to only allow one type of ammo, changed with move to inventory_selector
    // todo: use furniture name instead of pseudo item name
    item::reload_option opt = game_menus::inv::select_ammo( you, pseudo_loc );

    if( !opt ) {
        return;
    }

    if( ammo_loaded && opt.ammo->type != ammo_loaded ) {
        add_msg( m_info, _( "This %s is already loaded with %s!" ), f.name(), ammo_loaded->nname( 0 ) );
        return;
    }
    const int max_reload_amount = item( pseudo_type ).ammo_capacity(
                                      opt.ammo->ammo_type() ) - amount_in_furn;
    const itype *opt_type = opt.ammo->type;
    const int max_amount = std::min( opt.qty(), max_reload_amount );
    int amount = max_amount;
    query_int( amount, true, _( "Put how many of the %s into the %s?" ), opt_type->nname( max_amount ),
               f.name() );
    if( amount <= 0 || amount > max_amount ) {
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    auto place_item = [&here, &examp]( const item & it ) {
        for( item &e : here.i_at( examp ) ) {
            if( e.merge_charges( it ) ) {
                return;
            }
        }

        here.add_item( examp, it );
    };

    item moved( opt_type, opt.ammo.get_item()->birthday(), amount );
    place_item( moved );
    you.mod_moves( -you.item_handling_cost( moved ) );
    std::list<item>used;
    if( opt.ammo.get_item()->use_charges( opt.ammo, opt_type->get_id(), amount, used,
                                          opt.ammo.pos_bub( here ) ) ) {
        opt.ammo.remove_item();
    }

    const int amount_in_furn_after_placing = count_charges_in_list( opt_type,
            here.i_at( examp ) );
    //~ %1$s - furniture, %2$d - number, %3$s items.
    add_msg( _( "The %1$s contains %2$d %3$s." ), f.name(), amount_in_furn_after_placing,
             opt_type->nname( amount_in_furn_after_placing ) );

    add_msg( _( "You reload the %s." ), here.furnname( examp ) );

    you.invalidate_crafting_inventory();
}

void iexamine::reload_furniture( Character &you, const tripoint_bub_ms &examp )
{
    reload_furniture( you, examp, true );
}

void iexamine::curtains( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const bool closed_window_with_curtains = here.has_flag(
                ter_furn_flag::TFLAG_BARRICADABLE_WINDOW_CURTAINS,
                examp );
    if( here.is_outside( you.pos_bub() ) && ( here.has_flag( ter_furn_flag::TFLAG_WALL, examp ) ||
            closed_window_with_curtains ) ) {
        locked_object( you, examp );
        return;
    }

    const ter_id &ter = here.ter( examp );

    // Peek through the curtains, or tear them down.
    uilist window_menu;
    window_menu.text = _( "Do what with the curtains?" );
    window_menu.addentry( 0, ( !ter.obj().close &&
                               closed_window_with_curtains ), 'p', _( "Peek through the closed curtains." ) );
    window_menu.addentry( 1, true, 't', _( "Tear down the curtains." ) );
    window_menu.query();
    const int choice = window_menu.ret;

    if( choice == 0 ) {
        // Peek
        g->peek( examp );
        you.add_msg_if_player( _( "You carefully peek through the curtains." ) );
    } else if( choice == 1 ) {
        // Mr. Gorbachev, tear down those curtains!
        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
            return;
        }
        const ter_id &t = here.ter( examp );
        if( t->has_curtains() ) {
            here.ter_set( examp, t->curtain_transform );
        }

        here.spawn_item( you.pos_bub(), itype_nail, 1, 4, calendar::turn );
        here.spawn_item( you.pos_bub(), itype_sheet, 2, 0, calendar::turn );
        here.spawn_item( you.pos_bub(), itype_stick, 1, 0, calendar::turn );
        here.spawn_item( you.pos_bub(), itype_string_36, 1, 0, calendar::turn );
        you.mod_moves( -to_moves<int>( 10_seconds ) );
        you.add_msg_if_player( _( "You tear the curtains and curtain rod off the windowframe." ) );
    } else {
        you.add_msg_if_player( _( "Never mind." ) );
    }
}

void iexamine::sign( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    std::string existing_signage = here.get_signage( examp );
    bool previous_signage_exists = !existing_signage.empty();

    // Display existing message, or lack thereof.
    if( here.furn( examp )->has_flag( ter_furn_flag::TFLAG_SIGN_ALWAYS ) || previous_signage_exists ) {
        if( you.has_trait( trait_ILLITERATE ) ) {
            popup( _( "You're illiterate, and can't read the message on the sign." ) );
        } else if( previous_signage_exists ) {
            popup( existing_signage );
        } else {
            you.add_msg_if_player( m_neutral, _( "Nothing legible on the sign." ) );
        }

        // Allow chance to modify message.
        std::vector<tool_comp> tools;
        std::vector<const item *> filter = you.crafting_inventory().items_with( []( const item & it ) {
            return it.has_flag( flag_WRITE_MESSAGE ) && it.charges > 0;
        } );
        tools.reserve( filter.size() );
        for( const item *writing_item : filter ) {
            tools.emplace_back( writing_item->typeId(), 1 );
        }
        if( !tools.empty() ) {
            // Different messages if the sign already has writing associated with it.
            std::string query_message = previous_signage_exists ?
                                        _( "Overwrite the existing message on the sign?" ) :
                                        _( "Add a message to the sign?" );
            std::string ignore_message = _( "You leave the sign alone." );
            if( query_yn( query_message ) ) {
                string_input_popup_imgui write_popup( 50 );
                write_popup.set_label( _( "Write what?" ) );
                write_popup.set_identifier( "signage" );
                std::string signage = write_popup.query();

                if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                    return;
                }

                if( signage.empty() ) {
                    you.add_msg_if_player( m_neutral, ignore_message );
                } else {
                    std::string spray_painted_message = previous_signage_exists ?
                                                        _( "You overwrite the previous message on the sign with your graffiti." ) :
                                                        _( "You graffiti a message onto the sign." );
                    here.set_signage( examp, signage );
                    you.add_msg_if_player( m_info, spray_painted_message );
                    you.mod_moves( - 20 * signage.length() );
                    you.consume_tools( tools, 1 );
                }
            } else {
                you.add_msg_if_player( m_neutral, ignore_message );
            }
        }
    }
}

static int getNearPumpCount( const tripoint_bub_ms &p, fuel_station_fuel_type &fuel_type )
{
    int result = 0;
    map &here = get_map();
    for( const tripoint_bub_ms &tmp : here.points_in_radius( p, 12 ) ) {
        const ter_id &t = here.ter( tmp );
        if( t == ter_t_gas_pump || t == ter_t_gas_pump_a ) {
            result++;
            fuel_type = FUEL_TYPE_GASOLINE;
        } else if( t == ter_t_diesel_pump || t == ter_t_diesel_pump_a ) {
            result++;
            fuel_type = FUEL_TYPE_DIESEL;
        }
    }
    return result;
}

std::optional<tripoint_bub_ms> iexamine::getNearFilledGasTank( const tripoint_bub_ms &center,
        int &fuel_units,
        fuel_station_fuel_type &fuel_type )
{
    std::optional<tripoint_bub_ms> tank_loc;
    int distance = INT_MAX;
    fuel_units = 0;

    map &here = get_map();
    for( const tripoint_bub_ms &tmp : here.points_in_radius( center, SEEX * 2 ) ) {

        const furn_id &check_for_fuel_tank = here.furn( tmp );

        if( ( fuel_type == FUEL_TYPE_GASOLINE && check_for_fuel_tank != furn_f_gas_tank ) ||
            ( fuel_type == FUEL_TYPE_DIESEL && check_for_fuel_tank != furn_f_diesel_tank ) ) {
            continue;
        }

        const int new_distance = rl_dist( center, tmp );

        if( new_distance >= distance ) {
            continue;
        }
        if( !tank_loc ) {
            // Return a potentially empty tank, but only if we don't find a closer full one.
            tank_loc.emplace( tmp );
        }
        for( item &k : here.i_at( tmp ) ) {
            if( k.made_of( phase_id::LIQUID ) ) {
                distance = new_distance;
                tank_loc.emplace( tmp );
                fuel_units = k.charges;
                break;
            }
        }
    }
    return tank_loc;
}

static int getGasDiscountCardQuality( const item &it )
{
    for( const flag_id &tag : it.type->get_flags() ) {
        if( string_starts_with( tag->id.str(), "DISCOUNT_VALUE_" ) ) {
            ret_val<int> discount_value =
                try_parse_integer<int>( tag->id.str().substr( 15 ), false );
            if( discount_value.success() ) {
                return discount_value.value();
            } else {
                debugmsg( "Error parsing ammo DISCOUNT_VALUE_ suffix: %s", discount_value.str() );
            }
        }
    }
    return 0;
}

static int findBestGasDiscount( Character &you )
{
    int discount = 0;

    you.cache_visit_items_with( flag_GAS_DISCOUNT, [&discount]( const item_location & it ) {
        discount = std::max( discount, getGasDiscountCardQuality( *it ) );
    } );

    return discount;
}

static std::string str_to_illiterate_str( std::string s )
{
    if( !get_player_character().has_trait( trait_ILLITERATE ) ) {
        return s;
    } else {
        for( char &i : s ) {
            i = i + rng( 0, 5 ) - rng( 0, 5 );
            if( i < ' ' ) {
                // some control character, most likely not handled correctly be the print functions
                i = ' ';
            } else if( i == '%' ) {
                // avoid characters that trigger formatting in the various print functions
                i++;
            }
        }
        return s;
    }
}

static std::string getGasDiscountName( int discount )
{
    if( discount == 3 ) {
        return str_to_illiterate_str( _( "Platinum member" ) );
    } else if( discount == 2 ) {
        return str_to_illiterate_str( _( "Gold member" ) );
    } else if( discount == 1 ) {
        return str_to_illiterate_str( _( "Silver member" ) );
    } else {
        return str_to_illiterate_str( _( "Beloved customer" ) );
    }
}

static int getGasPricePerLiter( int discount )
{
    // Those prices are in cents
    static constexpr std::array<int, 4> prices = { 1400, 1320, 1200, 1000 };
    if( discount < 0 || discount > 3 ) {
        return prices[0];
    } else {
        return prices[discount];
    }
}

std::optional<tripoint_bub_ms> iexamine::getGasPumpByNumber( const tripoint_bub_ms &p, int number )
{
    int k = 0;
    map &here = get_map();
    for( const tripoint_bub_ms &tmp : here.points_in_radius( p, 12 ) ) {
        const ter_id &t = here.ter( tmp );
        if( ( t == ter_t_gas_pump || t == ter_t_gas_pump_a
              || t == ter_t_diesel_pump || t == ter_t_diesel_pump_a ) && number == k++ ) {
            return tmp;
        }
    }
    return std::nullopt;
}

bool iexamine::toPumpFuel( const tripoint_bub_ms &src, const tripoint_bub_ms &dst, int units )
{
    map &here = get_map();
    map_stack items = here.i_at( src );
    for( auto item_it = items.begin(); item_it != items.end(); ++item_it ) {
        if( item_it->made_of( phase_id::LIQUID ) ) {
            if( item_it->charges < units ) {
                return false;
            }

            item_it->charges -= units;

            item liq_d( item_it->type, calendar::turn, units );

            here.add_item_or_charges( dst, liq_d );

            if( item_it->charges < 1 ) {
                items.erase( item_it );
            }

            return true;
        }
    }

    return false;
}

static int fromPumpFuel( const tripoint_bub_ms &dst, const tripoint_bub_ms &src )
{
    map &here = get_map();
    map_stack items = here.i_at( src );
    for( auto item_it = items.begin(); item_it != items.end(); ++item_it ) {
        if( item_it->made_of( phase_id::LIQUID ) ) {
            // how much do we have in the pump?
            const int amount = item_it->charges;
            item liq_d( item_it->type, calendar::turn, amount );

            // add the charges to the destination
            const ter_id &backup_ter = here.ter( dst );
            const furn_id &backup_furn = here.furn( dst );
            here.ter_set( dst, ter_str_id::NULL_ID() );
            here.furn_set( dst, furn_str_id::NULL_ID() );
            here.add_item_or_charges( dst, liq_d );
            here.ter_set( dst, backup_ter );
            here.furn_set( dst, backup_furn );

            // remove the liquid from the pump
            items.erase( item_it );
            return amount;
        }
    }
    return -1;
}

static void turnOnSelectedPump( const tripoint_bub_ms &p, int number,
                                fuel_station_fuel_type &fuel_type )
{
    int k = 0;
    map &here = get_map();
    for( const tripoint_bub_ms &tmp : here.points_in_radius( p, 12 ) ) {
        const ter_id &t = here.ter( tmp );
        if( fuel_type == FUEL_TYPE_GASOLINE ) {
            if( t == ter_t_gas_pump || t == ter_t_gas_pump_a ) {
                if( number == k++ ) {
                    here.ter_set( tmp, ter_t_gas_pump_a );
                } else {
                    here.ter_set( tmp, ter_t_gas_pump );
                }
            }
        } else if( fuel_type == FUEL_TYPE_DIESEL ) {
            if( t == ter_t_diesel_pump || t == ter_t_diesel_pump_a ) {
                if( number == k++ ) {
                    here.ter_set( tmp, ter_t_diesel_pump_a );
                } else {
                    here.ter_set( tmp, ter_t_diesel_pump );
                }
            }
        }
    }
}

void iexamine::pay_gas( Character &you, const tripoint_bub_ms &examp )
{
    int choice = -1;
    const int buy_gas = 1;
    const int choose_pump = 2;
    const int hack = 3;
    const int refund = 4;

    if( you.has_trait( trait_ILLITERATE ) ) {
        popup( _( "You're illiterate, and can't read the screen." ) );
    }

    fuel_station_fuel_type fuelType = FUEL_TYPE_NONE;
    std::string fuelTypeStr;
    int pumpCount = getNearPumpCount( examp, fuelType );
    fuelTypeStr = fuelType == FUEL_TYPE_GASOLINE ? _( "gasoline" ) : fuelType == FUEL_TYPE_DIESEL ?
                  _( "diesel" ) : "";
    if( pumpCount == 0 ) {
        popup( str_to_illiterate_str( string_format( _( "Failure!  No %s pumps found!" ), fuelTypeStr ) ) );
        return;
    }

    int tankUnits;
    const std::optional<tripoint_bub_ms> pTank_ = getNearFilledGasTank( examp, tankUnits, fuelType );
    if( !pTank_ ) {
        popup( str_to_illiterate_str( string_format( _( "Failure!  No %s tank found!" ), fuelTypeStr ) ) );
        return;
    }
    const tripoint_bub_ms pTank = *pTank_;

    if( tankUnits == 0 ) {
        popup( str_to_illiterate_str(
                   string_format( _( "This station is out of %s.  We apologize for the inconvenience." ),
                                  fuelTypeStr ) ) );
        return;
    }

    if( uistate.ags_pay_gas_selected_pump + 1 > pumpCount ) {
        uistate.ags_pay_gas_selected_pump = 0;
    }

    int discount = findBestGasDiscount( you );
    std::string discountName = getGasDiscountName( discount );

    int pricePerUnit = getGasPricePerLiter( discount );

    uilist amenu;
    amenu.selected = 1;
    amenu.text = str_to_illiterate_str( _( "Welcome to AutoGas!" ) );
    amenu.addentry( 0, false, -1, str_to_illiterate_str( _( "What would you like to do?" ) ) );

    amenu.addentry( buy_gas, true, 'b', str_to_illiterate_str( string_format( _( "Buy %s." ),
                    fuelTypeStr ) ) );
    amenu.addentry( refund, true, 'r', str_to_illiterate_str( _( "Refund cash." ) ) );

    std::string gaspumpselected = str_to_illiterate_str( string_format( _( "Current %s pump: " ),
                                  fuelTypeStr ) + std::to_string( uistate.ags_pay_gas_selected_pump + 1 ) );
    amenu.addentry( 0, false, -1, gaspumpselected );
    amenu.addentry( choose_pump, true, 'p',
                    str_to_illiterate_str( string_format( _( "Choose a %s pump." ), fuelTypeStr ) ) );

    amenu.addentry( 0, false, -1, str_to_illiterate_str( _( "Your discount: " ) ) + discountName );
    amenu.addentry( 0, false, -1, string_format( str_to_illiterate_str(
                        _( "Your price per %s unit: " ) ), fuelTypeStr )
                    +
                    format_money( pricePerUnit ) );

    if( can_hack( you ) ) {
        amenu.addentry( hack, true, 'h', _( "Hack console." ) );
    }

    amenu.query();
    choice = amenu.ret;

    if( choose_pump == choice ) {
        uilist amenu;
        amenu.selected = uistate.ags_pay_gas_selected_pump;
        amenu.text = str_to_illiterate_str( string_format( _( "Please choose %s pump:" ), fuelTypeStr ) );

        std::vector<tripoint_bub_ms> pumps;
        for( int i = 0; i < pumpCount; i++ ) {
            amenu.addentry( i, true, -1,
                            str_to_illiterate_str( _( "Pump " ) ) + std::to_string( i + 1 ) );
            pumps.emplace_back( getGasPumpByNumber( examp, i ).value_or( examp ) );
        }
        pointmenu_cb callback( pumps );
        amenu.callback = &callback;
        amenu.query();
        choice = amenu.ret;

        if( choice < 0 ) {
            return;
        }

        uistate.ags_pay_gas_selected_pump = choice;

        turnOnSelectedPump( examp, uistate.ags_pay_gas_selected_pump, fuelType );

        return;

    }

    if( buy_gas == choice ) {
        int money = you.charges_of( itype_cash_card );

        if( money < pricePerUnit ) {
            popup( str_to_illiterate_str(
                       _( "Not enough money, please refill your cash card." ) ) ); //or ride on a solar car, ha ha ha
            return;
        }

        int maximum_liters = std::min( money / pricePerUnit, tankUnits / 1000 );

        int liters = maximum_liters;
        if( !query_int( liters, true, str_to_illiterate_str(
                            _( "How many liters of %s to buy?  Max: %d L." ) ).c_str(),
                        fuelTypeStr, maximum_liters ) || liters <= 0 ) {
            return;
        }
        clamp( liters, 0, maximum_liters );

        const std::optional<tripoint_bub_ms> pGasPump = getGasPumpByNumber( examp,
                uistate.ags_pay_gas_selected_pump );
        if( !pGasPump || !toPumpFuel( pTank, *pGasPump, liters * 1000 ) ) {
            return;
        }

        sounds::sound( you.pos_bub(), 6, sounds::sound_t::activity, _( "Glug Glug Glug" ), true, "tool",
                       "gaspump" );

        int cost = liters * pricePerUnit;
        money -= cost;
        you.use_charges( itype_cash_card, cost );

        add_msg( m_info, _( "Your cash cards now hold %s." ), format_money( money ) );
        you.mod_moves( -to_moves<int>( 5_seconds ) );
        return;
    }

    if( hack == choice ) {
        try_start_hacking( you, examp );
    }

    if( refund == choice ) {
        std::vector<item_location> cash_cards = you.cache_get_items_with( "is_cash_card",
                                                &item::is_cash_card );
        if( cash_cards.empty() ) {
            popup( _( "You do not have a cash card to refund money!" ) );
            return;
        }

        const std::optional<tripoint_bub_ms> pGasPump = getGasPumpByNumber( examp,
                uistate.ags_pay_gas_selected_pump );
        int amount_fuel = pGasPump ? fromPumpFuel( pTank, *pGasPump ) : -1;
        if( amount_fuel < 0 ) {
            popup( _( "Unable to refund, no fuel in pump." ) );
            return;
        }
        sounds::sound( you.pos_bub(), 6, sounds::sound_t::activity, _( "Glug Glug Glug" ), true, "tool",
                       "gaspump" );

        // getGasPricePerLiter( platinum_discount) min price to avoid exploit
        int amount_money = amount_fuel * getGasPricePerLiter( 3 ) / 1000.0f;
        std::sort( cash_cards.begin(), cash_cards.end(), []( item_location & l, const item_location & r ) {
            return l->ammo_remaining( ) > r->ammo_remaining( );
        } );
        for( item_location &cc : cash_cards ) {
            if( amount_money == 0 ) {
                break;
            }
            const int transfer = std::min( amount_money, cc->remaining_ammo_capacity() );
            cc->ammo_set( cc->ammo_default(), transfer + cc->ammo_remaining( ) );
            amount_money -= transfer;
        }
        if( amount_money ) {
            add_msg( m_info, _( "All cash cards at maximum capacity." ) );
            // all fuel already removed from pump, so remaining amount_money simply ignored
        }
        add_msg( m_info, _( "Your cash cards now hold %s." ),
                 format_money( you.charges_of( itype_cash_card ) ) );
        you.mod_moves( -to_moves<int>( 5_seconds ) );
        return;
    }
}

void iexamine::ledge( Character &you, const tripoint_bub_ms &examp )
{
    enum ledge_actions {
        ledge_peek_down = 1,
        ledge_jump_across,
        ledge_fall_down,
        ledge_examine_furniture_below,
        ledge_glide,
    };

    map &here = get_map();
    const tripoint_bub_ms pos = you.pos_bub( here );

    tripoint_bub_ms jump_target( pos.x() + 2 * sgn( examp.x() - pos.x() ),
                                 pos.y() + 2 * sgn( examp.y() - pos.y() ),
                                 pos.z() );
    bool jump_target_valid = !here.is_open_air( jump_target );
    point_rel_ms jd( examp.xy() - pos.xy() );
    int jump_direction = 0;

    if( jd.y() > 0 && jd.x() == 0 ) {
        jump_direction = 0; //south
    } else if( jd.y() > 0 && jd.x() < 0 ) {
        jump_direction = 1; //southwest
    } else if( jd.y() == 0 && jd.x() < 0 ) {
        jump_direction = 2; //west
    } else if( jd.y() < 0 && jd.x() < 0 ) {
        jump_direction = 3; //northwest
    } else if( jd.y() < 0 && jd.x() == 0 ) {
        jump_direction = 4; //north
    } else if( jd.y() < 0 && jd.x() > 0 ) {
        jump_direction = 5; //northeast
    } else if( jd.y() == 0 && jd.x() > 0 ) {
        jump_direction = 6; //east
    } else if( jd.y() > 0 && jd.x() > 0 ) {
        jump_direction = 7; //southeast
    }

    tripoint_bub_ms just_below = examp + tripoint::below;

    uilist cmenu;
    cmenu.text = _( "There is a ledge here.  What do you want to do?" );

    // NOTE this menu is merged with the climb down menu, manage keys carefully.
    cmenu.addentry( ledge_peek_down, true, 'p', _( "Peek down." ) );
    g->climb_down_menu_gen( examp, cmenu );
    if( here.has_flag_furn( "EXAMINE_FROM_ABOVE", just_below ) ) {
        cmenu.addentry( ledge_examine_furniture_below, true, 'e',
                        _( "Reach for the %s below." ), here.furn( just_below ).obj().name() );
    }
    cmenu.addentry( ledge_jump_across, jump_target_valid, 'j',
                    ( jump_target_valid ? _( "Jump across." ) : _( "Can't jump across (need a small gap)." ) ) );
    cmenu.addentry( ledge_fall_down, true, 'f', _( "Fall down." ) );
    if( you.has_flag( json_flag_GLIDE ) || you.has_flag( json_flag_WING_GLIDE ) ||
        you.has_bodypart_with_flag( json_flag_WING_ARMS ) ) {
        cmenu.addentry( ledge_glide, you.can_fly(), 'g',
                        ( you.can_fly() ? _( "Glide away." ) : _( "You can't glide in your current state" ) ) );
    }
    cmenu.query();


    creature_tracker &creatures = get_creature_tracker();
    if( g->climb_down_menu_pick( examp, cmenu.ret ) ) {
        // This branch means the player chose some option generated by the climb menu.
        return;
    }
    switch( cmenu.ret ) {
        case ledge_jump_across: {
            // If player is grabbed, trapped, or somehow otherwise movement-impeded, first try to break free
            if( !you.move_effects( false ) ) {
                you.mod_moves( -to_moves<int>( 1_seconds ) );
                return;
            }

            if( you.get_str() < 4 ) {
                add_msg( m_warning, _( "You are too weak to jump over an obstacle." ) );
            } else if( 100 * you.weight_carried() / you.weight_capacity() > 25 ) {
                add_msg( m_warning, _( "You are too burdened to jump over an obstacle." ) );
            } else if( !here.valid_move( examp, jump_target, false, true ) ) {
                add_msg( m_warning, _( "You cannot jump over an obstacle - something is blocking the way." ) );
            } else if( creatures.creature_at( jump_target ) ) {
                add_msg( m_warning, _( "You cannot jump over an obstacle - there is %s blocking the way." ),
                         creatures.creature_at( jump_target )->disp_name() );
            } else if( !jump_target_valid ) {
                add_msg( m_warning, _( "You are not going to jump over an obstacle only to fall down." ) );
            } else {
                add_msg( m_info, _( "You jump over an obstacle." ) );
                you.set_activity_level( BRISK_EXERCISE );
                g->place_player( jump_target );
            }
            break;
        }
        case ledge_peek_down: {
            // Peek
            tripoint_bub_ms where = examp;
            tripoint_bub_ms below = examp + tripoint::below;
            while( here.valid_move( where, below, false, true ) ) {
                where += tripoint::below;
                below += tripoint::below;
            }

            const int height = examp.z() - where.z();
            add_msg_debug( debugmode::DF_IEXAMINE, "Ledge height %d", height );
            if( height == 0 ) {
                you.add_msg_if_player( _( "You can't peek down there." ) );
                return;
            }

            g->peek( where );
            you.add_msg_if_player( _( "You peek over the ledge." ) );
            break;
        }
        case ledge_examine_furniture_below: {
            // Examine the furniture below.
            here.furn( just_below ).obj().examine( you, just_below );
            break;
        }
        case ledge_glide: {
            int glide_distance = 5;
            const weather_manager &weather = get_weather();
            add_msg( m_info, _( "You soar away from the ledge." ) );
            int angledifference = std::abs( weather.winddirection - jump_direction * 45 );
            // Handle cases where the difference wraps around due to compass directions
            angledifference = std::min( angledifference, 360 - angledifference );
            if( angledifference <= 45 && weather.windspeed >= 12 ) {
                add_msg( m_warning, _( "Your glide is aided by a tailwind." ) );
                glide_distance += 1;
            }
            // Check if the directions are greater than 135 degrees apart
            else if( angledifference >= 135 && weather.windspeed >= 12 ) {
                add_msg( m_warning, _( "Your glide is hindered by a headwind." ) );
                glide_distance -= 1;
            }
            if( jump_direction == 1 || jump_direction == 3 || jump_direction == 5 || jump_direction == 7 ) {
                glide_distance = std::round( 0.7 * glide_distance );
            }
            you.as_avatar()->grab( object_type::NONE );
            glide_activity_actor glide( &you, jump_direction, glide_distance );
            you.remove_effect( effect_bouldering );
            you.assign_activity( glide );
            you.add_effect( effect_gliding, 1_turns, true );
            you.setpos( here, examp );
            break;
        }
        case ledge_fall_down: {
            if( query_yn( _( "Climbing might be safer.  Really fall from the ledge?" ) ) ) {
                you.mod_moves( -to_moves<int>( 1_seconds ) );
                // If player is grabbed, trapped, or somehow otherwise movement-impeded, first try to break free
                if( !you.move_effects( false ) ) {
                    return;
                }
                // Step into open air, then fall...
                if( you.has_effect_with_flag( json_flag_LEVITATION ) ) {
                    you.add_effect( effect_slow_descent, 1_seconds, false );
                }
                you.setpos( here, examp );
                you.gravity_check();
            } else {
                // Just to highlight the trepidation
                popup( _( "You decided to step back from the ledge." ) );
            }
            break;
        }
        default:
            popup( _( "You decided to step back from the ledge." ) );
            break;
    }
}

static Character &player_on_couch( Character &you, const tripoint_bub_ms &autodoc_loc,
                                   Character &null_patient, bool &adjacent_couch, tripoint_bub_ms &couch_pos )
{
    map &here = get_map();
    for( const tripoint_bub_ms &couch_loc : here.points_in_radius( autodoc_loc, 1 ) ) {
        if( here.has_flag_furn( ter_furn_flag::TFLAG_AUTODOC_COUCH, couch_loc ) ) {
            adjacent_couch = true;
            couch_pos = couch_loc;
            if( you.pos_bub() == couch_loc ) {
                return you;
            }
            for( const npc *e : g->allies() ) {
                if( e->pos_bub() == couch_loc ) {
                    return  *g->critter_by_id<Character>( e->getID() );
                }
            }
        }
    }
    return null_patient;
}

static Character &operator_present( Character &you, const tripoint_bub_ms &autodoc_loc,
                                    Character &null_patient )
{
    map &here = get_map();
    for( const tripoint_bub_ms &loc : here.points_in_radius( autodoc_loc, 1 ) ) {
        if( !here.has_flag_furn( ter_furn_flag::TFLAG_AUTODOC_COUCH, loc ) ) {
            if( you.pos_bub() == loc ) {
                return you;
            }
            for( const npc *e : g->allies() ) {
                if( e->pos_bub() == loc ) {
                    return  *g->critter_by_id<Character>( e->getID() );
                }
            }
        }
    }
    return null_patient;
}

static item &cyborg_on_couch( const tripoint_bub_ms &couch_pos, item &null_cyborg )
{
    for( item &it : get_map().i_at( couch_pos ) ) {
        if( it.typeId() == itype_bot_broken_cyborg || it.typeId() == itype_bot_prototype_cyborg ) {
            return it;
        }
        if( it.typeId() == itype_corpse ) {
            if( it.get_mtype()->id == mon_broken_cyborg || it.get_mtype()->id == mon_prototype_cyborg ) {
                return it;
            }
        }
    }
    return null_cyborg;
}

static Character &best_installer( Character &you, Character &null_player, int difficulty )
{
    std::vector< std::pair<int, int>> ally_chances;
    ally_chances.reserve( g->allies().size() );
    for( size_t i = 0; i < g->allies().size() ; i ++ ) {
        std::pair<int, int> ally_skill;
        const npc *e = g->allies()[ i ];

        Character &ally = *g->critter_by_id<Character>( e->getID() );
        ally_skill.second = i;
        ally_skill.first = bionic_success_chance( true, -1, difficulty, ally );
        ally_chances.push_back( ally_skill );
    }
    std::sort( ally_chances.begin(), ally_chances.end(), [&]( const std::pair<int, int> &lhs,
    const std::pair<int, int> &rhs ) {
        return rhs.first < lhs.first;
    } );
    int player_cos = bionic_success_chance( true, -1, difficulty, you );
    avatar &player_character = get_avatar();
    for( size_t i = 0; i < g->allies().size() ; i ++ ) {
        if( ally_chances[ i ].first > player_cos ) {
            const npc *e = g->allies()[ ally_chances[ i ].second ];
            Character &ally = *g->critter_by_id<Character>( e->getID() );
            if( e->has_effect( effect_sleep ) ) {
                if( !player_character.query_yn(
                        //~ %1$s is the name of the ally
                        _( "<color_white>%1$s is asleep, but has a <color_green>%2$d<color_white> chance of success compared to your <color_red>%3$d<color_white> chance of success.  Continue with a higher risk of failure?</color>" ),
                        ally.disp_name(), ally_chances[i].first, player_cos ) ) {
                    return null_player;
                } else {
                    continue;
                }
            }
            //~ %1$s is the name of the ally
            add_msg( _( "%1$s will perform the operation with a %2$d chance of success." ), ally.disp_name(),
                     ally_chances[i].first );
            return ally;
        } else {
            break;
        }
    }

    return you;
}

template<typename ...Args>
static inline void popup_player_or_npc( Character &you, const char *player_mes, const char *npc_mes,
                                        Args &&... args )
{
    if( you.is_avatar() ) {
        popup( player_mes, std::forward<Args>( args )... );
    } else {
        popup( you.replace_with_npc_name( string_format( npc_mes, std::forward<Args>( args )... ) ) );
    }
}

void iexamine::autodoc( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    enum options {
        INSTALL_CBM,
        UNINSTALL_CBM,
        BONESETTING,
        TREAT_WOUNDS,
        RAD_AWAY,
        BLOOD_ANALYSIS,
    };

    bool adjacent_couch = false;
    static avatar null_player;
    tripoint_bub_ms couch_pos;
    Character &patient = player_on_couch( you, examp, null_player, adjacent_couch, couch_pos );
    Character &Operator = operator_present( you, examp, null_player );

    static item null_cyborg;
    item &cyborg = cyborg_on_couch( couch_pos, null_cyborg );

    if( !adjacent_couch ) {
        popup( _( "No connected couches found.  Operation impossible.  Exiting." ) );
        return;
    }
    if( &patient == &null_player ) {
        if( &cyborg != &null_cyborg ) {
            if( cyborg.typeId() == itype_corpse && !cyborg.active ) {
                popup( _( "Patient is dead.  Please remove corpse to proceed.  Exiting." ) );
                return;
            } else if( cyborg.typeId() == itype_bot_broken_cyborg ||
                       cyborg.typeId() == itype_corpse ) {
                popup( _( "ERROR Bionic Level Assessment: FULL CYBORG.  Autodoc Mk. XI can't operate.  Please move patient to appropriate facility.  Exiting." ) );
                return;
            }

            uilist cmenu;
            cmenu.text = _( "Autodoc Mk. XI.  Status: Online.  Please choose operation." );
            cmenu.addentry( 1, true, 'i', _( "Choose Compact Bionic Module to install." ) );
            cmenu.addentry( 2, true, 'u', _( "Choose installed bionic to uninstall." ) );
            cmenu.query();

            switch( cmenu.ret ) {
                case 1: {
                    popup( _( "ERROR NO SPACE AVAILABLE.  Operation impossible.  Exiting." ) );
                    break;
                }
                case 2: {
                    std::vector<std::string> choice_names;
                    choice_names.emplace_back( _( "Personality_Override" ) );
                    for( size_t i = 0; i < 6; i++ ) {
                        choice_names.emplace_back( _( "C0RR#PTED?D#TA" ) );
                    }
                    int choice_index = uilist( _( "Choose bionic to uninstall" ), choice_names );
                    if( choice_index == 0 ) {
                        //I think this is a dead branch right now but putting the check here just in case
                        //TODO Check for status of 'saving cyborgs' and possibly rip out this part
                        if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                            return;
                        }
                        g->save_cyborg( &cyborg, couch_pos, you );
                    } else {
                        popup( _( "UNKNOWN COMMAND.  Autodoc Mk. XI. Crashed." ) );
                        return;
                    }
                    break;
                }
                default:
                    return;
            }
            return;
        } else {
            popup( _( "No patient found located on the connected couches.  Operation impossible.  Exiting." ) );
            return;
        }
    } else if( patient.activity.id() == ACT_OPERATION ) {
        popup( _( "Operation underway.  Please wait until the end of the current procedure.  Estimated time remaining: %s." ),
               to_string( time_duration::from_moves( patient.activity.moves_left ) ) );
        you.add_msg_if_player( m_info, _( "The Autodoc is working on %s." ), patient.disp_name() );
        return;
    }

    const bool unsafe_usage = &Operator == &null_player || ( &Operator == &you && &patient == &you );
    std::string autodoc_header = _( "Autodoc Mk. XI.  Status: Online.  Please choose operation." );
    if( unsafe_usage ) {
        const std::string &warning_sign = colorize( " /", c_yellow ) + colorize( "!",
                                          c_red ) + colorize( "\\", c_yellow );
        const std::string &warning = warning_sign + colorize( _( " WARNING: Operator missing" ),
                                     c_red ) + warning_sign;
        autodoc_header = warning +
                         _( "\n Using the Autodoc without an operator can lead to <color_light_cyan>serious injuries</color> or <color_light_cyan>death</color>.\n By continuing with the operation you accept the risks and acknowledge that you will not take any legal actions against this facility in case of an accident. " );
    }

    std::vector<item> arm_splints;
    std::vector<item> leg_splints;

    for( const item &supplies : here.i_at( examp ) ) {
        if( supplies.typeId() == itype_arm_splint ) {
            arm_splints.push_back( supplies );
        }
        if( supplies.typeId() == itype_leg_splint ) {
            leg_splints.push_back( supplies );
        }
    }

    autodoc_header +=
        string_format(
            _( "\n\n<color_white>Internal supplies:</color>\n Arm splints: %d\n Leg splints: %d" ),
            arm_splints.size(), leg_splints.size() );

    uilist amenu;
    amenu.text = autodoc_header;
    amenu.addentry( INSTALL_CBM, true, 'i', _( "Choose Compact Bionic Module to install" ) );
    amenu.addentry( UNINSTALL_CBM, true, 'u', _( "Choose installed bionic to uninstall" ) );
    amenu.addentry( BONESETTING, true, 's', _( "Splint broken limbs" ) );
    amenu.addentry( TREAT_WOUNDS, true, 'w', _( "Treat wounds" ) );
    amenu.addentry( RAD_AWAY, true, 'r', _( "Check radiation level" ) );
    amenu.addentry( BLOOD_ANALYSIS, true, 'b', _( "Conduct blood analysis" ) );

    amenu.query();

    bool needs_anesthesia = true;
    std::vector<tool_comp> anesth_kit;

    if( patient.has_flag( json_flag_PAIN_IMMUNE ) || patient.has_bionic( bio_painkiller ) ||
        amenu.ret > 1 ) {
        needs_anesthesia = false;
    } else {
        const temp_crafting_inventory &crafting_inv = you.crafting_inventory();
        std::vector<const item *> a_filter = crafting_inv.items_with( []( const item & it ) {
            return it.get_quality( qual_ANESTHESIA ) > 0;
        } );
        for( const item *anesthesia_item : a_filter ) {
            if( anesthesia_item->ammo_remaining( ) >= 1 ) {
                anesth_kit.emplace_back( anesthesia_item->typeId(), 1 );
            }
        }
    }

    switch( amenu.ret ) {
        case INSTALL_CBM: {
            item_location bionic = game_menus::inv::install_bionic( you, you, patient );

            if( !bionic ) {
                return;
            }

            const itype *itemtype = bionic.get_item()->type;
            const std::string bionic_name = bionic.get_item()->typeId().c_str();

            Character &installer = best_installer( you, null_player, itemtype->bionic->difficulty );
            if( &installer == &null_player ) {
                return;
            }

            std::vector<item_comp> progs;
            bool has_install_program = false;

            std::vector<const item *> install_programs = you.crafting_inventory().items_with( [itemtype](
                        const item & it ) -> bool { return it.typeId() == itemtype->bionic->installation_data; } );

            if( !install_programs.empty() ) {
                has_install_program = true;
                progs.emplace_back( install_programs[0]->typeId(), 1 );
            }

            const int weight = units::to_kilogram( patient.bodyweight() ) / 10;
            const int surgery_duration = itemtype->bionic->difficulty * 2;
            const requirement_data req_anesth = *requirement_data_anesthetic *
                                                surgery_duration * weight;

            if( patient.can_install_bionics( ( *itemtype ), installer, true, has_install_program ? 10 : -1 ) ) {
                if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                    return;
                }
                const time_duration duration = itemtype->bionic->difficulty * 20_minutes;
                patient.introduce_into_anesthesia( duration, installer, needs_anesthesia );
                bionic.remove_item();
                if( needs_anesthesia ) {
                    for( const auto &e : req_anesth.get_components() ) {
                        you.consume_items( e, 1, is_crafting_component );
                    }
                    for( const auto &e : req_anesth.get_tools() ) {
                        you.consume_tools( e );
                    }
                    you.invalidate_crafting_inventory();
                }
                installer.mod_moves( -to_moves<int>( 1_minutes ) );

                patient.install_bionics( ( *itemtype ), installer, true, has_install_program ? 10 : -1 );

                if( has_install_program ) {
                    you.consume_items( progs );
                }
            }
            break;
        }

        case UNINSTALL_CBM: {
            const bionic_collection &installed_bionics = *patient.my_bionics;
            if( installed_bionics.empty() ) {
                popup_player_or_npc( patient, _( "You don't have any bionics installed." ),
                                     _( "<npcname> doesn't have any bionics installed." ) );
                return;
            }

            std::vector<bionic_id> bio_list;
            std::vector<std::string> bionic_names;
            std::vector<const bionic *> bionics;
            for( const bionic &bio : installed_bionics ) {
                if( item::type_is_defined( bio.info().itype() ) ) {
                    bio_list.emplace_back( bio.id );
                    bionic_names.emplace_back( bio.info().name.translated() );
                    bionics.push_back( &bio );
                }
            }
            int bionic_index = uilist( _( "Choose bionic to uninstall" ), bionic_names );
            if( bionic_index < 0 ) {
                return;
            }

            const bionic_id &bid = bio_list[bionic_index];
            const int difficulty =  bid->itype()->bionic->difficulty;
            const float volume_anesth = difficulty * 20 * 2; // 2ml/min

            Character &installer = best_installer( you, null_player, difficulty );
            if( &installer == &null_player ) {
                return;
            }

            if( patient.can_uninstall_bionic( *bionics[bionic_index], installer, true ) ) {
                if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                    return;
                }
                const time_duration duration = difficulty * 20_minutes;
                patient.introduce_into_anesthesia( duration, installer, needs_anesthesia );
                if( needs_anesthesia ) {
                    you.consume_tools( anesth_kit, volume_anesth );
                }
                installer.mod_moves( -to_moves<int>( 1_minutes ) );
                patient.uninstall_bionic( *bionics[bionic_index], installer, true );
            }
            break;
        }

        case BONESETTING: {
            if( arm_splints.empty() && leg_splints.empty() ) {
                popup( _( "Internal supply of splints exhausted.  Operation impossible.  Exiting." ) );
                return;
            }

            // If the player chooses to anger the faction here but has no broken limbs, they will still have angered them for no reason
            // It would require a rewrite of this snippet into an accumulator for broken limbs and checks for splints, then this, then actually splint
            // Broken limbs will be reworked as part of wounds anyways so I'll just skip the work for a niche interaction
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }

            int broken_limbs_count = 0;
            for( const bodypart_id &part :
                 patient.get_all_body_parts( get_body_part_flags::only_main ) ) {
                const bool broken = patient.is_limb_broken( part );
                effect &existing_effect = patient.get_effect( effect_mending, part );
                // Skip part if not broken or already healed 50%
                if( !broken || ( !existing_effect.is_null() &&
                                 existing_effect.get_duration() >
                                 existing_effect.get_max_duration() - 5_days - 1_turns ) ) {
                    continue;
                }
                broken_limbs_count++;
                patient.mod_moves( -to_moves<int>( 5_seconds ) );
                // TODO: fail here if unable to perform the action, i.e. can't wear more, trait mismatch.
                int quantity = 1;
                if( part == bodypart_id( "arm_l" ) || part == bodypart_id( "arm_r" ) ) {
                    if( !arm_splints.empty() ) {
                        for( const item &it : here.use_amount( examp, 1, itype_arm_splint, quantity ) ) {
                            patient.wear_item( it, false );
                        }
                    } else {
                        popup( _( "Internal supply of arm splints exhausted.  Splinting broken arms impossible.  Exiting." ) );
                        continue;
                    }
                } else if( part == bodypart_id( "leg_l" ) || part == bodypart_id( "leg_r" ) ) {
                    if( !leg_splints.empty() ) {
                        for( const item &it : here.use_amount( examp, 1, itype_leg_splint, quantity ) ) {
                            patient.wear_item( it, false );
                        }
                    } else {
                        popup( _( "Internal supply of leg splints exhausted.  Splinting broken legs impossible.  Exiting." ) );
                        continue;
                    }
                }

                if( patient.worn_with_flag( flag_SPLINT, part ) ) {
                    patient.add_msg_player_or_npc( m_good, _( "The machine rapidly sets and splints your broken %s." ),
                                                   _( "The machine rapidly sets and splints <npcname>'s broken %s." ),
                                                   body_part_name( part ) );
                    patient.add_effect( effect_mending, 0_turns, part, true );
                    effect &mending_effect = patient.get_effect( effect_mending, part );
                    mending_effect.set_duration( mending_effect.get_max_duration() - 5_days );
                }
            }
            if( broken_limbs_count == 0 ) {
                popup_player_or_npc( patient, _( "You have no limbs that require splinting." ),
                                     _( "<npcname> doesn't have limbs that require splinting." ) );
            }
            break;
        }

        case TREAT_WOUNDS: {
            if( !patient.has_effect( effect_bleed ) && !patient.has_effect( effect_infected ) &&
                !patient.has_effect( effect_bite ) ) {
                you.add_msg_player_or_npc( m_info, _( "You don't have any wounds that need treatment." ),
                                           _( "<npcname> doesn't have any wounds that need treatment." ) );
                return;
            }

            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }

            if( patient.has_effect( effect_infected ) || patient.has_effect( effect_tetanus ) ) {
                if( patient.has_effect( effect_strong_antibiotic ) ||
                    patient.has_effect( effect_antibiotic ) ||
                    patient.has_effect( effect_weak_antibiotic ) ) {
                    patient.add_msg_player_or_npc( m_info,
                                                   _( "The Autodoc detected a bacterial infection in your body, but as it also detected you've already taken antibiotics, it decided not to apply another dose right now." ),
                                                   _( "The Autodoc detected a bacterial infection in <npcname>'s body, but as it also detected they've already taken antibiotics, it decided not to apply another dose right now." ) );
                } else {
                    patient.add_effect( effect_strong_antibiotic, 12_hours );
                    patient.add_effect( effect_strong_antibiotic_visible, rng( 9_hours, 15_hours ) );
                    patient.mod_pain( 3 );
                    patient.add_msg_player_or_npc( m_good,
                                                   _( "The Autodoc detected a bacterial infection in your body and injected antibiotics to treat it." ),
                                                   _( "The Autodoc detected a bacterial infection in <npcname>'s body and injected antibiotics to treat it." ) );

                    if( patient.has_effect( effect_tetanus ) ) {
                        if( one_in( 3 ) ) {
                            patient.remove_effect( effect_tetanus );
                            patient.add_msg_if_player( m_good, _( "The muscle spasms start to go away." ) );
                        } else {
                            patient.add_msg_if_player( m_warning, _( "The medication does nothing to help the spasms." ) );
                        }
                    }
                }
            }

            for( const bodypart_id &bp_healed :
                 patient.get_all_body_parts( get_body_part_flags::only_main ) ) {
                if( patient.has_effect( effect_bleed, bp_healed.id() ) ) {
                    patient.remove_effect( effect_bleed, bp_healed );
                    patient.add_msg_player_or_npc( m_good,
                                                   _( "The Autodoc detected ongoing blood loss from your %s and administered you hemostatic drugs to stop it." ),
                                                   _( "The Autodoc detected ongoing blood loss from <npcname>'s %s and administered them hemostatic drugs to stop it." ),
                                                   body_part_name( bp_healed ) );
                }

                if( patient.has_effect( effect_bite, bp_healed.id() ) ) {
                    patient.remove_effect( effect_bite, bp_healed );
                    patient.add_msg_player_or_npc( m_good,
                                                   _( "The Autodoc detected an open wound on your %s and applied disinfectant to sterilize it." ),
                                                   _( "The Autodoc detected an open wound on <npcname>'s %s and applied disinfectant to sterilize it." ),
                                                   body_part_name( bp_healed ) );

                    // Fixed disinfectant intensity of 4 disinfectant_power + 10 first aid skill level of Autodoc.
                    const int disinfectant_intensity = 14;
                    patient.add_effect( effect_disinfected, 1_turns, bp_healed );
                    effect &e = patient.get_effect( effect_disinfected, bp_healed );
                    e.set_duration( e.get_int_dur_factor() * disinfectant_intensity );
                    patient.set_part_damage_disinfected( bp_healed,
                                                         patient.get_part_hp_max( bp_healed ) - patient.get_part_hp_cur( bp_healed ) );
                }
            }
            patient.mod_moves( -to_moves<int>( 5_seconds ) );
            break;
        }

        case RAD_AWAY: {
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            patient.mod_moves( -to_moves<int>( 5_seconds ) );
            patient.add_msg_player_or_npc( m_info,
                                           _( "The Autodoc scanned you and detected a radiation level of %d mSv." ),
                                           _( "The Autodoc scanned <npcname> and detected a radiation level of %d mSv." ),
                                           patient.get_rad() );
            if( patient.get_rad() ) {
                if( patient.has_effect( effect_pblue ) ) {
                    patient.add_msg_player_or_npc( m_info,
                                                   _( "The Autodoc detected an anti-radiation drug in your bloodstream, so it decided not to administer you another dose right now." ),
                                                   _( "The Autodoc detected an anti-radiation drug in <npcname>'s bloodstream, so it decided not to administer them another dose right now." ) );
                } else {
                    add_msg( m_good,
                             _( "The Autodoc administered an anti-radiation drug to treat radiation poisoning." ) );
                    patient.mod_pain( 3 );
                    patient.add_effect( effect_pblue, 1_hours );
                }
            }
            if( static_cast<int>( patient.get_leak_level() ) ) {
                popup( _( "Warning!  Autodoc detected a radiation leak of %d mSv from items in patient's possession.  Urgent decontamination procedures highly recommended." ),
                       static_cast<int>( patient.get_leak_level() ) );
            }
            break;
        }

        case BLOOD_ANALYSIS: {
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            patient.mod_moves( -to_moves<int>( 5_seconds ) );
            patient.conduct_blood_analysis();
            patient.add_msg_player_or_npc( m_info,
                                           _( "The Autodoc analyzed your blood." ),
                                           _( "The Autodoc analyzed <npcname>'s blood." ) );
            break;
        }

        default:
            return;
    }
}

//food avg. 1.1 kg/L, which would be 110u of smoking_heat or 686 charcoal. rounding down to 600 as there are likely some batch fuel savings involved. it's roughly 1:1-1:2 charcoal:food to smoke.
namespace sm_rack
{
static const int MIN_CHARCOAL = 1200;
static const int CHARCOAL_PER_LITER = 600;
static const units::volume MAX_FOOD_VOLUME = units::from_liter( 20 );
static const units::volume MAX_FOOD_VOLUME_PORTABLE = units::from_liter( 15 );
} // namespace sm_rack

static int get_charcoal_charges( units::volume food )
{
    const int charcoal = to_liter( food ) * sm_rack::CHARCOAL_PER_LITER;

    return  std::max( charcoal, sm_rack::MIN_CHARCOAL );
}

static bool is_non_rotten_crafting_component( const item &it )
{
    return is_crafting_component( it ) && !it.rotten();
}

static void mill_activate( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &cur_mill_type = here.furn( examp );
    furn_id next_mill_type = furn_str_id::NULL_ID();
    if( cur_mill_type == furn_f_wind_mill ) {
        next_mill_type = furn_f_wind_mill_active;
    } else if( cur_mill_type == furn_f_water_mill ) {
        next_mill_type = furn_f_water_mill_active;
    } else {
        debugmsg( "Examined furniture has action mill_activate, but is of type %s",
                  cur_mill_type.id().c_str() );
        return;
    }
    bool food_present = false;
    map_stack items = here.i_at( examp );
    units::volume food_volume = 0_ml;

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    std::map<itype_id, int> millable_counts;

    for( const item &iter : items ) {
        if( iter.type->milling_data && !iter.type->milling_data->into_.is_null() ) {
            if( millable_counts.find( iter.typeId() ) == millable_counts.end() ) {
                millable_counts.emplace( iter.typeId(), 1 );
            } else {
                millable_counts[iter.typeId()]++;
            }
        }
    }

    for( const std::pair<const string_id<itype>, int> &mill_type_count : millable_counts ) {
        item source( mill_type_count.first );
        const item product( source.type->milling_data->into_ );
        const recipe rec = *source.type->milling_data->recipe_;

        if( rec.is_null() ) {
            debugmsg( _( "Failed to find milling recipe for %s." ),
                      source.tname( 1, false ) );
            add_msg( m_bad, _( "This mill contains %s, which can't be milled!" ), source.tname( 1, false ) );
            add_msg( _( "You remove the %s from the mill." ), source.tname() );

            for( int i = 0; i < mill_type_count.second; i++ ) {
                here.add_item_or_charges( you.pos_bub(), source );
                you.mod_moves( -you.item_handling_cost( source ) );
                for( item &iter : items ) {
                    if( iter.typeId() == source.typeId() ) {
                        here.i_rem( examp, &iter );
                        break;
                    }
                }
            }

        } else {
            const requirement_data::alter_item_comp_vector &components =
                rec.simple_requirements().get_components();
            int lot_size = 0;

            // Making the assumption that milling only uses a single type of input product. Support for mixed products would require additional logic.
            // We also make the assumption that this is the only relevant input, so if lubricants etc. was to be added more logic would be needed.
            for( const std::vector<item_comp> &component : components ) {
                for( const item_comp &comp : component ) {
                    if( comp.type == mill_type_count.first ) {
                        lot_size = comp.count;
                        break;
                    }
                }

                if( lot_size > 0 ) {
                    break;
                }
            }

            if( lot_size == 0 ) {
                debugmsg( _( "Failed to find milling recipe for %s. It can't be milled." ),
                          source.display_name().c_str() );
                add_msg( m_bad, _( "This mill contains %s, which can't be milled!" ), source.tname( 1, false ) );
                add_msg( _( "You remove the %s from the mill." ), source.tname() );

                for( int i = 0; i < mill_type_count.second; i++ ) {
                    here.add_item_or_charges( you.pos_bub(), source );
                    you.mod_moves( -you.item_handling_cost( source ) );
                    for( item &iter : items ) {
                        if( iter.typeId() == source.typeId() ) {
                            here.i_rem( examp, &iter );
                            break;
                        }
                    }
                }
            } else {
                const int batches = mill_type_count.second / lot_size;
                const int process_count = batches * lot_size;

                if( batches == 0 ) {
                    add_msg( m_bad, _( "This mill contains too little of %s, which requires a batch size of %d." ),
                             source.tname( 1, false ), lot_size );
                    add_msg( _( "You remove the %s from the mill." ), source.tname() );
                    for( int i = 0; i < mill_type_count.second; i++ ) {
                        here.add_item_or_charges( you.pos_bub(), source );
                        you.mod_moves( -you.item_handling_cost( source ) );
                        for( item &iter : items ) {
                            if( iter.typeId() == source.typeId() ) {
                                here.i_rem( examp, &iter );
                                break;
                            }
                        }
                    }
                } else if( process_count != mill_type_count.second ) {
                    add_msg( m_bad,
                             _( "This mill doesn't contain a full last batch of %s, which requires a batch size of %d." ),
                             source.tname( 1, false ), lot_size );
                    add_msg( _( "You remove the excess %s from the mill." ), source.tname() );
                    for( int i = 0; i < mill_type_count.second - process_count; i++ ) {
                        here.add_item_or_charges( you.pos_bub(), source );
                        you.mod_moves( -you.item_handling_cost( source ) );
                        for( item &iter : items ) {
                            if( iter.typeId() == source.typeId() ) {
                                here.i_rem( examp, &iter );
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    for( item &it : items ) {
        if( it.type->milling_data && !it.type->milling_data->into_.is_null() ) {
            food_present = true;
            food_volume += it.volume();
            continue;
        } else {
            add_msg( m_bad, _( "This mill contains %s, which can't be milled!" ), it.tname( 1, false ) );
            add_msg( _( "You remove the %s from the mill." ), it.tname() );
            here.add_item_or_charges( you.pos_bub(), it );
            you.mod_moves( -you.item_handling_cost( it ) );
            here.i_rem( examp, &it );
            return;
        }
    }
    if( !food_present ) {
        add_msg( _( "This mill is empty.  Fill it with starchy products such as wheat, barley or oats and try again." ) );
        return;
    }
    // TODO: currently mill just uses sm_rack defined max volume
    if( food_volume > sm_rack::MAX_FOOD_VOLUME ) {
        add_msg( _( "This mill is overloaded with products, and the millstone can't turn.  Remove some and try again." ) );
        add_msg( pgettext( "volume units", "You think that you can load about %s %s in it." ),
                 format_volume( sm_rack::MAX_FOOD_VOLUME ), volume_units_long() );
        return;
    }

    for( item &it : here.i_at( examp ) ) {
        if( it.type->milling_data && !it.type->milling_data->into_.is_null() ) {
            // Do one final rot check before milling, then apply the PROCESSING flag to prevent further checks.
            it.process_temperature_rot( 1, examp, here, nullptr );
            it.set_flag( flag_PROCESSING );
        }
    }
    here.furn_set( examp, next_mill_type );
    item result( itype_fake_milling_item, calendar::turn );
    result.item_counter = to_turns<int>( milling_time );
    result.activate();
    here.add_item( examp, result );
    add_msg( _( "You remove the brake on the millstone and it slowly starts to turn." ) );
}

static void smoker_activate( Character &you, const tripoint_bub_ms &examp )
{
    if( !iexamine::smoker_prep( you, examp ) ) {
        return;
    };

    pick_firestarter_and_fire( you, examp, firestarter_actor::start_type::SMOKER );
}

static std::pair<item *, units::volume> smoker_prep_internal(
    const tripoint_bub_ms &examp
)
{
    map &here = get_map();

    map_stack items = here.i_at( examp );

    std::pair<item *, units::volume> data;

    for( item &it : items ) {
        if( it.is_smokable() ) {
            data.second += it.volume();
            continue;
        }
        if( it.typeId() == itype_charcoal ) {
            data.first = &it;
        }
    }

    return data;
}

bool iexamine::smoker_prep( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    const furn_id &cur_smoker_type = here.furn( examp );

    const bool portable = cur_smoker_type == furn_f_metal_smoking_rack ||
                          cur_smoker_type == furn_f_metal_smoking_rack_active;

    if( cur_smoker_type != furn_f_smoking_rack && cur_smoker_type != furn_f_metal_smoking_rack ) {
        debugmsg( "Examined furniture has action smoker_activate, but is of type %s",
                  cur_smoker_type.id().c_str() );
        return false;
    }

    map_stack items = here.i_at( examp );

    for( item &it : items ) {
        if( it.has_flag( flag_SMOKED ) && !it.is_smokable() ) {
            add_msg( _( "This rack already contains smoked food." ) );
            add_msg( _( "Remove it before firing the smoking rack again." ) );
            return false;
        }
        if( it.typeId() != itype_charcoal && !it.is_smokable() ) {
            add_msg( m_bad, _( "This rack contains %s, which can't be smoked!" ), it.tname( 1,
                     false ) );
            add_msg( _( "You remove %s from the rack." ), it.tname() );
            here.add_item_or_charges( you.pos_bub(), it );
            you.mod_moves( -you.item_handling_cost( it ) );
            here.i_rem( examp, &it );
            return false;
        }
        if( it.has_flag( flag_SMOKED ) && it.is_smokable() ) {
            add_msg( _( "This rack has some smoked food that might be dehydrated by smoking it again." ) );
        }
    }

    std::pair<item *, units::volume> prep_data = smoker_prep_internal( examp );
    item *charcoal = prep_data.first;
    units::volume food_volume = prep_data.second;

    if( food_volume == 0_ml ) {
        add_msg( _( "This rack is empty.  Fill it with raw meat, fish or sausages and try again." ) );
        return false;
    }
    if( charcoal == nullptr ) {
        add_msg( _( "There is no charcoal in the rack." ) );
        return false;
    }
    if( portable && food_volume > sm_rack::MAX_FOOD_VOLUME_PORTABLE ) {
        add_msg( _( "This rack is overloaded with food, and it blocks the flow of smoke.  Remove some and try again." ) );
        add_msg( _( "You think that you can load about %s %s in it." ),
                 format_volume( sm_rack::MAX_FOOD_VOLUME_PORTABLE ), volume_units_long() );
        return false;
    } else if( food_volume > sm_rack::MAX_FOOD_VOLUME ) {
        add_msg( _( "This rack is overloaded with food, and it blocks the flow of smoke.  Remove some and try again." ) );
        add_msg( _( "You think that you can load about %s %s in it." ),
                 format_volume( sm_rack::MAX_FOOD_VOLUME ), volume_units_long() );
        return false;
    }

    int char_charges = get_charcoal_charges( food_volume );

    if( count_charges_in_list( charcoal->type, here.i_at( examp ) ) < char_charges ) {
        add_msg( _( "There is not enough charcoal in the rack to smoke this much food." ) );
        add_msg( _( "You need at least %1$s pieces of charcoal, and the smoking rack has %2$s inside." ),
                 char_charges, count_charges_in_list( charcoal->type, here.i_at( examp ) ) );
        return false;
    }

    return true;
}

bool iexamine::smoker_fire( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    if( !smoker_prep( you, examp ) ) {
        return false;
    }

    const furn_id &cur_smoker_type = here.furn( examp );
    furn_id next_smoker_type = furn_str_id::NULL_ID();
    if( cur_smoker_type == furn_f_smoking_rack ) {
        next_smoker_type = furn_f_smoking_rack_active;
    } else if( cur_smoker_type == furn_f_metal_smoking_rack ) {
        next_smoker_type = furn_f_metal_smoking_rack_active;
    }

    for( item &it : here.i_at( examp ) ) {
        if( it.is_smokable() ) {
            it.process_temperature_rot( 1, examp, here, nullptr );
            it.set_flag( flag_PROCESSING );
        }
    }

    std::pair<item *, units::volume> prep_data = smoker_prep_internal( examp );
    item *charcoal = prep_data.first;
    units::volume food_volume = prep_data.second;

    int char_charges = get_charcoal_charges( food_volume );

    here.furn_set( examp, next_smoker_type );
    if( charcoal->charges == char_charges ) {
        here.i_rem( examp, charcoal );
    } else {
        charcoal->charges -= char_charges;
    }
    item result( itype_fake_smoke_plume, calendar::turn );
    result.item_counter = to_turns<int>( 6_hours );
    result.activate();
    here.add_item( examp, result );

    return true;
}

void iexamine::mill_finalize( Character &, map &here, const tripoint_bub_ms &examp )
{
    const furn_id &cur_mill_type = here.furn( examp );
    furn_id next_mill_type = furn_str_id::NULL_ID();
    if( cur_mill_type == furn_f_wind_mill_active ) {
        next_mill_type = furn_f_wind_mill;
    } else if( cur_mill_type == furn_f_water_mill_active ) {
        next_mill_type = furn_f_water_mill;
    } else {
        debugmsg( "Furniture executed action mill_finalize, but is of type %s",
                  cur_mill_type.id().c_str() );
        return;
    }

    map_stack items = here.i_at( examp );
    if( items.empty() ) {
        here.furn_set( examp, next_mill_type );
        return;
    }

    std::map<itype_id, int> millable_counts;

    for( const item &iter : items ) {
        if( iter.type->milling_data && !iter.type->milling_data->into_.is_null() ) {
            if( millable_counts.find( iter.typeId() ) == millable_counts.end() ) {
                millable_counts.emplace( iter.typeId(), 1 );
            } else {
                millable_counts[iter.typeId()]++;
            }
        }
    }

    for( std::pair<const string_id<itype>, int> mill_type_count : millable_counts ) {
        const item source( mill_type_count.first );
        const item product( source.type->milling_data->into_ );
        const recipe rec = *source.type->milling_data->recipe_;

        if( rec.is_null() ) {
            debugmsg( _( "Failed to find milling recipe for %s. It wasn't milled." ),
                      source.display_name().c_str() );

        } else {
            const requirement_data::alter_item_comp_vector &components =
                rec.simple_requirements().get_components();
            int lot_size = 0;

            // Making the assumption that milling only uses a single type of input product. Support for mixed products would require additional logic.
            // We also make the assumption that this is the only relevant input, so if lubricants etc. was to be added more logic would be needed.
            for( const std::vector<item_comp> &component : components ) {
                for( const item_comp &comp : component ) {
                    if( comp.type == mill_type_count.first ) {
                        lot_size = comp.count;
                        break;
                    }
                }

                if( lot_size > 0 ) {
                    break;
                }
            }

            if( lot_size == 0 ) {
                debugmsg( _( "Failed to find milling recipe for %s. Milling of it failed." ),
                          source.display_name().c_str() );
                mill_type_count.second = 0;
            } else {
                const int batches = mill_type_count.second / lot_size;
                const int process_count = batches * lot_size;

                if( batches == 0 ) {
                    add_msg( m_info, _( "%s is milled in batches of %d, so none was processed." ),
                             source.tname(), lot_size );
                } else if( process_count != mill_type_count.second ) {
                    add_msg( m_info, _( "%s is milled in batches of %d, so %d remained unprocessed." ),
                             source.tname(), lot_size, mill_type_count.second - batches * lot_size );
                }

                mill_type_count.second = process_count;

                item_components item_component_lot;
                int count = 0;

                for( item &iter : items ) {
                    if( iter.typeId() == mill_type_count.first ) {
                        item_component_lot.add( iter );
                        count++;
                        if( count == mill_type_count.second ) {
                            break;
                        }
                    }
                }

                std::vector<item> results = rec.create_results( batches, &item_component_lot );

                for( const item &result : results ) {
                    here.add_item( examp, result );
                }

                for( map_stack::iterator iter = items.begin(); iter != items.end(); ) {
                    item &it = *iter;

                    if( it.typeId() == mill_type_count.first && mill_type_count.second > 0 ) {
                        iter = items.erase( iter );
                        mill_type_count.second--;
                    } else {
                        ++iter;
                    }
                }
            }
        }
    }

    here.furn_set( examp, next_mill_type );
}

static void smoker_finalize( map &here, Character &, const tripoint_bub_ms &examp,
                             const time_point &start_time )
{
    const furn_id &cur_smoker_type = here.furn( examp );
    furn_id next_smoker_type = furn_str_id::NULL_ID();
    if( cur_smoker_type == furn_f_smoking_rack_active ) {
        next_smoker_type = furn_f_smoking_rack;
    } else if( cur_smoker_type == furn_f_metal_smoking_rack_active ) {
        next_smoker_type = furn_f_metal_smoking_rack;
    } else {
        debugmsg( "Furniture executed action smoker_finalize, but is of type %s",
                  cur_smoker_type.id().c_str() );
        return;
    }

    map_stack items = here.i_at( examp );
    if( items.empty() ) {
        here.furn_set( examp, next_smoker_type );
        return;
    }

    for( item &it : items ) {
        if( it.is_smokable() ) {
            if( it.get_comestible()->smoking_result == itype_id::NULL_ID() ) {
                it.unset_flag( flag_PROCESSING );
            } else {
                it.calc_rot_while_processing( 6_hours );

                item result( it.get_comestible()->smoking_result, start_time + 6_hours );
                if( it.count_by_charges() ) {
                    result.charges = it.charges;
                }

                // Set flag to tell set_relative_rot() to calc from bday not now
                result.set_flag( flag_PROCESSING_RESULT );
                result.set_relative_rot( it.get_relative_rot() );
                result.unset_flag( flag_PROCESSING_RESULT );

                recipe rec;
                result.inherit_flags( it, rec );
                if( !result.has_flag( flag_NUTRIENT_OVERRIDE ) ) {
                    // If the item has "cooks_like" it will be replaced by that item as a component.
                    if( !it.get_comestible()->cooks_like.is_empty() ) {
                        // Set charges to 1 for stacking purposes.
                        it = item( it.get_comestible()->cooks_like, it.birthday(), 1 );
                    }
                    result.components.add( it );
                    // Smoking is always 1:1, so these must be equal for correct kcal/vitamin calculation.
                    result.recipe_charges = it.count();
                    result.set_flag_recursive( flag_COOKED );
                }

                it = result;
            }
        }
    }
    here.furn_set( examp, next_smoker_type );
}

static void smoker_load_food( Character &you, const tripoint_bub_ms &examp,
                              const units::volume &remaining_capacity )
{
    map &here = get_map();
    const furn_id &rack = here.furn( examp );
    if( rack == furn_f_smoking_rack_active ||
        rack == furn_f_metal_smoking_rack_active ) {
        you.add_msg_if_player( _( "You can't place more food while it's smoking." ) );
        return;
    }

    units::volume total_capacity = rack == furn_f_metal_smoking_rack ?
                                   sm_rack::MAX_FOOD_VOLUME_PORTABLE :
                                   sm_rack::MAX_FOOD_VOLUME;
    units::volume used_capacity = total_capacity - remaining_capacity;

    drop_locations locs = game_menus::inv::smoke_food( you, total_capacity, used_capacity );

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    units::volume vol = remaining_capacity;
    for( const drop_location &dloc : locs ) {
        item_location original = dloc.first;
        original.overflow( here );
        item copy( *original );
        if( copy.count_by_charges() ) {
            copy.charges = clamp( copy.charges_per_volume( vol ), 1, dloc.second );
        }

        if( vol < copy.volume() ) {
            add_msg( m_info, _( "The %s doesn't fit in the rack." ), copy.tname( copy.count() ) );
            continue;
        }

        here.add_item( examp, copy );
        you.mod_moves( -you.item_handling_cost( copy ) );
        add_msg( m_info, _( "You carefully place %1$d %2$s in the rack." ), copy.count(),
                 copy.tname( copy.count() ) );

        vol -= copy.volume();
        if( !copy.count_by_charges() || original->charges == copy.charges ) {
            original.remove_item();
        } else {
            original->charges -= copy.charges;
        }
    }
}

static void mill_load_food( Character &you, const tripoint_bub_ms &examp,
                            const units::volume &remaining_capacity )
{
    std::vector<item_comp> comps;
    map &here = get_map();
    const furn_id &f = here.furn( examp );
    if( f == furn_f_wind_mill_active ||
        f == furn_f_water_mill_active ) {
        you.add_msg_if_player( _( "You can't place more food while it's milling." ) );
        return;
    }
    // filter millable food
    temp_crafting_inventory inv = you.crafting_inventory();
    inv.remove_items_with( []( const item & it ) {
        return it.rotten();
    } );
    std::vector<const item *> filtered = you.crafting_inventory().items_with( []( const item & it ) {
        if( !it.type->milling_data || it.type->milling_data->into_.is_null() ) {
            return false;
        }

        const item product( it.type->milling_data->into_ );
        const recipe rec = *it.type->milling_data->recipe_;

        if( rec.is_null() ) {
            debugmsg( _( "Failed to find milling recipe for %s. It can't be inserted into the mill." ),
                      it.display_name().c_str() );
            return false;
        }

        const requirement_data::alter_item_comp_vector &components =
            rec.simple_requirements().get_components();

        // Making the assumption that milling only uses a single type of input product. Support for mixed products would require additional logic.
        // We also make the assumption that this is the only relevant input, so if lubricants etc. was to be added more logic would be needed.
        for( const std::vector<item_comp> &component : components ) {
            for( const item_comp &comp : component ) {
                if( comp.type == it.typeId() ) {
                    return true;
                }
            }
        }

        debugmsg( _( "Failed to find milling recipe for %s. Cannot be placed into the mill." ),
                  it.display_name().c_str() );

        return false;
    } );

    uilist smenu;
    smenu.text = _( "Load mill with what kind of product?" );
    // count and ask for item to be placed ...
    std::list<std::string> names;
    std::vector<const item *> entries;
    for( const item *millable_item : filtered ) {
        int count;
        if( millable_item->count_by_charges() ) {
            count = inv.charges_of( millable_item->typeId() );
        } else {
            count = inv.amount_of( millable_item->typeId() );
        }
        if( count != 0 ) {
            auto on_list = std::find( names.begin(), names.end(), item::nname( millable_item->typeId(), 1 ) );
            if( on_list == names.end() ) {
                smenu.addentry( item::nname( millable_item->typeId(), 1 ) );
                entries.push_back( millable_item );
            }
            names.push_back( item::nname( millable_item->typeId(), 1 ) );
            comps.emplace_back( millable_item->typeId(), count );
        }
    }

    if( comps.empty() ) {
        you.add_msg_if_player( _( "You don't have any products that can be milled." ) );
        return;
    }

    smenu.query();

    if( smenu.ret < 0 || static_cast<size_t>( smenu.ret ) >= entries.size() ) {
        add_msg( m_info, _( "Never mind." ) );
        return;
    }
    int count = 0;
    const item *what = entries[smenu.ret];
    for( const item_comp &c : comps ) {
        if( c.type == what->typeId() ) {
            count = c.count;
        }
    }

    const int max_count_for_capacity = remaining_capacity / what->base_volume();
    const int max_count = std::min( count, max_count_for_capacity );

    // ... then ask how many to put it
    int amount = max_count;
    if( !query_int( amount, true, _( "Insert how many %s into the mill?" ),
                    item::nname( what->typeId(), count ) ) || amount <= 0 ) {
        add_msg( m_info, _( "Never mind." ) );
        return;
    } else if( amount > count ) {
        add_msg( m_info, _( "You don't have that many." ) );
        return;
    } else if( amount > max_count_for_capacity ) {
        add_msg( m_info, _( "You can't place that many." ) );
        return;
    }

    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }

    // reload comps with chosen items and quantity
    comps.clear();
    comps.emplace_back( what->typeId(), amount );

    Character &player_character = get_player_character();
    // select from where to get the items from and place them
    inv.form_from_map( player_character.pos_bub(), PICKUP_RANGE, &player_character );
    inv.remove_items_with( []( const item & it ) {
        return it.rotten();
    } );

    comp_selection<item_comp> selected = you.select_item_component( comps, 1, inv, true,
                                         is_non_rotten_crafting_component );
    std::list<item> moved = you.consume_items( selected, 1, is_non_rotten_crafting_component );
    for( const item &m : moved ) {
        here.add_item( examp, m );
        you.mod_moves( -you.item_handling_cost( m ) );
        add_msg( m_info, _( "You carefully place %1$d %2$s in the mill." ), m.count(),
                 m.tname( m.count() ) );
    }
    you.invalidate_crafting_inventory();
}

void iexamine::on_smoke_out( map &here, const tripoint_bub_ms &examp, const time_point &start_time )
{
    const furn_id &f = here.furn( examp );
    if( f == furn_f_smoking_rack_active ||
        f == furn_f_metal_smoking_rack_active ) {
        smoker_finalize( here, get_avatar(), examp, start_time );
    }
}

void iexamine::quern_examine( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &f = here.furn( examp );
    if( f == furn_f_water_mill ) {
        if( !here.is_water_shallow_current( examp ) ) {
            add_msg( _( "The water mill needs to be over shallow flowing water to work." ) );
            return;
        }
    }
    if( f == furn_f_wind_mill ) {
        if( g->is_sheltered( examp ) ) {
            add_msg( _( "The wind mill needs to be outside in the wind to work." ) );
            return;
        }
    }

    const bool active = f == furn_f_water_mill_active ||
                        f == furn_f_wind_mill_active;
    map_stack items_here = here.i_at( examp );

    if( items_here.empty() && active ) {
        debugmsg( "active mill was empty!" );
        if( f == furn_f_water_mill_active ) {
            here.furn_set( examp, furn_f_water_mill );
        } else if( f == furn_f_wind_mill_active ) {
            here.furn_set( examp, furn_f_wind_mill );
        }
        return;
    }

    if( items_here.size() == 1 && items_here.begin()->typeId() == itype_fake_milling_item ) {
        debugmsg( "f_mill_active was empty, and had fake_milling_item!" );
        if( f == furn_f_water_mill_active ) {
            here.furn_set( examp, furn_f_water_mill );
        } else if( f == furn_f_wind_mill_active ) {
            here.furn_set( examp, furn_f_wind_mill );
        }
        items_here.erase( items_here.begin() );
        return;
    }

    time_duration time_left = 0_turns;
    units::volume f_volume = 0_ml;
    bool f_check = false;

    for( const item &it : items_here ) {
        if( it.typeId() != itype_fake_milling_item ) {
            f_check = true;
            f_volume += it.volume();
        }
        if( active && it.typeId() == itype_fake_milling_item ) {
            time_left = time_duration::from_turns( it.item_counter );
        }
    }

    const bool empty = f_volume == 0_ml;
    const bool full = f_volume >= sm_rack::MAX_FOOD_VOLUME;
    const auto remaining_capacity = sm_rack::MAX_FOOD_VOLUME - f_volume;

    uilist smenu;
    smenu.text = _( "What to do with the mill?" );
    smenu.desc_enabled = true;

    smenu.addentry( 0, true, 'i', _( "Inspect mill" ) );

    if( !active ) {
        smenu.addentry_desc( 1, !empty, 'r',
                             empty ?  _( "Remove brake and start milling… insert some products for milling first" ) :
                             _( "Remove brake and start milling" ),
                             string_format( _( "Remove brake and start milling, milling will take about %s." ),
                                            to_string( milling_time ) ) );

        smenu.addentry_desc( 2, !full, 'p',
                             full ? _( "Insert products for milling… mill is full" ) :
                             string_format( _( "Insert products for milling… remaining capacity is %s %s" ),
                                            format_volume( remaining_capacity ), volume_units_abbr() ),
                             _( "Fill the mill with starchy products such as wheat, barley or oats." ) );

        if( f_check ) {
            smenu.addentry( 3, f_check, 'e', _( "Remove products from mill" ) );
        }

    } else {
        smenu.addentry_desc( 4, true, 'x',
                             _( "Apply brake to mill" ),
                             _( "Applying the brake will stop milling process." ) );
    }

    smenu.query();

    switch( smenu.ret ) {
        case 0: { //inspect mill
            std::string pop;
            if( active ) {
                pop = colorize( _( "There's a mill here.  It is turning and milling." ), c_green ) + "\n";
                if( time_left > 0_turns ) {
                    pop += string_format( _( "It should take about %s to finish milling." ),
                                          to_string_clipped( time_left ) ) + "\n";
                }
            } else {
                pop += colorize( _( "There's a mill here." ), c_green ) + "\n";
            }
            pop += colorize( _( "You inspect its contents and find: " ), c_green ) + "\n\n";
            if( items_here.empty() ) {
                pop += _( "…that it is empty." );
            } else {
                for( const item &it : items_here ) {
                    if( it.typeId() == itype_fake_milling_item ) {
                        pop += "\n" + colorize( _( "You see some grains that are not yet milled to fine flour." ),
                                                c_red ) + "\n";
                        continue;
                    }
                    pop += "-> " + it.display_name() + "\n";
                }
            }
            popup( pop, PF_NONE );
            break;
        }
        case 1:
            //activate
            if( active ) {
                add_msg( _( "It is already milling." ) );
            } else {
                mill_activate( you, examp );
            }
            break;
        case 2:
            // load food
            mill_load_food( you, examp, remaining_capacity );
            break;
        case 3:
            // remove food
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            for( map_stack::iterator it = items_here.begin(); it != items_here.end(); ) {
                if( it->typeId() != itype_fake_milling_item ) {
                    // get handling cost before the item reference is invalidated
                    const int handling_cost = -you.item_handling_cost( *it );

                    add_msg( _( "You remove %s from the mill." ), it->tname() );
                    here.add_item_or_charges( you.pos_bub(), *it );
                    it = items_here.erase( it );
                    you.mod_moves( handling_cost );
                } else {
                    ++it;
                }
            }
            if( active ) {
                const furn_id &f = here.furn( examp );
                if( f == furn_f_water_mill_active ) {
                    here.furn_set( examp, furn_f_water_mill );
                } else if( f == furn_f_wind_mill_active ) {
                    here.furn_set( examp, furn_f_wind_mill );
                }
                add_msg( m_info, _( "You stop the milling process." ) );
            }
            break;
        default:
            add_msg( m_info, _( "Never mind." ) );
            break;
        case 4:
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            const furn_id &f = here.furn( examp );
            if( f == furn_f_water_mill_active ) {
                here.furn_set( examp, furn_f_water_mill );
            } else if( f == furn_f_wind_mill_active ) {
                here.furn_set( examp, furn_f_wind_mill );
            }
            for( map_stack::iterator it = items_here.begin(); it != items_here.end(); ) {
                if( it->typeId() == itype_fake_milling_item ) {
                    it = items_here.erase( it );
                } else {
                    ++it;
                }
            }
            add_msg( m_info, _( "You stop the milling process." ) );
            break;
    }
}

void iexamine::smoker_options( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();
    const furn_id &f = here.furn( examp );
    const bool active = f == furn_f_smoking_rack_active ||
                        f == furn_f_metal_smoking_rack_active;
    const bool portable = f == furn_f_metal_smoking_rack ||
                          f == furn_f_metal_smoking_rack_active;
    map_stack items_here = here.i_at( examp );

    if( portable && items_here.empty() && active ) {
        debugmsg( "f_metal_smoking_rack_active was empty!" );
        here.furn_set( examp, furn_f_metal_smoking_rack );
        return;
    } else if( items_here.empty() && active ) {
        debugmsg( "f_smoking_rack_active was empty!" );
        here.furn_set( examp, furn_f_smoking_rack );
        return;
    }
    if( portable && items_here.size() == 1 && items_here.begin()->typeId() == itype_fake_smoke_plume ) {
        debugmsg( "f_metal_smoking_rack_active was empty, and had fake_smoke_plume!" );
        here.furn_set( examp, furn_f_metal_smoking_rack );
        items_here.erase( items_here.begin() );
        return;
    } else if( items_here.size() == 1 && items_here.begin()->typeId() == itype_fake_smoke_plume ) {
        debugmsg( "f_smoking_rack_active was empty, and had fake_smoke_plume!" );
        here.furn_set( examp, furn_f_smoking_rack );
        items_here.erase( items_here.begin() );
        return;
    }

    bool rem_f_opt = false;
    time_duration time_left = 0_turns;
    int hours_left = 0;
    int minutes_left = 0;
    units::volume f_volume = 0_ml;
    bool f_check = false;

    for( const item &it : items_here ) {
        if( it.is_food() ) {
            f_check = true;
            f_volume += it.volume();
        }
        if( active && it.typeId() == itype_fake_smoke_plume ) {
            time_left = time_duration::from_turns( it.item_counter );
            hours_left = to_hours<int>( time_left );
            minutes_left = to_minutes<int>( time_left ) + 1;
        }
    }

    const furn_t &fo = f.obj();
    const itype *type = fo.crafting_pseudo_item_type();
    std::vector<const itype *> ammo_list = fo.crafting_ammo_item_types();
    const bool empty = f_volume == 0_ml;
    const bool full = f_volume >= sm_rack::MAX_FOOD_VOLUME;
    const bool full_portable = f_volume >= sm_rack::MAX_FOOD_VOLUME_PORTABLE;
    const auto remaining_capacity = sm_rack::MAX_FOOD_VOLUME - f_volume;
    const auto remaining_capacity_portable = sm_rack::MAX_FOOD_VOLUME_PORTABLE - f_volume;
    const bool has_coal_in_inventory = you.crafting_inventory().charges_of( itype_charcoal ) > 0;
    const int coal_charges = count_charges_in_list( item::find_type( itype_charcoal ), items_here );
    const int need_charges = get_charcoal_charges( f_volume );
    const int max_charges = type == nullptr || ammo_list.empty() ||
                            !ammo_list[0]->ammo ? 0 : item( type ).ammo_capacity( ammo_list[0]->ammo->type );
    const bool has_coal = coal_charges > 0;
    const bool has_enough_coal = coal_charges >= need_charges;

    uilist smenu;
    smenu.text = _( "What to do with the smoking rack:" );
    smenu.desc_enabled = true;

    smenu.addentry( 0, true, 'i', _( "Inspect smoking rack" ) );

    if( !active ) {
        smenu.addentry_desc( 1, !empty && has_enough_coal, 'l',
                             empty ?  _( "Light up and smoke food… insert some food for smoking first" ) :
                             !has_enough_coal ? string_format(
                                 _( "Light up and smoke food… need extra %d charges of charcoal" ),
                                 need_charges - coal_charges ) :
                             _( "Light up and smoke food" ),
                             _( "Light up the smoking rack and start smoking.  Smoking will take about 6 hours." ) );
        if( portable ) {
            smenu.addentry_desc( 2, !full_portable, 'f',
                                 full_portable ? _( "Insert food for smoking… smoking rack is full" ) :
                                 string_format( _( "Insert food for smoking… remaining capacity is %s %s" ),
                                                format_volume( remaining_capacity_portable ), volume_units_abbr() ),
                                 _( "Fill the smoking rack with raw meat, fish or sausages for smoking or fruit or vegetable or smoked meat for drying." ) );

            smenu.addentry_desc( 8, !active, 'z',
                                 active ? _( "You cannot disassemble this smoking rack while it is active!" ) :
                                 _( "Disassemble the smoking rack" ), "" );

        } else {
            smenu.addentry_desc( 2, !full, 'f',
                                 full ? _( "Insert food for smoking… smoking rack is full" ) :
                                 string_format( _( "Insert food for smoking… remaining capacity is %s %s" ),
                                                format_volume( remaining_capacity ), volume_units_abbr() ),
                                 _( "Fill the smoking rack with raw meat, fish or sausages for smoking or fruit or vegetable or smoked meat for drying." ) );
        }

        if( f_check ) {
            smenu.addentry( 4, f_check, 'e', _( "Remove food from smoking rack" ) );
        }

        smenu.addentry_desc( 3, has_coal_in_inventory && coal_charges < max_charges, 'r',
                             !has_coal_in_inventory ? _( "Reload with charcoal… you don't have any" ) :
                             ( coal_charges >= max_charges ? _( "Reload with charcoal… at maximum capacity" ) :
                               _( "Reload with charcoal" ) ),
                             string_format(
                                 _( "You need %d charges of charcoal for %s %s of food.  Minimal amount of charcoal is %d charges." ),
                                 sm_rack::CHARCOAL_PER_LITER, format_volume( 1_liter ), volume_units_long(),
                                 sm_rack::MIN_CHARCOAL ) );

    } else {
        smenu.addentry_desc( 7, true, 'x',
                             _( "Quench burning charcoal" ),
                             _( "Quenching will stop smoking process, but also destroy all used charcoal." ) );
    }

    if( has_coal ) {
        smenu.addentry( 5, true, 'c',
                        active ? string_format( _( "Rake out %d excess charges of charcoal from smoking rack" ),
                                                coal_charges ) :
                        string_format( _( "Remove %d charges of charcoal from smoking rack" ), coal_charges ) );
    }

    smenu.query();

    switch( smenu.ret ) {
        case 0: { //inspect smoking rack
            std::string pop;
            if( active ) {
                pop += colorize( _( "There's a smoking rack here.  It is lit and smoking." ), c_green ) + "\n";
                if( time_left > 0_turns ) {
                    if( minutes_left > 60 ) {
                        pop += string_format( n_gettext( "It will finish smoking in about %d hour.",
                                                         "It will finish smoking in about %d hours.",
                                                         hours_left ), hours_left ) + "\n\n";
                    } else if( minutes_left > 30 ) {
                        pop += _( "It will finish smoking in less than an hour." ) + std::string( "\n" );
                    } else {
                        pop += string_format( n_gettext( "It should take about %d minute to finish smoking.",
                                                         "It should take about %d minutes to finish smoking.",
                                                         minutes_left ), minutes_left ) + "\n ";
                    }
                }
            } else {
                pop += colorize( _( "There's a smoking rack here." ), c_green ) + "\n";
            }
            pop += colorize( _( "You inspect its contents and find: " ), c_green ) + "\n";
            if( items_here.empty() ) {
                pop += _( "…that it is empty." );
            } else {
                for( const item &it : items_here ) {
                    if( it.typeId() == itype_fake_smoke_plume ) {
                        pop += "\n" + colorize( _( "You see some smoldering embers there." ), c_red ) + "\n";
                        continue;
                    }
                    pop += "-> " + it.display_name() + "\n";
                }
            }
            popup( pop, PF_NONE );
            break;
        }
        case 1:
            //activate
            if( active ) {
                add_msg( _( "It is already lit and smoking." ) );
            } else {
                smoker_activate( you, examp );
            }
            break;
        case 2:
            // load food
            if( portable ) {
                smoker_load_food( you, examp, remaining_capacity_portable );
            } else {
                smoker_load_food( you, examp, remaining_capacity );
            }
            break;
        case 3:
            // load charcoal
            reload_furniture( you, examp, false );
            break;
        case 4:
            // remove food
            rem_f_opt = true;
            [[fallthrough]];
        case 5: {
            //remove charcoal
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            for( map_stack::iterator it = items_here.begin(); it != items_here.end(); ) {
                if( ( rem_f_opt && it->is_food() ) || ( !rem_f_opt && ( it->typeId() == itype_charcoal ) ) ) {
                    // get handling cost before the item reference is invalidated
                    const int handling_cost = -you.item_handling_cost( *it );

                    add_msg( _( "You remove %s from the rack." ), it->tname() );
                    here.add_item_or_charges( you.pos_bub(), *it );
                    it = items_here.erase( it );
                    you.mod_moves( handling_cost );
                } else {
                    ++it;
                }
            }
            if( portable && active && rem_f_opt ) {
                here.furn_set( examp, furn_f_metal_smoking_rack );
                add_msg( m_info, _( "You stop the smoking process." ) );
            } else if( active && rem_f_opt ) {
                here.furn_set( examp, furn_f_smoking_rack );
                add_msg( m_info, _( "You stop the smoking process." ) );
            }
        }
        break;
        default:
            add_msg( m_info, _( "Never mind." ) );
            break;
        case 7:
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            if( portable ) {
                here.furn_set( examp, furn_f_metal_smoking_rack );
                add_msg( m_info, _( "You stop the smoking process." ) );
            } else {
                here.furn_set( examp, furn_f_smoking_rack );
                add_msg( m_info, _( "You stop the smoking process." ) );
            }
            break;
        case 8:
            if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
                return;
            }
            here.furn_set( examp, furn_f_metal_smoking_rack );
            deployed_furniture( you, examp );
            break;
    }
}

void iexamine::open_safe( Character &, const tripoint_bub_ms &examp )
{
    if( !g->examine_ter_furn_faction_anger_check( examp ) ) {
        return;
    }
    add_msg( m_info, _( "You open the unlocked safe." ) );
    get_map().furn_set( examp, furn_f_safe_o );
}

void iexamine::workbench( Character &you, const tripoint_bub_ms &examp )
{
    map &here = get_map();

    if( get_option<bool>( "WORKBENCH_ALL_OPTIONS" ) ) {
        workbench_internal( you, examp, std::nullopt );
    } else {
        if( !here.i_at( examp ).empty() ) {
            g->pickup( examp );
        }
        if( item::type_is_defined( here.furn( examp ).obj().deployed_item ) ) {
            deployed_furniture( you, examp );
        }
    }
}

void iexamine::workbench_internal( Character &you, const tripoint_bub_ms &examp,
                                   const std::optional<vpart_reference> &part )
{
    std::vector<item_location> crafts;
    std::string name;
    bool is_undeployable = false;
    bool items_at_loc = false;
    map &here = get_map();

    if( part ) {
        name = part->part().name();
        for( item &it : part->items() ) {
            if( it.is_craft() ) {
                crafts.emplace_back( vehicle_cursor( part->vehicle(), part->part_index() ), &it );
            }
        }
    } else {
        const furn_t &fo = here.furn( examp ).obj();
        name = fo.name();
        if( item::type_is_defined( fo.deployed_item ) ) {
            is_undeployable = true;
        }

        map_stack items_at_furn = here.i_at( examp );
        items_at_loc = !items_at_furn.empty();

        for( item &it : items_at_furn ) {
            if( it.is_craft() ) {
                crafts.emplace_back( map_cursor( tripoint_bub_ms( examp ) ), &it );
            }
        }
    }

    uilist amenu;

    enum option : int {
        start_craft = 0,
        repeat_craft,
        start_long_craft,
        work_on_craft,
        get_items,
        undeploy
    };

    amenu.text = string_format( pgettext( "furniture", "What to do at the %s?" ), name );
    amenu.addentry( start_craft,      true,            '1', _( "Craft items" ) );
    amenu.addentry( repeat_craft,     true,            '2', _( "Recraft last recipe" ) );
    amenu.addentry( start_long_craft, true,            '3', _( "Craft as long as possible" ) );
    amenu.addentry( work_on_craft,    !crafts.empty(), '4', _( "Work on craft or disassembly" ) );
    if( !part && here.has_items( examp ) ) {
        amenu.addentry( get_items,    items_at_loc,    'g', _( "Get items" ) );
    }
    if( is_undeployable ) {
        amenu.addentry( undeploy,     true,            't', _( "Take down the %s" ), name );
    }

    amenu.query();

    const option choice = static_cast<option>( amenu.ret );
    bool in_shell = you.has_active_mutation( trait_SHELL2 ) ||
                    you.has_active_mutation( trait_SHELL3 );
    bool shapeshift_handless = you.has_flag( json_flag_TEMPORARY_SHAPESHIFT_NO_HANDS );
    switch( choice ) {
        case start_craft: {
            if( in_shell ) {
                you.add_msg_if_player( m_info, _( "You can't craft while you're in your shell." ) );
            } else if( you.has_effect( effect_incorporeal ) ) {
                add_msg( m_info, _( "You lack the substance to affect anything." ) );
            } else if( shapeshift_handless ) {
                add_msg( m_info, _( "You don't have proper hands to do that." ) );
            } else {
                you.craft( examp );
            }
            break;
        }
        case repeat_craft: {
            if( in_shell ) {
                you.add_msg_if_player( m_info, _( "You can't craft while you're in your shell." ) );
            } else if( you.has_effect( effect_incorporeal ) ) {
                add_msg( m_info, _( "You lack the substance to affect anything." ) );
            } else if( shapeshift_handless ) {
                add_msg( m_info, _( "You don't have proper hands to do that." ) );
            } else {
                you.recraft( examp );
            }
            break;
        }
        case start_long_craft: {
            if( in_shell ) {
                you.add_msg_if_player( m_info, _( "You can't craft while you're in your shell." ) );
            } else if( you.has_effect( effect_incorporeal ) ) {
                add_msg( m_info, _( "You lack the substance to affect anything." ) );
            } else if( shapeshift_handless ) {
                add_msg( m_info, _( "You don't have proper hands to do that." ) );
            } else {
                you.long_craft( examp );
            }
            break;
        }
        case work_on_craft: {
            std::vector<std::string> item_names;
            for( item_location &it : crafts ) {
                if( it ) {
                    item_names.emplace_back( it->get_craft_listing_name( you ) );
                }
            }
            uilist amenu2( _( "Which craft or disassembly to work on?" ), item_names );

            if( amenu2.ret == UILIST_CANCEL ) {
                break;
            }

            item *selected_craft = crafts[amenu2.ret].get_item();

            if( !selected_craft ) {
                break;
            }

            if( selected_craft->typeId() == itype_disassembly ) {
                you.disassemble( crafts[amenu2.ret], true );
            } else {
                craft_resolve_overdue_passive( *selected_craft, calendar::turn, crafts[amenu2.ret] );
                if( !crafts[amenu2.ret] || !crafts[amenu2.ret].get_item() ) {
                    break;
                }
                selected_craft = crafts[amenu2.ret].get_item();
                if( selected_craft->is_awaiting_collection() ) {
                    craft_collect_finalized( crafts[amenu2.ret] );
                    break;
                }
                const recipe &rec = selected_craft->get_making();
                std::optional<std::vector<attention_plan>> chosen;
                if( rec.has_remaining_attention_steps( selected_craft->get_current_step() )
                    && you.is_avatar() ) {
                    chosen = show_craft_planning_modal( rec, you,
                                                        selected_craft->get_making_batch_size(),
                                                        selected_craft->get_current_step(),
                                                        selected_craft->get_step_plans(),
                                                        selected_craft );
                    if( !chosen ) {
                        break;
                    }
                }
                if( !you.can_continue_craft( *selected_craft ) ) {
                    break;
                }
                if( !you.has_recipe( &rec ) ) {
                    you.add_msg_player_or_npc(
                        _( "You don't know the recipe for the %s and can't continue crafting." ),
                        _( "<npcname> doesn't know the recipe for the %s and can't continue crafting." ),
                        rec.result_name() );
                    break;
                }
                if( chosen ) {
                    selected_craft->set_step_plans( std::move( *chosen ) );
                    selected_craft->set_crafter_id( you.getID() );
                    craft_apply_resume_replan( crafts[amenu2.ret] );
                }
                you.add_msg_player_or_npc(
                    pgettext( "in progress craft", "You start working on the %s." ),
                    pgettext( "in progress craft", "<npcname> starts working on the %s." ),
                    selected_craft->tname() );
                you.assign_activity( craft_activity_actor( crafts[amenu2.ret], false ) );
            }
            break;
        }
        case get_items: {
            g->pickup( examp );
            break;
        }
        case undeploy: {
            deployed_furniture( you, examp );
            break;
        }
    }
}

void iexamine::workout( Character &you, const tripoint_bub_ms &examp )
{
    if( !query_yn( _( "Use the %s to exercise?" ), get_map().furnname( examp ) ) ) {
        none( you, examp );
        return;
    }
    if( !g->examine_ter_furn_faction_anger_check( examp, std::nullopt, true ) ) {
        return;
    }
    you.assign_activity( workout_activity_actor( examp ) );
}

void iexamine::invalid( Character &/*you*/, const tripoint_bub_ms &examp )
{
    debugmsg( "Called invalid iexamine function on %s!", get_map().tername( examp ) );
}

/**
 * Given then name of one of the above functions, returns the matching function
 * pointer. If no match is found, defaults to iexamine::none but prints out a
 * debug message as a warning.
 * @param function_name The name of the function to get.
 * @return A function pointer to the specified function.
 */
iexamine_functions iexamine_functions_from_string( const std::string &function_name )
{
    struct function_data {
        translation name;
        iexamine_examine_function function;
    };

    static const std::map<std::string, function_data> function_map = {{
            { "none", { no_translation( "none" ), &iexamine::none } },
            { "deployed_furniture", { to_translation( "Take down or deploy furniture" ), &iexamine::deployed_furniture } },
            { "iso_recycler", { to_translation( "Use recycler" ), &iexamine::iso_recycler } },
            { "change_appearance", { to_translation( "Change your appearance" ), &iexamine::change_appearance } },
            { "genemill", { to_translation( "Use genemill" ), &iexamine::genemill } },
            { "nanofab", { to_translation( "Use nanofab" ), &iexamine::nanofab } },
            { "gaspump", { to_translation( "Use gas pump" ), &iexamine::gaspump } },
            { "atm", { to_translation( "Use ATM" ), &iexamine::atm } },
            { "vending", { to_translation( "Use vending machine" ), &iexamine::vending } },
            { "elevator", { to_translation( "Use elevator" ), &iexamine::elevator } },
            { "controls_gate", { to_translation( "Use control gate" ), &iexamine::controls_gate } },
            { "cardreader_robofac", { to_translation( "Use card reader" ), &iexamine::cardreader_robofac } },
            { "cardreader_fp", { to_translation( "Use card reader" ), &iexamine::cardreader_foodplace } },
            { "intercom", { to_translation( "Use intercom" ), &iexamine::intercom } },
            { "intercom_balthazar", { to_translation( "Use intercom" ), &iexamine::intercom_balthazar } },
            { "rubble", { to_translation( "Clear rubble" ), &iexamine::rubble } },
            { "chainfence", { to_translation( "Hop over" ), &iexamine::chainfence } },
            { "bars", { to_translation( "Try to slip through the bars" ), &iexamine::bars } },
            { "portable_structure", { to_translation( "Take down" ), &iexamine::portable_structure } },
            { "pit", { to_translation( "Cover the pit" ), &iexamine::pit } },
            { "pit_covered", { to_translation( "Uncover the pit" ), &iexamine::pit_covered } },
            { "thin_ice", { to_translation( "Check the thickness of ice" ), &iexamine::thin_ice } },
            { "safe", { to_translation( "Attempt to crack a safe" ), &iexamine::safe } },
            { "bulletin_board", { to_translation( "Arrange tasks of faction camp" ), &iexamine::bulletin_board } },
            { "pedestal_wyrm", { to_translation( "Interact with pedestal" ), &iexamine::pedestal_wyrm } },
            { "pedestal_temple", { to_translation( "Interact with pedestal" ), &iexamine::pedestal_temple } },
            { "door_peephole", { to_translation( "Use a peephole" ), &iexamine::door_peephole } },
            { "fswitch", { to_translation( "Flip the switch" ), &iexamine::fswitch } },
            { "flower_poppy", { to_translation( "Pick the poppy" ), &iexamine::flower_poppy } },
            { "flower_cactus", { to_translation( "Pick the cactus" ), &iexamine::flower_cactus } },
            { "fungus", { to_translation( "Touch the fungus" ), &iexamine::fungus } },
            { "flower_dahlia", { to_translation( "Check the dahlia" ), &iexamine::flower_dahlia } },
            { "flower_marloss", { to_translation( "Pick the marloss flower" ), &iexamine::flower_marloss } },
            { "dirtmound", { to_translation( "Plant seeds" ), &iexamine::dirtmound } },
            { "aggie_plant", { to_translation( "Harvest plants" ), &iexamine::aggie_plant } },
            { "fvat_empty", { to_translation( "Use fermenting vat (empty)" ), &iexamine::fvat_empty } },
            { "fvat_full", { to_translation( "Use fermenting vat (full)" ), &iexamine::fvat_full } },
            { "compost_empty", { to_translation( "Use composter (empty)" ), &iexamine::compost_empty } },
            { "compost_full", { to_translation( "Use composter (full)" ), &iexamine::compost_full } },
            { "keg", { to_translation( "Use keg" ), &iexamine::keg } },
            { "harvest_furn_nectar", { to_translation( "Harvest nectar" ), &iexamine::harvest_furn_nectar } },
            { "harvest_furn", { to_translation( "Harvest" ), &iexamine::harvest_furn } },
            { "harvest_ter_nectar", { to_translation( "Harvest nectar" ), &iexamine::harvest_ter_nectar } },
            { "harvest_ter", { to_translation( "Harvest" ), &iexamine::harvest_ter } },
            { "clear_overgrown", { to_translation( "Clear overgrown plants" ), &iexamine::clear_overgrown } },
            { "harvest_plant_ex", { to_translation( "Harvest" ), &iexamine::harvest_plant_ex } },
            { "harvested_plant", { to_translation( "Harvest" ), &iexamine::harvested_plant } },
            { "shrub_marloss", { to_translation( "Pick marloss bush" ), &iexamine::shrub_marloss } },
            { "translocator", { to_translation( "Use translocator" ), &iexamine::translocator } },
            { "tree_marloss", { to_translation( "Pick marloss tree" ), &iexamine::tree_marloss } },
            { "tree_hickory", { to_translation( "Pick hickory tree" ), &iexamine::tree_hickory } },
            { "tree_maple", { to_translation( "Tap the maple tree" ), &iexamine::tree_maple } },
            { "tree_maple_tapped", { to_translation( "Harvest maple sap" ), &iexamine::tree_maple_tapped } },
            { "shrub_wildveggies", { to_translation( "Harvest wild veggies" ), &iexamine::shrub_wildveggies } },
            { "water_source", { to_translation( "Use provided liquid" ), &iexamine::water_source } },
            { "finite_water_source", { to_translation( "Use provided liquid" ), &iexamine::finite_water_source } },
            { "reload_furniture", { to_translation( "Reload" ), &iexamine::reload_furniture } },
            { "curtains", { to_translation( "Use curtains" ), &iexamine::curtains } },
            { "sign", { to_translation( "Read sign" ), &iexamine::sign } },
            { "pay_gas", { to_translation( "Pay for fuel" ), &iexamine::pay_gas } },
            { "gunsafe_el", { to_translation( "Try to hack e-safe" ), &iexamine::gunsafe_el } },
            { "locked_object", { to_translation( "Try to open" ), &iexamine::locked_object } },
            { "locked_object_pickable", { to_translation( "Try to lockpick" ), &iexamine::locked_object_pickable } },
            { "kiln_empty", { to_translation( "Use kiln (empty)" ), &iexamine::kiln_empty } },
            { "kiln_full", { to_translation( "Use kiln (full)" ), &iexamine::kiln_full } },
            { "stook_empty", { to_translation( "Use stook" ), &iexamine::stook_empty } },
            { "stook_full", { to_translation( "Use stook" ), &iexamine::stook_full } },
            { "arcfurnace_empty", { to_translation( "Use arc furnace (empty)" ), &iexamine::arcfurnace_empty } },
            { "arcfurnace_full", { to_translation( "Use arc furnace (full)" ), &iexamine::arcfurnace_full } },
            { "autoclave_empty", { to_translation( "Use autoclave (empty)" ), &iexamine::autoclave_empty } },
            { "autoclave_full", { to_translation( "Use autoclave (full)" ), &iexamine::autoclave_full } },
            { "fireplace", { to_translation( "Set some fire" ), &iexamine::fireplace } },
            { "ledge", { to_translation( "Check the ledge" ), &iexamine::ledge } },
            { "autodoc", { to_translation( "Use autodoc" ), &iexamine::autodoc } },
            { "quern_examine", { to_translation( "Use quern" ), &iexamine::quern_examine } },
            { "smoker_options", { to_translation( "Use smoker" ), &iexamine::smoker_options } },
            { "open_safe", { to_translation( "Open the safe" ), &iexamine::open_safe } },
            { "workbench", { to_translation( "Craft something" ), &iexamine::workbench } },
            { "workout", { to_translation( "Workout" ), &iexamine::workout } },
            { "invalid", { no_translation( "invalid" ), &iexamine::invalid } },
        }
    };

    static const std::set<std::string> harvestable_functions = {
        "harvest_furn_nectar",
        "harvest_furn",
        "harvest_ter_nectar",
        "harvest_ter",
        "harvest_plant",
    };

    auto iter = function_map.find( function_name );
    if( iter != function_map.end() ) {
        function_data func = iter->second;
        if( function_name == "none" ) {
            return iexamine_functions{&iexamine::always_false, func.function, func.name};
        } else if( function_name == "invalid" ) {
            return iexamine_functions{&iexamine::false_and_debugmsg, func.function, func.name};
        } else if( harvestable_functions.find( function_name ) != harvestable_functions.end() ) {
            return iexamine_functions{&iexamine::harvestable_now, func.function, func.name};
        } else {
            return iexamine_functions{&iexamine::always_true, func.function, func.name};
        }
    }

    //No match found
    debugmsg( "Could not find an iexamine function matching '%s'!", function_name );
    return iexamine_functions{&iexamine::always_false, &iexamine::none, no_translation( "invalid" ) };
}

void iexamine::practice_survival_while_foraging( Character &who )
{
    ///\EFFECT_INT Intelligence caps survival skill gains from foraging
    const int max_forage_skill = who.get_int() / 3 + 1;
    ///\EFFECT_SURVIVAL decreases survival skill gain from foraging (NEGATIVE)
    const int max_exp = 2 * ( max_forage_skill - static_cast<int>( who.get_skill_level(
                                  skill_survival ) ) );
    // Award experience for foraging attempt regardless of success
    who.practice( skill_survival, rng( 1, max_exp ), max_forage_skill );
}
