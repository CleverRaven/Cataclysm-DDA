#include "activity_handlers.h" // IWYU pragma: associated
#include "activity_item_handling.h" // IWYU pragma: associated

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "activity_actor_definitions.h"
#include "activity_type.h"
#include "avatar.h"
#include "basecamp.h"
#include "butchery.h"
#include "calendar.h"
#include "cata_utility.h"
#include "character.h"
#include "clzones.h"
#include "construction.h"
#include "coordinates.h"
#include "craft_command.h"
#include "craft_reservation.h"
#include "crafting.h"
#include "creature.h"
#include "creature_tracker.h"
#include "debug.h"
#include "enums.h"
#include "faction.h"
#include "field.h"
#include "field_type.h"
#include "fire.h"
#include "flag.h"
#include "game.h"
#include "game_constants.h"
#include "iexamine.h"
#include "item.h"
#include "item_components.h"
#include "item_contents.h"
#include "item_location.h"
#include "item_pocket.h"
#include "item_uid.h"
#include "itype.h"
#include "iuse.h"
#include "lightmap.h"
#include "map.h"
#include "map_iterator.h"
#include "map_scale_constants.h"
#include "map_selector.h"
#include "mapdata.h"
#include "messages.h"
#include "mtype.h"
#include "npc.h"
#include "options.h"
#include "overmapbuffer.h"
#include "pathfinding.h"
#include "pickup.h"
#include "player_activity.h"
#include "pocket_type.h"
#include "point.h"
#include "proficiency.h"
#include "recipe.h"
#include "recipe_dictionary.h"
#include "requirements.h"
#include "ret_val.h"
#include "stomach.h"
#include "temp_crafting_inventory.h"
#include "translation.h"
#include "translations.h"
#include "trap.h"
#include "units.h"
#include "value_ptr.h"
#include "veh_interact.h"
#include "veh_type.h"
#include "vehicle.h"
#include "vehicle_selector.h"
#include "visitable.h"
#include "vpart_position.h"
#include "vpart_range.h"
#include "weather.h"

static const activity_id ACT_BUILD( "ACT_BUILD" );
static const activity_id ACT_FETCH_REQUIRED( "ACT_FETCH_REQUIRED" );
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
static const activity_id ACT_MULTIPLE_STUDY( "ACT_MULTIPLE_STUDY" );
static const activity_id ACT_VEHICLE_DECONSTRUCTION( "ACT_VEHICLE_DECONSTRUCTION" );
static const activity_id ACT_VEHICLE_REPAIR( "ACT_VEHICLE_REPAIR" );

static const addiction_id addiction_alcohol( "alcohol" );

static const flag_id json_flag_CUT_HARVEST( "CUT_HARVEST" );
static const flag_id json_flag_MOP( "MOP" );
static const flag_id json_flag_NO_AUTO_CONSUME( "NO_AUTO_CONSUME" );

static const itype_id itype_battery( "battery" );
static const itype_id itype_disassembly( "disassembly" );
static const itype_id itype_log( "log" );
static const itype_id itype_soldering_iron( "soldering_iron" );
static const itype_id itype_water_faucet( "water_faucet" );
static const itype_id itype_welder( "welder" );

static const quality_id qual_AXE( "AXE" );
static const quality_id qual_BUTCHER( "BUTCHER" );
static const quality_id qual_CUT_FINE( "CUT_FINE" );
static const quality_id qual_DIG( "DIG" );
static const quality_id qual_FISHING_ROD( "FISHING_ROD" );
static const quality_id qual_GRASS_CUT( "GRASS_CUT" );
static const quality_id qual_SAW_M( "SAW_M" );
static const quality_id qual_SAW_W( "SAW_W" );
static const quality_id qual_WELD( "WELD" );

static const requirement_id requirement_data_mining_standard( "mining_standard" );
static const requirement_id requirement_data_mopping_standard( "mopping_standard" );
static const requirement_id requirement_data_multi_butcher( "multi_butcher" );
static const requirement_id requirement_data_multi_butcher_big( "multi_butcher_big" );
static const requirement_id requirement_data_multi_chopping_planks( "multi_chopping_planks" );
static const requirement_id requirement_data_multi_chopping_trees( "multi_chopping_trees" );
static const requirement_id requirement_data_multi_dissect( "multi_dissect" );
static const requirement_id
requirement_data_multi_farm_cut_harvesting( "multi_farm_cut_harvesting" );
static const requirement_id requirement_data_multi_farm_tilling( "multi_farm_tilling" );
static const requirement_id requirement_data_multi_fishing( "multi_fishing" );

static const ter_str_id ter_t_stump( "t_stump" );
static const ter_str_id ter_t_trunk( "t_trunk" );

static const trait_id trait_SAPROPHAGE( "SAPROPHAGE" );
static const trait_id trait_SAPROVORE( "SAPROVORE" );
static const trait_id trait_THRESH_MYCUS( "THRESH_MYCUS" );

static const trap_str_id tr_firewood_source( "tr_firewood_source" );

static const zone_type_id zone_type_( "" );
static const zone_type_id zone_type_AUTO_DRINK( "AUTO_DRINK" );
static const zone_type_id zone_type_AUTO_EAT( "AUTO_EAT" );
static const zone_type_id zone_type_CAMP_STORAGE( "CAMP_STORAGE" );
static const zone_type_id zone_type_CHOP_TREES( "CHOP_TREES" );
static const zone_type_id zone_type_CONSTRUCTION_BLUEPRINT( "CONSTRUCTION_BLUEPRINT" );
static const zone_type_id zone_type_DISASSEMBLE( "DISASSEMBLE" );
static const zone_type_id zone_type_DISSECT( "DISSECT" );
static const zone_type_id zone_type_FARM_PLOT( "FARM_PLOT" );
static const zone_type_id zone_type_FISHING_SPOT( "FISHING_SPOT" );
static const zone_type_id zone_type_LOOT_CORPSE( "LOOT_CORPSE" );
static const zone_type_id zone_type_LOOT_CUSTOM( "LOOT_CUSTOM" );
static const zone_type_id zone_type_LOOT_IGNORE( "LOOT_IGNORE" );
static const zone_type_id zone_type_LOOT_IGNORE_FAVORITES( "LOOT_IGNORE_FAVORITES" );
static const zone_type_id zone_type_LOOT_ITEM_GROUP( "LOOT_ITEM_GROUP" );
static const zone_type_id zone_type_LOOT_UNSORTED( "LOOT_UNSORTED" );
static const zone_type_id zone_type_LOOT_WOOD( "LOOT_WOOD" );
static const zone_type_id zone_type_MINING( "MINING" );
static const zone_type_id zone_type_MOPPING( "MOPPING" );
static const zone_type_id zone_type_SOURCE_FIREWOOD( "SOURCE_FIREWOOD" );
static const zone_type_id zone_type_STRIP_CORPSES( "STRIP_CORPSES" );
static const zone_type_id zone_type_STUDY_ZONE( "STUDY_ZONE" );
static const zone_type_id zone_type_UNLOAD_ALL( "UNLOAD_ALL" );
static const zone_type_id zone_type_VEHICLE_DECONSTRUCT( "VEHICLE_DECONSTRUCT" );
static const zone_type_id zone_type_VEHICLE_REPAIR( "VEHICLE_REPAIR" );

namespace
{
faction_id _fac_id( Character &you )
{
    faction const *fac = you.get_faction();
    return fac == nullptr ? faction_id() : fac->id;
}
} // namespace

static bool is_valid_study_book( const item &it, const Character &you,
                                 const std::set<skill_id> *skill_prefs )
{
    if( it.has_var( "activity_var" ) && it.get_var( "activity_var" ) != you.name ) {
        return false;
    }
    if( you.check_read_condition( it ) != read_condition_result::SUCCESS ) {
        return false;
    }
    // if zone has skill preferences, filter by them
    if( skill_prefs && it.is_book() && it.type->book ) {
        const skill_id &book_skill = it.type->book->skill;
        if( book_skill == skill_id::NULL_ID() ) {
            return false;
        }
        if( skill_prefs->count( book_skill ) == 0 ) {
            return false;
        }
    }
    return true;
}

static item_location find_study_book( const tripoint_abs_ms &zone_pos, Character &you )
{
    map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();
    const zone_data *zone = mgr.get_zone_at( zone_pos, zone_type_STUDY_ZONE, _fac_id( you ) );
    const std::set<skill_id> *skill_prefs = nullptr;
    if( zone && zone->has_options() ) {
        const study_zone_options *options = dynamic_cast<const study_zone_options *>
                                            ( &zone->get_options() );
        if( options ) {
            skill_prefs = options->get_skill_preferences( you.name );
        }
    }
    const tripoint_bub_ms zone_loc = here.get_bub( zone_pos );

    // items on the ground
    for( item &it : here.i_at( zone_loc ) ) {
        if( is_valid_study_book( it, you, skill_prefs ) ) {
            return item_location( map_cursor( zone_loc ), &it );
        }

        // books in containers
        if( it.has_pocket_type( pocket_type::CONTAINER ) ) {
            for( item *contained : it.all_items_container_top() ) {
                if( is_valid_study_book( *contained, you, skill_prefs ) ) {
                    item_location container_loc( map_cursor( zone_loc ), &it );
                    return item_location( container_loc, contained );
                }
            }
        }
    }
    return item_location();
}

namespace
{
/** Activity-associated item */
struct act_item {
    /// inventory item
    item_location loc;
    /// How many items need to be processed
    int count;
    /// Amount of moves that processing will consume
    int consumed_moves;

    act_item( const item_location &loc, int count, int consumed_moves )
        : loc( loc ),
          count( count ),
          consumed_moves( consumed_moves ) {}
};
} // namespace

namespace multi_activity_actor
{
void check_npc_revert( Character &you )
{
    if( you.is_npc() ) {
        npc *guy = dynamic_cast<npc *>( &you );
        if( guy ) {
            guy->revert_after_activity();
        }
    }
}

void call_off_fetch_and_task( Character &you )
{
    you.set_moves( 0 );
    you.activity = player_activity();
    you.backlog.clear();
    check_npc_revert( you );
}
} //namespace multi_activity_actor

// TODO: Deliberately unified with multidrop. Unify further.
static bool same_type( const std::list<item> &items )
{
    return std::all_of( items.begin(), items.end(), [&items]( const item & it ) {
        return it.type == items.begin()->type;
    } );
}

// Deprecated. See `contents_change_handler` and `Character::handle_contents_changed`
// for contents handling with item_location.
static bool handle_spillable_contents( Character &c, item &it, map &m )
{
    if( it.is_bucket_nonempty() ) {
        it.spill_open_pockets( c, /*avoid=*/&it );

        // If bucket is still not empty then player opted not to handle the
        // rest of the contents
        if( !it.empty() ) {
            c.add_msg_player_or_npc(
                _( "To avoid spilling its contents, you set your %1$s on the %2$s." ),
                _( "To avoid spilling its contents, <npcname> sets their %1$s on the %2$s." ),
                it.display_name(), m.name( c.pos_bub() )
            );
            m.add_item_or_charges( c.pos_bub(), it );
            return true;
        }
    }

    return false;
}

//try to put items into_vehicle .If fail,first try to add to character bag, then character try wield  it, last drop.
static std::vector<item_location> try_to_put_into_vehicle( Character &c, item_drop_reason reason,
        const std::list<item> &items,
        const vpart_reference &vpr )
{
    map &here = get_map();
    std::vector<item_location> result;
    if( items.empty() ) {
        return result;
    }
    c.invalidate_weight_carried_cache();
    vehicle_part &vp = vpr.part();
    vehicle &veh = vpr.vehicle();
    const tripoint_bub_ms where = veh.bub_part_pos( here, vp );
    int items_did_not_fit_count = 0;
    int into_vehicle_count = 0;
    const std::string part_name = vp.info().name();
    // can't use constant reference here because of the spill_contents()
    for( item it : items ) {
        if( handle_spillable_contents( c, it, here ) ) {
            continue;
        }

        if( it.made_of( phase_id::LIQUID ) ) {
            here.add_item_or_charges( c.pos_bub(), it );
            it.charges = 0;
        }

        if( std::optional<vehicle_stack::iterator> maybe_item = veh.add_item( here, vp, it ) ) {
            into_vehicle_count += it.count();
            result.emplace_back( vehicle_cursor( veh, vpr.part_index() ), &*maybe_item.value() );
            craft_relocated( result.back() );
        } else {
            if( it.count_by_charges() ) {
                // Maybe we can add a few charges in the trunk and the rest on the ground.
                int charges_added = 0;
                if( std::optional<vehicle_stack::iterator> part_in =
                        veh.add_charges_where( here, vp, it, charges_added ) ) {
                    result.emplace_back( vehicle_cursor( veh, vpr.part_index() ), &*part_in.value() );
                }
                it.mod_charges( -charges_added );
                into_vehicle_count += charges_added;
            }
            items_did_not_fit_count += it.count();
            //~ %1$s is item name, %2$s is vehicle name, %3$s is vehicle part name
            add_msg( m_mixed, _( "Unable to fit %1$s in the %2$s's %3$s." ), it.tname(), veh.name, part_name );
            // Retain item in inventory if overflow not too large/heavy or wield if possible otherwise drop on the ground
            if( c.can_pickVolume( it ) && c.can_pickWeight( it, false ) ) {
                result.push_back( c.i_add( it ) );
                craft_relocated( result.back() );
            } else if( !c.has_wield_conflicts( it ) && c.can_wield( it ).success() ) {
                c.wield( it );
                result.emplace_back( c.get_wielded_item() );
                craft_relocated( result.back() );
            } else {
                const std::string ter_name = here.name( where );
                //~ %1$s - item name, %2$s - terrain name
                add_msg( _( "The %1$s falls to the %2$s." ), it.tname(), ter_name );
                result.push_back( here.add_item_or_charges_ret_loc( where, it ) );
                craft_relocated( result.back() );
            }
        }
        it.handle_pickup_ownership( c );
    }

    if( same_type( items ) ) {
        const item &it = items.front();
        const int dropcount = items.size() * it.count();
        const std::string it_name = it.tname( dropcount );

        switch( reason ) {
            case item_drop_reason::deliberate:
                if( items_did_not_fit_count == 0 ) {
                    c.add_msg_player_or_npc(
                        n_gettext( "You put your %1$s in the %2$s's %3$s.",
                                   "You put your %1$s in the %2$s's %3$s.", dropcount ),
                        n_gettext( "<npcname> puts their %1$s in the %2$s's %3$s.",
                                   "<npcname> puts their %1$s in the %2$s's %3$s.", dropcount ),
                        it_name, veh.name, part_name
                    );
                } else if( into_vehicle_count > 0 ) {
                    c.add_msg_player_or_npc(
                        n_gettext( "You put some of your %1$s in the %2$s's %3$s.",
                                   "You put some of your %1$s in the %2$s's %3$s.", dropcount ),
                        n_gettext( "<npcname> puts some of their %1$s in the %2$s's %3$s.",
                                   "<npcname> puts some of their %1$s in the %2$s's %3$s.", dropcount ),
                        it_name, veh.name, part_name
                    );
                }
                break;
            case item_drop_reason::too_large:
                c.add_msg_if_player(
                    n_gettext(
                        "There's no room in your inventory for the %1$s, so you drop it into the %2$s's %3$s.",
                        "There's no room in your inventory for the %1$s, so you drop them into the %2$s's %3$s.",
                        dropcount ),
                    it_name, veh.name, part_name
                );
                break;
            case item_drop_reason::too_heavy:
                c.add_msg_if_player(
                    n_gettext( "The %1$s is too heavy to carry, so you drop it into the %2$s's %3$s.",
                               "The %1$s are too heavy to carry, so you drop them into the %2$s's %3$s.", dropcount ),
                    it_name, veh.name, part_name
                );
                break;
            case item_drop_reason::tumbling:
                c.add_msg_if_player(
                    m_bad,
                    n_gettext( "Your %1$s tumbles into the %2$s's %3$s.",
                               "Your %1$s tumble into the %2$s's %3$s.", dropcount ),
                    it_name, veh.name, part_name
                );
                break;
        }
    } else {
        switch( reason ) {
            case item_drop_reason::deliberate:
                c.add_msg_player_or_npc(
                    _( "You put several items in the %1$s's %2$s." ),
                    _( "<npcname> puts several items in the %1$s's %2$s." ),
                    veh.name, part_name
                );
                break;
            case item_drop_reason::too_large:
            case item_drop_reason::too_heavy:
            case item_drop_reason::tumbling:
                c.add_msg_if_player(
                    m_bad, _( "Some items tumble into the %1$s's %2$s." ),
                    veh.name, part_name
                );
                break;
        }
    }
    return result;
}

static itype_id get_first_fertilizer_itype( Character &you, const tripoint_abs_ms &src )
{
    const zone_manager &mgr = zone_manager::get_manager();
    std::vector<zone_data> zones = mgr.get_zones( zone_type_FARM_PLOT, src, _fac_id( you ) );
    for( const zone_data &zone : zones ) {
        const itype_id fertilizer =
            dynamic_cast<const plot_options &>( zone.get_options() ).get_fertilizer();
        if( fertilizer.is_valid() ) {
            std::vector<item_location> fertilizer_inv = you.cache_get_items_with( fertilizer );
            fertilizer_inv.erase( std::remove_if( fertilizer_inv.begin(), fertilizer_inv.end(),
            []( const item_location & loc ) {
                return !loc || !craft_reservation::usable_by_automation( *loc );
            } ), fertilizer_inv.end() );
            if( fertilizer_inv.empty() ) {
                continue;
            }
            return fertilizer_inv.front()->typeId();
        }
    }
    return itype_id::NULL_ID();
}

std::vector<item_location> drop_on_map( Character &you, item_drop_reason reason,
                                        const std::list<item> &items,
                                        map *here, const tripoint_bub_ms &where )
{
    if( items.empty() ) {
        return {};
    }
    const std::string ter_name = here->name( where );
    const bool can_move_there = here->passable_through( where );

    if( same_type( items ) ) {
        const item &it = items.front();
        const int dropcount = items.size() * it.count();
        const std::string it_name = it.tname( dropcount );

        switch( reason ) {
            case item_drop_reason::deliberate:
                if( can_move_there ) {
                    you.add_msg_player_or_npc(
                        n_gettext( "You drop your %1$s on the %2$s.",
                                   "You drop your %1$s on the %2$s.", dropcount ),
                        n_gettext( "<npcname> drops their %1$s on the %2$s.",
                                   "<npcname> drops their %1$s on the %2$s.", dropcount ),
                        it_name, ter_name
                    );
                } else {
                    you.add_msg_player_or_npc(
                        n_gettext( "You put your %1$s in the %2$s.",
                                   "You put your %1$s in the %2$s.", dropcount ),
                        n_gettext( "<npcname> puts their %1$s in the %2$s.",
                                   "<npcname> puts their %1$s in the %2$s.", dropcount ),
                        it_name, ter_name
                    );
                }
                break;
            case item_drop_reason::too_large:
                you.add_msg_if_player(
                    n_gettext( "There's no room in your inventory for the %s, so you drop it.",
                               "There's no room in your inventory for the %s, so you drop them.", dropcount ),
                    it_name
                );
                break;
            case item_drop_reason::too_heavy:
                you.add_msg_if_player(
                    n_gettext( "The %s is too heavy to carry, so you drop it.",
                               "The %s is too heavy to carry, so you drop them.", dropcount ),
                    it_name
                );
                break;
            case item_drop_reason::tumbling:
                you.add_msg_if_player(
                    m_bad,
                    n_gettext( "Your %1$s tumbles to the %2$s.",
                               "Your %1$s tumble to the %2$s.", dropcount ),
                    it_name, ter_name
                );
                break;
        }

        if( get_option<bool>( "AUTO_NOTES_DROPPED_FAVORITES" )
            && ( it.is_favorite
        || it.has_any_with( []( const item & it ) {
        return it.is_favorite;
    }, pocket_type::CONTAINER ) ) ) {
            const tripoint_abs_omt your_pos = you.pos_abs_omt();
            if( !overmap_buffer.has_note( your_pos ) ) {
                overmap_buffer.add_note( your_pos, it.display_name() );
            } else {
                overmap_buffer.add_note( your_pos, overmap_buffer.note( your_pos ) + "; " + it.display_name() );
            }
        }
    } else {
        switch( reason ) {
            case item_drop_reason::deliberate:
                if( can_move_there ) {
                    you.add_msg_player_or_npc(
                        _( "You drop several items on the %s." ),
                        _( "<npcname> drops several items on the %s." ),
                        ter_name
                    );
                } else {
                    you.add_msg_player_or_npc(
                        _( "You put several items in the %s." ),
                        _( "<npcname> puts several items in the %s." ),
                        ter_name
                    );
                }
                break;
            case item_drop_reason::too_large:
            case item_drop_reason::too_heavy:
            case item_drop_reason::tumbling:
                you.add_msg_if_player( m_bad, _( "Some items tumble to the %s." ), ter_name );
                break;
        }
    }
    std::vector<item_location> items_dropped;
    for( const item &it : items ) {
        // Use ret_loc variant so the item_location tracks the actual position,
        // which may differ from 'where' if the tile overflowed to an adjacent one.
        item_location dropped_loc = here->add_item_or_charges_ret_loc( where, it );
        if( dropped_loc.get_item() ) {
            craft_relocated( dropped_loc );
            items_dropped.push_back( std::move( dropped_loc ) );
        }
        // Create a new temporary, handle pickup ownership on it, immediately throw away the temporary??
        item( it ).handle_pickup_ownership( you );
    }

    you.recoil = MAX_RECOIL;
    you.invalidate_weight_carried_cache();

    return items_dropped;
}

void put_into_vehicle_or_drop( Character &you, item_drop_reason reason,
                               const std::list<item> &items )
{
    map &here = get_map();

    put_into_vehicle_or_drop( you, reason, items, &here, you.pos_bub( here ) );
}

std::vector<item_location> put_into_vehicle_or_drop( Character &you, item_drop_reason reason,
        const std::list<item> &items,
        map *here, const tripoint_bub_ms &where, bool force_ground )
{
    const std::optional<vpart_reference> vp = here->veh_at( where ).cargo();
    if( vp && !force_ground ) {
        return try_to_put_into_vehicle( you, reason, items, *vp );
    }

    // If dropping on the ground and it's on purpose, then it's now property of whoever owns this place.
    if( reason == item_drop_reason::deliberate ) {
        std::optional<basecamp *> bcp = overmap_buffer.find_camp( you.pos_abs_omt().xy() );
        if( bcp ) {
            if( basecamp *actual_camp = *bcp; actual_camp ) {
                if( !actual_camp->allowed_access_by( you, true ) ) {
                    std::list<item> copy_items = items;
                    for( item &copy : copy_items ) {
                        copy.set_owner( actual_camp->get_owner() );
                        copy.set_var( "Forfeited_at", to_turn<int>( calendar::turn ) );
                        copy.set_old_owner( you.get_faction_id() );
                    }
                    return drop_on_map( you, reason, copy_items, here, where );
                }
            }
        }
    }

    return drop_on_map( you, reason, items, here, where );
}

std::vector<item_location> put_into_vehicle_or_drop_ret_locs( Character &you,
        item_drop_reason reason,
        const std::list<item> &items, tripoint_bub_ms dest )
{
    map &here = get_map();

    // If they didn't specify somewhere to place, drop at the character's feet.
    if( dest == tripoint_bub_ms::invalid ) {
        dest = you.pos_bub( here );
    }

    return put_into_vehicle_or_drop_ret_locs( you, reason, items, &here, dest );
}

std::vector<item_location> put_into_vehicle_or_drop_ret_locs( Character &you,
        item_drop_reason reason,
        const std::list<item> &items,
        map *here, const tripoint_bub_ms &where, bool force_ground )
{
    const std::optional<vpart_reference> vp = here->veh_at( where ).cargo();
    if( vp && !force_ground ) {
        return try_to_put_into_vehicle( you, reason, items, *vp );
    }
    return drop_on_map( you, reason, items, here, where );
}

std::vector<item_location> activity_handlers::drop_fetched_items( Character &who,
        const std::list<item> &items, map *here, const tripoint_bub_ms &where )
{
    std::list<item> marked = items;
    for( item &it : marked ) {
        it.set_var( "activity_var", who.name );
    }
    std::vector<item_location> placed = put_into_vehicle_or_drop( who,
                                        item_drop_reason::deliberate, marked, here, where );
    for( const item_location &loc : placed ) {
        if( loc ) {
            who.may_activity_occupancy_after_end_items_loc.push_back( loc );
        }
    }
    return placed;
}

static double get_capacity_fraction( int capacity, int volume )
{
    // fraction of capacity the item would occupy
    // fr = 1 is for capacity smaller than is size of item
    // in such case, let's assume player does the trip for full cost with item in hands
    double fr = 1;

    if( capacity > volume ) {
        fr = static_cast<double>( volume ) / capacity;
    }

    return fr;
}

int activity_handlers::move_cost_inv( const item &it, const tripoint_bub_ms &src,
                                      const tripoint_bub_ms &dest )
{
    // to prevent potentially ridiculous number
    const int MAX_COST = 500;

    // it seems that pickup cost is flat 100
    // in function pick_one_up, variable moves_taken has initial value of 100
    // and never changes until it is finally used in function
    // remove_from_map_or_vehicle
    const int pickup_cost = 100;

    // drop cost for non-tumbling items (from inventory overload) is also flat 100
    // according to convert_to_items (it does contain todo to use calculated costs)
    const int drop_cost = 100;

    // typical flat ground move cost
    const int mc_per_tile = 100;

    Character &player_character = get_player_character();
    // only free inventory capacity
    const int inventory_capacity = units::to_milliliter( player_character.free_space() );

    const int item_volume = units::to_milliliter( it.volume() );

    const double fr = get_capacity_fraction( inventory_capacity, item_volume );

    // approximation of movement cost between source and destination
    const int move_cost = mc_per_tile * rl_dist( src, dest ) * fr;

    return std::min( pickup_cost + drop_cost + move_cost, MAX_COST );
}

int activity_handlers::move_cost_cart(
    const item &it, const tripoint_bub_ms &src, const tripoint_bub_ms &dest,
    const units::volume &capacity )
{
    // to prevent potentially ridiculous number
    const int MAX_COST = 500;

    // cost to move item into the cart
    const int pickup_cost = Pickup::cost_to_move_item( get_player_character(), it );

    // cost to move item out of the cart
    const int drop_cost = pickup_cost;

    // typical flat ground move cost
    const int mc_per_tile = 100;

    // only free cart capacity
    const int cart_capacity = units::to_milliliter( capacity );

    const int item_volume = units::to_milliliter( it.volume() );

    const double fr = get_capacity_fraction( cart_capacity, item_volume );

    // approximation of movement cost between source and destination
    const int move_cost = mc_per_tile * rl_dist( src, dest ) * fr;

    return std::min( pickup_cost + drop_cost + move_cost, MAX_COST );
}

int activity_handlers::move_cost( const item &it, const tripoint_bub_ms &src,
                                  const tripoint_bub_ms &dest )
{
    // ?!??!?! This always checks the player regardless of who's doing the activity
    avatar &player_character = get_avatar();
    if( player_character.get_grab_type() == object_type::VEHICLE ) {
        const tripoint_bub_ms cart_position = player_character.pos_bub() + player_character.grab_point;
        if( const std::optional<vpart_reference> ovp = get_map().veh_at( cart_position ).cargo() ) {
            return move_cost_cart( it, src, dest, ovp->items().free_volume() );
        }
    }

    return move_cost_inv( it, src, dest );
}

// return true if activity was assigned.
// return false if it was not possible.
static bool vehicle_activity( Character &you, const tripoint_bub_ms &src_loc, int vpindex,
                              vehicle_action type )
{
    map &here = get_map();
    vehicle *veh = veh_pointer_or_null( here.veh_at( src_loc ) );
    if( !veh ) {
        return false;
    }
    time_duration time_to_take = 0_seconds;
    if( vpindex >= veh->part_count() ) {
        // if parts got removed during our work, we can't just carry on removing, we want to repair parts!
        // so just bail out, as we don't know if the next shifted part is suitable for repair.
        if( type == VEHICLE_REPAIR ) {
            return false;
        } else if( type == VEHICLE_REMOVE ) {
            vpindex = veh->get_next_shifted_index( vpindex, you );
            if( vpindex == -1 ) {
                return false;
            }
        }
    }
    const vehicle_part &vp = veh->part( vpindex );
    const vpart_info &vpi = vp.info();
    if( type == VEHICLE_REPAIR ) {
        const int frac = ( vp.damage() - vp.degradation() ) / ( vp.max_damage() - vp.degradation() );
        time_to_take = vpi.repair_time( you ) * frac;
    } else if( type == VEHICLE_REMOVE ) {
        time_to_take = vpi.removal_time( you );
    }
    you.assign_activity( vehicle_activity_actor( type, time_to_take, veh, here.get_abs( src_loc ),
                         tripoint_rel_ms::zero, veh->index_of_part( &vp ), vpi.id ) );
    // so , NPCs can remove the last part on a position, then there is no vehicle there anymore,
    // for someone else who stored that position at the start of their activity.
    // so we may need to go looking a bit further afield to find it , at activities end.
    you.activity_vehicle_part_index = -1;
    return true;
}

static void drop_moved_item( Character &you, const item &it, const tripoint_bub_ms &src,
                             const tripoint_bub_ms &dest, const activity_id &activity_to_restore )
{
    map &here = get_map();
    you.mod_moves( -activity_handlers::move_cost( it, src, dest ) );
    if( activity_to_restore == ACT_FETCH_REQUIRED ) {
        activity_handlers::drop_fetched_items( you, { it }, &here, dest );
    } else {
        put_into_vehicle_or_drop( you, item_drop_reason::deliberate, { it }, &here, dest );
    }
}

static void move_item( Character &you, item &it, const int quantity, const tripoint_bub_ms &src,
                       const tripoint_bub_ms &dest, const std::optional<vpart_reference> &vpr_src,
                       const activity_id &activity_to_restore = activity_id::NULL_ID() )
{
    item leftovers = it;

    if( quantity != 0 && it.count_by_charges() ) {
        // Reinserting leftovers happens after item removal to avoid stacking issues.
        leftovers.charges = it.charges - quantity;
        if( leftovers.charges > 0 ) {
            it.charges = quantity;
        }
    } else {
        leftovers.charges = 0;
    }

    map &here = get_map();
    // Check that we can pick it up.
    if( !it.made_of_from_type( phase_id::LIQUID ) ) {
        drop_moved_item( you, it, src, dest, activity_to_restore );
        // Remove from map or vehicle.
        if( vpr_src ) {
            vpr_src->vehicle().remove_item( vpr_src->part(), &it );
        } else {
            here.i_rem( src, &it );
        }
    }

    // If we didn't pick up a whole stack, put the remainder back where it came from.
    if( leftovers.charges > 0 ) {
        if( vpr_src ) {
            if( !vpr_src->vehicle().add_item( here, vpr_src->part(), leftovers ) ) {
                debugmsg( "SortLoot: Source vehicle failed to receive leftover charges." );
            }
        } else {
            here.add_item_or_charges( src, leftovers );
        }
    }
}

// loose first. top-level item holding anything reserved is skipped whole, as
// fill_requirement_inventory does; contained liquid would spill if taken out
static std::vector<item_location> fetchable_items_at( const tripoint_bub_ms &p )
{
    std::vector<item_location> loose;
    std::vector<item_location> contained;
    for( item &top : get_map().i_at( p ) ) {
        if( craft_reservation::contains_reserved( top ) ) {
            continue;
        }
        const item_location top_loc( map_cursor( p ), &top );
        loose.push_back( top_loc );
        top_loc.visit_contents( [&contained]( const item_location & node ) {
            if( !node->made_of_from_type( phase_id::LIQUID ) ) {
                contained.push_back( node );
            }
            return VisitResponse::NEXT;
        } );
    }
    loose.insert( loose.end(), contained.begin(), contained.end() );
    return loose;
}

// like item::use_amount, whatever's left inside is no longer sealed
static void unseal_source_pocket( const item_location &loc )
{
    if( item_pocket *const pocket = loc.parent_pocket() ) {
        pocket->unseal();
    }
}

// rest of a split stack stays in the container
static item take_out_of_container( item_location &loc, const int quantity )
{
    unseal_source_pocket( loc );
    item taken = loc->split( quantity );
    if( !taken.is_null() ) {
        loc.on_contents_changed();
        return taken;
    }
    taken = *loc;
    loc.remove_item();
    return taken;
}

namespace zone_sorting
{

// Cache routes computed by route_length() for reuse by route_to_destination().
// Avoids recomputing the same A* when the sorter probes route distance and
// then immediately routes to the same destination.
namespace
{
struct zone_route_cache {
    static constexpr size_t max_entries = 200;

    tripoint_bub_ms start;
    object_type grab_type = object_type::NONE;
    tripoint_rel_ms grab_point;
    int arm_str = 0;
    units::mass veh_mass = 0_gram;
    // destination -> route. Empty route means unreachable.
    std::unordered_map<tripoint_bub_ms, std::vector<tripoint_bub_ms>> entries;
    // FIFO eviction order -- front is oldest.
    std::deque<tripoint_bub_ms> insertion_order;
    bool initialized = false;

    void ensure_valid( const Character &who ) {
        object_type gt = object_type::NONE;
        tripoint_rel_ms gp;
        int cur_arm_str = 0;
        units::mass cur_veh_mass = 0_gram;
        if( who.is_avatar() ) {
            gt = who.as_avatar()->get_grab_type();
            gp = who.as_avatar()->grab_point;
            if( gt == object_type::VEHICLE ) {
                map &here = get_map();
                const tripoint_bub_ms veh_pos = who.pos_bub() + gp;
                const optional_vpart_position ovp = here.veh_at( veh_pos );
                if( ovp && ovp->vehicle().get_points().size() == 1 ) {
                    cur_arm_str = who.get_arm_str();
                    cur_veh_mass = ovp->vehicle().total_mass( here );
                }
            }
        }
        if( !initialized || start != who.pos_bub() || grab_type != gt ||
            grab_point != gp || arm_str != cur_arm_str || veh_mass != cur_veh_mass ) {
            start = who.pos_bub();
            grab_type = gt;
            grab_point = gp;
            arm_str = cur_arm_str;
            veh_mass = cur_veh_mass;
            entries.clear();
            insertion_order.clear();
            initialized = true;
        }
    }

    const std::vector<tripoint_bub_ms> *find( const tripoint_bub_ms &dest ) const {
        auto it = entries.find( dest );
        if( it != entries.end() ) {
            return &it->second;
        }
        return nullptr;
    }

    void store( const tripoint_bub_ms &dest, std::vector<tripoint_bub_ms> route ) {
        auto it = entries.find( dest );
        if( it != entries.end() ) {
            it->second = std::move( route );
            return;
        }
        while( entries.size() >= max_entries && !insertion_order.empty() ) {
            entries.erase( insertion_order.front() );
            insertion_order.pop_front();
        }
        entries.emplace( dest, std::move( route ) );
        insertion_order.push_back( dest );
    }
};

zone_route_cache g_route_cache;
} // namespace

bool route_to_destination( Character &you, player_activity &act,
                           const tripoint_bub_ms &dest, zone_activity_stage &stage )
{
    map &here = get_map();
    std::vector<tripoint_bub_ms> route;

    // Check if route_length() already computed a path for this destination.
    g_route_cache.ensure_valid( you );
    bool used_grab_routing = false;
    bool from_cache = false;
    if( const std::vector<tripoint_bub_ms> *cached = g_route_cache.find( dest ) ) {
        if( !cached->empty() ) {
            route = *cached;
            from_cache = true;
            used_grab_routing = ( you.is_avatar() &&
                                  you.as_avatar()->get_grab_type() == object_type::VEHICLE );
        }
    }

    if( route.empty() && !from_cache ) {
        // Use grab-aware A* when dragging a single-tile vehicle - searches over
        // (position, grab_direction) state so both player and cart can move.
        if( has_grabbed_single_tile_vehicle( you, here ) ) {
            // Single-tile vehicle: use grab-aware A*. If no path found,
            // treat as unreachable (don't fall back to player-only routing
            // which would cause cart collisions).
            used_grab_routing = true;
            route = route_with_grab( here, you, pathfinding_target::adjacent( dest ) );
        } else {
            route = here.route( you, pathfinding_target::adjacent( dest ) );
        }
    }

    add_msg_debug( debugmode::DF_ACTIVITY,
                   "route_to_dest: dest=(%d,%d) %s route_len=%zu %s",
                   dest.x(), dest.y(),
                   from_cache ? "cached" :
                   ( used_grab_routing ? "grab_astar" : "normal_astar" ),
                   route.size(),
                   route.empty() ? "FAILED" : "OK" );

    if( route.empty() ) {
        add_msg( m_info, _( "%s can't reach the source tile.  Try to sort out loot without a cart." ),
                 you.disp_name() );
        return false;
    }
    // set the destination and restart activity after player arrives there
    // note: we don't need to check for safe mode,
    // the activity will be restarted only if player arrives on destination tile
    stage = DO;
    you.set_destination( route, act );
    you.activity.set_to_null();
    return true;
}

bool sort_skip_item( Character &you, const item *it,
                     const std::vector<item_location> &other_activity_items,
                     bool ignore_favorite, const tripoint_abs_ms &src,
                     bool *spillable_skipped )
{
    const zone_manager &mgr = zone_manager::get_manager();

    // skip unpickable liquid
    if( !it->made_of_from_type( phase_id::SOLID ) ) {
        return true;
    }

    // skip nonempty spillable containers -- picking them up triggers the
    // interactive liquid dialog, which is inappropriate during automated
    // sorting.  Normal pickup also refuses these (pickup.cpp, ACT_INSERT_ITEM).
    if( it->is_bucket_nonempty() ) {
        if( spillable_skipped ) {
            *spillable_skipped = true;
        }
        return true;
    }

    // don't steal disassembly in progress
    if( it->has_var( "activity_var" ) ) {
        return true;
    }

    // don't move a provider a live unattended step has claimed, and don't copy a live
    // craft, which would strand its schedule under a dead uid
    if( craft_reservation::contains_reserved_or_live_craft( *it ) ) {
        return true;
    }

    // don't steal items from other activities, e.g. crafts in progress
    if( std::find_if( other_activity_items.begin(), other_activity_items.end(),
    [&it]( const item_location & activity_it ) {
    return activity_it.get_item() == it;
    } ) != other_activity_items.end() ) {
        return true;
    }

    // skip items not owned by you
    if( !it->is_owned_by( you, true ) ) {
        return true;
    }

    if( it->is_favorite && ignore_favorite ) {
        return true;
    }

    const faction_id fac_id = _fac_id( you );
    const zone_type_id zt_id = mgr.get_near_zone_type_for_item( *it, you.pos_abs(),
                               MAX_VIEW_DISTANCE, fac_id );
    // Skip items already at their destination regardless of whether the zone
    // is bound to terrain or vehicle cargo. Delivery tries cargo first, so
    // items often land in vehicle storage even at terrain-bound zones (e.g.,
    // a fridge appliance on a LOOT_FOOD tile). Binding-agnostic check
    // prevents infinite re-sort loops in that situation.
    if( zt_id != zone_type_LOOT_CUSTOM && zt_id != zone_type_LOOT_ITEM_GROUP &&
        mgr.has( zt_id, src, fac_id ) ) {
        return true;
    }
    if( ( zt_id == zone_type_LOOT_CUSTOM || zt_id == zone_type_LOOT_ITEM_GROUP ) &&
        mgr.custom_loot_has( src, it, zt_id, fac_id ) ) {
        return true;
    }

    return false;
}

unload_sort_options set_unload_options( Character &you, const tripoint_abs_ms &src,
                                        bool use_zone_type )
{
    const zone_manager &mgr = zone_manager::get_manager();
    unload_sort_options zone_sort_options;

    std::vector<zone_data const *> const zones = mgr.get_zones_at( src, zone_type_UNLOAD_ALL,
            _fac_id( you ) );

    // set rules from all zones in stack
    for( zone_data const *zone : zones ) {
        if( !zone->get_enabled() ) {
            continue;
        };
        unload_options const &options = dynamic_cast<const unload_options &>( zone->get_options() );
        zone_sort_options.unload_molle |= options.unload_molle();
        zone_sort_options.unload_mods |= options.unload_mods();
        zone_sort_options.unload_always |= options.unload_always();

        zone_sort_options.unload_sparse_only |= options.unload_sparse_only();
        if( options.unload_sparse_only() &&
            options.unload_sparse_threshold() > zone_sort_options.unload_sparse_threshold ) {
            zone_sort_options.unload_sparse_threshold = options.unload_sparse_threshold();
        }

        if( use_zone_type ) {
            zone_sort_options.ignore_favorite |= zone->get_type() == zone_type_LOOT_IGNORE_FAVORITES;
            zone_sort_options.unload_all |= zone->get_type() == zone_type_UNLOAD_ALL;
            zone_sort_options.unload_corpses |= zone->get_type() == zone_type_STRIP_CORPSES;
        }
    }
    return zone_sort_options;
}

zone_items populate_items( const tripoint_bub_ms &src_bub )
{
    map &here = get_map();
    const std::optional<vpart_reference> vp = here.veh_at( src_bub ).cargo();

    zone_items items;
    // Collect items from both vehicle cargo and ground at this tile.
    // The bool in each pair tracks whether the item is from vehicle cargo.
    if( vp ) {
        for( item &it : vp->items() ) {
            items.emplace_back( &it, true );
        }
    }
    for( item &it : here.i_at( src_bub ) ) {
        items.emplace_back( &it, false );
    }
    return items;
}

bool ignore_contents( Character &you, const tripoint_abs_ms &src )
{
    const zone_manager &mgr = zone_manager::get_manager();
    // check ignorable zones for ignore_contents enabled
    for( const auto &zone_type : ignorable_zone_types ) {
        // add zones using mgr.get_zones_at
        for( zone_data const *zone : mgr.get_zones_at( src, zone_type, _fac_id( you ) ) ) {
            ignorable_options const &options = dynamic_cast<const ignorable_options &>( zone->get_options() );
            if( options.get_ignore_contents() ) {
                return true;
            }
        }
    }
    return false;
}

bool ignore_zone_position( Character &you, const tripoint_abs_ms &src,
                           bool ignore_contents )
{
    const zone_manager &mgr = zone_manager::get_manager();
    map &here = get_map();
    const tripoint_bub_ms src_bub = here.get_bub( src );

    return mgr.has( zone_type_LOOT_IGNORE, src, _fac_id( you ) ) ||
           ignore_contents ||
           here.get_field( src_bub, fd_fire ) != nullptr ||
           !here.can_put_items_ter_furn( src_bub ) ||
           here.impassable_field_at( src_bub );
}

carry_gate_result carry_gate_check( Character &you, const item &it,
                                    const bool have_staged_items )
{
    // can_add(), not can_stash(): try_add() wields an item when no pocket fits,
    // so bulky things stay sortable with free hands
    if( !you.can_add( it ) ) {
        return carry_gate_result::no_space;
    }
    // TODO: haul items instead of skipping
    if( you.weight_carried() + it.weight() > you.max_pickup_capacity() ) {
        return carry_gate_result::knockdown;
    }
    if( have_staged_items &&
        you.weight_carried() + it.weight() > you.weight_capacity() ) {
        return carry_gate_result::over_capacity;
    }
    return carry_gate_result::ok;
}

// vehicle::add_item and map::add_item_or_charges silently fail at the count
// limits even when volume fits, so sort must pre-check to avoid bounce loops.
bool dest_has_capacity( const tripoint_abs_ms &dest, const zone_type_id &ztype,
                        const item &sample, const faction_id &fac )
{
    const zone_manager &mgr = zone_manager::get_manager();
    map &here = get_map();
    const tripoint_bub_ms dest_bub = here.get_bub( dest );
    const bool has_veh_zone = mgr.has_vehicle( ztype, dest, fac );
    const bool has_ter_zone = mgr.has_terrain( ztype, dest, fac );
    if( has_veh_zone ) {
        if( const std::optional<vpart_reference> vp_dest = here.veh_at( dest_bub ).cargo() ) {
            if( vp_dest->items().amount_can_fit( sample ) > 0 ) {
                return true;
            }
        }
        if( !has_ter_zone ) {
            return false;
        }
    }
    return static_cast<int>( here.i_at( dest_bub ).size() ) < MAX_ITEM_IN_SQUARE &&
           here.free_volume( dest_bub ) >= sample.volume();
}

static bool any_dest_has_capacity( const std::unordered_set<tripoint_abs_ms> &dests,
                                   const zone_type_id &ztype, const item &sample,
                                   const faction_id &fac )
{
    for( const tripoint_abs_ms &dest : dests ) {
        if( dest_has_capacity( dest, ztype, sample, fac ) ) {
            return true;
        }
    }
    return false;
}

bool has_items_to_sort( Character &you, const tripoint_abs_ms &src,
                        unload_sort_options zone_unload_options,
                        const std::vector<item_location> &other_activity_items,
                        const zone_items &items, bool *pickup_failure,
                        bool *spillable_skipped )
{
    const zone_manager &mgr = zone_manager::get_manager();
    const faction_id fac_id = _fac_id( you );
    const tripoint_abs_ms &abspos = you.pos_abs();

    *pickup_failure = false;

    // Any UNSORTED zone at src (terrain or vehicle) makes all items at that
    // tile eligible for sorting. The terrain/vehicle distinction only matters
    // at the destination (where items get placed), not at the source.
    const bool src_has_unsorted = mgr.has( zone_type_LOOT_UNSORTED, src, fac_id );
    const bool src_has_vehicle_unsorted = mgr.has_vehicle( zone_type_LOOT_UNSORTED, src, fac_id );

    // When grabbed cart sits on the source tile, items stay in cart cargo
    // (virtual pickup) so the player carry capacity check doesn't apply.
    bool virtual_pickup_available = false;
    if( you.is_avatar() && you.as_avatar()->get_grab_type() == object_type::VEHICLE ) {
        const tripoint_bub_ms cart_pos = you.pos_bub() + you.as_avatar()->grab_point;
        if( get_map().get_abs( cart_pos ) == src ) {
            virtual_pickup_available = get_map().veh_at( cart_pos ).cargo().has_value();
        }
    }

    // When the grabbed cart is at a terrain-only unsorted zone (no vehicle
    // zone), it's being used for transport - don't re-sort its cargo.
    // If there IS a vehicle zone on the cart, the user explicitly wants
    // the cart's cargo sorted.
    const bool skip_cart_cargo = virtual_pickup_available && !src_has_vehicle_unsorted;

    for( std::pair<item *, bool> it_pair : items ) {
        if( !src_has_unsorted ) {
            continue;
        }
        if( it_pair.second && skip_cart_cargo ) {
            continue;
        }

        item *it = it_pair.first;
        const zone_type_id dest_zone_type_id = mgr.get_near_zone_type_for_item( *it, abspos,
                                               MAX_VIEW_DISTANCE, fac_id );

        if( dest_zone_type_id == zone_type_id::NULL_ID() ) {
            continue;
        }

        // Virtual pickup only applies to vehicle items
        if( !( virtual_pickup_available && it_pair.second ) && !you.can_add( *it ) ) {
            bool vehicle_can_hold = false;
            if( you.is_avatar() && you.as_avatar()->get_grab_type() == object_type::VEHICLE ) {
                const tripoint_bub_ms cart_pos = you.pos_bub() + you.as_avatar()->grab_point;
                if( std::optional<vpart_reference> ovp = get_map().veh_at( cart_pos ).cargo() ) {
                    // Approximation: only checks volume, not weight or other cargo constraints.
                    // If this over-reports, the empty-pickup guard in stage_do handles it.
                    vehicle_can_hold = ovp->items().free_volume() >= it->volume();
                }
            }
            if( !vehicle_can_hold ) {
                *pickup_failure = true;
                continue;
            }
        }

        if( sort_skip_item( you, it, other_activity_items,
                            zone_unload_options.ignore_favorite, src, spillable_skipped ) ) {
            continue;
        }

        const std::unordered_set<tripoint_abs_ms> dest_set =
            mgr.get_near( dest_zone_type_id, abspos, MAX_VIEW_DISTANCE, it, fac_id );

        //if we're unloading all or a corpse
        if( zone_unload_options.unload_all || ( zone_unload_options.unload_corpses && it->is_corpse() ) ) {
            if( dest_set.empty() || zone_unload_options.unload_always ) {
                if( you.rate_action_unload( *it ) == hint_rating::good &&
                    !it->any_pockets_sealed() ) {
                    //we can unload this item, so stop here
                    return true;
                }

                // if unloading mods
                if( zone_unload_options.unload_mods ) {
                    // remove each mod, skip irremovable
                    for( const item *mod : it->gunmods() ) {
                        if( mod->is_irremovable() ) {
                            continue;
                        }
                        // we can remove a mod, so stop here
                        return true;
                    }
                }

                // if unloading molle
                if( zone_unload_options.unload_molle && !it->get_contents().get_added_pockets().empty() ) {
                    // we can unload the MOLLE, so stop here
                    return true;
                }
            }
        }
        if( !dest_set.empty() &&
            any_dest_has_capacity( dest_set, dest_zone_type_id, *it, fac_id ) ) {
            return true;
        }
    }
    return false;
}

bool can_unload( item *it )
{
    return it->made_of( phase_id::SOLID );
}

void add_item( const std::optional<vpart_reference> &vp,
               const tripoint_bub_ms &src_bub,
               const item &it )
{
    map &here = get_map();
    if( vp ) {
        vp->vehicle().add_item( here, vp->part(), it );
    } else {
        here.add_item_or_charges( src_bub, it );
    }
}

void remove_item( const std::optional<vpart_reference> &vp,
                  const tripoint_bub_ms &src_bub,
                  item *it )
{
    map &here = get_map();
    if( vp ) {
        vp->vehicle().remove_item( vp->part(), it );
    } else {
        here.i_rem( src_bub, it );
    }
}

std::optional<bool> unload_item( Character &you, const tripoint_abs_ms &src,
                                 unload_sort_options zone_unload_options, const std::optional<vpart_reference> &vpr_src,
                                 item_location it, const std::unordered_set<tripoint_abs_ms> &dest_set,
                                 int &num_processed )
{
    const zone_manager &mgr = zone_manager::get_manager();
    const faction_id fac_id = _fac_id( you );
    map &here = get_map();
    const tripoint_bub_ms src_bub = here.get_bub( src );
    const tripoint_abs_ms &abspos = you.pos_abs();
    // if this item isn't going anywhere and its not sealed
    // check if it is in a unload zone or a strip corpse zone
    // then we should unload it and see what is inside
    bool move_and_reset = false;
    bool moved_something = false;

    // teleport an item from container to ground
    // TODO: less egregious than teleporting over a distance, but still not good
    auto unload_teleport_item = [&you, &src_bub, &vpr_src, &it]( item * contained ) {
        move_item( you, *contained, contained->count(), src_bub, src_bub, vpr_src );
        it.remove_item( *contained );
    };

    if( mgr.has_near( zone_type_UNLOAD_ALL, abspos, 1, fac_id ) ||
        ( mgr.has_near( zone_type_STRIP_CORPSES, abspos, 1, fac_id ) && it->is_corpse() ) ) {
        if( dest_set.empty() || zone_unload_options.unload_always ) {

            if( you.rate_action_unload( *it ) == hint_rating::good &&
                !it->any_pockets_sealed() ) {

                //first, count items by type at top-level
                std::unordered_map<itype_id, int> item_counts;
                if( zone_unload_options.unload_sparse_only ) {
                    for( item *contained : it->all_items_top( pocket_type::CONTAINER ) ) {
                        if( zone_sorting::can_unload( contained ) ) {
                            item_counts[contained->typeId()]++;
                        }
                        if( you.get_moves() <= 0 ) {
                            return std::nullopt;
                        }
                    }
                }

                //unload all containers
                //if the item count is below the sparse threshold set above, don't unload
                for( item *contained : it->all_items_top( pocket_type::CONTAINER ) ) {
                    if( zone_sorting::can_unload( contained ) ) {
                        if( zone_unload_options.unload_sparse_only &&
                            item_counts[contained->typeId()] > zone_unload_options.unload_sparse_threshold ) {
                            continue;
                        }
                        unload_teleport_item( contained );
                        moved_something = true;
                    }
                    if( you.get_moves() <= 0 ) {
                        return std::nullopt;
                    }
                }

                //unload all magazines
                for( item *contained : it->all_items_top( pocket_type::MAGAZINE ) ) {
                    if( zone_sorting::can_unload( contained ) ) {
                        if( it->is_ammo_belt() ) {
                            if( it->type->magazine->linkage ) {
                                item link( *it->type->magazine->linkage, calendar::turn, contained->count() );
                                zone_sorting::add_item( vpr_src, src_bub, link );
                            }
                        }
                        unload_teleport_item( contained );
                        moved_something = true;
                    }

                    // destroy fully unloaded magazines
                    if( it->has_flag( flag_MAG_DESTROY ) && it->ammo_remaining() == 0 ) {
                        zone_sorting::remove_item( vpr_src, src_bub, it.get_item() );
                        num_processed = std::max( num_processed - 1, 0 );
                        return std::nullopt;
                    }

                    if( you.get_moves() <= 0 ) {
                        return std::nullopt;
                    }
                }

                //unload all magazine wells
                for( item *contained : it->all_items_top( pocket_type::MAGAZINE_WELL ) ) {
                    if( zone_sorting::can_unload( contained ) ) {
                        unload_teleport_item( contained );
                        moved_something = true;
                    }
                }

            }

            // if unloading mods
            if( zone_unload_options.unload_mods ) {
                // remove each mod, skip irremovable
                for( item *mod : it->gunmods() ) {
                    if( mod->is_irremovable() ) {
                        continue;
                    }
                    you.gunmod_remove( *it, *mod );
                    // need to return so the remove gunmod activity starts
                    return std::nullopt;
                }
            }

            // if unloading molle
            if( zone_unload_options.unload_molle ) {
                while( !it->get_contents().get_added_pockets().empty() ) {
                    item removed = it->get_contents().remove_pocket( 0 );
                    move_item( you, removed, 1, src_bub, src_bub, vpr_src );
                    moved_something = true;
                    if( you.get_moves() <= 0 ) {
                        return std::nullopt;
                    }
                }
            }

            // after dumping items go back to start of activity loop
            // so that can re-assess the items in the tile
            // perhaps move the last item first however
            if( zone_unload_options.unload_always && moved_something ) {
                move_and_reset = true;
            } else if( moved_something ) {
                return std::nullopt;
            }
        }
    }
    return move_and_reset;
}

//TODO: teleports item without picking it up; remove this behavior
void move_item( Character &you, const std::optional<vpart_reference> &vpr_src,
                const tripoint_bub_ms &src_bub, const std::unordered_set<tripoint_abs_ms> &dest_set,
                item &it, int &num_processed )
{
    map &here = get_map();

    for( const tripoint_abs_ms &dest : dest_set ) {
        const tripoint_bub_ms dest_loc = here.get_bub( dest );
        units::volume free_space;

        //Check destination for cargo part
        if( const std::optional<vpart_reference> ovp = here.veh_at( dest_loc ).cargo() ) {
            free_space = ovp->items().free_volume();
        } else {
            free_space = here.free_volume( dest_loc );
        }

        // skip tiles with inaccessible furniture, like filled charcoal kiln
        if( !here.can_put_items_ter_furn( dest_loc ) ||
            static_cast<int>( here.i_at( dest_loc ).size() ) >= MAX_ITEM_IN_SQUARE ) {
            continue;
        }

        // check free space at destination
        if( free_space >= it.volume() ) {
            move_item( you, it, it.count(), src_bub, dest_loc, vpr_src );

            // moved item away from source so decrement
            if( num_processed > 0 ) {
                --num_processed;
            }
            break;
        }
    }
}
int route_length( const Character &you, const tripoint_bub_ms &dest )
{
    if( square_dist( you.pos_bub(), dest ) <= 1 ) {
        return 0;
    }

    g_route_cache.ensure_valid( you );

    if( const std::vector<tripoint_bub_ms> *cached = g_route_cache.find( dest ) ) {
        return cached->empty() ? INT_MAX : static_cast<int>( cached->size() );
    }

    map &here = get_map();
    std::vector<tripoint_bub_ms> route;

    if( has_grabbed_single_tile_vehicle( you, here ) ) {
        route = route_with_grab( here, you, pathfinding_target::adjacent( dest ) );
    } else {
        route = here.route( you, pathfinding_target::adjacent( dest ) );
    }

    g_route_cache.store( dest, route );
    return route.empty() ? INT_MAX : static_cast<int>( route.size() );
}

std::optional<tripoint_bub_ms> worst_drag_tile_on_route(
    const Character &who, const std::vector<tripoint_abs_ms> &dropoff_coords )
{
    if( !who.is_avatar() ||
        who.as_avatar()->get_grab_type() != object_type::VEHICLE ) {
        return std::nullopt;
    }
    map &here = get_map();
    const tripoint_bub_ms veh_pos = who.pos_bub() + who.as_avatar()->grab_point;
    const optional_vpart_position ovp = here.veh_at( veh_pos );
    if( !ovp || ovp->vehicle().get_points().size() != 1 ) {
        return std::nullopt;
    }
    if( dropoff_coords.empty() ) {
        return std::nullopt;
    }
    const tripoint_bub_ms dest_bub = here.get_bub( dropoff_coords.front() );
    // Trigger route computation and caching in g_route_cache.
    const int rlen = route_length( who, dest_bub );
    if( rlen == INT_MAX || rlen == 0 ) {
        return std::nullopt;
    }
    g_route_cache.ensure_valid( who );
    const std::vector<tripoint_bub_ms> *route = g_route_cache.find( dest_bub );
    if( !route || route->empty() ) {
        return std::nullopt;
    }
    vehicle &veh = ovp->vehicle();
    const units::mass cur_mass = veh.total_mass( here );
    int worst_req = 0;
    std::optional<tripoint_bub_ms> worst_tile;
    for( const tripoint_bub_ms &pos : *route ) {
        const int req = veh.drag_str_req_at( here, pos, cur_mass );
        if( req > worst_req ) {
            worst_req = req;
            worst_tile = pos;
        }
    }
    return worst_tile;
}

int viewport_bbox::width() const
{
    return max_corner.x() - min_corner.x();
}

int viewport_bbox::height() const
{
    return max_corner.y() - min_corner.y();
}

viewport_bbox calc_zone_bbox( const std::unordered_set<tripoint_abs_ms> &tiles )
{
    viewport_bbox bbox;
    if( tiles.empty() ) {
        return bbox;
    }
    auto it = tiles.begin();
    bbox.min_corner = *it;
    bbox.max_corner = *it;
    ++it;
    for( ; it != tiles.end(); ++it ) {
        const tripoint_abs_ms &p = *it;
        bbox.min_corner.x() = std::min( bbox.min_corner.x(), p.x() );
        bbox.min_corner.y() = std::min( bbox.min_corner.y(), p.y() );
        bbox.min_corner.z() = std::min( bbox.min_corner.z(), p.z() );
        bbox.max_corner.x() = std::max( bbox.max_corner.x(), p.x() );
        bbox.max_corner.y() = std::max( bbox.max_corner.y(), p.y() );
        bbox.max_corner.z() = std::max( bbox.max_corner.z(), p.z() );
    }
    bbox.centroid.x() = ( bbox.min_corner.x() + bbox.max_corner.x() ) / 2;
    bbox.centroid.y() = ( bbox.min_corner.y() + bbox.max_corner.y() ) / 2;
    bbox.centroid.z() = ( bbox.min_corner.z() + bbox.max_corner.z() ) / 2;
    return bbox;
}

bool expand_bbox( viewport_bbox &bbox, const tripoint_abs_ms &tile )
{
    bool grew = false;
    if( tile.x() < bbox.min_corner.x() ) {
        bbox.min_corner.x() = tile.x();
        grew = true;
    }
    if( tile.y() < bbox.min_corner.y() ) {
        bbox.min_corner.y() = tile.y();
        grew = true;
    }
    if( tile.x() > bbox.max_corner.x() ) {
        bbox.max_corner.x() = tile.x();
        grew = true;
    }
    if( tile.y() > bbox.max_corner.y() ) {
        bbox.max_corner.y() = tile.y();
        grew = true;
    }
    if( grew ) {
        bbox.centroid.x() = ( bbox.min_corner.x() + bbox.max_corner.x() ) / 2;
        bbox.centroid.y() = ( bbox.min_corner.y() + bbox.max_corner.y() ) / 2;
    }
    return grew;
}

bool expand_bbox_raw( tripoint_abs_ms &bbox_min, tripoint_abs_ms &bbox_max,
                      const tripoint_abs_ms &tile )
{
    bool grew = false;
    if( tile.x() < bbox_min.x() ) {
        bbox_min.x() = tile.x();
        grew = true;
    }
    if( tile.y() < bbox_min.y() ) {
        bbox_min.y() = tile.y();
        grew = true;
    }
    if( tile.x() > bbox_max.x() ) {
        bbox_max.x() = tile.x();
        grew = true;
    }
    if( tile.y() > bbox_max.y() ) {
        bbox_max.y() = tile.y();
        grew = true;
    }
    return grew;
}

int calc_target_zoom( int bbox_w, int bbox_h,
                      int visible_w, int visible_h, int current_zoom,
                      int saved_zoom, int padding )
{
    const int padded_w = bbox_w + padding;
    const int padded_h = bbox_h + padding;
    const int screen_px_w = visible_w * current_zoom;
    const int screen_px_h = visible_h * current_zoom;

    // 64 = most detail / fewest tiles, 4 = least detail / most tiles
    static const std::array<int, 5> zoom_levels = { 64, 32, 16, 8, 4 };
    int best = 4;  // fallback: most zoomed out
    for( const int z : zoom_levels ) {
        if( z > saved_zoom ) {
            continue;  // never zoom in beyond original
        }
        const int tiles_w = screen_px_w / z;
        const int tiles_h = screen_px_h / z;
        if( tiles_w >= padded_w && tiles_h >= padded_h ) {
            best = z;
            break;  // first (largest) that fits
        }
    }
    return best;
}
} //namespace zone_sorting

std::vector<tripoint_bub_ms> route_adjacent( const Character &you, const tripoint_bub_ms &dest )
{
    std::unordered_set<tripoint_bub_ms> passable_tiles;
    map &here = get_map();

    for( const tripoint_bub_ms &tp : here.points_in_radius( dest, 1 ) ) {
        if( tp != you.pos_bub() && here.passable_through( tp ) ) {
            passable_tiles.emplace( tp );
        }
    }

    const std::vector<tripoint_bub_ms> &sorted =
        get_sorted_tiles_by_distance( you.pos_bub(), passable_tiles );

    for( const tripoint_bub_ms &tp : sorted ) {
        std::vector<tripoint_bub_ms> route =
            here.route( you, pathfinding_target::point( tp ) );

        if( !route.empty() ) {
            return route;
        }
    }

    return {};
}

static std::vector<tripoint_bub_ms> route_best_workbench(
    const Character &you, const tripoint_bub_ms &dest )
{
    std::unordered_set<tripoint_bub_ms> passable_tiles;
    map &here = get_map();
    creature_tracker &creatures = get_creature_tracker();
    for( const tripoint_bub_ms &tp : here.points_in_radius( dest, 1 ) ) {
        if( tp == you.pos_bub() || ( here.passable_through( tp ) && !creatures.creature_at( tp ) ) ) {
            passable_tiles.insert( tp );
        }
    }
    // Make sure current tile is at first
    // so that the "best" tile doesn't change on reaching our destination
    // if we are near the best workbench
    std::vector<tripoint_bub_ms> sorted =
        get_sorted_tiles_by_distance( you.pos_bub(), passable_tiles );

    const auto cmp = [&]( const tripoint_bub_ms & a, const tripoint_bub_ms & b ) {
        float best_bench_multi_a = 0.0f;
        float best_bench_multi_b = 0.0f;
        for( const tripoint_bub_ms &adj : here.points_in_radius( a, 1 ) ) {
            if( here.dangerous_field_at( adj ) ) {
                continue;
            }
            if( const cata::value_ptr<furn_workbench_info> &wb = here.furn( adj ).obj().workbench ) {
                if( wb->multiplier > best_bench_multi_a ) {
                    best_bench_multi_a = wb->multiplier;
                }
            } else if( const std::optional<vpart_reference> vp = here.veh_at(
                           adj ).part_with_feature( "WORKBENCH", true ) ) {
                if( const std::optional<vpslot_workbench> &wb_info = vp->part().info().workbench_info ) {
                    if( wb_info->multiplier > best_bench_multi_a ) {
                        best_bench_multi_a = wb_info->multiplier;
                    }
                } else {
                    debugmsg( "part '%s' with WORKBENCH flag has no workbench info", vp->part().name() );
                }
            }
        }
        for( const tripoint_bub_ms &adj : here.points_in_radius( b, 1 ) ) {
            if( here.dangerous_field_at( adj ) ) {
                continue;
            }
            if( const cata::value_ptr<furn_workbench_info> &wb = here.furn( adj ).obj().workbench ) {
                if( wb->multiplier > best_bench_multi_b ) {
                    best_bench_multi_b = wb->multiplier;
                }
            } else if( const std::optional<vpart_reference> vp = here.veh_at(
                           adj ).part_with_feature( "WORKBENCH", true ) ) {
                if( const std::optional<vpslot_workbench> &wb_info = vp->part().info().workbench_info ) {
                    if( wb_info->multiplier > best_bench_multi_b ) {
                        best_bench_multi_b = wb_info->multiplier;
                    }
                } else {
                    debugmsg( "part '%s' with WORKBENCH flag has no workbench info", vp->part().name() );
                }
            }
        }
        return best_bench_multi_a > best_bench_multi_b;
    };
    std::stable_sort( sorted.begin(), sorted.end(), cmp );
    if( sorted.front() == you.pos_bub() ) {
        // We are on the best tile
        return {};
    }
    for( const tripoint_bub_ms &tp : sorted ) {
        std::vector<tripoint_bub_ms> route =
            here.route( you, pathfinding_target::point( tp ) );

        if( !route.empty() ) {
            return route;
        }
    }
    return {};

}

namespace
{

bool _can_construct(
    tripoint_bub_ms const &loc, construction_id const &idx, construction const &check,
    std::optional<construction_id> const &part_con_idx )
{
    return ( part_con_idx && *part_con_idx == check.id ) ||
           ( ( check.pre_terrain.find( idx->post_terrain ) == check.pre_terrain.end() ) &&
             can_construct( check, loc ) );
}

construction const *
_find_alt_construction( tripoint_bub_ms const &loc, construction_id const &idx,
                        std::optional<construction_id> const &part_con_idx,
                        std::function<bool( construction const & )> const &filter )
{
    std::vector<const construction *> cons = constructions_by_filter( filter );
    for( construction const *el : cons ) {
        if( _can_construct( loc, idx, *el, part_con_idx ) ) {
            return el;
        }
    }
    return nullptr;
}

template <class ID>
ID _get_id( construction_id const &idx )
{
    return idx->post_terrain.empty() ? ID() : ID( idx->post_terrain );
}

using checked_cache_t = std::vector<construction_id>;
construction const *_find_prereq( tripoint_bub_ms const &loc, construction_id const &idx,
                                  construction_id const &top_idx,
                                  std::optional<construction_id> const &part_con_idx, checked_cache_t &checked_cache )
{
    construction const *con = nullptr;
    std::vector<const construction *> cons = constructions_by_filter( [&idx, &top_idx](
    construction const & it ) {
        furn_id const f = top_idx->post_is_furniture ? _get_id<furn_id>( top_idx ) : furn_id();
        ter_id const t = top_idx->post_is_furniture ? ter_id() : _get_id<ter_id>( top_idx );
        return it.group != idx->group && !it.post_terrain.empty() &&
               ( idx->pre_terrain.find( it.post_terrain ) != idx->pre_terrain.end() )  &&
               // don't get stuck building and deconstructing the top level post_terrain
               ( it.pre_terrain.find( top_idx->post_terrain ) == it.pre_terrain.end() )  &&
               ( it.pre_flags.empty() || !has_pre_flags( it, f, t ) );
    } );

    for( construction const *gcon : cons ) {
        if( std::find( checked_cache.begin(), checked_cache.end(), gcon->id ) !=
            checked_cache.end() ) {
            continue;
        }
        checked_cache.emplace_back( gcon->id );
        if( _can_construct( loc, idx, *gcon, part_con_idx ) ) {
            return gcon;
        }
        // try to find a prerequisite of this prerequisite
        if( !gcon->pre_terrain.empty() || !gcon->pre_flags.empty() ) {
            con = _find_prereq( loc, gcon->id, top_idx, part_con_idx, checked_cache );
        }
        if( con != nullptr ) {
            return con;
        }
    }
    return nullptr;
}

bool already_done( construction const &build, tripoint_bub_ms const &loc )
{
    map &here = get_map();
    const furn_id &furn = here.furn( loc );
    const ter_id &ter = here.ter( loc );
    return !build.post_terrain.empty() &&
           ( ( !build.post_is_furniture && ter_id( build.post_terrain ) == ter ) ||
             ( build.post_is_furniture && furn_id( build.post_terrain ) == furn ) );
}

} // namespace

static activity_reason_info find_base_construction(
    Character &you,
    const tripoint_bub_ms &inv_from_loc,
    const tripoint_bub_ms &loc,
    const std::optional<construction_id> &part_con_idx,
    const construction_id &idx )
{
    if( already_done( idx.obj(), loc ) ) {
        return activity_reason_info::build( do_activity_reason::ALREADY_DONE, false, idx->id );
    }
    bool cc = can_construct( idx.obj(), loc );
    construction const *con = nullptr;

    if( !cc ) {
        // try to build a variant from the same group
        con = _find_alt_construction( loc, idx, part_con_idx, [&idx]( construction const & it ) {
            return it.group == idx->group;
        } );
        if( !idx->strict && con == nullptr ) {
            // try to build a pre-requisite from a different group, recursively
            checked_cache_t checked_cache;
            for( construction const *vcon : constructions_by_group( idx->group ) ) {
                con = _find_prereq( loc, vcon->id, vcon->id, part_con_idx, checked_cache );
                if( con != nullptr ) {
                    break;
                }
            }
        }
        cc = con != nullptr;
    }

    const construction &build = con == nullptr ? idx.obj() : *con;
    if( already_done( build, loc ) ) {
        return activity_reason_info::build( do_activity_reason::ALREADY_DONE, false, build.id );
    }
    if( !you.meets_skill_requirements( build ) ) {
        return activity_reason_info::build( do_activity_reason::DONT_HAVE_SKILL, false, build.id );
    }
    //if there's an appropriate partial construction on the tile, then we can work on it, no need to check inventories.
    if( part_con_idx ) {
        if( *part_con_idx != build.id ) {
            //have a partial construction which is not leading to the required construction
            return activity_reason_info::build( do_activity_reason::BLOCKING_TILE, false, idx );
        }
        return activity_reason_info::build( do_activity_reason::CAN_DO_CONSTRUCTION, true, build.id );
    }
    if( !cc ) {
        return activity_reason_info::build( do_activity_reason::BLOCKING_TILE, false, idx );
    }
    const temp_crafting_inventory &inv = you.crafting_inventory( inv_from_loc, PICKUP_RANGE );
    if( !player_can_build( you, inv, build, true ) ) {
        //can't build with current inventory, do not look for pre-req
        return activity_reason_info::build( do_activity_reason::NO_COMPONENTS, false, build.id );
    }
    return activity_reason_info::build( do_activity_reason::CAN_DO_CONSTRUCTION, true, build.id );
}

namespace multi_activity_actor
{

void fill_requirement_inventory( temp_crafting_inventory &temp_inv,
                                 const std::vector<tripoint_bub_ms> &loot_spots, Character &you,
                                 const activity_id &activity_to_restore, const bool in_loot_zones,
                                 const tripoint_bub_ms &src_loc )
{
    zone_manager &mgr = zone_manager::get_manager();
    units::volume volume_allowed;
    units::mass weight_allowed;
    static const auto check_weight_if = []( const activity_id & id ) {
        return id == ACT_MULTIPLE_FARM ||
               id == ACT_MULTIPLE_CHOP_PLANKS ||
               id == ACT_MULTIPLE_BUTCHER ||
               id == ACT_MULTIPLE_DISSECT ||
               id == ACT_VEHICLE_DECONSTRUCTION ||
               id == ACT_VEHICLE_REPAIR ||
               id == ACT_MULTIPLE_CHOP_TREES ||
               id == ACT_MULTIPLE_FISH ||
               id == ACT_MULTIPLE_MINE ||
               id == ACT_MULTIPLE_MOP;
    };
    const bool check_weight = check_weight_if( activity_to_restore ) || ( !you.backlog.empty() &&
                              check_weight_if( you.backlog.front().id() ) );

    if( check_weight ) {
        volume_allowed = you.free_space();
        weight_allowed = you.weight_capacity() - you.weight_carried();
    }

    bool found_welder = false;
    for( item *elem : you.inv_dump() ) {
        // temp_crafting_inventory holds references, so visit_items would still reach a
        // reserved provider inside an added container
        if( craft_reservation::contains_reserved( *elem ) ) {
            continue;
        }
        if( elem->has_quality( qual_WELD ) ) {
            found_welder = true;
        }
        temp_inv.add_item_loc( item_location( you, &*elem ) );
    }
    map &here = get_map();
    for( const tripoint_bub_ms &elem : loot_spots ) {
        // if we are searching for things to fetch, we can skip certain things.
        // if, however they are already near the work spot, then the crafting / inventory functions will have their own method to use or discount them.
        if( in_loot_zones ) {
            // skip tiles in IGNORE zone and tiles on fire
            // (to prevent taking out wood off the lit brazier)
            // and inaccessible furniture, like filled charcoal kiln
            if( mgr.has( zone_type_LOOT_IGNORE, here.get_abs( elem ), _fac_id( you ) ) ||
                here.dangerous_field_at( elem ) ||
                !here.can_put_items_ter_furn( elem ) ) {
                continue;
            }
        }
        for( item &elem2 : here.i_at( elem ) ) {
            if( in_loot_zones ) {
                if( elem2.made_of_from_type( phase_id::LIQUID ) ) {
                    continue;
                }

                if( check_weight ) {
                    // this fetch task will need to pick up an item. so check for its weight/volume before setting off.
                    if( elem2.volume() > volume_allowed ||
                        elem2.weight() > weight_allowed ) {
                        continue;
                    }
                }
            }
            if( craft_reservation::contains_reserved( elem2 ) ) {
                continue;
            }
            temp_inv.add_item_loc( item_location( map_cursor( elem ), &elem2 ) );
        }

        if( !in_loot_zones ) {
            if( const std::optional<vpart_reference> ovp = here.veh_at( elem ).cargo() ) {
                for( item &it : ovp->items() ) {
                    if( craft_reservation::contains_reserved( it ) ) {
                        continue;
                    }
                    temp_inv.add_item_loc( item_location( vehicle_cursor( ovp->vehicle(), ovp->part_index() ), &it ) );
                }
            }
        }
    }
    // use nearby welding rig without needing to drag it or position yourself on the right side of the vehicle.
    if( !found_welder ) {
        for( const tripoint_bub_ms &elem : here.points_in_radius( src_loc, PICKUP_RANGE - 1,
                PICKUP_RANGE - 1 ) ) {
            const std::optional<vpart_reference> &vp =
                here.veh_at( elem ).part_with_unreserved_tool( here, itype_welder );

            if( vp ) {
                const int veh_battery = vp->vehicle().fuel_left( here, itype_battery );

                item welder( itype_welder, calendar::turn_zero );
                welder.charges = veh_battery;
                welder.set_flag( flag_PSEUDO );
                temp_inv.add_item_copy( welder );
                item soldering_iron( itype_soldering_iron, calendar::turn_zero );
                soldering_iron.charges = veh_battery;
                soldering_iron.set_flag( flag_PSEUDO );
                temp_inv.add_item_copy( soldering_iron );
            }
        }
    }
}

bool are_requirements_nearby(
    const std::vector<tripoint_bub_ms> &loot_spots, const requirement_id &needed_things,
    Character &you, const activity_id &activity_to_restore, const bool in_loot_zones,
    const tripoint_bub_ms &src_loc )
{
    temp_crafting_inventory temp_inv;
    fill_requirement_inventory( temp_inv, loot_spots, you, activity_to_restore, in_loot_zones,
                                src_loc );
    return needed_things.obj().can_make_with_inventory( &you, temp_inv, is_crafting_component, 1,
            craft_flags::ignore_hammerspace );
}

} //namespace multi_activity_actor

//common function for deconstruction/repair
static activity_reason_info vehicle_work_can_do( const activity_id &, Character &you,
        const tripoint_bub_ms &src_loc, std::vector<int> &already_working_indexes,
        vehicle *veh )
{

    Character &player_character = get_player_character();
    map &here = get_map();

    if( !veh || veh->is_appliance() ) {
        return activity_reason_info::fail( do_activity_reason::NO_VEHICLE );
    }
    // if the vehicle is moving or player is controlling it.
    if( std::abs( veh->velocity ) > 100 || veh->player_in_control( here, player_character ) ) {
        return activity_reason_info::fail( do_activity_reason::NO_VEHICLE );
    }
    do_activity_reason result = do_activity_reason::NO_ZONE;
    for( const npc &guy : g->all_npcs() ) {
        if( &guy == &you ) {
            continue;
        }
        // If the NPC has an activity - make sure they're not duplicating work.
        tripoint_bub_ms guy_work_spot;
        if( guy.has_player_activity() &&
            guy.activity.placement != player_activity::invalid_place ) {
            guy_work_spot = here.get_bub( guy.activity.placement );
        }
        // If their position or intended position or player position/intended position
        // then discount, don't need to move each other out of the way.
        if( here.get_bub( player_character.activity.placement ) == src_loc ||
            guy_work_spot == src_loc || guy.pos_bub() == src_loc ||
            ( you.is_npc() && player_character.pos_bub() == src_loc ) ) {
            return activity_reason_info::fail( do_activity_reason::ALREADY_WORKING );
        }
        if( guy_work_spot != tripoint_bub_ms::zero ) {
            vehicle *other_veh = veh_pointer_or_null( here.veh_at( guy_work_spot ) );
            // working on same vehicle - store the index to check later.
            if( other_veh && other_veh == veh && guy.activity_vehicle_part_index != -1 ) {
                already_working_indexes.push_back( guy.activity_vehicle_part_index );
            }
        }
    }
    if( you.is_npc() && player_character.activity_vehicle_part_index != -1 ) {
        already_working_indexes.push_back( player_character.activity_vehicle_part_index );
    }
    return activity_reason_info::ok( result );
}

activity_reason_info multi_vehicle_deconstruct_activity_actor::multi_activity_can_do(
    Character &you,
    const tripoint_bub_ms &src_loc )
{
    const activity_id act = get_type();
    Character &player_character = get_player_character();
    map &here = get_map();

    std::vector<int> already_working_indexes;
    vehicle *veh = veh_pointer_or_null( here.veh_at( src_loc ) );

    activity_reason_info common_vehicle_work = vehicle_work_can_do( act, you, src_loc,
            already_working_indexes, veh );
    if( !common_vehicle_work.can_do ) {
        return common_vehicle_work;
    }
    do_activity_reason failed_work = common_vehicle_work.reason;

    // find out if there is a vehicle part here we can remove.
    std::vector<vehicle_part *> parts =
        veh->get_parts_at( &here, src_loc, "", part_status_flag::any );
    for( vehicle_part *part_elem : parts ) {
        const int vpindex = veh->index_of_part( part_elem, true );
        // if part is not on this vehicle, or if its attached to another part that needs to be removed first.
        if( vpindex < 0 || !veh->can_unmount( *part_elem ).success() ) {
            continue;
        }
        if( get_craft_reservations().vehicle_part_reserved(
                part_elem->get_base().uid().get_value() ) ) {
            continue;
        }
        const vpart_info &vpinfo = part_elem->info();
        // If removing this part would make the vehicle non-flyable, avoid it
        if( veh->would_removal_prevent_flyable( *part_elem, player_character ) ) {
            return activity_reason_info::fail( do_activity_reason::WOULD_PREVENT_VEH_FLYING );
        }
        // this is the same part that somebody else wants to work on, or already is.
        if( std::find( already_working_indexes.begin(), already_working_indexes.end(),
                       vpindex ) != already_working_indexes.end() ) {
            continue;
        }
        // don't have skill to remove it
        if( !you.meets_skill_requirements( vpinfo.removal_skills ) ) {
            if( failed_work == do_activity_reason::NO_ZONE ) {
                failed_work = do_activity_reason::DONT_HAVE_SKILL;
            }
            continue;
        }
        item base( vpinfo.base_item );
        const units::mass max_lift = you.best_nearby_lifting_assist( src_loc );
        const bool use_aid = max_lift >= base.weight();
        const bool use_str = you.can_lift( base );
        if( !( use_aid || use_str ) ) {
            failed_work = do_activity_reason::NO_COMPONENTS;
            continue;
        }
        const requirement_data &reqs = vpinfo.removal_requirements();
        const temp_crafting_inventory &inv = you.crafting_inventory( false );

        const bool can_make = reqs.can_make_with_inventory( &you, inv, is_crafting_component );
        you.set_value( "veh_index_type", vpinfo.name() );
        // temporarily store the intended index, we do this so two NPCs don't try and work on the same part at same time.
        you.activity_vehicle_part_index = vpindex;
        if( !can_make ) {
            return activity_reason_info::fail( do_activity_reason::NEEDS_VEH_DECONST );
        } else {
            return activity_reason_info::ok( do_activity_reason::NEEDS_VEH_DECONST );
        }
    }
    you.activity_vehicle_part_index = -1;
    return activity_reason_info::fail( failed_work );
}

activity_reason_info multi_vehicle_repair_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{
    const activity_id act = get_type();
    Character &player_character = get_player_character();
    map &here = get_map();

    std::vector<int> already_working_indexes;
    vehicle *veh = veh_pointer_or_null( here.veh_at( src_loc ) );

    activity_reason_info common_vehicle_work = vehicle_work_can_do( act, you, src_loc,
            already_working_indexes, veh );
    if( !common_vehicle_work.can_do ) {
        return common_vehicle_work;
    }
    do_activity_reason failed_work = common_vehicle_work.reason;

    // find out if there is a vehicle part here we can repair.
    std::vector<vehicle_part *> parts = veh->get_parts_at( &here, src_loc, "", part_status_flag::any );
    for( vehicle_part *part_elem : parts ) {
        const vpart_info &vpinfo = part_elem->info();
        int vpindex = veh->index_of_part( part_elem, true );
        // if part is undamaged or beyond repair - can skip it.
        if( !part_elem->is_repairable() ) {
            continue;
        }
        // If repairing this part would make the vehicle non-flyable, avoid it
        if( veh->would_repair_prevent_flyable( *part_elem, player_character ) ) {
            return activity_reason_info::fail( do_activity_reason::WOULD_PREVENT_VEH_FLYING );
        }
        if( std::find( already_working_indexes.begin(), already_working_indexes.end(),
                       vpindex ) != already_working_indexes.end() ) {
            continue;
        }
        // don't have skill to repair it

        if( !you.meets_skill_requirements( vpinfo.repair_skills ) ) {
            if( failed_work == do_activity_reason::NO_ZONE ) {
                failed_work = do_activity_reason::DONT_HAVE_SKILL;
            }
            continue;
        }
        const requirement_data &reqs = vpinfo.repair_requirements();
        const temp_crafting_inventory &inv =
            you.crafting_inventory( src_loc, PICKUP_RANGE - 1, false );
        const bool can_make = reqs.can_make_with_inventory( &you, inv, is_crafting_component );
        you.set_value( "veh_index_type", vpinfo.name() );
        // temporarily store the intended index, we do this so two NPCs don't try and work on the same part at same time.
        you.activity_vehicle_part_index = vpindex;
        if( !can_make ) {
            return activity_reason_info::fail( do_activity_reason::NEEDS_VEH_REPAIR );
        } else {
            return activity_reason_info::ok( do_activity_reason::NEEDS_VEH_REPAIR );
        }
    }
    you.activity_vehicle_part_index = -1;
    return activity_reason_info::fail( failed_work );
}

activity_reason_info multi_mine_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{

    map &here = get_map();

    if( !here.has_flag( ter_furn_flag::TFLAG_MINEABLE, src_loc ) ) {
        return activity_reason_info::fail( do_activity_reason::NO_ZONE );
    }
    std::vector<item *> mining_inv = you.items_with( [&you]( const item & itm ) {
        return craft_reservation::usable_by_automation( itm ) &&
               ( ( itm.has_flag( flag_DIG_TOOL ) && !itm.type->can_use( "JACKHAMMER" ) ) ||
                 ( itm.type->can_use( "JACKHAMMER" ) && itm.ammo_sufficient( &you ) ) );
    } );
    if( mining_inv.empty() ) {
        return activity_reason_info::fail( do_activity_reason::NEEDS_MINING );
    } else {
        return activity_reason_info::ok( do_activity_reason::NEEDS_MINING );
    }
}

activity_reason_info multi_mop_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{

    map &here = get_map();

    if( !here.terrain_moppable( src_loc ) ) {
        return activity_reason_info::fail( do_activity_reason::NO_ZONE );
    }

    // flag cache is fast negative only; a hit still pays for a filtered pass since the
    // cache can't express which mop a craft has claimed
    if( you.cache_has_item_with( json_flag_MOP ) &&
    !you.items_with( []( const item & itm ) {
    return craft_reservation::usable_by_automation( itm ) && itm.has_flag( json_flag_MOP );
    } ).empty() ) {
        return activity_reason_info::ok( do_activity_reason::NEEDS_MOP );
    } else {
        return activity_reason_info::fail( do_activity_reason::NEEDS_MOP );
    }
}

activity_reason_info multi_fish_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{

    map &here = get_map();

    if( !here.has_flag( ter_furn_flag::TFLAG_FISHABLE, src_loc ) ) {
        return activity_reason_info::fail( do_activity_reason::NO_ZONE );
    }
    std::vector<item *> rod_inv = you.items_with( [&you]( const item & itm ) {
        return craft_reservation::usable_by_automation( itm ) &&
               provider_quality_level( itm, qual_FISHING_ROD, &you, false ) >= 1;
    } );
    if( rod_inv.empty() ) {
        return activity_reason_info::fail( do_activity_reason::NEEDS_FISHING );
    } else {
        return activity_reason_info::ok( do_activity_reason::NEEDS_FISHING );
    }
}

activity_reason_info multi_chop_trees_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{

    map &here = get_map();

    const ter_id &t = here.ter( src_loc );
    if( t == ter_t_trunk || t == ter_t_stump || here.has_flag( ter_furn_flag::TFLAG_TREE, src_loc ) ) {
        if( you.has_unreserved_quality( qual_AXE ) ) {
            return activity_reason_info::ok( do_activity_reason::NEEDS_TREE_CHOPPING );
        } else {
            return activity_reason_info::fail( do_activity_reason::NEEDS_TREE_CHOPPING );
        }
    } else {
        return activity_reason_info::fail( do_activity_reason::NO_ZONE );
    }
}

activity_reason_info multi_butchery_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{
    map &here = get_map();

    std::vector<item> corpses;
    int big_count = 0;
    int small_count = 0;
    for( const item &i : here.i_at( src_loc ) ) {
        // make sure nobody else is working on that corpse right now
        if( i.is_corpse() &&
            ( !i.has_var( "activity_var" ) || i.get_var( "activity_var" ) == you.name ) ) {
            const mtype corpse = *i.get_mtype();
            if( corpse.size > creature_size::medium ) {
                big_count += 1;
            } else {
                small_count += 1;
            }
            corpses.push_back( i );
        }
    }
    if( corpses.empty() ) {
        return activity_reason_info::fail( do_activity_reason::NO_COMPONENTS );
    }
    bool b_rack_present = false;
    for( const tripoint_bub_ms &pt : here.points_in_radius( src_loc, 2 ) ) {
        if( here.has_flag_furn( ter_furn_flag::TFLAG_BUTCHER_EQ, pt ) ) {
            b_rack_present = true;
        }
    }
    if( !corpses.empty() ) {
        for( item &body : corpses ) {
            const mtype &corpse = *body.get_mtype();
            for( species_id species : corpse.species ) {
                if( you.empathizes_with_species( species ) ) {
                    return activity_reason_info::fail( do_activity_reason::REFUSES_THIS_WORK );
                }
            }
        }
        if( big_count > 0 && small_count == 0 ) {
            if( !b_rack_present ) {
                return activity_reason_info::fail( do_activity_reason::NO_ZONE );
            }
            if( you.has_unreserved_quality( quality_id( qual_BUTCHER ), 1 ) &&
                ( you.has_unreserved_quality( qual_SAW_W ) ||
                  you.has_unreserved_quality( qual_SAW_M ) ) ) {
                return activity_reason_info::ok( do_activity_reason::NEEDS_BIG_BUTCHERING );
            } else {
                return activity_reason_info::fail( do_activity_reason::NEEDS_BIG_BUTCHERING );
            }
        }
        if( ( big_count > 0 && small_count > 0 ) || ( big_count == 0 ) ) {
            // there are small corpses here, so we can ignore any big corpses here for the moment.
            if( you.has_unreserved_quality( qual_BUTCHER, 1 ) ) {
                return activity_reason_info::ok( do_activity_reason::NEEDS_BUTCHERING );
            } else {
                return activity_reason_info::fail( do_activity_reason::NEEDS_BUTCHERING );
            }
        }
    }
    return activity_reason_info::fail( do_activity_reason::NO_ZONE );
}

activity_reason_info multi_dissection_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{
    map &here = get_map();

    std::vector<item> corpses;
    for( const item &i : here.i_at( src_loc ) ) {
        // make sure nobody else is working on that corpse right now
        if( i.is_corpse() &&
            ( !i.has_var( "activity_var" ) || i.get_var( "activity_var" ) == you.name ) ) {
            const mtype corpse = *i.get_mtype();
            corpses.push_back( i );
        }
    }
    if( corpses.empty() ) {
        return activity_reason_info::fail( do_activity_reason::NO_COMPONENTS );
    }
    // Multi-dissection is refused if the corpses include species we empathize with
    for( item &body : corpses ) {
        const mtype &corpse = *body.get_mtype();
        for( species_id species : corpse.species ) {
            if( you.empathizes_with_species( species ) ) {
                return activity_reason_info::fail( do_activity_reason::REFUSES_THIS_WORK );
            }
        }
    }
    // We need a fine cutting implement
    if( you.has_unreserved_quality( qual_CUT_FINE, 1 ) ) {
        return activity_reason_info::ok( do_activity_reason::NEEDS_DISSECTING );
    } else {
        return activity_reason_info::fail( do_activity_reason::NEEDS_DISSECTING );
    }
}

activity_reason_info multi_read_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms & )
{
    const item_filter filter = [&you]( const item & i ) {
        // Check well lit after
        read_condition_result condition = you.check_read_condition( i );
        return condition == read_condition_result::SUCCESS ||
               condition == read_condition_result::TOO_DARK;
    };
    if( !you.items_with( filter ).empty() ) {
        return activity_reason_info::ok( do_activity_reason::NEEDS_BOOK_TO_LEARN );
    }
    // TODO: find books from zone?
    return activity_reason_info::fail( do_activity_reason::ALREADY_DONE );
}

activity_reason_info multi_study_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{
    map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();
    const tripoint_abs_ms abspos = here.get_abs( src_loc );
    if( !mgr.has( zone_type_STUDY_ZONE, abspos, _fac_id( you ) ) ) {
        return activity_reason_info::fail( do_activity_reason::NO_ZONE );
    }

    item_location book = find_study_book( abspos, you );
    if( book ) {
        book->set_var( "activity_var", you.name );
        return activity_reason_info::ok( do_activity_reason::NEEDS_BOOK_TO_LEARN );
    }

    return activity_reason_info::fail( do_activity_reason::ALREADY_DONE );
}

activity_reason_info multi_chop_planks_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{

    map &here = get_map();
    //are there even any logs there?
    for( item &i : here.i_at( src_loc ) ) {
        if( i.typeId() == itype_log ) {
            // do we have an axe?
            if( you.has_unreserved_quality( qual_AXE, 1 ) ) {
                return activity_reason_info::ok( do_activity_reason::NEEDS_CHOPPING );
            } else {
                return activity_reason_info::fail( do_activity_reason::NEEDS_CHOPPING );
            }
        }
    }
    return activity_reason_info::fail( do_activity_reason::NO_ZONE );
}

activity_reason_info multi_build_construction_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{

    map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();
    std::vector<zone_data> zones;

    zones = mgr.get_zones( zone_type_CONSTRUCTION_BLUEPRINT,
                           here.get_abs( src_loc ), _fac_id( you ) );
    const partial_con *part_con = here.partial_con_at( src_loc );
    std::optional<construction_id> part_con_idx;
    if( part_con ) {
        part_con_idx = part_con->id;
    }

    tripoint_bub_ms nearest_src_loc;
    if( square_dist( you.pos_bub(), src_loc ) == 1 ) {
        nearest_src_loc = you.pos_bub();
    } else {
        std::vector<tripoint_bub_ms> const route = route_adjacent( you, src_loc );
        if( route.empty() ) {
            return activity_reason_info::fail( do_activity_reason::BLOCKING_TILE );
        }
        nearest_src_loc = route.back();
    }
    if( !zones.empty() ) {
        const blueprint_options &options = dynamic_cast<const blueprint_options &>
                                           ( zones.front().get_options() );
        const construction_id index = options.get_index();
        return find_base_construction( you, nearest_src_loc, src_loc, part_con_idx,
                                       index );
    }
    return activity_reason_info::fail( do_activity_reason::NO_ZONE );
}
activity_reason_info multi_farm_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{

    map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();
    std::vector<zone_data> zones;

    zones = mgr.get_zones( zone_type_FARM_PLOT, here.get_abs( src_loc ), _fac_id( you ) );
    for( const zone_data &zone : zones ) {
        const plot_options &options = dynamic_cast<const plot_options &>( zone.get_options() );
        const itype_id seed = options.get_seed();
        ret_val<void>can_plant = !seed.is_empty() ?
                                 warm_enough_to_plant( src_loc, seed ) : ret_val<void>::make_success();

        if( here.has_flag_furn( ter_furn_flag::TFLAG_GROWTH_OVERGROWN, src_loc ) ) {
            return activity_reason_info::ok( do_activity_reason::NEEDS_CLEARING );
        }

        if( here.has_flag_furn( ter_furn_flag::TFLAG_GROWTH_HARVEST, src_loc ) ) {
            map_stack items = here.i_at( src_loc );
            const map_stack::iterator seed_iter =
            std::find_if( items.begin(), items.end(), []( const item & it ) {
                return it.is_seed();
            } );
            if( seed_iter == items.end() ) {
                debugmsg( "Missing seed item at %s", src_loc.to_string() );
                return activity_reason_info::fail( do_activity_reason::ALREADY_DONE );
            } else if( seed_iter->has_flag( json_flag_CUT_HARVEST ) ) {
                // The plant in this location needs a grass cutting tool.
                if( you.has_unreserved_quality( quality_id( qual_GRASS_CUT ), 1 ) ) {
                    return activity_reason_info::ok( do_activity_reason::NEEDS_CUT_HARVESTING );
                } else {
                    return activity_reason_info::fail( do_activity_reason::NEEDS_CUT_HARVESTING );
                }
            } else {
                // We can harvest this plant without any tools.
                return activity_reason_info::ok( do_activity_reason::NEEDS_HARVESTING );
            }
        }
        // there's a plant that isn't overgrown or harvestable, apply fertilizer if possible
        else if( here.has_flag_furn( ter_furn_flag::TFLAG_PLANT, src_loc ) &&
                 multi_farm_activity_actor::can_fertilize( you, src_loc ).success() &&
                 !get_first_fertilizer_itype( you, here.get_abs( src_loc ) ).is_null() ) {
            return activity_reason_info::ok( do_activity_reason::NEEDS_FERTILIZING );
        } else if( here.has_flag( ter_furn_flag::TFLAG_PLOWABLE, src_loc ) && !here.has_furn( src_loc ) ) {
            if( you.has_unreserved_quality( qual_DIG, 1 ) ) {
                // we have a shovel/hoe already, great
                return activity_reason_info::ok( do_activity_reason::NEEDS_TILLING );
            } else {
                // we need a shovel/hoe
                return activity_reason_info::fail( do_activity_reason::NEEDS_TILLING );
            }
            // do we have the required seed on our person?
            // If its a farm zone with no specified seed, and we've checked for tilling and harvesting.
            // then it means no further work can be done here
        } else if( !seed.is_empty() &&
                   can_plant.success() &&
                   here.has_flag_ter_or_furn( seed->seed->required_terrain_flag, src_loc ) ) {
            if( here.has_items( src_loc ) ) {
                return activity_reason_info::fail( do_activity_reason::BLOCKING_TILE );
            } else {
                if( you.cache_has_item_with( "is_seed", &item::is_seed, [&seed]( const item & it ) {
                return it.typeId() == itype_id( seed ) &&
                           craft_reservation::usable_by_automation( it );
                } ) ) {
                    return activity_reason_info::ok( do_activity_reason::NEEDS_PLANTING );
                }
                // didn't find the seed, but maybe there are overlapping farm zones
                // and another of the zones is for a seed that we have
                // so loop again, and return false once all zones are done.
            }

        } else {
            // Extra, specific messaging returned from warm_enough_to_plant()
            if( !can_plant.success() ) {
                you.add_msg_if_player( can_plant.c_str() );
            }
            // can't plant, till or harvest
            return activity_reason_info::fail( do_activity_reason::ALREADY_DONE );
        }

    }
    // looped through all zones, and only got here if its plantable, but have no seeds.
    return activity_reason_info::fail( do_activity_reason::NEEDS_PLANTING );
}

activity_reason_info fetch_required_activity_actor::multi_activity_can_do( Character &,
        const tripoint_bub_ms & )
{
    // We check if it's possible to get all the requirements for fetching at two other places:
    // 1. before we even assign the fetch activity and;
    // 2. when we form the src_set to loop through at the beginning of the fetch activity.
    return activity_reason_info::ok( do_activity_reason::CAN_DO_FETCH );
}

activity_reason_info multi_craft_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{
    // only npc is supported
    npc *p = you.as_npc();
    if( p ) {
        item_location to_craft = p->get_item_to_craft();
        if( to_craft && to_craft->is_craft() ) {
            const temp_crafting_inventory &inv = you.crafting_inventory( src_loc, PICKUP_RANGE, false );
            const recipe &r = to_craft->get_making();
            std::vector<std::vector<item_comp>> item_comp_vector =
                                                 to_craft->get_continue_reqs().get_components();
            std::vector<std::vector<quality_requirement>> quality_comp_vector;
            std::vector<std::vector<tool_comp>> tool_comp_vector;
            if( r.has_steps() ) {
                // Step recipes consume tools per step; gate continuation on the
                // current step's tools and qualities plus the recipe-root tools,
                // not the whole recipe, so a later step's tool cannot block the
                // current one.
                const int n_steps = static_cast<int>( r.steps().size() );
                const int cur = std::clamp( to_craft->get_current_step(), 0, n_steps - 1 );
                const recipe_step &step = r.steps()[cur];
                const requirement_data &root = r.root_requirements();
                quality_comp_vector = step.requirements.get_qualities();
                const std::vector<std::vector<quality_requirement>> &root_quals = root.get_qualities();
                quality_comp_vector.insert( quality_comp_vector.end(), root_quals.begin(),
                                            root_quals.end() );
                tool_comp_vector = step.requirements.get_tools();
                const std::vector<std::vector<tool_comp>> &root_tools = root.get_tools();
                tool_comp_vector.insert( tool_comp_vector.end(), root_tools.begin(), root_tools.end() );
            } else {
                quality_comp_vector = r.simple_requirements().get_qualities();
                tool_comp_vector = r.simple_requirements().get_tools();
            }
            requirement_data req = requirement_data( tool_comp_vector, quality_comp_vector, item_comp_vector );
            if( req.can_make_with_inventory( &you, inv, is_crafting_component ) ) {
                return activity_reason_info::ok( do_activity_reason::NEEDS_CRAFT );
            } else {
                return activity_reason_info( do_activity_reason::NEEDS_CRAFT, false, req );
            }
        }
    }
    return activity_reason_info::fail( do_activity_reason::ALREADY_DONE );
}

activity_reason_info multi_disassemble_activity_actor::multi_activity_can_do( Character &you,
        const tripoint_bub_ms &src_loc )
{

    map &here = get_map();
    // Is there anything to be disassembled?
    const temp_crafting_inventory &inv = you.crafting_inventory( src_loc, PICKUP_RANGE, false );
    requirement_data req;
    for( item &i : here.i_at( src_loc ) ) {
        // Skip items marked by other ppl.
        if( i.has_var( "activity_var" ) && i.get_var( "activity_var" ) != you.name ) {
            continue;
        }
        //unmark the item before check
        i.erase_var( "activity_var" );
        if( i.is_disassemblable() ) {
            // Are the requirements fulfilled?
            const recipe &r = recipe_dictionary::get_uncraft( ( i.typeId() == itype_disassembly ) ?
                              i.components.only_item().typeId() : i.typeId() );
            req = r.disassembly_requirements();
            if( !std::all_of( req.get_qualities().begin(),
            req.get_qualities().end(), [&inv, &you]( const std::vector<quality_requirement> &cur ) {
            return cur.empty() ||
                std::any_of( cur.begin(), cur.end(), [&inv, &you]( const quality_requirement & curr ) {
                    return curr.has( &you, inv, return_true<item> );
                } );
            } ) ) {
                continue;
            }
            if( !std::all_of( req.get_tools().begin(),
            req.get_tools().end(), [&inv, &you]( const std::vector<tool_comp> &cur ) {
            return cur.empty() || std::any_of( cur.begin(), cur.end(), [&inv, &you]( const tool_comp & curr ) {
                    return  curr.has( &you, inv, return_true<item> );
                } );
            } ) ) {
                continue;
            }
            // check passed, mark the item
            i.set_var( "activity_var", you.name );
            return activity_reason_info::ok( do_activity_reason::NEEDS_DISASSEMBLE );
        }
    }
    if( !req.is_null() || !req.is_empty() ) {
        // need tools
        return activity_reason_info( do_activity_reason::NEEDS_DISASSEMBLE, false, req );
    } else {
        // nothing to disassemble
        return activity_reason_info::fail( do_activity_reason::NO_COMPONENTS );
    }
}

namespace multi_activity_actor
{

bool can_do_in_dark( const activity_id &act_id )
{
    return act_id == ACT_MULTIPLE_MOP ||
           act_id == ACT_MOVE_LOOT ||
           act_id == ACT_FETCH_REQUIRED;
}

bool activity_reason_quit( do_activity_reason reason )
{
    return reason == do_activity_reason::DONT_HAVE_SKILL ||
           reason == do_activity_reason::NO_ZONE ||
           reason == do_activity_reason::NO_VEHICLE ||
           reason == do_activity_reason::ALREADY_DONE ||
           reason == do_activity_reason::BLOCKING_TILE ||
           reason == do_activity_reason::UNKNOWN_ACTIVITY;
}

bool activity_reason_continue( do_activity_reason reason )
{
    return
        reason == do_activity_reason::NO_COMPONENTS ||
        reason == do_activity_reason::NEEDS_CUT_HARVESTING ||
        reason == do_activity_reason::NEEDS_PLANTING ||
        reason == do_activity_reason::NEEDS_TILLING ||
        reason == do_activity_reason::NEEDS_CHOPPING ||
        reason == do_activity_reason::NEEDS_BUTCHERING ||
        reason == do_activity_reason::NEEDS_BIG_BUTCHERING ||
        reason == do_activity_reason::NEEDS_DISSECTING ||
        reason == do_activity_reason::NEEDS_VEH_DECONST ||
        reason == do_activity_reason::NEEDS_VEH_REPAIR ||
        reason == do_activity_reason::NEEDS_TREE_CHOPPING ||
        reason == do_activity_reason::NEEDS_FISHING ||
        reason == do_activity_reason::NEEDS_MINING ||
        reason == do_activity_reason::NEEDS_MOP ||
        reason == do_activity_reason::NEEDS_CRAFT ||
        reason == do_activity_reason::NEEDS_DISASSEMBLE;
}

bool activity_reason_picks_up_tools( do_activity_reason reason )
{
    return
        reason == do_activity_reason::NEEDS_CUT_HARVESTING ||
        reason == do_activity_reason::NEEDS_PLANTING ||
        reason == do_activity_reason::NEEDS_TILLING ||
        reason == do_activity_reason::NEEDS_CHOPPING ||
        reason == do_activity_reason::NEEDS_BUTCHERING ||
        reason == do_activity_reason::NEEDS_BIG_BUTCHERING ||
        reason == do_activity_reason::NEEDS_DISSECTING ||
        reason == do_activity_reason::NEEDS_VEH_DECONST ||
        reason == do_activity_reason::NEEDS_VEH_REPAIR ||
        reason == do_activity_reason::NEEDS_TREE_CHOPPING ||
        reason == do_activity_reason::NEEDS_MINING ||
        reason == do_activity_reason::NEEDS_MOP;
}

bool activity_must_be_in_zone( activity_id act_id, const tripoint_bub_ms &src_loc )
{
    map &here = get_map();
    return
        act_id == ACT_FETCH_REQUIRED ||
        act_id == ACT_MULTIPLE_FARM ||
        act_id == ACT_MULTIPLE_BUTCHER ||
        act_id == ACT_MULTIPLE_DISSECT ||
        act_id == ACT_MULTIPLE_CHOP_PLANKS ||
        act_id == ACT_MULTIPLE_CHOP_TREES ||
        act_id == ACT_VEHICLE_DECONSTRUCTION ||
        act_id == ACT_VEHICLE_REPAIR ||
        act_id == ACT_MULTIPLE_FISH ||
        act_id == ACT_MULTIPLE_MINE ||
        act_id == ACT_MULTIPLE_DIS ||
        act_id == ACT_MULTIPLE_STUDY ||
        ( act_id == ACT_MULTIPLE_CONSTRUCTION &&
          !here.partial_con_at( src_loc ) );
}

requirement_check_result requirement_fail( Character &you, const do_activity_reason &reason,
        const activity_id &act_id, const zone_data *zone )
{
    // we can discount this tile, the work can't be done.
    if( reason == do_activity_reason::DONT_HAVE_SKILL ) {
        if( zone ) {
            you.add_msg_if_player( m_info, _( "You don't have the skill for the \"%1$s\" task at zone %2$s." ),
                                   act_id.obj().verb().translated(), zone->get_name() );
        } else {
            you.add_msg_if_player( m_info, _( "You don't have the skill for the \"%s\" task." ),
                                   act_id.obj().verb().translated() );
        }
    } else if( reason == do_activity_reason::BLOCKING_TILE ) {
        if( zone ) {
            you.add_msg_if_player( m_info,
                                   _( "There is something blocking the location for the \"%1$s\" task at zone %2$s." ),
                                   act_id.obj().verb().translated(),
                                   zone->get_name() );
        } else {
            you.add_msg_if_player( m_info, _( "There is something blocking the location for the \"%s\" task." ),
                                   act_id.obj().verb().translated() );
        }
    }
    if( you.is_npc() ) {
        if( reason == do_activity_reason::DONT_HAVE_SKILL ) {
            return requirement_check_result::SKIP_LOCATION_NO_SKILL;
        } else if( reason == do_activity_reason::NO_ZONE ) {
            return requirement_check_result::SKIP_LOCATION_NO_ZONE;
        } else if( reason == do_activity_reason::NO_VEHICLE ) {
            return requirement_check_result::SKIP_LOCATION_NO_MATCH;
        } else if( reason == do_activity_reason::ALREADY_DONE ) {
            return requirement_check_result::SKIP_LOCATION;
        } else if( reason == do_activity_reason::BLOCKING_TILE ) {
            return requirement_check_result::SKIP_LOCATION_BLOCKING;
        } else if( reason == do_activity_reason::UNKNOWN_ACTIVITY ) {
            return requirement_check_result::SKIP_LOCATION_UNKNOWN_ACTIVITY;
        }
    } else {
        return requirement_check_result::SKIP_LOCATION;
    }
    return requirement_check_result::SKIP_LOCATION_NO_MATCH;
}

requirement_id hash_and_cache_requirement_data( const requirement_data &reqs_data )
{
    const requirement_id req_id( std::to_string( reqs_data.make_hash() ) );
    if( requirement_data::all().count( req_id ) == 0 ) {
        requirement_data::save_requirement( reqs_data, req_id );
    }
    return req_id;
}

requirement_id synthesize_requirements(
    const requirement_data::alter_item_comp_vector &requirement_comp_vector,
    const requirement_data::alter_quali_req_vector &quality_comp_vector,
    const requirement_data::alter_tool_comp_vector &tool_comp_vector )
{

    requirement_data reqs_data = requirement_data( tool_comp_vector, quality_comp_vector,
                                 requirement_comp_vector );

    return hash_and_cache_requirement_data( reqs_data );
}

requirement_id remove_met_requirements( requirement_id base_req_id, Character &you )
{

    const requirement_data &reqs = base_req_id.obj();
    // Remove the requirements already met
    requirement_data::alter_tool_comp_vector tool_reqs_vector = reqs.get_tools();
    requirement_data::alter_quali_req_vector quality_reqs_vector = reqs.get_qualities();
    const requirement_data::alter_item_comp_vector &component_reqs_vector = reqs.get_components();
    requirement_data::alter_tool_comp_vector reduced_tool_reqs_vector;
    requirement_data::alter_quali_req_vector reduced_quality_reqs_vector;

    // We cannot assume that required items on the ground when the multi-activity starts
    // will *always* be in the multi-activity work area to meet requirements.
    // Therefore, items on the ground aren't counted here for met requirements.
    const temp_crafting_inventory &inv = you.crafting_inventory( tripoint_bub_ms::zero, -1 );

    for( std::vector<tool_comp> &tools : tool_reqs_vector ) {
        bool found = false;
        for( tool_comp &tool : tools ) {
            if( inv.has_tools( tool.type, tool.count ) ) {
                found = true;
            }
        }
        if( !found ) {
            reduced_tool_reqs_vector.push_back( tools );
        }
    }

    for( std::vector<quality_requirement> &qualities : quality_reqs_vector ) {
        bool found = false;
        for( quality_requirement &qual : qualities ) {
            if( inv.has_quality( qual.type, qual.level ) ) {
                found = true;
            }
        }
        if( !found ) {
            reduced_quality_reqs_vector.push_back( qualities );
        }
    }

    requirement_data reduced_reqs = requirement_data( reduced_tool_reqs_vector,
                                    reduced_quality_reqs_vector,
                                    component_reqs_vector );
    return hash_and_cache_requirement_data( reduced_reqs );
}

} //namespace multi_activity_actor

// returns nullopt if src_loc should be skipped
std::optional<requirement_id> multi_build_construction_activity_actor::multi_activity_requirements(
    Character &,
    activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NO_COMPONENTS ) {
        if( !act_info.con_idx ) {
            debugmsg( "no construction selected" );
            return std::nullopt;
        }
        // its a construction and we need the components.
        const construction &built_chosen = act_info.con_idx->obj();
        return built_chosen.requirements;
    }
    return requirement_id::NULL_ID();
}

namespace multi_activity_actor
{

std::optional<requirement_id> vehicle_work_requirements( Character &you,
        activity_reason_info &act_info, const tripoint_bub_ms &src_loc )
{

    const do_activity_reason &reason = act_info.reason;
    if( reason == do_activity_reason::NEEDS_VEH_DECONST ||
        reason == do_activity_reason::NEEDS_VEH_REPAIR ) {

        map &here = get_map();
        const vehicle *veh = veh_pointer_or_null( here.veh_at( src_loc ) );
        // we already checked this in can_do_activity() but check again just incase.
        if( !veh ) {
            you.activity_vehicle_part_index = 1;
            return std::nullopt;
        }
        requirement_data reqs;
        if( you.activity_vehicle_part_index >= 0 &&
            you.activity_vehicle_part_index < static_cast<int>( veh->part_count() ) ) {
            const vpart_info &vpi = veh->part( you.activity_vehicle_part_index ).info();
            if( reason == do_activity_reason::NEEDS_VEH_DECONST ) {
                reqs = vpi.removal_requirements();
            } else if( reason == do_activity_reason::NEEDS_VEH_REPAIR ) {
                reqs = vpi.repair_requirements();
            }
        }
        return multi_activity_actor::hash_and_cache_requirement_data( reqs );
    }
    return requirement_id::NULL_ID();
}

} //namespace multi_activity_actor

std::optional<requirement_id> multi_mine_activity_actor::multi_activity_requirements( Character &,
        activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_MINING ) {
        return requirement_data_mining_standard;
    }
    return requirement_id::NULL_ID();
}

std::optional<requirement_id> multi_farm_activity_actor::multi_activity_requirements( Character &,
        activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data *zone )
{

    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_TILLING ) {
        return requirement_data_multi_farm_tilling;
    } else if( reason == do_activity_reason::NEEDS_FERTILIZING ) {
        // no requirements
    } else if( reason == do_activity_reason::NEEDS_PLANTING ) {
        // we can't hardcode individual seed types in JSON, so make a custom requirement
        requirement_data::alter_item_comp_vector requirement_comp_vector = { {
                item_comp( itype_id( dynamic_cast<const plot_options &>
                                     ( zone->get_options() ).get_seed() ), 1 )
            }
        };
        requirement_data::alter_quali_req_vector quality_comp_vector; //no qualities required
        requirement_data::alter_tool_comp_vector tool_comp_vector; //no tools required
        return multi_activity_actor::synthesize_requirements( requirement_comp_vector, quality_comp_vector,
                tool_comp_vector );
    } else if( reason == do_activity_reason::NEEDS_CUT_HARVESTING ) {
        return requirement_data_multi_farm_cut_harvesting;
    }
    return requirement_id::NULL_ID();
}

std::optional<requirement_id> multi_chop_planks_activity_actor::multi_activity_requirements(
    Character &,
    activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_CHOPPING ) {
        return requirement_data_multi_chopping_planks;
    }
    return requirement_id::NULL_ID();
}

std::optional<requirement_id> multi_chop_trees_activity_actor::multi_activity_requirements(
    Character &,
    activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_TREE_CHOPPING ) {
        return requirement_data_multi_chopping_trees;
    }
    return requirement_id::NULL_ID();
}

std::optional<requirement_id> multi_butchery_activity_actor::multi_activity_requirements(
    Character &,
    activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_BUTCHERING ) {
        return requirement_data_multi_butcher;
    } else if( act_info.reason == do_activity_reason::NEEDS_BIG_BUTCHERING ) {
        return requirement_data_multi_butcher_big;
    }
    return requirement_id::NULL_ID();
}

std::optional<requirement_id> multi_dissection_activity_actor::multi_activity_requirements(
    Character &,
    activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_DISSECTING ) {
        return requirement_data_multi_dissect;
    }
    return requirement_id::NULL_ID();
}

std::optional<requirement_id> multi_fish_activity_actor::multi_activity_requirements( Character &,
        activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_FISHING ) {
        return requirement_data_multi_fishing;
    }
    return requirement_id::NULL_ID();
}

std::optional<requirement_id> multi_craft_activity_actor::multi_activity_requirements( Character &,
        activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_CRAFT ) {
        return multi_activity_actor::synthesize_requirements( act_info.req.get_components(),
                act_info.req.get_qualities(), act_info.req.get_tools() );
    }
    return requirement_id::NULL_ID();
}

std::optional<requirement_id> multi_disassemble_activity_actor::multi_activity_requirements(
    Character &,
    activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_DISASSEMBLE ) {
        requirement_data::alter_item_comp_vector requirement_comp_vector; //no items required
        return multi_activity_actor::synthesize_requirements( requirement_comp_vector,
                act_info.req.get_qualities(), act_info.req.get_tools() );
    }
    return requirement_id::NULL_ID();
}

namespace multi_activity_actor
{

void add_basecamp_storage_to_loot_zone_list(
    zone_manager &mgr, const tripoint_bub_ms &src_loc, Character &you,
    std::vector<tripoint_bub_ms> &loot_zone_spots, std::vector<tripoint_bub_ms> &combined_spots )
{
    if( npc *const guy = dynamic_cast<npc *>( &you ) ) {
        map &here = get_map();
        if( guy->assigned_camp &&
            mgr.has_near( zone_type_CAMP_STORAGE, here.get_abs( src_loc ), MAX_VIEW_DISTANCE,
                          _fac_id( you ) ) ) {
            std::unordered_set<tripoint_abs_ms> bc_storage_set =
                mgr.get_near( zone_type_CAMP_STORAGE, here.get_abs( src_loc ),
                              MAX_VIEW_DISTANCE, nullptr, _fac_id( you ) );
            for( const tripoint_abs_ms &elem : bc_storage_set ) {
                tripoint_bub_ms here_local = here.get_bub( elem );

                // Check that a coordinate is not already in the combined list, otherwise actions
                // like construction may erroneously count materials twice if an object is both
                // in the camp zone and in a loot zone.
                if( std::find( combined_spots.begin(), combined_spots.end(),
                               here_local ) == combined_spots.end() ) {
                    loot_zone_spots.push_back( here_local );
                    combined_spots.push_back( here_local );
                }
            }
        }
    }
}
} //namespace multi_activity_actor

namespace
{
struct fetch_lines {
    requirement_data::alter_tool_comp_vector tools;
    requirement_data::alter_quali_req_vector qualities;
    requirement_data::alter_item_comp_vector components;
};
} // namespace

// lines of reference the inventory cannot meet on top of lines it already meets
static fetch_lines open_fetch_lines( const requirement_data &reference, Character &you,
                                     const temp_crafting_inventory &have )
{
    fetch_lines closed;
    fetch_lines open;
    const auto meets = [&]( const fetch_lines & trial ) {
        return requirement_data( trial.tools, trial.qualities, trial.components )
               .can_make_with_inventory( &you, have, is_crafting_component, 1,
                                         craft_flags::ignore_hammerspace );
    };
    // tools first: item that can be tool and component counts as the tool
    for( const std::vector<tool_comp> &line : reference.get_tools() ) {
        fetch_lines trial = closed;
        trial.tools.push_back( line );
        ( meets( trial ) ? closed : open ).tools.push_back( line );
    }
    for( const std::vector<quality_requirement> &line : reference.get_qualities() ) {
        fetch_lines trial = closed;
        trial.qualities.push_back( line );
        ( meets( trial ) ? closed : open ).qualities.push_back( line );
    }
    for( const std::vector<item_comp> &line : reference.get_components() ) {
        fetch_lines trial = closed;
        trial.components.push_back( line );
        ( meets( trial ) ? closed : open ).components.push_back( line );
    }
    return open;
}

// counted as item_comp::has does: only copies usable as components
static int still_missing( const item_comp &comp, const temp_crafting_inventory &have )
{
    const int held = item::count_by_charges( comp.type ) ?
                     have.charges_of( comp.type, INT_MAX, is_crafting_component ) :
                     have.amount_of( comp.type, false, INT_MAX, is_crafting_component );
    return std::max( 1, comp.count - held );
}

std::vector<std::tuple<tripoint_bub_ms, itype_id, int>>
        fetch_required_activity_actor::requirements_map( Character &you,
                const int distance )
{
    std::vector<std::tuple<tripoint_bub_ms, itype_id, int>> requirement_map;
    last_plan = fetch_plan::fetching;
    if( !fetch_activity_valid( you ) ) {
        return requirement_map;
    }
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
    requirement_id things_to_fetch_id = fetch_requirements;
    const requirement_data things_to_fetch = *fetch_requirements;
    const activity_id activity_to_restore = you.backlog.front().id();
    zone_manager &mgr = zone_manager::get_manager();
    const bool pickup_task = activity_to_restore->fetch_items_to_zone();
    // where it is, what it is, how much of it, and how much in total is required of that item.
    std::vector<std::tuple<tripoint_bub_ms, itype_id, int>> final_map;
    std::vector<tripoint_bub_ms> loot_spots;
    std::vector<tripoint_bub_ms> already_there_spots;
    std::vector<tripoint_bub_ms> combined_spots;
    std::map<itype_id, int> total_map;
    map &here = get_map();
    const tripoint_bub_ms &src_loc = here.get_bub( fetch_for_activity_position );
    for( const tripoint_bub_ms &elem : here.points_in_radius( src_loc,
            PICKUP_RANGE - 1 ) ) {
        already_there_spots.push_back( elem );
        combined_spots.push_back( elem );
    }
    temp_crafting_inventory have;
    multi_activity_actor::fill_requirement_inventory( have, pickup_task ?
            std::vector<tripoint_bub_ms>() : already_there_spots, you, activity_to_restore, false,
            src_loc );
    if( things_to_fetch.can_make_with_inventory( &you, have, is_crafting_component, 1,
            craft_flags::ignore_hammerspace ) ) {
        last_plan = fetch_plan::met;
        return requirement_map;
    }
    const fetch_lines open = open_fetch_lines( things_to_fetch, you, have );
    std::vector<std::vector<item_comp>> req_comps = open.components;
    for( std::vector<item_comp> &line : req_comps ) {
        for( item_comp &comp : line ) {
            comp.count = still_missing( comp, have );
        }
    }
    std::vector<std::vector<tool_comp>> tool_comps = open.tools;
    std::vector<std::vector<quality_requirement>> quality_comps = open.qualities;
    for( const tripoint_bub_ms &elem : mgr.get_point_set_loot(
             you.pos_abs(), distance, you.is_npc(), _fac_id( you ) ) ) {
        // if there is a loot zone that's already near the work spot, we don't want it to be added twice.
        if( std::find( already_there_spots.begin(), already_there_spots.end(),
                       elem ) != already_there_spots.end() ) {
            // construction tasks don't need the loot spot *and* the already_there/combined spots both added.
            // but a farming task will need to go and fetch the tool no matter if its near the work spot.
            // whereas the construction will automatically use what's nearby anyway.
            if( pickup_task ) {
                loot_spots.emplace_back( elem );
            } else {
                continue;
            }
        } else {
            loot_spots.emplace_back( elem );
            combined_spots.emplace_back( elem );
        }
    }
    multi_activity_actor::add_basecamp_storage_to_loot_zone_list( mgr, src_loc, you, loot_spots,
            combined_spots );
    // if the requirements aren't available, then stop.
    if( !multi_activity_actor::are_requirements_nearby( pickup_task ? loot_spots : combined_spots,
            things_to_fetch_id, you,
            activity_to_restore, pickup_task, src_loc ) ) {
        return requirement_map;
    }
    // a vector of every item in every tile that matches any part of the requirements.
    // will be filtered for amounts/charges afterwards.
    for( const tripoint_bub_ms &point_elem : pickup_task ? loot_spots : combined_spots ) {
        std::map<itype_id, int> temp_map;
        for( const item_location &loc : fetchable_items_at( point_elem ) ) {
            const item &stack_elem = *loc;
            for( std::vector<item_comp> &elem : req_comps ) {
                for( item_comp &comp_elem : elem ) {
                    if( comp_elem.type == stack_elem.typeId() ) {
                        temp_map[stack_elem.typeId()] += stack_elem.count();
                    }
                }
            }
            for( std::vector<tool_comp> &elem : tool_comps ) {
                for( tool_comp &comp_elem : elem ) {
                    if( comp_elem.type == stack_elem.typeId() ) {
                        if( comp_elem.by_charges() ) {
                            // we don't care if there are 10 welders with 5 charges each
                            // we only want the one welder that has the required charge.
                            if( stack_elem.ammo_remaining( &you ) >= comp_elem.count ) {
                                temp_map[stack_elem.typeId()] += stack_elem.ammo_remaining( &you );
                            }
                        } else {
                            temp_map[stack_elem.typeId()] += stack_elem.count();
                        }
                    }
                }
            }

            for( std::vector<quality_requirement> &elem : quality_comps ) {
                for( quality_requirement &comp_elem : elem ) {
                    const quality_id tool_qual = comp_elem.type;
                    const int qual_level = comp_elem.level;
                    if( stack_elem.has_quality( tool_qual, qual_level ) ) {
                        if( !pickup_task &&
                            std::find( already_there_spots.begin(), already_there_spots.end(),
                                       point_elem ) != already_there_spots.end() ) {
                            comp_elem.count -= stack_elem.count();
                        }
                        temp_map[stack_elem.typeId()] += stack_elem.count();
                    }
                }
            }
        }
        for( const auto &map_elem : temp_map ) {
            total_map[map_elem.first] += map_elem.second;
            // if its a construction/crafting task, we can discount any items already near the work spot.
            // we don't need to fetch those, they will be used automatically in the construction.
            // a shovel for tilling, for example, however, needs to be picked up, no matter if its near the spot or not.
            if( !pickup_task ) {
                if( std::find( already_there_spots.begin(), already_there_spots.end(),
                               point_elem ) != already_there_spots.end() ) {
                    continue;
                }
            }
            requirement_map.emplace_back( point_elem, map_elem.first, map_elem.second );
        }
    }
    // Ok we now have a list of all the items that match the requirements, their points, and a quantity for each one.
    // we need to consolidate them, and winnow it down to the minimum required counts, instead of all matching.
    for( const std::vector<item_comp> &elem : req_comps ) {
        bool line_found = false;
        for( const item_comp &comp_elem : elem ) {
            if( line_found || comp_elem.count <= 0 ) {
                break;
            }
            int quantity_required = comp_elem.count;
            int item_quantity = 0;
            auto it = requirement_map.begin();
            int remainder = 0;
            while( it != requirement_map.end() ) {
                tripoint_bub_ms pos_here = std::get<0>( *it );
                itype_id item_here = std::get<1>( *it );
                int quantity_here = std::get<2>( *it );
                if( comp_elem.type == item_here ) {
                    item_quantity += quantity_here;
                }
                if( item_quantity >= quantity_required ) {
                    // it's just this spot that can fulfil the requirement on its own
                    final_map.emplace_back( pos_here, item_here, std::min<int>( quantity_here,
                                            quantity_required ) );
                    if( quantity_here >= quantity_required ) {
                        line_found = true;
                        break;
                    } else {
                        remainder = quantity_required - quantity_here;
                    }
                    break;
                }
                ++it;
            }
            if( line_found ) {
                while( true ) {
                    // go back over things
                    if( it == requirement_map.begin() ) {
                        break;
                    }
                    if( remainder <= 0 ) {
                        line_found = true;
                        break;
                    }
                    tripoint_bub_ms pos_here2 = std::get<0>( *it );
                    itype_id item_here2 = std::get<1>( *it );
                    int quantity_here2 = std::get<2>( *it );
                    if( comp_elem.type == item_here2 ) {
                        if( quantity_here2 >= remainder ) {
                            final_map.emplace_back( pos_here2, item_here2, remainder );
                            line_found = true;
                        } else {
                            final_map.emplace_back( pos_here2, item_here2, remainder );
                            remainder -= quantity_here2;
                        }
                    }
                    --it;
                }
            }
        }
    }
    for( const std::vector<tool_comp> &elem : tool_comps ) {
        bool line_found = false;
        for( const tool_comp &comp_elem : elem ) {
            if( line_found || comp_elem.count < -1 ) {
                break;
            }
            int quantity_required = std::max( 1, comp_elem.count );
            int item_quantity = 0;
            auto it = requirement_map.begin();
            int remainder = 0;
            while( it != requirement_map.end() ) {
                tripoint_bub_ms pos_here = std::get<0>( *it );
                itype_id item_here = std::get<1>( *it );
                int quantity_here = std::get<2>( *it );
                if( comp_elem.type == item_here ) {
                    item_quantity += quantity_here;
                }
                if( item_quantity >= quantity_required ) {
                    // it's just this spot that can fulfil the requirement on its own
                    final_map.emplace_back( pos_here, item_here, std::min<int>( quantity_here,
                                            quantity_required ) );
                    if( quantity_here >= quantity_required ) {
                        line_found = true;
                        break;
                    } else {
                        remainder = quantity_required - quantity_here;
                    }
                    break;
                }
                ++it;
            }
            if( line_found ) {
                while( true ) {
                    // go back over things
                    if( it == requirement_map.begin() ) {
                        break;
                    }
                    if( remainder <= 0 ) {
                        line_found = true;
                        break;
                    }
                    tripoint_bub_ms pos_here2 = std::get<0>( *it );
                    itype_id item_here2 = std::get<1>( *it );
                    int quantity_here2 = std::get<2>( *it );
                    if( comp_elem.type == item_here2 ) {
                        if( quantity_here2 >= remainder ) {
                            final_map.emplace_back( pos_here2, item_here2, remainder );
                            line_found = true;
                        } else {
                            final_map.emplace_back( pos_here2, item_here2, remainder );
                            remainder -= quantity_here2;
                        }
                    }
                    --it;
                }
            }
        }
    }
    for( const std::vector<quality_requirement> &elem : quality_comps ) {
        bool line_found = false;
        for( const quality_requirement &comp_elem : elem ) {
            if( line_found || comp_elem.count <= 0 ) {
                break;
            }
            const quality_id tool_qual = comp_elem.type;
            const int qual_level = comp_elem.level;
            for( auto it = requirement_map.begin(); it != requirement_map.end(); ) {
                tripoint_bub_ms pos_here = std::get<0>( *it );
                itype_id item_here = std::get<1>( *it );
                item test_item = item( item_here, calendar::turn_zero );
                if( test_item.has_quality( tool_qual, qual_level ) ) {
                    // it's just this spot that can fulfil the requirement on its own
                    final_map.emplace_back( pos_here, item_here, 1 );
                    line_found = true;
                    break;
                }
                ++it;
            }
        }
    }
    last_plan = final_map.empty() ? fetch_plan::cannot_supply : fetch_plan::fetching;
    for( const std::tuple<tripoint_bub_ms, itype_id, int> &elem : final_map ) {
        add_msg_debug( debugmode::DF_REQUIREMENTS_MAP, "%s is fetching %s from %s ",
                       you.disp_name(),
                       std::get<1>( elem ).str(), std::get<0>( elem ).to_string_writable() );
    }
    return final_map;
}

static bool construction_activity( Character &you, const zone_data * /*zone*/,
                                   const tripoint_bub_ms &src_loc,
                                   const activity_reason_info &act_info )
{
    // the actual desired construction
    if( !act_info.con_idx ) {
        debugmsg( "no construction selected" );
        return false;
    }
    const construction &built_chosen = act_info.con_idx->obj();
    map &construction_map = get_map();
    const tripoint_abs_ms site = construction_map.get_abs( src_loc );
    if( get_craft_reservations().craft_site_reserved( site ) ||
        get_craft_reservations().provider_tile_reserved( site ) ) {
        return false;
    }
    std::list<item> used;
    // create the partial construction struct
    partial_con pc;
    pc.id = built_chosen.id;
    map &here = get_map();
    // Set the trap that has the examine function
    // Use up the components
    for( const std::vector<item_comp> &it : built_chosen.requirements->get_components() ) {
        for( const item_comp &comp : it ) {
            comp_selection<item_comp> sel;
            sel.use_from = usage_from::both;
            sel.comp = comp;
            std::list<item> consumed = you.consume_items( sel, 1, is_crafting_component );
            used.splice( used.end(), consumed );
        }
    }
    pc.components = used;
    here.partial_con_set( src_loc, pc );
    for( const std::vector<tool_comp> &it : built_chosen.requirements->get_tools() ) {
        you.consume_tools( it );
    }
    you.assign_activity( build_construction_activity_actor( here.get_abs( src_loc ) ) );
    return true;
}

bool fetch_required_activity_actor::fetch_activity(
    Character &you, const tripoint_bub_ms &src_loc, const activity_id &activity_to_restore,
    int distance )
{
    if( !fetch_activity_valid( you ) ) {
        return false;
    }
    const activity_id fetch_for_activity = you.backlog.front().id();
    map &here = get_map();
    if( !here.can_put_items_ter_furn( here.get_bub( fetched_item_destination ) ) ) {
        return false;
    }
    const std::vector<std::tuple<tripoint_bub_ms, itype_id, int>> mental_item_map =
                requirements_map( you, distance );
    int pickup_count = 1;
    const units::volume volume_allowed = you.free_space();
    const units::mass weight_allowed = you.weight_capacity() - you.weight_carried();

    // if the items are in vehicle cargo, move them to their position
    const std::optional<vpart_reference> ovp = here.veh_at( src_loc ).cargo();
    if( ovp ) {
        for( item &veh_elem : ovp->items() ) {
            // These loops match by itype_id alone, so a reserved instance would be
            // fetched in place of the free one planning cleared.
            if( craft_reservation::contains_reserved( veh_elem ) ) {
                continue;
            }
            for( auto elem : mental_item_map ) {
                if( std::get<0>( elem ) == src_loc && veh_elem.typeId() == std::get<1>( elem ) ) {
                    if( fetch_for_activity == ACT_MULTIPLE_CONSTRUCTION ) {
                        //TODO: this teleports the item, assign an item moving activity
                        move_item( you, veh_elem, veh_elem.count_by_charges() ? std::get<2>( elem ) : 1, src_loc,
                                   here.get_bub( fetched_item_destination ), ovp,
                                   activity_to_restore );
                        return true;
                    }
                }
            }
        }
    }
    for( item_location &loc : fetchable_items_at( src_loc ) ) {
        item &it = *loc;
        for( auto elem : mental_item_map ) {
            if( std::get<0>( elem ) == src_loc && it.typeId() == std::get<1>( elem ) ) {
                // some tasks (construction/crafting) want the required item moved near the work spot.
                if( !fetch_for_activity->fetch_items_to_zone() ) {
                    const int quantity = it.count_by_charges() ? std::get<2>( elem ) : 1;
                    const tripoint_bub_ms dest = here.get_bub( fetched_item_destination );
                    //TODO: this teleports the item, assign an item moving activity
                    if( loc.has_parent() ) {
                        drop_moved_item( you, take_out_of_container( loc, quantity ), src_loc, dest,
                                         activity_to_restore );
                    } else {
                        move_item( you, it, quantity, src_loc, dest, ovp, activity_to_restore );
                    }
                    return true;
                    // other tasks want the item picked up
                } else {
                    // TODO: most of this `else` block should be handled by exactly one function call

                    if( it.volume() > volume_allowed || it.weight() > weight_allowed ) {
                        add_msg_if_player_sees( you, _( "%1s failed to fetch tools." ), you.name );
                        continue;
                    }
                    item leftovers = it;
                    if( pickup_count != 1 && it.count_by_charges() ) {
                        // Reinserting leftovers happens after item removal to avoid stacking issues.
                        leftovers.charges = it.charges - pickup_count;
                        if( leftovers.charges > 0 ) {
                            it.charges = pickup_count;
                        }
                    } else {
                        leftovers.charges = 0;
                    }
                    it.set_var( "activity_var", you.name );
                    item_location fetched = you.i_add( it );
                    const bool held = fetched && fetched.held_by( you );
                    if( held ) {
                        you.may_activity_occupancy_after_end_items_loc.push_back( fetched );
                        if( you.is_npc() ) {
                            if( pickup_count == 1 ) {
                                const std::string item_name = it.tname();
                                add_msg( _( "%1$s picks up a %2$s." ), you.disp_name(), item_name );
                            } else {
                                add_msg( _( "%s picks up several items." ),  you.disp_name() );
                            }
                        }
                    } else if( fetched ) {
                        // i_add dropped it; nothing clears a mark on the floor
                        fetched->erase_var( "activity_var" );
                    }
                    unseal_source_pocket( loc );
                    loc.remove_item();
                    // If we didn't pick up a whole stack, put the remainder back where it came from.
                    if( leftovers.charges > 0 ) {
                        here.add_item_or_charges( src_loc, leftovers );
                    }
                    if( !held ) {
                        // second fetch would drop it again
                        add_msg_if_player_sees( you, _( "%s can't carry what the task needs." ),
                                                you.disp_name( true ) );
                        multi_activity_actor::call_off_fetch_and_task( you );
                    }
                    return true;
                }
            }
        }
    }
    // if we got here, then the fetch failed for reasons that weren't predicted before assigning it.
    // nothing was moved or picked up, and nothing can be moved or picked up
    // so call the whole thing off to stop it looping back to this point ad nauseum.
    multi_activity_actor::call_off_fetch_and_task( you );
    return true;
}

static bool butcher_corpse_activity( Character &you, const tripoint_bub_ms &src_loc,
                                     const do_activity_reason &reason, butcher_type type )
{
    map &here = get_map();
    map_stack items = here.i_at( src_loc );
    std::vector<butchery_data> bd;
    for( item &elem : items ) {
        if( elem.is_corpse() &&
            ( !elem.has_var( "activity_var" ) || elem.get_var( "activity_var" ) == you.name ) ) {
            const mtype corpse = *elem.get_mtype();
            if( corpse.size > creature_size::medium && reason != do_activity_reason::NEEDS_BIG_BUTCHERING
                && type != butcher_type::DISSECT ) {
                continue;
            }
            elem.set_var( "activity_var", you.name );
            item_location corpse_loc = item_location( map_cursor( src_loc ), &elem );
            bd.emplace_back( corpse_loc, type );
        }
    }
    if( !bd.empty() ) {
        you.assign_activity( butchery_activity_actor( bd ) );
        return true;
    }
    return false;
}

static bool chop_plank_activity( Character &you, const tripoint_bub_ms &src_loc )
{
    item &best_qual = you.best_unreserved_item_with_quality( qual_AXE );
    if( best_qual.is_null() ) {
        return false;
    }
    if( best_qual.type->can_have_charges() ) {
        best_qual.consume_tool_uses( 1, get_map(), you.pos_bub(), &you );
    }
    map &here = get_map();
    for( item &i : here.i_at( src_loc ) ) {
        if( i.typeId() == itype_log ) {
            here.i_rem( src_loc, &i );
            int moves = to_moves<int>( 20_minutes );
            you.add_msg_if_player( _( "You cut the log into planks." ) );
            you.assign_activity( chop_planks_activity_actor( moves ) );
            you.activity.placement = here.get_abs( src_loc );
            return true;
        }
    }
    return false;
}

static int chop_moves( Character &you, item &it )
{
    // quality of tool
    const int quality = it.get_quality( qual_AXE );

    // attribute; regular tools - based on STR, powered tools - based on DEX
    const int attr = it.has_flag( flag_POWERED ) ? you.get_dex() : you.get_arm_str();

    int moves = to_moves<int>( time_duration::from_minutes( 60 - attr ) / std::pow( 2, quality - 1 ) );
    const int helpersize = you.get_num_crafting_helpers( 3 );
    moves *= ( 1.0f - ( helpersize / 10.0f ) );
    return moves;
}

static bool mine_activity( Character &you, const tripoint_bub_ms &src_loc )
{
    map &here = get_map();
    // We pre-exclude jackhammers for wall mining here, just in case the character is carrying both a jackhammer and a pickaxe.
    // If we don't then our iteration will preferentially select the (powered) jackhammer and always fail in subsequent calls to dig_tool(). Very troublesome!
    const bool is_wall_mining = here.has_flag_ter_or_furn( ter_furn_flag::TFLAG_WALL, src_loc );
    std::vector<item_location> mining_inv;
    you.visit_items( [&mining_inv, &you, is_wall_mining]( const item_location & node ) {

        if( !craft_reservation::usable_by_automation( *node ) ) {
            return VisitResponse::NEXT;
        };

        if( ( node->has_flag( flag_DIG_TOOL ) && !node->type->can_use( "JACKHAMMER" ) ) ||
            ( !is_wall_mining && node->type->can_use( "JACKHAMMER" ) && node->ammo_sufficient( &you ) ) ) {
            mining_inv.emplace_back( node );
        };

        return VisitResponse::NEXT;
    } );

    // All other failure conditions are handled in subsequent calls to dig_tool() with specific messaging for the player. This is just an early short circuit.
    if( mining_inv.empty() ) {
        return false;
    }

    item_location chosen_item;
    bool powered = false;
    // is it a pickaxe or jackhammer?
    for( item_location elem : mining_inv ) {
        if( chosen_item.valid() ) {
            chosen_item = elem;
            if( elem->type->can_use( "JACKHAMMER" ) ) {
                powered = true;
            }
        } else {
            // prioritise powered tools
            if( chosen_item->type->can_use( "PICKAXE" ) &&
                elem->type->can_use( "JACKHAMMER" ) ) {
                chosen_item = elem;
                powered = true;
                break;
            }
        }
    }
    if( chosen_item.valid() ) {
        return false;
    }
    std::optional<int> did_we_mine = std::nullopt;
    if( powered ) {
        did_we_mine = iuse::jackhammer( &you, chosen_item, src_loc );
    } else {
        did_we_mine = iuse::pickaxe( &you, chosen_item, src_loc );
    }
    // Any value at all means that we succeeded and started the activity. Actual contained value will be 0 on success, for iuse's normal returns.
    return did_we_mine.has_value();
}

// Not really an activity like the others; relies on zone activity alerting on enemies
static bool mop_activity( Character &you, const tripoint_bub_ms &src_loc )
{
    // iuse::mop costs 15 moves per use
    you.assign_activity( mop_activity_actor( 15 ) );
    you.activity.placement = get_map().get_abs( src_loc );
    return true;
}

static bool chop_tree_activity( Character &you, const tripoint_bub_ms &src_loc )
{
    item &best_qual = you.best_unreserved_item_with_quality( qual_AXE );
    if( best_qual.is_null() ) {
        return false;
    }
    int moves = chop_moves( you, best_qual );
    if( best_qual.type->can_have_charges() ) {
        best_qual.consume_tool_uses( 1, get_map(), you.pos_bub(), &you );
    }
    map &here = get_map();
    const ter_id &ter = here.ter( src_loc );
    if( here.has_flag( ter_furn_flag::TFLAG_TREE, src_loc ) ) {
        you.assign_activity( chop_tree_activity_actor( moves, item_location( you, &best_qual ) ) );
        you.activity.placement = here.get_abs( src_loc );
        return true;
    } else if( ter == ter_t_trunk || ter == ter_t_stump ) {
        you.assign_activity( chop_logs_activity_actor( moves, item_location( you, &best_qual ) ) );
        you.activity.placement = here.get_abs( src_loc );
        return true;
    }
    return false;
}

namespace multi_activity_actor
{

zone_type_id get_zone_for_act( const tripoint_bub_ms &src_loc, const zone_manager &mgr,
                               const activity_id &act_id, const faction_id &fac_id )
{
    zone_type_id ret = zone_type_;
    if( act_id == ACT_VEHICLE_DECONSTRUCTION ) {
        ret = zone_type_VEHICLE_DECONSTRUCT;
    }
    if( act_id == ACT_VEHICLE_REPAIR ) {
        ret = zone_type_VEHICLE_REPAIR;
    }
    if( act_id == ACT_MULTIPLE_CHOP_TREES ) {
        ret = zone_type_CHOP_TREES;
    }
    if( act_id == ACT_MULTIPLE_CONSTRUCTION ) {
        ret = zone_type_CONSTRUCTION_BLUEPRINT;
    }
    if( act_id == ACT_MULTIPLE_FARM ) {
        ret = zone_type_FARM_PLOT;
    }
    if( act_id == ACT_MULTIPLE_BUTCHER ) {
        ret = zone_type_LOOT_CORPSE;
    }
    if( act_id == ACT_MULTIPLE_DISSECT ) {
        ret = zone_type_DISSECT;
    }
    if( act_id == ACT_MULTIPLE_CHOP_PLANKS ) {
        ret = zone_type_LOOT_WOOD;
    }
    if( act_id == ACT_MULTIPLE_FISH ) {
        ret = zone_type_FISHING_SPOT;
    }
    if( act_id == ACT_MULTIPLE_MINE ) {
        ret = zone_type_MINING;
    }
    if( act_id == ACT_MULTIPLE_MOP ) {
        ret = zone_type_MOPPING;
    }
    if( act_id == ACT_MULTIPLE_DIS ) {
        ret = zone_type_DISASSEMBLE;
    }
    if( act_id == ACT_MULTIPLE_STUDY ) {
        ret = zone_type_STUDY_ZONE;
    }
    if( src_loc != tripoint_bub_ms() && act_id == ACT_FETCH_REQUIRED ) {
        const zone_data *zd = mgr.get_zone_at( get_map().get_abs( src_loc ), false, fac_id );
        if( zd ) {
            ret = zd->get_type();
        }
    }
    return ret;
}

void prune_same_tile_locations( Character &you, std::unordered_set<tripoint_abs_ms> &src_set )
{

    for( auto src_set_iter = src_set.begin(); src_set_iter != src_set.end(); ) {
        bool skip = false;

        for( const npc &guy : g->all_npcs() ) {
            if( &guy == &you ) {
                continue;
            }
            if( guy.has_player_activity() && guy.activity.placement == *src_set_iter ) {
                src_set_iter = src_set.erase( src_set_iter );
                skip = true;
                break;
            }
        }
        if( skip ) {
            continue;
        } else {
            ++src_set_iter;
        }
    }
}

std::unordered_set<tripoint_abs_ms> occupied_construction_sites( const Character &you )
{
    std::unordered_set<tripoint_abs_ms> sites;
    const auto add_site = [&you, &sites]( const Character & guy ) {
        if( &guy != &you && guy.activity.id() == ACT_BUILD ) {
            sites.insert( guy.activity.placement );
        }
    };
    add_site( get_avatar() );
    for( const npc &guy : g->all_npcs() ) {
        add_site( guy );
    }
    return sites;
}

void prune_dark_locations( Character &you, std::unordered_set<tripoint_abs_ms> &src_set,
                           const activity_id &act_id )
{
    map &here = get_map();
    bool src_set_empty = src_set.empty();

    for( auto src_set_iter = src_set.begin(); src_set_iter != src_set.end(); ) {
        const tripoint_bub_ms set_pt = here.get_bub( *src_set_iter );
        if( you.fine_detail_vision_mod( set_pt ) > LIGHT_AMBIENT_DIM ) {
            src_set_iter = src_set.erase( src_set_iter );
            continue;
        }
        ++src_set_iter;
    }

    // if all pruned locations were too dark
    if( !src_set_empty && src_set.empty() && you.is_avatar() ) {
        you.add_msg_if_player( m_info, _( "It is too dark to do the \"%s\" activity." ),
                               act_id.obj().verb().translated() );
    }
}

void prune_dangerous_field_locations( std::unordered_set<tripoint_abs_ms> &src_set )
{

    map &here = get_map();

    for( auto src_set_iter = src_set.begin(); src_set_iter != src_set.end(); ) {
        // remove dangerous tiles
        const tripoint_bub_ms set_pt = here.get_bub( *src_set_iter );
        if( here.dangerous_field_at( set_pt ) ) {
            src_set_iter = src_set.erase( src_set_iter );
            continue;
        }
        ++src_set_iter;
    }
}

std::unordered_set<tripoint_abs_ms> generic_locations( Character &you, const activity_id &act_id )
{
    zone_manager &mgr = zone_manager::get_manager();
    std::unordered_set<tripoint_abs_ms> src_set;

    zone_type_id zone_type = multi_activity_actor::get_zone_for_act( tripoint_bub_ms::zero, mgr, act_id,
                             _fac_id( you ) );
    src_set = mgr.get_near( zone_type, you.pos_abs(), MAX_VIEW_DISTANCE, nullptr, _fac_id( you ) );

    // prune the set to remove tiles that are never gonna work out.
    multi_activity_actor::prune_dangerous_field_locations( src_set );
    if( !multi_activity_actor::can_do_in_dark( act_id ) ) {
        multi_activity_actor::prune_dark_locations( you, src_set, act_id );
    }
    return src_set;
}

std::unordered_set<tripoint_abs_ms> no_same_tile_locations( Character &you,
        const activity_id &act_id )
{
    std::unordered_set<tripoint_abs_ms> src_set = multi_activity_actor::generic_locations( you,
            act_id );
    multi_activity_actor::prune_same_tile_locations( you, src_set );

    return src_set;
}

} // namespace multi_activity_actor

std::unordered_set<tripoint_abs_ms>
multi_build_construction_activity_actor::multi_activity_locations(
    Character &you )
{
    const activity_id act_id = get_type();
    map &here = get_map();

    // multiple construction will form a list of targets based on blueprint zones and unfinished constructions
    std::unordered_set<tripoint_abs_ms> src_set = multi_activity_actor::generic_locations( you,
            act_id );
    for( const tripoint_bub_ms &elem : here.points_in_radius( you.pos_bub(), MAX_VIEW_DISTANCE ) ) {
        partial_con *pc = here.partial_con_at( elem );
        if( pc ) {
            src_set.insert( here.get_abs( elem ) );
        }
    }
    multi_activity_actor::prune_dangerous_field_locations( src_set );
    multi_activity_actor::prune_dark_locations( you, src_set, act_id );

    return src_set;
}

std::unordered_set<tripoint_abs_ms> multi_read_activity_actor::multi_activity_locations(
    Character &you )
{
    const activity_id act_id = get_type();
    map &here = get_map();
    const tripoint_bub_ms localpos = you.pos_bub();
    std::unordered_set<tripoint_abs_ms> src_set;

    // anywhere well lit
    for( const tripoint_bub_ms &elem : here.points_in_radius( localpos, MAX_VIEW_DISTANCE ) ) {
        src_set.insert( here.get_abs( elem ) );
    }
    multi_activity_actor::prune_dangerous_field_locations( src_set );
    multi_activity_actor::prune_dark_locations( you, src_set, act_id );
    return src_set;
}

std::unordered_set<tripoint_abs_ms> multi_study_activity_actor::multi_activity_locations(
    Character &you )
{
    const activity_id act_id = get_type();
    map &here = get_map();
    zone_manager &mgr = zone_manager::get_manager();
    const tripoint_abs_ms abspos = here.get_abs( you.pos_bub() );
    std::unordered_set<tripoint_abs_ms> src_set;

    std::unordered_set<tripoint_abs_ms> all_zone_tiles = mgr.get_near( zone_type_STUDY_ZONE, abspos,
            MAX_VIEW_DISTANCE, nullptr, _fac_id( you ) );
    for( const tripoint_abs_ms &zone_pos : all_zone_tiles ) {
        if( find_study_book( zone_pos, you ) ) {
            src_set.insert( zone_pos );
        }
    }
    multi_activity_actor::prune_dangerous_field_locations( src_set );
    multi_activity_actor::prune_dark_locations( you, src_set, act_id );
    return src_set;
}

std::unordered_set<tripoint_abs_ms> multi_craft_activity_actor::multi_activity_locations(
    Character &you )
{
    const activity_id act_id = get_type();
    map &here = get_map();
    const tripoint_bub_ms localpos = you.pos_bub();
    std::unordered_set<tripoint_abs_ms> src_set;

    // Craft only with what is on the spot
    // TODO: add zone type like zone_type_CRAFT?
    src_set.insert( here.get_abs( localpos ) );
    multi_activity_actor::prune_dangerous_field_locations( src_set );
    multi_activity_actor::prune_dark_locations( you, src_set, act_id );

    return src_set;
}

std::unordered_set<tripoint_abs_ms> multi_fish_activity_actor::multi_activity_locations(
    Character &you )
{
    const activity_id act_id = get_type();
    map &here = get_map();
    std::unordered_set<tripoint_abs_ms> src_set = multi_activity_actor::generic_locations( you,
            act_id );

    for( auto src_set_iter = src_set.begin(); src_set_iter != src_set.end(); ) {
        const tripoint_bub_ms set_pt = here.get_bub( *src_set_iter );
        const ter_id &terrain_id = here.ter( set_pt );
        if( !terrain_id.obj().has_flag( ter_furn_flag::TFLAG_DEEP_WATER ) ) {
            src_set_iter = src_set.erase( src_set_iter );
        } else {
            ++src_set_iter;
        }
    }
    return src_set;
}

std::unordered_set<tripoint_abs_ms> multi_mop_activity_actor::multi_activity_locations(
    Character &you )
{
    const activity_id act_id = get_type();
    map &here = get_map();
    std::unordered_set<tripoint_abs_ms> src_set = multi_activity_actor::generic_locations( you,
            act_id );
    for( auto src_set_iter = src_set.begin(); src_set_iter != src_set.end(); ) {
        const tripoint_bub_ms set_pt = here.get_bub( *src_set_iter );
        if( !here.mopsafe_field_at( set_pt ) ) {
            src_set_iter = src_set.erase( src_set_iter );
            continue;
        }
        ++src_set_iter;
    }
    return src_set;
}

bool multi_farm_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc )
{

    const map &here = get_map();
    const zone_manager &mgr = zone_manager::get_manager();
    const do_activity_reason &reason = act_info.reason;

    // it was here earlier, in the space of one turn, maybe it got harvested by someone else.
    if( ( ( reason == do_activity_reason::NEEDS_HARVESTING ) ||
          ( reason == do_activity_reason::NEEDS_CUT_HARVESTING ) ) &&
        here.has_flag_furn( ter_furn_flag::TFLAG_GROWTH_HARVEST, src_loc ) ) {
        iexamine::harvest_plant( you, src_loc, true );
        return false;
    } else if( ( reason == do_activity_reason::NEEDS_CLEARING ) &&
               here.has_flag_furn( ter_furn_flag::TFLAG_GROWTH_OVERGROWN, src_loc ) ) {
        iexamine::clear_overgrown( you, src_loc );
        return false;
    } else if( reason == do_activity_reason::NEEDS_TILLING &&
               here.has_flag( ter_furn_flag::TFLAG_PLOWABLE, src_loc ) &&
               you.has_unreserved_quality( qual_DIG, 1 ) && !here.has_furn( src_loc ) ) {
        you.assign_activity( churn_activity_actor( 18000, item_location() ) );
        you.activity.placement = src;
        return false;
    } else if( reason == do_activity_reason::NEEDS_PLANTING ) {
        std::vector<zone_data> zones = mgr.get_zones( zone_type_FARM_PLOT, src, _fac_id( you ) );
        for( const zone_data &zone : zones ) {
            const itype_id seed =
                dynamic_cast<const plot_options &>( zone.get_options() ).get_seed();
            std::vector<item_location> seed_inv = you.cache_get_items_with( "is_seed", itype_id( seed ), {},
                                                  &item::is_seed );
            seed_inv.erase( std::remove_if( seed_inv.begin(), seed_inv.end(),
            []( const item_location & loc ) {
                return !loc || !craft_reservation::usable_by_automation( *loc );
            } ), seed_inv.end() );
            if( seed_inv.empty() ) {
                // we don't have the required seed, even though we should at this point.
                // move onto the next tile, and if need be that will prompt a fetch seeds activity.
                continue;
            }
            if( !here.has_flag_ter_or_furn( seed->seed->required_terrain_flag, src_loc ) ) {
                continue;
            }
            iexamine::plant_seed( you, src_loc, itype_id( seed ) );
            return false;
        }
    } else if( reason == do_activity_reason::NEEDS_FERTILIZING ) {
        itype_id used_fertilizer = get_first_fertilizer_itype( you, src );
        if( !used_fertilizer.is_null() ) {
            iexamine::fertilize_plant( you, src_loc, used_fertilizer );
        }
        return false;
    }
    return true;
}

bool multi_chop_planks_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{

    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_CHOPPING && you.has_unreserved_quality( qual_AXE, 1 ) ) {
        if( chop_plank_activity( you, src_loc ) ) {
            return false;
        }
    }
    return true;
}

bool multi_butchery_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{

    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_BUTCHERING ||
        reason == do_activity_reason::NEEDS_BIG_BUTCHERING ) {
        if( butcher_corpse_activity( you, src_loc, reason, butcher_type::FULL ) ) {
            return false;
        }
    }
    return true;
}

bool multi_dissection_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{

    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_DISSECTING ) {
        if( butcher_corpse_activity( you, src_loc, reason, butcher_type::DISSECT ) ) {
            return false;
        }
    }
    return true;
}

bool multi_read_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms & )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_BOOK_TO_LEARN ) {
        const item_filter filter = [&you]( const item & i ) {
            read_condition_result condition = you.check_read_condition( i );
            return condition == read_condition_result::SUCCESS;
        };
        std::vector<item *> books = you.items_with( filter );
        if( !books.empty() && books[0] ) {
            const time_duration time_taken = you.time_to_read( *books[0], you );
            item_location book = item_location( you, books[0] );
            item_location ereader;
            you.assign_activity( read_activity_actor( time_taken, book, ereader, true ) );
            return false;
        }
    }
    return true;
}

bool multi_study_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &src, const tripoint_bub_ms & )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_BOOK_TO_LEARN ) {
        item_location book_loc = find_study_book( src, you );
        if( book_loc ) {
            book_loc->set_var( "activity_var", you.name );
            you.may_activity_occupancy_after_end_items_loc.push_back( book_loc );
            const time_duration time_taken = you.time_to_read( *book_loc, you );
            item_location ereader;
            you.assign_activity( read_activity_actor( time_taken, book_loc, ereader, true ) );
            return false;
        }
        if( !book_loc && you.is_npc() ) {
            add_msg_if_player_sees( you, m_info, _( "%s found no readable books at this location." ),
                                    you.disp_name() );
        }
    }
    return true;
}

bool multi_build_construction_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc )
{
    map &here = get_map();
    const do_activity_reason &reason = act_info.reason;
    const zone_manager &mgr = zone_manager::get_manager();
    const zone_data *zone =
        mgr.get_zone_at( src, multi_activity_actor::get_zone_for_act( src_loc, mgr,
                         ACT_MULTIPLE_CONSTRUCTION, _fac_id( you ) ),
                         _fac_id( you ) );

    if( reason == do_activity_reason::CAN_DO_CONSTRUCTION ) {
        if( here.partial_con_at( src_loc ) ) {
            you.assign_activity( build_construction_activity_actor( src ) );
            return false;
        }
        if( construction_activity( you, zone, src_loc, act_info ) ) {
            return false;
        }
    }
    return true;
}

bool multi_chop_trees_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_TREE_CHOPPING &&
        you.has_unreserved_quality( qual_AXE, 1 ) ) {
        if( chop_tree_activity( you, src_loc ) ) {
            return false;
        }
    }
    return true;
}

bool multi_fish_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_FISHING &&
        you.has_unreserved_quality( qual_FISHING_ROD, 1 ) ) {
        // we don't want to keep repeating the fishing activity, just piggybacking on this functions structure to find requirements.
        you.activity = player_activity();
        item_location best_rod_loc( you, &you.best_unreserved_item_with_quality( qual_FISHING_ROD ) );
        you.assign_activity( fish_activity_actor( best_rod_loc,
                             g->get_fishable_locations_abs( MAX_VIEW_DISTANCE, src_loc ), 5_hours ) );
        return false;
    }
    return true;
}

bool multi_mine_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_MINING ) {
        // if have enough batteries to continue etc.
        if( mine_activity( you, src_loc ) ) {
            return false;
        }
    }
    return true;
}

std::optional<requirement_id> multi_mop_activity_actor::multi_activity_requirements( Character &,
        activity_reason_info &act_info, const tripoint_bub_ms &, const zone_data * )
{
    if( act_info.reason == do_activity_reason::NEEDS_MOP ) {
        return requirement_data_mopping_standard;
    }
    return requirement_id::NULL_ID();
}

bool multi_mop_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_MOP ) {
        if( mop_activity( you, src_loc ) ) {
            return false;
        }
    }
    return true;
}

bool multi_vehicle_deconstruct_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_VEH_DECONST ) {
        if( vehicle_activity( you, src_loc, you.activity_vehicle_part_index, VEHICLE_REMOVE ) ) {
            return false;
        }
        you.activity_vehicle_part_index = -1;
    }
    return true;
}

bool multi_vehicle_repair_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_VEH_REPAIR ) {
        if( vehicle_activity( you, src_loc, you.activity_vehicle_part_index, VEHICLE_REPAIR ) ) {
            return false;
        }

        you.activity_vehicle_part_index = -1;
    }
    return true;
}

bool multi_craft_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms & )
{
    const do_activity_reason &reason = act_info.reason;

    if( reason == do_activity_reason::NEEDS_CRAFT ) {
        // only npc is supported
        npc *p = you.as_npc();
        if( p ) {
            item_location to_craft = p->get_item_to_craft();
            if( to_craft && to_craft->is_craft() &&
                you.lighting_craft_speed_multiplier( to_craft->get_making() ) > 0 ) {
                player_activity act = player_activity( craft_activity_actor( to_craft, false ) );
                you.assign_activity( act );
                return false;
            }
        }
    }
    return true;
}

bool multi_disassemble_activity_actor::multi_activity_do( Character &you,
        const activity_reason_info &act_info,
        const tripoint_abs_ms &, const tripoint_bub_ms &src_loc )
{
    const do_activity_reason &reason = act_info.reason;
    map &here = get_map();

    if( reason == do_activity_reason::NEEDS_DISASSEMBLE ) {
        map_stack items = here.i_at( src_loc );
        for( item &elem : items ) {
            if( elem.is_disassemblable() ) {
                // Disassemble the checked one.
                if( elem.get_var( "activity_var" ) == you.name ) {
                    const recipe &r = ( elem.typeId() == itype_disassembly ) ? elem.get_making() :
                                      recipe_dictionary::get_uncraft( elem.typeId() );
                    int const qty = std::max( 1, elem.typeId() == itype_disassembly ? elem.get_making_batch_size() :
                                              elem.charges );
                    player_activity act = player_activity( disassemble_activity_actor( r.time_to_craft_moves( you, {},
                                                           recipe_time_flag::ignore_proficiencies ) * qty ) );
                    act.targets.emplace_back( map_cursor( src_loc ), &elem );
                    act.placement = here.get_abs( src_loc );
                    act.position = qty;
                    act.index = false;
                    you.assign_activity( act );
                    break;
                }
            }
        }
        return false;
    }
    return true;
}

namespace multi_activity_actor
{

void activity_failure_message( Character &you, activity_id new_activity,
                               const requirement_failure_reasons &fail_reason, bool no_locations )
{

    if( no_locations ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because no suitable locations were found." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    } else if( fail_reason.no_path ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because no path to a suitable location could be found." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    } else if( fail_reason.skip_location_no_zone ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because no required zone was found." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    } else if( fail_reason.skip_location_blocking ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because the target location is blocked or cannot be reached." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    } else if( fail_reason.skip_location_no_skill ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because of insufficient skills." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    } else if( fail_reason.skip_location_unknown_activity ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because the activity couldn't be found.  This is probably an error." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    } else if( fail_reason.skip_location_no_location ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because no suitable location could be found." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    } else if( fail_reason.skip_location_no_match ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because no criteria could be matched." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    } else if( fail_reason.skip_location ) {
        // Assumed to have been reported already.
    } else if( fail_reason.no_craft_disassembly_location_route_found ) {
        add_msg( m_neutral,
                 _( "%1$s failed to perform the \"%2$s\" activity because no path to a suitable crafting/disassembly location could be found." ),
                 you.disp_name(), new_activity.obj().verb().translated() );
    }
}

//returns nullopt for no route to src_bub, true for restarted activity, false otherwise
std::optional<bool> route( Character &you, player_activity &act, const tripoint_bub_ms &src_bub,
                           requirement_failure_reasons &fail_reason, bool check_only )
{
    activity_id act_id = act.id();
    //route to destination if needed
    std::vector<tripoint_bub_ms> route_workbench;
    if( act_id == ACT_MULTIPLE_CRAFT || act_id == ACT_MULTIPLE_DIS ) {
        // returns empty vector if we can't reach best tile
        // or we are already on the best tile
        route_workbench = route_best_workbench( you, src_bub );
    }
    // If we are doing disassemble we need to stand on the "best" tile
    if( square_dist( you.pos_bub(), src_bub ) > 1 || !route_workbench.empty() ) {
        std::vector<tripoint_bub_ms> route;
        // find best workbench if possible
        if( !route_workbench.empty() ) {
            route = route_workbench;
        } else {
            route = route_adjacent( you, src_bub );
        }
        // check if we found path to source / adjacent tile
        if( route.empty() ) {
            fail_reason.no_craft_disassembly_location_route_found = true;
            return std::nullopt;
        }
        if( !check_only ) {
            if( you.get_moves() <= 0 ) {
                // Restart activity and break from cycle.
                you.assign_activity( act );
                return true;
            }
            // set the destination and restart activity after player arrives there
            // we don't need to check for safe mode,
            // activity will be restarted only if
            // player arrives on destination tile
            you.set_destination( route, act );
            return true;
        }
    }
    return false;
}

bool out_of_moves( Character &you )
{
    if( you.get_moves() <= 0 ) {
        // Restart activity and break from cycle.
        you.activity_vehicle_part_index = -1;
        return true;
    }
    return false;
}

void revert_npc_post_activity( Character &you, activity_id, bool no_locations )
{
    // if we got here, we need to revert otherwise NPC will be stuck in AI Limbo and have a head explosion.
    if( you.is_npc() && ( you.backlog.empty() || no_locations ) ) {
        /**
        * This should really be a debug message, but too many places rely on this broken behavior.
        * debugmsg( "Reverting %s activity for %s, probable infinite loop", activity_to_restore.c_str(),
        *           you.get_name() );
        */
        check_npc_revert( you );
    }
    you.activity_vehicle_part_index = -1;
}

} //namespace multi_activity_actor

void requirement_failure_reasons::convert_requirement_check_result( requirement_check_result
        req_res )
{
    if( req_res == requirement_check_result::SKIP_LOCATION ) {
        skip_location = true;
    } else if( req_res == requirement_check_result::SKIP_LOCATION_NO_ZONE ) {
        skip_location_no_zone = true;
    } else if( req_res == requirement_check_result::SKIP_LOCATION_NO_SKILL ) {
        skip_location_no_skill = true;
    } else if( req_res == requirement_check_result::SKIP_LOCATION_BLOCKING ) {
        skip_location_blocking = true;
    } else if( req_res == requirement_check_result::SKIP_LOCATION_UNKNOWN_ACTIVITY ) {
        skip_location_unknown_activity = true;
    } else if( req_res == requirement_check_result::SKIP_LOCATION_NO_LOCATION ) {
        skip_location_no_location = true;
    } else if( req_res == requirement_check_result::SKIP_LOCATION_NO_MATCH ) {
        skip_location_no_match = true;
    }
}

bool requirement_failure_reasons::check_skip_location() const
{
    return
        skip_location ||
        skip_location_no_zone ||
        skip_location_no_skill ||
        skip_location_blocking ||
        skip_location_unknown_activity ||
        skip_location_no_location ||
        skip_location_no_match;
}

static std::optional<tripoint_bub_ms> find_best_fire( const std::vector<tripoint_bub_ms> &from,
        const tripoint_bub_ms &center )
{
    std::optional<tripoint_bub_ms> best_fire;
    time_duration best_fire_age = 1_days;
    map &here = get_map();
    for( const tripoint_bub_ms &pt : from ) {
        field_entry *fire = here.get_field( pt, fd_fire );
        if( fire == nullptr || fire->get_field_intensity() > 1 ||
            !here.clear_path( center, pt, PICKUP_RANGE, 1, 100 ) ) {
            continue;
        }
        time_duration fire_age = fire->get_field_age();
        // Refuel only the best fueled fire (if it needs it)
        if( fire_age < best_fire_age ) {
            best_fire = pt;
            best_fire_age = fire_age;
        }
        // If a contained fire exists, ignore any other fires
        if( here.has_flag_furn( ter_furn_flag::TFLAG_FIRE_CONTAINER, pt ) ) {
            return pt;
        }
    }

    return best_fire;
}

static bool has_clear_path_to_pickup_items(
    const tripoint_bub_ms &from, const tripoint_bub_ms &to )
{
    map &here = get_map();
    return here.has_items( to ) &&
           here.accessible_items( to ) &&
           here.clear_path( from, to, PICKUP_RANGE, 1, 100 );
}

static std::optional<tripoint_bub_ms> find_refuel_spot_zone( const tripoint_bub_ms &center,
        const faction_id &fac )
{
    const zone_manager &mgr = zone_manager::get_manager();
    map &here = get_map();
    const tripoint_abs_ms center_abs = here.get_abs( center );

    const std::unordered_set<tripoint_abs_ms> tiles_abs_unordered =
        mgr.get_near( zone_type_SOURCE_FIREWOOD, center_abs, PICKUP_RANGE, nullptr, fac );
    const std::vector<tripoint_abs_ms> &tiles_abs =
        get_sorted_tiles_by_distance( center_abs, tiles_abs_unordered );

    for( const tripoint_abs_ms &tile_abs : tiles_abs ) {
        const tripoint_bub_ms tile = here.get_bub( tile_abs );
        if( has_clear_path_to_pickup_items( center, tile ) ) {
            return tile;
        }
    }

    return {};
}

static std::optional<tripoint_bub_ms> find_refuel_spot_trap(
    const std::vector<tripoint_bub_ms> &from, const tripoint_bub_ms &center )
{
    const auto tile = std::find_if( from.begin(), from.end(),
    [center]( const tripoint_bub_ms & pt ) {
        // Hacky - firewood spot is a trap and it's ID-checked
        return get_map().tr_at( pt ).id == tr_firewood_source
               && has_clear_path_to_pickup_items( center, pt );
    } );

    if( tile != from.end() ) {
        return *tile;
    }

    return {};
}

// Visits an item and all its contents.
static VisitResponse visit_item_contents( item_location &loc,
        const std::function<VisitResponse( item_location & )> &func )
{
    switch( func( loc ) ) {
        case VisitResponse::ABORT:
            return VisitResponse::ABORT;

        case VisitResponse::NEXT:
            for( item_pocket *pocket : loc->get_container_pockets() ) {
                for( item &i : pocket->edit_contents() ) {
                    item_location child_loc( loc, &i );
                    if( visit_item_contents( child_loc, func ) == VisitResponse::ABORT ) {
                        return VisitResponse::ABORT;
                    }
                }
            }
            [[fallthrough]];

        case VisitResponse::SKIP:
            return VisitResponse::NEXT;
    }

    /* never reached; suppress the warning */
    return VisitResponse::ABORT;
}

static int get_comestible_order( Character &you, const item_location &loc,
                                 const time_duration &time )
{
    if( loc->rotten() ) {
        if( you.has_trait( trait_SAPROPHAGE ) || you.has_trait( trait_SAPROVORE ) ) {
            return 1;
        } else {
            return 5;
        }
    } else if( time == 0_turns ) {
        return 4;
    } else if( loc.has_parent() &&
               loc.parent_pocket()->spoil_multiplier() == 0.0f ) {
        return 3;
    } else {
        return 2;
    }
}

static time_duration get_comestible_time_left( const item_location &loc )
{
    time_duration time_left = 0_turns;
    const time_duration shelf_life = loc->is_comestible() ? loc->get_comestible()->spoils :
                                     calendar::INDEFINITELY_LONG_DURATION;
    if( shelf_life > 0_turns ) {
        const item &it = *loc;
        const double relative_rot = it.get_relative_rot();
        time_left = shelf_life - shelf_life * relative_rot;

        // Correct for an estimate that exceeds shelf life -- this happens especially with
        // fresh items.
        if( time_left > shelf_life ) {
            time_left = shelf_life;
        }
    }

    return time_left;
}

static bool comestible_sort_compare( Character &you, const item_location &lhs,
                                     const item_location &rhs )
{
    time_duration time_a = get_comestible_time_left( lhs );
    time_duration time_b = get_comestible_time_left( rhs );
    int order_a = get_comestible_order( you, lhs, time_a );
    int order_b = get_comestible_order( you, rhs, time_b );

    return order_a < order_b
           || ( order_a == order_b && time_a < time_b )
           || ( order_a == order_b && time_a == time_b );
}

int get_auto_consume_moves( Character &you, const bool food )
{
    if( you.is_npc() ) {
        return 0;
    }

    const tripoint_bub_ms pos = you.pos_bub();
    zone_manager &mgr = zone_manager::get_manager();
    zone_type_id consume_type_zone( "" );
    if( food ) {
        consume_type_zone = zone_type_AUTO_EAT;
    } else {
        consume_type_zone = zone_type_AUTO_DRINK;
    }
    map &here = get_map();
    const std::unordered_set<tripoint_abs_ms> &dest_set =
        mgr.get_near( consume_type_zone, here.get_abs( pos ), MAX_VIEW_DISTANCE, nullptr,
                      _fac_id( you ) );
    if( dest_set.empty() ) {
        return 0;
    }
    item_location best_comestible;
    for( const tripoint_abs_ms &loc : dest_set ) {
        if( loc.z() != pos.z() ) {
            continue;
        }

        const auto visit = [&]( item_location & it ) {
            if( !you.can_consume_as_is( *it ) ) {
                return VisitResponse::NEXT;
            }
            if( it->has_flag( json_flag_NO_AUTO_CONSUME ) ) {
                // ignored due to NO_AUTO_CONSUME flag
                return VisitResponse::NEXT;
            }
            if( it->is_null() || it->is_craft() || !it->is_food() ||
                you.fun_for( *it ).first < -5 ) {
                // not good eatings.
                return VisitResponse::NEXT;
            }
            if( food && you.compute_effective_nutrients( *it ).kcal() < 50 ) {
                // not filling enough
                return VisitResponse::NEXT;
            }
            if( !you.will_eat( *it, false ).success() ) {
                // wont like it, cannibal meat etc
                return VisitResponse::NEXT;
            }
            if( !it->is_owned_by( you, true ) ) {
                // it aint ours.
                return VisitResponse::NEXT;
            }
            if( !food && it->get_comestible()->quench < 15 ) {
                // not quenching enough
                return VisitResponse::NEXT;
            }
            if( !food && it->is_watertight_container() && it->made_of( phase_id::SOLID ) ) {
                // it's frozen
                return VisitResponse::NEXT;
            }
            const use_function *usef = it->type->get_use( "BLECH_BECAUSE_UNCLEAN" );
            if( usef ) {
                // it's unclean
                return VisitResponse::NEXT;
            }
            if( it->get_comestible()->addictions.count( addiction_alcohol ) &&
                !you.has_addiction( addiction_alcohol ) ) {
                return VisitResponse::NEXT;
            }
            if( it->has_flag( flag_MYCUS_OK ) && !you.has_trait( trait_THRESH_MYCUS ) ) {
                // prefer to not autoeat mycus stuff if not mycus yet
                return VisitResponse::NEXT;
            }

            if( !best_comestible || comestible_sort_compare( you, it, best_comestible ) ) {
                best_comestible = it;
            }

            return VisitResponse::NEXT;
        };

        const optional_vpart_position vp = here.veh_at( here.get_bub( loc ) );
        if( vp ) {
            if( const std::optional<vpart_reference> vp_cargo = vp.cargo() ) {
                for( item &it : vp_cargo->items() ) {
                    item_location i_loc( vehicle_cursor( vp->vehicle(), vp->part_index() ), &it );
                    visit_item_contents( i_loc, visit );
                }
            }

            // checks if we have a faucet we can drink from on the tile
            if( vp.part_with_tool( here, itype_water_faucet ) ) {

                // checks for any installed fluid tanks on the whole car with liquid in them
                for( const vpart_reference &vp_fluid_tank :
                     vp->vehicle().get_avail_parts( "FLUIDTANK" ) ) {
                    item_location i_loc =
                        vp->vehicle().part_base( vp_fluid_tank.part_index() );
                    visit_item_contents( i_loc, visit );
                }
            }
        } else {
            for( item &it : here.i_at( here.get_bub( loc ) ) ) {
                item_location i_loc( map_cursor( loc ), &it );
                visit_item_contents( i_loc, visit );
            }
        }
    }

    if( best_comestible ) {
        //The moves it takes you to walk there and back.
        int consume_moves = 2 * you.run_cost( 100, false ) * std::max( rl_dist( you.pos_abs(),
                            best_comestible.pos_abs() ), 1 );
        consume_moves += to_moves<int>( you.get_consume_time( *best_comestible ) );

        you.consume( best_comestible );
        // eat() may have removed the item, so check its still there.
        if( best_comestible.get_item() && best_comestible->is_container() ) {
            best_comestible->on_contents_changed();
        }

        return consume_moves;
    }
    return 0;
}

// Try to add fuel to a fire. Return true if there is both fire and fuel; return false otherwise.
bool try_fuel_fire( Character &you, std::optional<tripoint_bub_ms> fire_target )
{
    const tripoint_bub_ms pos = you.pos_bub();
    std::vector<tripoint_bub_ms> adjacent = closest_points_first( pos, 1, PICKUP_RANGE );

    map &here = get_map();
    std::optional<tripoint_bub_ms> best_fire =
        fire_target ? fire_target : find_best_fire( adjacent, pos );

    if( !best_fire || !here.accessible_items( *best_fire ) ) {
        return false;
    }

    std::optional<tripoint_bub_ms> refuel_spot = find_refuel_spot_zone( pos, _fac_id( you ) );
    if( !refuel_spot ) {
        refuel_spot = find_refuel_spot_trap( adjacent, pos );
        if( !refuel_spot ) {
            return false;
        }
    }

    // Special case: fire containers allow burning logs, so use them as fuel if fire is contained
    bool contained = here.has_flag_furn( ter_furn_flag::TFLAG_FIRE_CONTAINER, *best_fire );
    fire_data fd( 1, contained );
    time_duration fire_age = here.get_field_age( *best_fire, fd_fire );

    // Maybe TODO: - refueling in the rain could use more fuel
    // First, simulate expected burn per turn, to see if we need more fuel
    map_stack fuel_on_fire = here.i_at( *best_fire );
    for( item &it : fuel_on_fire ) {
        it.simulate_burn( fd );
        // Unconstrained fires grow below -50_minutes age
        if( !contained && fire_age < -40_minutes && fd.fuel_produced > 1.0f &&
            !it.made_of( phase_id::LIQUID ) ) {
            // Too much - we don't want a firestorm!
            // Move item back to refueling pile
            // Note: move_item() handles messages (they're the generic "you drop x")
            move_item( you, it, 0, *best_fire, *refuel_spot, std::nullopt );
            return true;
        }
    }

    // Enough to sustain the fire
    // TODO: It's not enough in the rain
    if( !fire_target && ( fd.fuel_produced >= 1.0f || fire_age < 10_minutes ) ) {
        return true;
    }

    // We need to move fuel from stash to fire
    map_stack potential_fuel = here.i_at( *refuel_spot );
    for( item &it : potential_fuel ) {
        if( it.made_of( phase_id::LIQUID ) ) {
            continue;
        }

        float last_fuel = fd.fuel_produced;
        it.simulate_burn( fd );
        if( fd.fuel_produced > last_fuel ) {
            int quantity = std::max( 1, std::min( it.charges, it.charges_per_volume( 250_ml ) ) );
            // Note: move_item() handles messages (they're the generic "you drop x")
            move_item( you, it, quantity, *refuel_spot, *best_fire, std::nullopt );
            return true;
        }
    }
    return true;
}

void activity_handlers::clean_may_activity_occupancy_items_var_if_is_avatar_and_no_activity_now(
    Character &you )
{
    if( you.is_avatar() && ( !you.activity )  && ( !you.get_destination_activity() ) ) {
        clean_may_activity_occupancy_items_var( you );
    }
}
void activity_handlers::clean_may_activity_occupancy_items_var( Character &you )
{
    std::string character_name = you.name;
    const std::function<bool( const item *const )> activity_var_checker = [character_name](
    const item * const it )->bool{
        return it->has_var( "activity_var" )
        && it->get_var( "activity_var", "" ) == character_name;
    };
    if( you.may_activity_occupancy_after_end_items_loc.empty() ) {
        return;
    }
    for( item_location &loc : you.may_activity_occupancy_after_end_items_loc ) {
        if( loc && activity_var_checker( loc.get_item() ) ) {
            loc.get_item()->erase_var( "activity_var" );
        }
    }
    you.may_activity_occupancy_after_end_items_loc.clear();
    // wielding or storing an item means its no longer where it was registered before
    // also existing saves might already have some stuck `(in use)` stuff
    // so just clear all of them
    const std::function<VisitResponse( const item_location & )> clear_mark =
    [&activity_var_checker]( const item_location & loc ) {
        if( activity_var_checker( loc.get_item() ) ) {
            item_location marked = loc;
            marked->erase_var( "activity_var" );
        }
        return VisitResponse::NEXT;
    };
    you.visit_items( clear_mark );
    map &here = get_map();

    // TODO: this checks in MAX_VIEW_DISTANCE but only on the Z level where the guy is.
    // a proper fix would be to the registration tracking the items properly so we don't need to hunt
    // - @datner
    for( const tripoint_bub_ms &p : here.points_in_radius( you.pos_bub(), MAX_VIEW_DISTANCE ) ) {
        map_cursor( &here, p ).visit_items( clear_mark );
        if( const optional_vpart_position vp = here.veh_at( p ) ) {
            vehicle_cursor( vp->vehicle(), vp->part_index() ).visit_items( clear_mark );
        }
    }
}
