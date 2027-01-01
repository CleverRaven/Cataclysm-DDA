#include "overmapbuffer.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>

#include "basecamp.h"
#include "calendar.h"
#include "cata_assert.h"
#include "cata_utility.h"
#include "character.h"
#include "character_id.h"
#include "city.h"
#include "color.h"
#include "coordinates.h"
#include "cuboid_rectangle.h"
#include "debug.h"
#include "filesystem.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "horde_entity.h"
#include "horde_map.h"
#include "imgui/imgui.h"
#include "json.h"
#include "line.h"
#include "map.h"
#include "mapgendata.h"
#include "memory_fast.h"
#include "messages.h"
#include "mod_manager.h"
#include "mongroup.h"
#include "monster.h"
#include "mtype.h"
#include "npc.h"
#include "omdata.h"
#include "overmap.h"
#include "overmap_connection.h"
#include "overmap_types.h"
#include "overmap_worldgen.h"
#include "path_info.h"
#include "perf.h"
#include "point.h"
#include "rng.h"
#include "simple_pathfinding.h"
#include "string_formatter.h"
#include "text.h"
#include "translations.h"
#include "vehicle.h"
#include "worldfactory.h"

static const oter_type_str_id oter_type_bridgehead_ground( "bridgehead_ground" );
static const oter_type_str_id oter_type_bridgehead_ramp( "bridgehead_ramp" );

static const int default_search_range = OMAPX * 5;

// Moved from obsolete coordinate_conversions.h to its only remaining user.
static int omt_to_sm_copy( int a )
{
    return 2 * a;
}

overmapbuffer overmap_buffer;

overmapbuffer::overmapbuffer()
    : last_requested_overmap( nullptr )
{
}

const city_reference city_reference::invalid{ nullptr, tripoint_abs_sm(), -1 };

int city_reference::get_distance_from_bounds() const
{
    cata_assert( city != nullptr );
    return distance - omt_to_sm_copy( city->size );
}

int camp_reference::get_distance_from_bounds() const
{
    cata_assert( camp != nullptr );
    return distance - omt_to_sm_copy( 4 );
}

std::string overmapbuffer::terrain_filename( const point_abs_om &p )
{
    return string_format( "o.%d.%d", p.x(), p.y() );
}

cata_path overmapbuffer::player_filename( const point_abs_om &p )
{
    return PATH_INFO::current_dimension_player_save_path() + string_format( ".seen.%d.%d", p.x(),
            p.y() );
}

overmap &overmapbuffer::get( const point_abs_om &p )
{
    if( last_requested_overmap != nullptr && last_requested_overmap->pos() == p ) {
        return *last_requested_overmap;
    }

    const auto it = overmaps.find( p );
    if( it != overmaps.end() ) {
        return *( last_requested_overmap = it->second.get() );
    }

    // That constructor loads an existing overmap or creates a new one.
    overmap &new_om = *( overmaps[ p ] = std::make_unique<overmap>( p ) );
    global_state.overmap_count++;
    new_om.populate();
    // Note: fix_mongroups might load other overmaps, so overmaps.back() is not
    // necessarily the overmap at (x,y)
    fix_mongroups( new_om );
    fix_npcs( new_om );

    last_requested_overmap = &new_om;
    return new_om;
}

void overmapbuffer::create_custom_overmap( const point_abs_om &p, overmap_special_batch &specials )
{
    if( last_requested_overmap != nullptr ) {
        auto om_iter = overmaps.find( p );
        if( om_iter != overmaps.end() && om_iter->second.get() == last_requested_overmap ) {
            last_requested_overmap = nullptr;
        }
    }
    overmap &new_om = *( overmaps[ p ] = std::make_unique<overmap>( p ) );
    global_state.overmap_count++;
    new_om.populate( specials );
}

void overmapbuffer::fix_mongroups( overmap &new_overmap )
{
    for( auto it = new_overmap.zg.begin(); it != new_overmap.zg.end(); ) {
        mongroup &mg = it->second;
        // spawn related code simply sets population to 0 when they have been
        // transformed into spawn points on a submap, the group can then be removed
        if( mg.empty() ) {
            new_overmap.zg.erase( it++ );
            continue;
        }
        // Inside the bounds of the overmap?
        point_abs_om omp;
        point_om_sm sm_rem;
        std::tie( omp, sm_rem ) = project_remain<coords::om>( mg.abs_pos.xy() );
        if( omp == new_overmap.pos() ) {
            ++it;
            continue;
        }
        if( !has( omp ) ) {
            // Don't generate new overmaps, as this can be called from the
            // overmap-generating code.
            ++it;
            continue;
        }
        overmap &om = get( omp );
        om.spawn_mon_group( mg, 1 );
        new_overmap.zg.erase( it++ );
    }
}

void overmapbuffer::fix_nemesis( overmap &new_overmap )
{
    for( std::multimap<tripoint_om_sm, mongroup>::iterator it = new_overmap.zg.begin();
         it != new_overmap.zg.end(); ) {
        mongroup &mg = it->second;

        //if it's not the nemesis, continue
        if( mg.behaviour != mongroup::horde_behaviour::nemesis ) {
            ++it;
            continue;
        }

        point_abs_om omp;
        point_om_sm sm_rem;
        std::tie( omp, sm_rem ) = project_remain<coords::om>( mg.abs_pos.xy() );
        //if the nemesis's abs coordinates put it in this overmap, it belongs here
        if( omp == new_overmap.pos() ) {
            ++it;
            continue;
        }

        //otherwise, place it in the overmap that corresponds to its abs_sm coords
        overmap &om = get( omp );
        om.spawn_mon_group( mg, 1 );
        new_overmap.zg.erase( it++ );
        //there should only be one nemesis, so we can break after finding it
        break;
    }
}

void overmapbuffer::fix_npcs( overmap &new_overmap )
{
    // First step: move all npcs that are located outside of the given overmap
    // into a separate container. After that loop, new_overmap.npcs is no
    // accessed anymore!
    decltype( overmap::npcs ) to_relocate;
    for( auto it = new_overmap.npcs.begin(); it != new_overmap.npcs.end(); ) {
        npc &np = **it;
        const tripoint_abs_omt npc_omt_pos = np.pos_abs_omt();
        const point_abs_om npc_om_pos = project_to<coords::om>( npc_omt_pos.xy() );
        if( npc_om_pos == new_overmap.pos() ) {
            // NPC is still in the same overmap (common case), nothing to do
            ++it;
            continue;
        }
        to_relocate.push_back( *it );
        it = new_overmap.npcs.erase( it );
    }
    // Second step: put them back where they belong. This step involves loading
    // new overmaps (via `get`), which does in turn call this function for the
    // newly loaded overmaps. This in turn may move NPCs from the second overmap
    // back into the first overmap. This messes up the iteration of it. The
    // iteration is therefore done in a separate step above (which does *not*
    // involve loading new overmaps).
    for( auto &ptr : to_relocate ) {
        npc &np = *ptr;
        const tripoint_abs_omt npc_omt_pos = np.pos_abs_omt();
        const point_abs_om npc_om_pos = project_to<coords::om>( npc_omt_pos.xy() );
        const point_abs_om loc = new_overmap.pos();
        if( !has( npc_om_pos ) ) {
            // This can't really happen without save editing
            // Just move the NPC back into the bounds of new_overmap, as close
            // as possible to where they were supposed to be.
            debugmsg( "NPC %s is out of bounds at %s, on non-generated overmap %s",
                      np.get_name(), npc_omt_pos.to_string(), loc.to_string() );
            // bounding box for new_overmap in omt coords
            const half_open_rectangle<point_abs_omt> om_bounds( project_to<coords::omt>( loc ),
                    project_to<coords::omt>( loc + point( 1, 1 ) ) ); // NOLINT(cata-use-named-point-constants)
            const tripoint_abs_omt adjusted_omt_pos( clamp( npc_omt_pos.xy(), om_bounds ),  npc_omt_pos.z() );
            np.spawn_at_omt( adjusted_omt_pos );
            new_overmap.npcs.push_back( ptr );
            continue;
        }

        // Simplest case: just move the pointer
        get( npc_om_pos ).insert_npc( ptr );
    }
}

void overmapbuffer::save()
{
    for( auto &omp : overmaps ) {
        // Note: this may throw io errors from std::ofstream
        omp.second->save();
    }
}

void overmapbuffer::reset()
{
    overmaps.clear();
    global_state.highway_intersections.clear();
    last_requested_overmap = nullptr;
}

void overmapbuffer::clear()
{
    overmaps.clear();
    known_non_existing.clear();
    global_state.clear();
    last_requested_overmap = nullptr;
}

void overmap_global_state::clear()
{
    placed_unique_specials.clear();
    placed_unique_extras.clear();
    unique_special_count.clear();
    unique_special_decks.clear();
    highway_intersections.clear();
    placed_regions.clear();
    overmap_count = 0;
    major_river_count = 0;
    planned_landmarks.clear();
    landmarks_planned = false;
}

void overmap_global_state::reset()
{
    overmap_global_state::clear();
}

const region_settings &overmapbuffer::get_settings( const tripoint_abs_omt &p )
{
    return *get_overmap_region( project_to<coords::om>( p ) );
}

void overmapbuffer::add_note( const tripoint_abs_omt &p, const std::string &message )
{
    overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->add_note( om_loc.local, message );
}

void overmapbuffer::delete_note( const tripoint_abs_omt &p )
{
    if( has_note( p ) ) {
        overmap_with_local_coords om_loc = get_om_global( p );
        om_loc.om->delete_note( om_loc.local );
    }
}

void overmapbuffer::mark_note_dangerous( const tripoint_abs_omt &p, int radius, bool is_dangerous )
{
    if( has_note( p ) ) {
        overmap_with_local_coords om_loc = get_om_global( p );
        om_loc.om->mark_note_dangerous( om_loc.local, radius, is_dangerous );
    }
}

void overmapbuffer::add_extra( const tripoint_abs_omt &p, const map_extra_id &id )
{
    overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->add_extra( om_loc.local, id );
}

void overmapbuffer::add_extra_note( const tripoint_abs_omt &p, const bool force_add )
{
    overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->add_extra_note( om_loc.local, force_add );
}

void overmapbuffer::delete_extra( const tripoint_abs_omt &p )
{
    if( has_extra( p ) ) {
        overmap_with_local_coords om_loc = get_om_global( p );
        om_loc.om->delete_extra( om_loc.local );
    }
}

overmap *overmapbuffer::get_existing( const point_abs_om &p )
{
    if( last_requested_overmap && last_requested_overmap->pos() == p ) {
        return last_requested_overmap;
    }
    const auto it = overmaps.find( p );
    if( it != overmaps.end() ) {
        return last_requested_overmap = it->second.get();
    }
    if( known_non_existing.count( p ) > 0 ) {
        // This overmap does not exist on disk (this has already been
        // checked in a previous call of this function).
        return nullptr;
    }

    cata_path path;

    const std::string terfilename = overmapbuffer::terrain_filename( p );
    const std::filesystem::path terfilename_path = std::filesystem::u8path( terfilename );

    if( world_generator->active_world->has_compression_enabled() ) {
        assure_dir_exist( PATH_INFO::current_dimension_save_path() / zzip_overmap_directory );
        path = PATH_INFO::current_dimension_save_path() / zzip_overmap_directory / terfilename_path
               +
               zzip_suffix;
    } else {
        assure_dir_exist( PATH_INFO::current_dimension_save_path() );
        path = PATH_INFO::current_dimension_save_path() / terfilename_path;
    }

    if( file_exist( path ) ) {
        // File exists, load it normally (the get function
        // indirectly call overmap::open to do so).
        return &get( p );
    }
    // File does not exist (or not readable which is essentially
    // the same for our usage). A second call of this function with
    // the same coordinates will not check the file system, and
    // return early.
    // If the overmap had been created in the mean time, the previous
    // loop would have found and returned it.
    known_non_existing.insert( p );
    return nullptr;
}

bool overmapbuffer::has( const point_abs_om &p )
{
    return get_existing( p ) != nullptr;
}

overmap_with_local_coords
overmapbuffer::get_om_global( const point_abs_omt &p )
{
    return get_om_global( tripoint_abs_omt( p, 0 ) );
}

overmap_with_local_coords
overmapbuffer::get_om_global( const tripoint_abs_omt &p )
{
    point_abs_om om_pos;
    point_om_omt local;
    std::tie( om_pos, local ) = project_remain<coords::om>( p.xy() );
    overmap *om = &get( om_pos );
    return { om, tripoint_om_omt( local, p.z() ) };
}

overmap_with_local_coords
overmapbuffer::get_existing_om_global( const point_abs_omt &p )
{
    return get_existing_om_global( tripoint_abs_omt( p, 0 ) );
}

overmap_with_local_coords
overmapbuffer::get_existing_om_global( const tripoint_abs_omt &p )
{
    point_abs_om om_pos;
    point_om_omt local;
    std::tie( om_pos, local ) = project_remain<coords::om>( p.xy() );
    overmap *om = get_existing( om_pos );
    if( om == nullptr ) {
        return overmap_with_local_coords{ nullptr, tripoint_om_omt() };
    }

    return overmap_with_local_coords{ om, tripoint_om_omt( local, p.z() ) };
}

bool overmapbuffer::is_omt_generated( const tripoint_abs_omt &loc )
{
    if( overmap_with_local_coords om_loc = get_existing_om_global( loc ) ) {
        return om_loc.om->is_omt_generated( om_loc.local );
    }

    // If the overmap doesn't exist, then for sure the local mapgen
    // hasn't happened.
    return false;
}

bool overmapbuffer::has_note( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->has_note( om_loc.local );
    }
    return false;
}

bool overmapbuffer::is_marked_dangerous( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->is_marked_dangerous( om_loc.local );
    }
    return false;
}

const std::string &overmapbuffer::note( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->note( om_loc.local );
    }
    static const std::string empty_string;
    return empty_string;
}

int overmapbuffer::note_danger_radius( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->note_danger_radius( om_loc.local );
    }
    return -1;
}

bool overmapbuffer::has_extra( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->has_extra( om_loc.local );
    }
    return false;
}

const map_extra_id &overmapbuffer::extra( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->extra( om_loc.local );
    }
    static const map_extra_id id;
    return id;
}

bool overmapbuffer::is_explored( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->is_explored( om_loc.local );
    }
    return false;
}

void overmapbuffer::toggle_explored( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->explored( om_loc.local ) = !om_loc.om->explored( om_loc.local );
}

bool overmapbuffer::distance_limit( const int distance, const tripoint_abs_omt &origin_pos,
                                    const tripoint_abs_omt &picked_pos )
{
    return rl_dist( origin_pos, picked_pos ) <= distance;
}

bool overmapbuffer::distance_limit_line( const int distance, const tripoint_abs_omt &origin_pos,
        const tripoint_abs_omt &picked_pos )
{
    return rl_dist( origin_pos, picked_pos ) == distance;
}

bool overmapbuffer::has_horde( const tripoint_abs_omt &p )
{
    for( mongroup * const &m : overmap_buffer.monsters_at( p ) ) {
        if( m->horde ) {
            return true;
        }
    }

    return false;
}

int overmapbuffer::get_horde_size( const tripoint_abs_omt &p, int filter )
{
    int horde_size = 0;
    std::vector<std::unordered_map<tripoint_abs_ms, horde_entity>*> hordes = overmap_buffer.hordes_at(
                p, filter );
    for( std::unordered_map<tripoint_abs_ms, horde_entity> *horde_group : hordes ) {
        horde_size += horde_group->size();
    }

    return horde_size;
}

bool overmapbuffer::has_camp( const tripoint_abs_omt &p )
{
    if( p.z() ) {
        return false;
    }

    const auto camp = find_camp( p.xy() );
    return !!camp;
}

bool overmapbuffer::has_vehicle( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !om_loc ) {
        return false;
    }

    for( const auto &v : om_loc.om->vehicles ) {
        if( v.second.p.xy() == om_loc.local.xy() ) {
            return true;
        }
    }

    return false;
}

std::vector<om_vehicle> overmapbuffer::get_vehicle( const tripoint_abs_omt &p )
{
    std::vector<om_vehicle> result;
    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !om_loc ) {
        return result;
    }
    for( const auto &ov : om_loc.om->vehicles ) {
        if( ov.second.p.xy() == om_loc.local.xy() ) {
            result.push_back( ov.second );
        }
    }
    return result;
}

std::string overmapbuffer::get_vehicle_ter_sym( const tripoint_abs_omt &omt )
{
    std::string ter_sym;
    std::vector<om_vehicle> vehicles = overmap_buffer.get_vehicle( omt );
    int distance = std::max( OVERMAP_DEPTH, OVERMAP_HEIGHT ) + 1;
    for( om_vehicle vehicle : vehicles ) {
        int temp_distance = std::abs( vehicle.p.z() - omt.z() );
        if( temp_distance < distance ) {
            distance = temp_distance;
            if( vehicle.p.z() == omt.z() ) {
                return "c"; // Break to always show vehicles on current level first
            } else if( vehicle.p.z() > omt.z() ) {
                ter_sym = "^";
            } else {
                ter_sym = "v";
            }
        }
    }

    return ter_sym;
}

std::string overmapbuffer::get_vehicle_tile_id( const tripoint_abs_omt &omt )
{
    std::string tile_id;
    std::vector<om_vehicle> vehicles = overmap_buffer.get_vehicle( omt );
    int distance = std::max( OVERMAP_DEPTH, OVERMAP_HEIGHT ) + 1;
    for( om_vehicle vehicle : vehicles ) {
        int temp_distance = std::abs( vehicle.p.z() - omt.z() );
        if( temp_distance < distance ) {
            distance = temp_distance;
            if( vehicle.p.z() == omt.z() ) {
                return "overmap_remembered_vehicle"; // Break to always show vehicles on current level first
            } else if( vehicle.p.z() > omt.z() ) {
                tile_id = "overmap_remembered_vehicle_above";
            } else {
                tile_id = "overmap_remembered_vehicle_below";
            }
        }
    }

    return tile_id;
}

bool overmapbuffer::passable( const tripoint_abs_ms &p )
{
    point_abs_om loc;
    tripoint_om_ms offset;
    std::tie( loc, offset ) = project_remain<coords::om>( p );
    overmap *om = get_existing( loc );
    if( om == nullptr ) {
        return false;
    }
    return om->passable( offset );
}

std::shared_ptr<map_data_summary> overmapbuffer::get_omt_summary( const tripoint_abs_omt &p )
{
    point_abs_om loc;
    tripoint_om_omt offset;
    std::tie( loc, offset ) = project_remain<coords::om>( p );
    overmap *om = get_existing( loc );
    if( om == nullptr ) {
        return {};
    }
    return om->get_omt_summary( offset );
}

void overmapbuffer::set_passable( const tripoint_abs_ms &p, bool new_passable )
{
    point_abs_om loc;
    tripoint_om_ms offset;
    std::tie( loc, offset ) = project_remain<coords::om>( p );
    overmap *om = get_existing( loc );
    if( om == nullptr ) {
        return;
    }
    om->set_passable( offset, new_passable );
}

void overmapbuffer::set_passable( const tripoint_abs_omt &p,
                                  const std::bitset<24 * 24> &new_passable )
{
    const tripoint_abs_om loc = project_to<coords::om>( p );
    overmap *om = get_existing( loc.xy() );
    if( om == nullptr ) {
        return;
    }
    om->set_passable( p, new_passable );
}

void overmapbuffer::signal_hordes( const tripoint_abs_sm &center, const int sig_power )
{
    for( overmap *&om : get_overmaps_near( center, sig_power ) ) {
        om->signal_hordes( project_to<coords::ms>( center ), sig_power );
    }
}

void overmapbuffer:: alert_entity( const tripoint_abs_ms &location,
                                   const tripoint_abs_ms &destination, int intensity )
{
    point_abs_om loc;
    tripoint_om_ms offset;
    std::tie( loc, offset ) = project_remain<coords::om>( location );
    overmap *om = get_existing( loc );
    if( om == nullptr ) {
        return;
    }
    om->alert_entity( offset, destination, intensity );
}

void overmapbuffer::signal_nemesis( const tripoint_abs_sm &p )
{

    for( std::pair<const point_abs_om, std::unique_ptr<overmap>> &omp : overmaps ) {
        omp.second->signal_nemesis( p );
    }

}

void overmapbuffer::add_nemesis( const tripoint_abs_omt &p )
{
    //takes location from kill_nemesis mission and adds a nemesis monstergroup into the overmap

    const tripoint_abs_om loc = project_to<coords::om>( p );
    overmap *om = get_existing( loc.xy() );
    om->place_nemesis( p );

}

void overmapbuffer::clear_mongroups()
{
    for( std::pair<const point_abs_om, std::unique_ptr<overmap>> &omp : overmaps ) {
        omp.second->clear_mon_groups();
        omp.second->hordes.clear();
    }
}

void overmapbuffer::process_mongroups()
{
    // arbitrary radius to include nearby overmaps (aside from the current one)
    const int radius = MAPSIZE * 2;
    const tripoint_abs_sm center = get_player_character().pos_abs_sm();
    for( overmap *&om : get_overmaps_near( center, radius ) ) {
        om->process_mongroups();
    }
}

void overmapbuffer::move_hordes()
{
    cata_timer horde_timer( "move hordes" );
    // arbitrary radius to include nearby overmaps (aside from the current one)
    const int radius = MAPSIZE * 2;
    const tripoint_abs_sm center = get_player_character().pos_abs_sm();
    for( overmap *&om : get_overmaps_near( center, radius ) ) {
        cata_timer horde_timer_om( string_format( "move hordes at %d/%d", om->global_base_point().x(),
                                   om->global_base_point().y() ) );
        om->move_hordes();
    }
}

void overmapbuffer::move_nemesis()
{
    for( std::pair<const point_abs_om, std::unique_ptr<overmap>> &omp : overmaps ) {
        omp.second->move_nemesis();
        fix_nemesis( *omp.second );
    }
}

void overmapbuffer::remove_nemesis()
{
    for( std::pair<const point_abs_om, std::unique_ptr<overmap>> &omp : overmaps ) {
        bool nemesis_removed = omp.second->remove_nemesis();
        if( nemesis_removed ) {
            break;
        }
    }
}

std::vector<mongroup *> overmapbuffer::monsters_at( const tripoint_abs_omt &p )
{
    // (x,y) are overmap terrain coordinates, they spawn 2x2 submaps,
    // but monster groups are defined with submap coordinates.
    tripoint_abs_sm p_sm = project_to<coords::sm>( p );
    std::vector<mongroup *> result;
    for( const point &offset : std::array<point, 4> { { { point::zero }, { point::south }, { point::east }, { point::south_east } } } ) {
        std::vector<mongroup *> tmp = groups_at( p_sm + offset );
        result.insert( result.end(), tmp.begin(), tmp.end() );
    }
    return result;
}

std::vector<mongroup *> overmapbuffer::groups_at( const tripoint_abs_sm &p )
{
    std::vector<mongroup *> result;
    point_om_sm sm_within_om;
    point_abs_om omp;
    std::tie( omp, sm_within_om ) = project_remain<coords::om>( p.xy() );
    if( !has( omp ) ) {
        return result;
    }
    overmap &om = get( omp );
    auto groups_range = om.zg.equal_range( tripoint_om_sm( sm_within_om, p.z() ) );
    for( auto it = groups_range.first; it != groups_range.second; ++it ) {
        mongroup &mg = it->second;
        if( mg.empty() ) {
            continue;
        }
        result.push_back( &mg );
    }
    return result;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-noreturn"
std::array<std::array<scent_trace, 3>, 3> overmapbuffer::scents_near( const tripoint_abs_omt
        &origin )
{
    std::array<std::array<scent_trace, 3>, 3> found_traces;

    for( int x = -1; x <= 1 ; ++x ) {
        for( int y = -1; y <= 1; ++y ) {
            tripoint_abs_omt iter = origin + point( x, y );
            found_traces[x + 1][y + 1] = scent_at( iter );
        }
    }

    return found_traces;
}
#pragma GCC diagnostic pop

scent_trace overmapbuffer::scent_at( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->scent_at( p );
    }
    return scent_trace();
}

void overmapbuffer::set_scent( const tripoint_abs_omt &loc, int strength )
{
    const overmap_with_local_coords om_loc = get_om_global( loc );
    scent_trace new_scent( calendar::turn, strength );
    om_loc.om->set_scent( loc, new_scent );
}

void overmapbuffer::move_vehicle( vehicle *veh, const point_abs_ms &old_msp )
{
    const point_abs_ms new_msp = veh->pos_abs().xy();
    const point_abs_omt old_omt = project_to<coords::omt>( old_msp );
    const point_abs_omt new_omt = project_to<coords::omt>( new_msp );
    const overmap_with_local_coords old_om_loc = get_om_global( old_omt );
    const overmap_with_local_coords new_om_loc = get_om_global( new_omt );
    if( old_om_loc.om == new_om_loc.om ) {
        new_om_loc.om->vehicles[veh->om_id].p = new_om_loc.local;
    } else {
        old_om_loc.om->vehicles.erase( veh->om_id );
        add_vehicle( veh );
    }
}

void overmapbuffer::remove_camp( const point_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !!om_loc.om ) {
        om_loc.om->remove_camp( p );
    }
}

void overmapbuffer::remove_vehicle( const vehicle *veh )
{
    const tripoint_abs_omt omt = veh->pos_abs_omt();
    const overmap_with_local_coords om_loc = get_existing_om_global( omt );
    if( !om_loc.om ) {
        debugmsg( "Can't find overmap for vehicle at %s", omt.to_string_writable() );
        return;
    }
    om_loc.om->vehicles.erase( veh->om_id );
}

void overmapbuffer::add_vehicle( vehicle *veh )
{
    const tripoint_abs_omt omt = veh->pos_abs_omt();
    const overmap_with_local_coords om_loc = get_existing_om_global( omt );
    if( !om_loc.om ) {
        debugmsg( "Can't find overmap for vehicle at %s", omt.to_string_writable() );
        return;
    }
    int id = om_loc.om->vehicles.size() + 1;
    // this *should* be unique but just in case
    while( om_loc.om->vehicles.count( id ) > 0 ) {
        id++;
    }
    om_vehicle &tracked_veh = om_loc.om->vehicles[id];
    tracked_veh.p = om_loc.local;
    tracked_veh.name = veh->name;
    veh->om_id = id;
}

void overmapbuffer::add_camp( const basecamp &camp )
{
    const point_abs_omt omt = camp.camp_omt_pos().xy();
    const overmap_with_local_coords om_loc = get_om_global( omt );
    om_loc.om->add_camp( omt, camp );
}

om_vision_level overmapbuffer::seen( const tripoint_abs_omt &p )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->seen( om_loc.local );
    }
    return om_vision_level::unseen;
}

void overmapbuffer::set_seen( const tripoint_abs_omt &p, om_vision_level seen )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->set_seen( om_loc.local, seen );
}

bool overmapbuffer::seen_more_than( const tripoint_abs_omt &p, om_vision_level test )
{
    if( const overmap_with_local_coords om_loc = get_existing_om_global( p ) ) {
        return om_loc.om->seen( om_loc.local ) > test;
    }
    return false;
}

const oter_id &overmapbuffer::ter( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->ter( om_loc.local );
}

const oter_id &overmapbuffer::ter_existing( const tripoint_abs_omt &p )
{
    static const oter_id ot_null;
    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !om_loc.om ) {
        return ot_null;
    }
    return om_loc.om->ter( om_loc.local );
}

void overmapbuffer::ter_set( const tripoint_abs_omt &p, const oter_id &id )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    om_loc.om->ter_set( om_loc.local, id );
}

std::optional<mapgen_arguments> *overmapbuffer::mapgen_args( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->mapgen_args( om_loc.local );
}

std::vector<pp_resolved_generator> *overmapbuffer::pp_decisions( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->pp_decisions( om_loc.local );
}

std::string *overmapbuffer::join_used_at( const std::pair<tripoint_abs_omt, cube_direction> &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p.first );
    return om_loc.om->join_used_at( { om_loc.local, p.second } );
}

std::vector<oter_id> overmapbuffer::predecessors( const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->predecessors( om_loc.local );
}

int overmapbuffer::highest_omt_point( tripoint_abs_omt loc )
{
    for( int i = OVERMAP_HEIGHT; i >= OVERMAP_DEPTH * -1; i-- ) {
        loc.z() = i;
        if( !ter( loc )->can_see_down_through() ) {
            return i;
        }
    }

    return 0;
}

bool overmapbuffer::reveal( const point_abs_omt &center, int radius, int z )
{
    return reveal( tripoint_abs_omt( center, z ), radius );
}

bool overmapbuffer::reveal( const tripoint_abs_omt &center, int radius )
{
    return reveal( center, radius, []( const oter_id & ) {
        return true;
    } );
}

bool overmapbuffer::reveal( const tripoint_abs_omt &center, int radius,
                            const std::function<bool( const oter_id & )> &filter )
{
    int radius_squared = radius * radius;
    bool result = false;
    for( int i = -radius; i <= radius; i++ ) {
        for( int j = -radius; j <= radius; j++ ) {
            const tripoint_abs_omt p = center + point( i, j );
            if( seen( p ) == om_vision_level::full ) {
                continue;
            }
            if( trigdist && i * i + j * j > radius_squared ) {
                continue;
            }
            if( !filter( ter( p ) ) ) {
                continue;
            }
            result = true;
            set_seen( p, om_vision_level::full );
        }
    }
    return result;
}

overmap_path_params overmap_path_params::for_player()
{
    overmap_path_params ret;
    // 24 tiles = 24 seconds walking
    ret.set_cost( oter_travel_cost_type::highway, 24 );
    ret.set_cost( oter_travel_cost_type::road, 24 );
    ret.set_cost( oter_travel_cost_type::dirt_road, 24 );
    ret.set_cost( oter_travel_cost_type::field, 36 );
    ret.set_cost( oter_travel_cost_type::crop_field, 54 );
    ret.set_cost( oter_travel_cost_type::trail, 43 );
    ret.set_cost( oter_travel_cost_type::shore, 48 );
    ret.set_cost( oter_travel_cost_type::forest, 72 );
    ret.set_cost( oter_travel_cost_type::swamp, 240 );
    ret.set_cost( oter_travel_cost_type::other, 72 );
    ret.set_cost( oter_travel_cost_type::structure, 60 );
    ret.set_cost( oter_travel_cost_type::roof, 36 );
    ret.set_cost( oter_travel_cost_type::basement, 60 );
    ret.set_cost( oter_travel_cost_type::tunnel, 30 );
    ret.allow_diagonal = true;
    return ret;
}

overmap_path_params overmap_path_params::for_npc()
{
    overmap_path_params ret = overmap_path_params::for_player();
    ret.only_known_by_player = false;
    ret.avoid_danger = false;
    return ret;
}

overmap_path_params overmap_path_params::for_land_vehicle( float offroad_coeff, bool tiny,
        bool amphibious )
{
    const bool can_offroad = offroad_coeff >= 0.05;
    overmap_path_params ret;
    ret.set_cost( oter_travel_cost_type::highway, 3 );
    ret.set_cost( oter_travel_cost_type::road, 8 ); // limited by vehicle autodrive speed
    const int field_cost = can_offroad ? std::lround( 12 / std::min( 1.0f, offroad_coeff ) ) : -1;
    ret.set_cost( oter_travel_cost_type::field, field_cost );
    ret.set_cost( oter_travel_cost_type::crop_field,
                  can_offroad ? std::lround( 36 / std::min( 1.0f, offroad_coeff ) ) : -1 );
    ret.set_cost( oter_travel_cost_type::dirt_road, field_cost );
    ret.set_cost( oter_travel_cost_type::trail,
                  ( can_offroad && tiny ) ? field_cost + 8 : -1 );
    if( amphibious ) {
        const overmap_path_params boat_params = overmap_path_params::for_watercraft();
        ret.set_cost( oter_travel_cost_type::water, boat_params.get_cost( oter_travel_cost_type::water ) );
        ret.set_cost( oter_travel_cost_type::shore, boat_params.get_cost( oter_travel_cost_type::shore ) );
    }
    ret.allow_diagonal = false;
    return ret;
}

overmap_path_params overmap_path_params::for_watercraft()
{
    overmap_path_params ret;
    ret.set_cost( oter_travel_cost_type::water, 8 ); // limited by vehicle autodrive speed
    ret.set_cost( oter_travel_cost_type::shore, 16 );
    ret.allow_diagonal = true;
    return ret;
}

overmap_path_params overmap_path_params::for_aircraft()
{
    overmap_path_params ret;
    ret.set_cost( oter_travel_cost_type::air, 8 ); // limited by vehicle autodrive speed
    ret.allow_diagonal = false;
    return ret;
}

// For the for-loop in the below function.
using enum_traits_int = std::underlying_type_t<oter_travel_cost_type>;
static constexpr enum_traits_int max = static_cast<enum_traits_int>
                                       ( enum_traits<oter_travel_cost_type>::last );
overmap_path_params overmap_path_params::flatten_pathfinding_costs( overmap_path_params orig )
{
    overmap_path_params ret = std::move( orig );

    for( enum_traits_int i = 0; i < max; ++i ) {
        // In order to make a more direct path we take the logarithm (base 2) of the existing travel cost.
        // This allows the pathfinding to consider most passable terrains as 'close enough', while still
        // avoiding any really bad routes, and never pathing into impassable terrains.

        oter_travel_cost_type checked = static_cast<oter_travel_cost_type>( i );

        if( ret.travel_cost_per_type.find( checked ) == ret.travel_cost_per_type.end() ) {
            continue; // Value doesn't already exist in the map, skip.
        }
        if( ret.travel_cost_per_type[checked] < 1 ) {
            continue; // Impassable, skip.
        }
        ret.travel_cost_per_type[checked] = log2( ret.travel_cost_per_type[checked] );
    }

    return ret;
}

static int get_terrain_cost( const tripoint_abs_omt &omt_pos, const overmap_path_params &params )
{
    if( params.only_known_by_player &&
        !overmap_buffer.seen_more_than( omt_pos, om_vision_level::vague ) ) {
        return -1;
    }
    if( params.avoid_danger && overmap_buffer.is_marked_dangerous( omt_pos ) ) {
        return -1;
    }
    const oter_id &oter = overmap_buffer.ter_existing( omt_pos );
    return params.get_cost( oter->get_travel_cost_type() );
}

static bool is_ramp( const tripoint_abs_omt &omt_pos )
{
    const oter_id &oter = overmap_buffer.ter_existing( omt_pos );
    return ( oter->get_type_id() == oter_type_bridgehead_ground ) ||
           ( oter->get_type_id() == oter_type_bridgehead_ramp );
}

pf::simple_path<tripoint_abs_omt> overmapbuffer::get_travel_path(
    const tripoint_abs_omt &src, const tripoint_abs_omt &dest, const overmap_path_params &params )
{
    if( src.is_invalid() || dest.is_invalid() ) {
        return {};
    }

    const pf::omt_scoring_fn estimate = [&]( tripoint_abs_omt pos ) {
        int cur_cost = get_terrain_cost( pos, params );
        if( cur_cost < 0 ) {
            if( pos == src ) {
                cur_cost = 0;
            } else {
                return pf::omt_score::rejected;
            }
        }
        return pf::omt_score( cur_cost, is_ramp( pos ) );
    };

    constexpr int radius = 4 * OMAPX; // radius of search in OMTs = 4 overmaps
    const pf::simple_path<tripoint_abs_omt> &path = pf::find_overmap_path( src, dest, radius, estimate,
            game::display_om_pathfinding_progress, std::nullopt, params.allow_diagonal );
    return path;
}

bool overmapbuffer::reveal_route( const tripoint_abs_omt &source, const tripoint_abs_omt &dest,
                                  int radius, bool road_only )
{
    static constexpr int max_om_radius = 4; // Maximal radius of search (in overmaps)
    static constexpr int margin_omt = OMAPX / 2;
    static constexpr int max_new_oms = 6;

    if( source.is_invalid() || dest.is_invalid() ) {
        return false;
    }

    const point_rel_omt delta = ( dest - source ).xy();
    if( std::abs( delta.x() ) >= max_om_radius * OMAPX ||
        std::abs( delta.y() ) >= max_om_radius * OMAPY ) {
        return false;
    }

    const int bound_min_x = std::max( source.x() - max_om_radius * OMAPX,
                                      std::min( source.x(), dest.x() ) - margin_omt );
    const int bound_max_x = std::min( source.x() + max_om_radius * OMAPX - 1,
                                      std::max( source.x(), dest.x() ) + margin_omt );
    const int bound_min_y = std::max( source.y() - max_om_radius * OMAPY,
                                      std::min( source.y(), dest.y() ) - margin_omt );
    const int bound_max_y = std::min( source.y() + max_om_radius * OMAPY - 1,
                                      std::max( source.y(), dest.y() ) + margin_omt );

    // Base coordinate of the tight search box
    const tripoint_abs_omt base( bound_min_x, bound_min_y, source.z() );
    // Local source and destination relative to base
    const point_rel_omt start = ( source - base ).xy();
    const point_rel_omt finish = ( dest - base ).xy();
    const point_rel_omt box_size( bound_max_x - bound_min_x + 1,
                                  bound_max_y - bound_min_y + 1 );

    const point_abs_om source_om = project_to<coords::om>( source.xy() );
    const point_abs_om dest_om = project_to<coords::om>( dest.xy() );
    // So detours around rivers/cities can still route without generating overmaps behind dest.
    const point_rel_om om_pad( source_om.x() == dest_om.x() ? 1 : 0,
                               source_om.y() == dest_om.y() ? 1 : 0 );
    const inclusive_rectangle<point_abs_om> allowed_gen_oms(
        point_abs_om( std::min( source_om.x(), dest_om.x() ),
                      std::min( source_om.y(), dest_om.y() ) ) - om_pad,
        point_abs_om( std::max( source_om.x(), dest_om.x() ),
                      std::max( source_om.y(), dest_om.y() ) ) + om_pad );
    int newly_generated_oms = 0;

    const oter_id start_oter = ter( source );
    const auto connection = overmap_connections::guess_for( start_oter );

    if( !connection ) {
        return false;
    }

    const pf::two_node_scoring_fn<point_rel_omt> estimate =
        [&]( pf::directed_node<point_rel_omt> cur,
    const std::optional<pf::directed_node<point_rel_omt>> & ) {
        int cost = 0;
        const tripoint_abs_omt abs_pos = base + cur.pos;
        const point_abs_om om_pos = project_to<coords::om>( abs_pos.xy() );
        if( !has( om_pos ) ) {
            if( !allowed_gen_oms.contains( om_pos ) || newly_generated_oms >= max_new_oms ) {
                return pf::node_score::rejected;
            }
            ++newly_generated_oms;
        }
        const oter_id oter = ter( abs_pos );
        if( !connection->has( oter ) ) {
            if( road_only ) {
                return pf::node_score::rejected;
            }
            if( is_river( oter ) ) {
                return pf::node_score::rejected; // Can't walk on water
            }
            // Allow going slightly off-road to overcome small obstacles (e.g. craters),
            // but heavily penalize that to make roads preferable
            cost = 250;
        }
        return pf::node_score( cost, manhattan_dist( finish, cur.pos ) );
    };

    // TODO: use overmapbuffer::get_travel_path() with appropriate params instead
    const auto path = pf::greedy_path( start, finish, box_size, estimate );

    for( const auto &node : path.nodes ) {
        reveal( base + node.pos, radius );
    }
    return !path.nodes.empty();
}

bool overmapbuffer::check_ot_existing( const std::string &type, ot_match_type match_type,
                                       const tripoint_abs_omt &loc )
{
    const overmap_with_local_coords om_loc = get_existing_om_global( loc );
    if( !om_loc ) {
        return false;
    }
    return om_loc.om->check_ot( type, match_type, om_loc.local );
}

bool overmapbuffer::check_overmap_special_type_existing(
    const overmap_special_id &id, const tripoint_abs_omt &loc )
{
    const overmap_with_local_coords om_loc = get_existing_om_global( loc );
    if( !om_loc ) {
        return false;
    }
    return om_loc.om->check_overmap_special_type( id, om_loc.local );
}

std::optional<overmap_special_id> overmapbuffer::overmap_special_at(
    const tripoint_abs_omt &loc )
{
    const overmap_with_local_coords om_loc = get_om_global( loc );
    return om_loc.om->overmap_special_at( om_loc.local );
}

std::optional<mapgen_arguments> overmapbuffer::get_existing_omt_stack_arguments(
    const point_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->get_existing_omt_stack_arguments( p );
}

bool overmapbuffer::check_ot( const std::string &type, ot_match_type match_type,
                              const tripoint_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_om_global( p );
    return om_loc.om->check_ot( type, match_type, om_loc.local );
}

bool overmapbuffer::check_overmap_special_type( const overmap_special_id &id,
        const tripoint_abs_omt &loc )
{
    const overmap_with_local_coords om_loc = get_om_global( loc );
    return om_loc.om->check_overmap_special_type( id, om_loc.local );
}

void overmapbuffer::add_unique_special( const overmap_special_id &id )
{
    if( contains_unique_special( id ) ) {
        debugmsg( "Globally unique overmap special placed more than once: %s", id.str() );
    }
    global_state.placed_unique_specials.emplace( id );
}

bool overmapbuffer::contains_unique_extra( const map_extra_id &id ) const
{
    return global_state.placed_unique_extras.count( id ) > 0;
}

void overmapbuffer::add_unique_extra( const map_extra_id &id )
{
    global_state.placed_unique_extras.emplace( id );
}

void overmapbuffer::log_unique_special( const overmap_special_id &id )
{
    global_state.unique_special_count[id]++;
}

bool overmapbuffer::contains_unique_special( const overmap_special_id &id ) const
{
    return global_state.placed_unique_specials.find( id ) != global_state.placed_unique_specials.end();
}

static omt_find_params assign_params(
    const std::string &type, int const radius, bool must_be_seen,
    ot_match_type match_type, bool existing_overmaps_only,
    const std::optional<overmap_special_id> &om_special )
{
    omt_find_params params;
    std::vector<std::pair<std::string, ot_match_type>> temp_types;
    std::pair<std::string, ot_match_type> temp_pair;
    temp_pair.first = type;
    temp_pair.second = match_type;
    temp_types.push_back( temp_pair );
    params.types = temp_types;
    params.search_range = radius;
    params.must_see = must_be_seen;
    params.existing_only = existing_overmaps_only;
    params.om_special = om_special;
    return params;
}

bool overmapbuffer::is_findable_location( const tripoint_abs_omt &location,
        const omt_find_params &params )
{
    bool type_matches = false;
    if( params.existing_only ) {
        for( const std::pair<std::string, ot_match_type> &elem : params.types ) {
            type_matches = check_ot_existing( elem.first, elem.second, location );
            if( type_matches ) {
                break;
            }
        }
    } else {
        for( const std::pair<std::string, ot_match_type> &elem : params.types ) {
            type_matches = check_ot( elem.first, elem.second, location );
            if( type_matches ) {
                break;
            }
        }
    }
    if( !type_matches ) {
        return false;
    }

    if( params.must_see && seen( location ) == om_vision_level::unseen ) {
        return false;
    }
    if( params.cant_see && seen( location ) != om_vision_level::unseen ) {
        return false;
    }

    if( params.om_special ) {
        bool meets_om_special = false;
        if( params.existing_only ) {
            meets_om_special = check_overmap_special_type_existing( *params.om_special, location );
        } else {
            meets_om_special = check_overmap_special_type( *params.om_special, location );
        }
        if( !meets_om_special ) {
            return false;
        }
    }

    return true;
}

const planned_landmark *overmapbuffer::get_planned_landmark( const overmap_landmark_id &id ) const
{
    const auto it = global_state.planned_landmarks.find( id );
    return it != global_state.planned_landmarks.end() ? &it->second : nullptr;
}

std::vector<const planned_landmark *> overmapbuffer::get_planned_landmarks_at(
    const point_abs_om &om_pos ) const
{
    std::vector<const planned_landmark *> result;
    for( const auto &entry : global_state.planned_landmarks ) {
        if( entry.second.location == om_pos ) {
            result.push_back( &entry.second );
        }
    }
    std::sort( result.begin(), result.end(),
    []( const planned_landmark * lhs, const planned_landmark * rhs ) {
        return lhs->id < rhs->id;
    } );
    return result;
}

std::vector<const planned_landmark *> overmapbuffer::get_planned_landmarks_for_special(
    const overmap_special_id &special_id ) const
{
    std::vector<const planned_landmark *> result;
    for( const auto &entry : global_state.planned_landmarks ) {
        if( entry.second.special == special_id ) {
            result.push_back( &entry.second );
        }
    }
    std::sort( result.begin(), result.end(),
    []( const planned_landmark * lhs, const planned_landmark * rhs ) {
        return lhs->id < rhs->id;
    } );
    return result;
}

void overmapbuffer::set_planned_landmark_status( const overmap_landmark_id &id,
        planned_landmark_status status )
{
    const auto it = global_state.planned_landmarks.find( id );
    if( it == global_state.planned_landmarks.end() ) {
        debugmsg( "Attempted to update status of unknown planned_landmark %s", id.str() );
        return;
    }
    it->second.status = status;
}

tripoint_abs_omt overmapbuffer::find_closest(
    const tripoint_abs_omt &origin, const std::string &type, int const radius, bool must_be_seen,
    ot_match_type match_type, bool existing_overmaps_only,
    const std::optional<overmap_special_id> &om_special )
{
    const omt_find_params params = assign_params( type, radius, must_be_seen, match_type,
                                   existing_overmaps_only, om_special );
    return find_closest( origin, params );
}

tripoint_abs_omt overmapbuffer::find_closest( const tripoint_abs_omt &origin,
        const omt_find_params &params )
{
    // Check the origin before searching adjacent tiles!
    if( params.min_distance == 0 && is_findable_location( origin, params ) ) {
        return origin;
    }

    // By default search overmaps within a radius of 4,
    // i.e. C = current overmap, X = overmaps searched:
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXCXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    // XXXXXXXXX
    //
    // See overmap::place_specials for how we attempt to insure specials are placed within this
    // range.  The actual number is 5 because 1 covers the current overmap,
    // and each additional one expends the search to the next concentric circle of overmaps.
    const int min_dist = params.min_distance;
    const int max_dist = params.search_range ? params.search_range : default_search_range;

    std::vector<tripoint_abs_omt> result;
    int found_dist = std::numeric_limits<int>::max();

    // If we're looking for an existing special we can make use of the OM's map of points with specials rather
    // than searching the whole OM.
    if( params.om_special.has_value() ) {
        const int om_range = max_dist / OMAPX + 1; // +1 because we may be close to OM borders.
        const tripoint_abs_om center = coords::project_to<coords::om>( origin );
        const overmap_special_id special_id = params.om_special.value();

        for( int i = 0; i <= om_range; i++ ) {
            for( const point_abs_om &om : closest_points_first( center.xy(), i, i ) ) {
                if( has( om ) ) {
                    overmap &om_data = get( om );
                    point_abs_omt om_base = coords::project_to<coords::omt>( om );

                    for( auto &element : om_data.overmap_special_placements ) {
                        if( element.second == special_id ) {
                            const tripoint_abs_omt loc = om_base + element.first.raw();
                            if( is_findable_location( loc, params ) ) {
                                const int dist_xy = square_dist( origin.xy(), loc.xy() );

                                if( dist_xy >= min_dist && dist_xy < max_dist ) {
                                    result.push_back( loc );
                                }
                            }
                        }
                    }
                }
            }

            if( !result.empty() ) {
                tripoint_abs_omt result_pos = result.front();
                int found_dist = square_dist( origin.xy(), result_pos.xy() );

                for( const tripoint_abs_omt &loc : result ) {
                    const int dist_xy = square_dist( origin.xy(), loc.xy() );

                    if( dist_xy < found_dist ) {
                        result_pos = loc;
                        found_dist = dist_xy;
                    }
                }

                // Note that this logic is less fancy than the non special one below. Here we just
                // return the first position with the shortest distance found in the unsorted map,
                // rather than collecting all positions with an equal distance and randomly select
                // one. The assumption is that an unsorted map provides the random element, while
                // the logic below removes the search order bias that would occur otherwise.
                return result_pos;
            }
        }

        return tripoint_abs_omt::invalid;
    } else {

        for( const point_abs_omt &loc_xy : closest_points_first( origin.xy(), min_dist, max_dist ) ) {
            const int dist_xy = square_dist( origin.xy(), loc_xy );

            if( found_dist < dist_xy ) {
                break;
            }

            for( int z = params.min_z; z <= params.max_z; z++ ) {
                const tripoint_abs_omt loc( loc_xy, z );
                const int dist = square_dist( origin, loc );

                if( found_dist < dist ) {
                    continue;
                }

                if( is_findable_location( loc, params ) ) {
                    found_dist = dist;
                    result.push_back( loc );
                }
            }
        }

        return random_entry( result, tripoint_abs_omt::invalid );
    }
}

tripoint_abs_omt overmapbuffer::find_existing_globally_unique( const tripoint_abs_omt &origin,
        const omt_find_params &params )
{
    // Should only be called if the target is present in the set of placed globally unique specials.

    //TODO: Update the globally unique set to contain positions and add code here
    // to return that position and only fall through to the search code below if the position is
    // invalid (because the entry is converted from an earlier version where the position wasn't
    // recorded).
    const tripoint_abs_om center = coords::project_to<coords::om>( origin );

    // Very long range which will take forever if filled. Max is an arbitrary number.
    const overmap_special_id special_id = params.om_special.value();
    for( point_abs_om om : closest_points_first( center.xy(), 0, 100 ) ) {
        if( has( om ) ) {
            overmap &om_data = get( om );
            point_abs_omt om_base = coords::project_to<coords::omt>( om );

            for( auto &element : om_data.overmap_special_placements ) {
                if( element.second == special_id ) {
                    const tripoint_abs_omt loc = om_base + element.first.raw();
                    if( is_findable_location( loc, params ) ) {
                        return loc;
                    }
                }
            }
        }
    }

    return tripoint_abs_omt::invalid;
}

std::vector<tripoint_abs_omt> overmapbuffer::find_all( const tripoint_abs_omt &origin,
        const omt_find_params &params )
{
    std::vector<tripoint_abs_omt> result;
    // dist == 0 means search a whole overmap diameter.
    const int min_dist = params.min_distance;
    const int max_dist = params.search_range ? params.search_range : OMAPX;

    // If we're looking for an existing special we can make use of the OM's map of points with specials rather
    // than searching the whole OM.
    if( params.om_special.has_value() ) {
        const int om_min_range = min_dist / OMAPX;
        const int om_max_range = max_dist / OMAPX + 1; // +1 because we may be close to OM borders.
        const tripoint_abs_om center = coords::project_to<coords::om>( origin );
        const overmap_special_id special_id = params.om_special.value();

        for( const point_abs_om &om : closest_points_first( center.xy(), om_min_range, om_max_range ) ) {
            if( has( om ) ) {
                overmap &om_data = get( om );
                point_abs_omt om_base = coords::project_to<coords::omt>( om );

                for( auto &element : om_data.overmap_special_placements ) {
                    if( element.second == special_id ) {
                        const tripoint_abs_omt loc = om_base + element.first.raw();
                        if( is_findable_location( loc, params ) ) {
                            const int dist_xy = square_dist( origin.xy(), loc.xy() );

                            if( dist_xy >= min_dist && dist_xy < max_dist ) {
                                result.push_back( loc );
                            }
                        }
                    }
                }
            }
        }
    } else {
        for( const tripoint_abs_omt &loc : closest_points_first( origin, min_dist, max_dist ) ) {
            if( is_findable_location( loc, params ) ) {
                result.push_back( loc );
            }
        }
    }

    return result;
}

std::vector<tripoint_abs_omt> overmapbuffer::find_all(
    const tripoint_abs_omt &origin, const std::string &type, int dist, bool must_be_seen,
    ot_match_type match_type, bool existing_overmaps_only,
    const std::optional<overmap_special_id> &om_special )
{
    const omt_find_params params = assign_params( type, dist, must_be_seen, match_type,
                                   existing_overmaps_only, om_special );
    return find_all( origin, params );
}

tripoint_abs_omt overmapbuffer::find_random( const tripoint_abs_omt &origin,
        const omt_find_params &params )
{
    return random_entry( find_all( origin, params ), tripoint_abs_omt::invalid );
}

tripoint_abs_omt overmapbuffer::find_random(
    const tripoint_abs_omt &origin, const std::string &type, int dist, bool must_be_seen,
    ot_match_type match_type, bool existing_overmaps_only,
    const std::optional<overmap_special_id> &om_special )
{
    const omt_find_params params = assign_params( type, dist, must_be_seen, match_type,
                                   existing_overmaps_only, om_special );
    return find_random( origin, params );
}

shared_ptr_fast<npc> overmapbuffer::find_npc( character_id id )
{
    for( auto &it : overmaps ) {
        if( auto p = it.second->find_npc( id ) ) {
            return p;
        }
    }
    return nullptr;
}

void overmapbuffer::populate_followers_vec( std::vector<npc *> &followers,
        bool only_following, bool ignore_hallu ) const
{
    followers.clear();
    for( const character_id &elem : g->get_follower_list() ) {
        shared_ptr_fast<npc> npc_to_get = overmap_buffer.find_npc( elem );
        if( !npc_to_get ||
            ( only_following && !npc_to_get->is_following() ) ||
            ( ignore_hallu && npc_to_get->is_hallucination() ) ) {
            continue;
        }
        npc *npc_to_add = npc_to_get.get();
        followers.push_back( npc_to_add );
    }
}

void overmapbuffer::foreach_npc( const std::function<void( npc & )> &callback )
{
    for( auto &it : overmaps ) {
        for( auto &guy : it.second->npcs ) {
            callback( *guy );
        }
    }
}

shared_ptr_fast<npc> overmapbuffer::find_npc_by_unique_id( const std::string &unique_id )
{
    point_abs_om loc = g->get_unique_npc_location( unique_id );
    return get( loc ).find_npc_by_unique_id( unique_id );
}

std::optional<basecamp *> overmapbuffer::find_camp( const point_abs_omt &p )
{
    for( auto &it : overmaps ) {
        const point_abs_omt p2( p );
        for( int x2 = p2.x() - 3; x2 < p2.x() + 3; x2++ ) {
            for( int y2 = p2.y() - 3; y2 < p2.y() + 3; y2++ ) {
                if( std::optional<basecamp *> camp = it.second->find_camp( point_abs_omt( x2, y2 ) ) ) {
                    return camp;
                }
            }
        }
    }
    return std::nullopt;
}

void overmapbuffer::clear_camps( const point_abs_omt &p )
{
    const overmap_with_local_coords om_loc = get_existing_om_global( p );
    if( !!om_loc.om ) {
        om_loc.om->clear_camps();
    }
}

void overmapbuffer::insert_npc( const shared_ptr_fast<npc> &who )
{
    cata_assert( who );
    const tripoint_abs_omt npc_omt_pos = who->pos_abs_omt();
    const point_abs_om npc_om_pos = project_to<coords::om>( npc_omt_pos.xy() );
    get( npc_om_pos ).insert_npc( who );
}

shared_ptr_fast<npc> overmapbuffer::remove_npc( const character_id &id )
{
    for( auto &it : overmaps ) {
        if( auto p = it.second->erase_npc( id ) ) {
            return p;
        }
    }
    debugmsg( "overmapbuffer::remove_npc: NPC (%d) not found.", id.get_value() );
    return nullptr;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_npcs_near_player( int radius )
{
    return get_npcs_near( get_player_character().pos_abs_sm(), radius );
}

std::vector<overmap *> overmapbuffer::get_overmaps_near( const tripoint_abs_sm &location,
        const int radius )
{
    return get_overmaps_near( location.xy(), radius );
}

std::vector<overmap *> overmapbuffer::get_overmaps_near( const point_abs_sm &p,
        const int radius )
{
    // Grab the corners of a square around the target location at distance radius.
    // Convert to overmap coordinates and iterate from the minimum to the maximum.
    const point_abs_om start = project_to<coords::om>( p + point( -radius, -radius ) );
    const point_abs_om end = project_to<coords::om>( p + point( radius, radius ) );
    const point_rel_om offset = end - start;

    std::vector<overmap *> result;
    result.reserve( static_cast<size_t>( offset.x() + 1 ) * static_cast<size_t>( offset.y() + 1 ) );

    for( int x = start.x(); x <= end.x(); ++x ) {
        for( int y = start.y(); y <= end.y(); ++y ) {
            if( overmap *existing_om = get_existing( point_abs_om( x, y ) ) ) {
                result.emplace_back( existing_om );
            }
        }
    }

    // Sort the resulting overmaps so that the closest ones are first.
    const point_abs_om center = project_to<coords::om>( p );
    std::sort( result.begin(), result.end(), [&center]( const overmap * lhs,
    const overmap * rhs ) {
        return trig_dist( center, lhs->pos() ) < trig_dist( center, rhs->pos() );
    } );

    return result;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_companion_mission_npcs( int range )
{
    std::vector<shared_ptr_fast<npc>> available;
    // TODO: this is an arbitrary radius, replace with something sane.
    for( const auto &guy : get_npcs_near_player( range ) ) {
        if( guy->has_companion_mission() ) {
            available.push_back( guy );
        }
    }
    return available;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_npcs_near( const tripoint_abs_sm &p,
                               int radius )
{
    std::vector<shared_ptr_fast<npc>> result;
    for( overmap *&it : get_overmaps_near( p.xy(), radius ) ) {
        auto temp = it->get_npcs( [&]( const npc & guy ) {
            // Global position of NPC, in submap coordinates
            const tripoint_abs_sm pos = guy.pos_abs_sm();
            return square_dist( p.xy(), pos.xy() ) <= radius;
        } );
        result.insert( result.end(), temp.begin(), temp.end() );
    }
    return result;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_npcs_near_omt( const tripoint_abs_omt &p,
                               int radius )
{
    std::vector<shared_ptr_fast<npc>> result;
    for( overmap *&it : get_overmaps_near( project_to<coords::sm>( p.xy() ), radius ) ) {
        auto temp = it->get_npcs( [&]( const npc & guy ) {
            // Global position of NPC, in submap coordinates
            tripoint_abs_omt pos = guy.pos_abs_omt();
            return square_dist( p.xy(), pos.xy() ) <= radius;
        } );
        result.insert( result.end(), temp.begin(), temp.end() );
    }
    return result;
}

static radio_tower_reference create_radio_tower_reference( const overmap &om, radio_tower &t,
        const tripoint_abs_sm &center )
{
    // global submap coordinates, same as center is
    const point_abs_sm pos = project_combine( om.pos(), t.pos );
    const int strength = t.strength - rl_dist( tripoint_abs_sm( pos, 0 ), center );
    return radio_tower_reference{ &t, pos, strength };
}

radio_tower_reference overmapbuffer::find_radio_station( const int frequency )
{
    const tripoint_abs_sm center = get_player_character().pos_abs_sm();
    for( overmap *&om : get_overmaps_near( center, RADIO_MAX_STRENGTH ) ) {
        for( radio_tower &tower : om->radios ) {
            const radio_tower_reference rref = create_radio_tower_reference( *om, tower, center );
            if( rref.signal_strength > 0 && tower.frequency == frequency ) {
                return rref;
            }
        }
    }
    return radio_tower_reference{ nullptr, point_abs_sm(), 0 };
}

std::vector<radio_tower_reference> overmapbuffer::find_all_radio_stations()
{
    std::vector<radio_tower_reference> result;
    const tripoint_abs_sm center = get_player_character().pos_abs_sm();
    // perceived signal strength is distance (in submaps) - signal strength, so towers
    // further than RADIO_MAX_STRENGTH submaps away can never be received at all.
    const int radius = RADIO_MAX_STRENGTH;
    for( overmap *&om : get_overmaps_near( center, radius ) ) {
        for( radio_tower &tower : om->radios ) {
            const radio_tower_reference rref = create_radio_tower_reference( *om, tower, center );
            if( rref.signal_strength > 0 ) {
                result.push_back( rref );
            }
        }
    }
    return result;
}

std::vector<camp_reference> overmapbuffer::get_camps_near( const tripoint_abs_sm &location,
        int radius )
{
    std::vector<camp_reference> result;
    for( overmap *om : get_overmaps_near( location, radius ) ) {
        for( const std::pair<const point_abs_omt, basecamp> &camp : om->get_camps() ) {
            const tripoint_abs_omt camp_pt = camp.second.camp_omt_pos();
            const tripoint_abs_sm camp_sm = project_to<coords::sm>( camp_pt );
            const int distance = rl_dist( camp_sm, location );
            if( distance <= radius ) {
                //This is very ugly but camp.second is const and camps should be private and the overmap can't pass back a camp_reference as it would be a circular include
                result.push_back( camp_reference{ om->find_camp( camp_pt.xy() ).value(), camp_sm, distance } );
            }
        }
    }
    std::sort( result.begin(), result.end(), []( const camp_reference & lhs,
    const camp_reference & rhs ) {
        return lhs.get_distance_from_bounds() < rhs.get_distance_from_bounds();
    } );
    return result;
}

std::vector<shared_ptr_fast<npc>> overmapbuffer::get_overmap_npcs()
{
    std::vector<shared_ptr_fast<npc>> result;
    for( auto &om : overmaps ) {
        const overmap &overmap = *om.second;
        for( const auto &guy : overmap.npcs ) {
            result.push_back( guy );
        }
    }
    return result;
}

std::vector<city_reference> overmapbuffer::get_cities_near( const tripoint_abs_sm &location,
        int radius )
{
    std::vector<city_reference> result;

    for( overmap *om : get_overmaps_near( location, radius ) ) {
        result.reserve( result.size() + om->cities.size() );
        std::transform( om->cities.begin(), om->cities.end(), std::back_inserter( result ),
        [&]( city & element ) {
            const auto rel_pos_city = project_to<coords::sm>( element.pos );
            const tripoint_abs_sm abs_pos_city =
                tripoint_abs_sm( project_combine( om->pos(), rel_pos_city ), 0 );
            const int distance = rl_dist( abs_pos_city, location );

            return city_reference{ &element, abs_pos_city, distance };
        } );
    }

    std::sort( result.begin(), result.end(), []( const city_reference & lhs,
    const city_reference & rhs ) {
        return lhs.get_distance_from_bounds() < rhs.get_distance_from_bounds();
    } );

    return result;
}

city_reference overmapbuffer::closest_city( const tripoint_abs_sm &center )
{
    const auto cities = get_cities_near( center, omt_to_sm_copy( OMAPX ) );

    if( !cities.empty() ) {
        return cities.front();
    }

    return city_reference::invalid;
}

city_reference overmapbuffer::closest_known_city( const tripoint_abs_sm &center )
{
    const auto cities = get_cities_near( center, omt_to_sm_copy( OMAPX ) );
    const auto it = std::find_if( cities.begin(), cities.end(),
    [this]( const city_reference & elem ) {
        const tripoint_abs_omt p = project_to<coords::omt>( elem.abs_sm_pos );
        return seen_more_than( p, om_vision_level::outlines );
    } );

    if( it != cities.end() ) {
        return *it;
    }

    return city_reference::invalid;
}

void overmap_feature_grid::clear()
{
    grid_origin = point_abs_om::invalid;
    feature_grid.clear();
}

void overmap_feature_grid::set_grid_origin( const point_abs_om &p )
{
    grid_origin = p;
}

point_abs_om overmap_feature_grid::get_grid_origin() const
{
    return grid_origin;
}

std::vector<overmap_feature_grid_node>
overmap_feature_grid::find_grid_adjacent_features( const point_abs_om &generated_om_pos )
{
    const int c_separation = column_separation;
    const int r_separation = row_separation;

    //generate adjacent intersection points
    std::vector<overmap_feature_grid_node> adjacent_features;
    for( const point &cardinal : four_adjacent_offsets ) {
        const point_abs_om p( generated_om_pos.x() + cardinal.x * c_separation,
                              generated_om_pos.y() + cardinal.y * r_separation );
        if( !feature_point_exists( p ) ) {
            generate_feature_point( p );
        }
        adjacent_features.emplace_back( get_feature_point( p ) );
    }

    //store adjacencies in calling intersection point
    overmap_feature_grid_node this_feature = get_feature_point( generated_om_pos );
    const int adjacencies = four_adjacent_offsets.size();
    for( int i = 0; i < adjacencies; i++ ) {
        if( this_feature.get_adjacent_pos( i ).is_invalid() ) {
            this_feature.set_adjacent_pos( adjacent_features[i].get_grid_pos(), i );
        }
    }
    set_feature_point( generated_om_pos, this_feature );

    return adjacent_features;
}

void overmap_feature_grid::serialize( JsonOut &out ) const
{
    out.start_object();
    out.member( "overmap_highway_offset", grid_origin );
    out.member( "overmap_highway_intersections", feature_grid );
    out.end_object();
}
void overmap_feature_grid::deserialize( const JsonObject &obj )
{
    obj.read( "overmap_highway_offset", grid_origin );
    obj.read( "overmap_highway_intersections", feature_grid );
}

int overmapbuffer::get_unique_special_count( const overmap_special_id &id )
{
    return global_state.unique_special_count[id];
}

int overmapbuffer::get_overmap_count() const
{
    return global_state.overmap_count;
}

int overmapbuffer::get_major_river_count() const
{
    return global_state.major_river_count;
}

void overmapbuffer::inc_major_river_count()
{
    global_state.major_river_count++;
}

unique_special_deck_state &overmapbuffer::get_deck_state(
    const overmap_special_id &id, int successes, int deck_size )
{
    auto [it, inserted] = global_state.unique_special_decks.try_emplace( id );
    unique_special_deck_state &deck = it->second;
    // Reset if: new entry, constraints changed (mod update), or saved
    // state has invalid invariants (corrupt save, manual edit, etc.).
    if( inserted || deck.successes != successes || deck.deck_size != deck_size ||
        deck.cards_remain <= 0 || deck.successes_remain > deck.cards_remain ||
        deck.successes_remain > successes || deck.to_place < 0 ) {
        deck.successes = successes;
        deck.deck_size = deck_size;
        deck.successes_remain = successes;
        deck.cards_remain = deck_size;
        if( inserted ) {
            deck.to_place = 0;
        }
        // On constraint change, keep to_place -- those draws already happened.
    }
    return deck;
}

void overmapbuffer::consume_deck_placement( const overmap_special_id &id )
{
    auto it = global_state.unique_special_decks.find( id );
    if( it != global_state.unique_special_decks.end() && it->second.to_place > 0 ) {
        it->second.to_place--;
    }
}

bool overmap_feature_grid::feature_point_exists( const point_abs_om &intersection_om ) const
{
    return feature_grid.find( intersection_om.to_string_writable() ) !=
           feature_grid.end();
}

void overmap_feature_grid::generate_feature_point( const point_abs_om &generated_om_pos )
{
    if( !feature_point_exists( generated_om_pos ) ) {
        overmap_feature_grid_node new_intersection( generated_om_pos );
        generate_offset( new_intersection );
        add_msg_debug( debugmode::DF_HIGHWAY, "Generated intersection at overmap %s.",
                       new_intersection.get_offset_pos().to_string_writable() );
        feature_grid.insert( { generated_om_pos.to_string_writable(), new_intersection } );
    }
}

std::vector<point_abs_om> overmap_feature_grid::find_feature_point_bounds( const point_abs_om
        & generated_om_pos )
{
    const int c_separation = column_separation;
    const int r_separation = row_separation;

    const point_abs_om center = grid_origin;
    const point_rel_om diff = generated_om_pos - center;

    const double col_diff = diff.x() / static_cast<double>( c_separation );
    const double row_diff = diff.y() / static_cast<double>( r_separation );
    const int colsign = std::copysign( 1.0, col_diff );
    const int rowsign = std::copysign( 1.0, row_diff );
    const bool col_aligned = diff.x() % c_separation == 0;
    const bool row_aligned = diff.y() % r_separation == 0;
    const int col = static_cast<int>( col_diff ) + ( colsign == -1 && !col_aligned ? -1 : 0 );
    const int row = static_cast<int>( row_diff ) + ( rowsign == -1 && !row_aligned ? -1 : 0 );

    point_abs_om top_left( center.x() + col * c_separation, center.y() + row * r_separation );
    std::vector<point_abs_om> bounds = { top_left + point_rel_om( c_separation, r_separation ),
                                         top_left + point_rel_om( 0, r_separation ),
                                         top_left + point_rel_om( c_separation, 0 ),
                                         top_left
                                       };
    for( const point_abs_om &p : bounds ) {
        if( !feature_point_exists( p ) ) {
            generate_feature_point( p );
        }
    }
    return bounds;
}


std::string overmapbuffer::get_description_at( const tripoint_abs_sm &where, bool draw_origin )
{
    const oter_id oter = ter( project_to<coords::omt>( where ) );
    om_vision_level vision = seen( project_to<coords::omt>( where ) );
    nc_color ter_color = oter->get_color( vision );
    std::string ter_name = colorize( oter->get_name( vision ), ter_color );
    if( oter->blends_adjacent( vision ) ) {
        oter_vision::blended_omt blended = oter_vision::get_blended_omt_info(
                                               project_to<coords::omt>( where ), vision );
        ter_color = blended.color;
        ter_name = colorize( blended.name, ter_color );
    }

    if( where.z() != 0 ) {
        return ter_name;
    }

    const city_reference closest_cref = closest_known_city( where );

    if( !closest_cref ) {
        if( draw_origin ) {
            return ter_name + "\n" + get_origin( oter->get_type_id()->src );
        } else {
            return ter_name;
        }
    }

    const struct city &closest_city = *closest_cref.city;
    const std::string closest_city_name = colorize( closest_city.name, c_yellow );
    const direction dir = direction_from( closest_cref.abs_sm_pos, where );
    const std::string dir_name = colorize( direction_name( dir ), c_light_gray );

    const int sm_size = omt_to_sm_copy( closest_cref.city->size );
    const int sm_dist = closest_cref.distance;

    //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
    std::string format_string = pgettext( "terrain description", "%1$s %2$s from %3$s" );
    if( sm_dist <= 3 * sm_size / 4 ) {
        if( sm_size >= 16 ) {
            // The city is big enough to be split in districts.
            if( sm_dist <= sm_size / 4 ) {
                //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
                format_string = pgettext( "terrain description", "%1$s in central %3$s" );
            } else {
                //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
                format_string = pgettext( "terrain description", "%1$s in %2$s %3$s" );
            }
        } else {
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s in %3$s" );
        }
    } else if( sm_dist <= sm_size ) {
        if( sm_size >= 8 ) {
            // The city is big enough to have outskirts.
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s on the %2$s outskirts of %3$s" );
        } else {
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s in %3$s" );
        }
    }

    if( draw_origin ) {
        format_string += "\n" + get_origin( oter->get_type_id()->src );
    }
    return string_format( format_string, ter_name, dir_name, closest_city_name );
}

void overmapbuffer::display_description_at( const tripoint_abs_sm &where, bool draw_origin )
{
    const oter_id oter = ter( project_to<coords::omt>( where ) );
    om_vision_level vision = seen( project_to<coords::omt>( where ) );
    nc_color ter_color = oter->get_color( vision );
    std::string ter_name = colorize( oter->get_name( vision ), ter_color );

    auto draw_origin_line = [&draw_origin, &oter]() {
        if( draw_origin ) {
            ImGui::NewLine();
            cataimgui::TextColoredParagraph( c_light_gray, get_origin( oter->get_type_id()->src ) );
        }
    };

    if( oter->blends_adjacent( vision ) ) {
        oter_vision::blended_omt blended = oter_vision::get_blended_omt_info(
                                               project_to<coords::omt>( where ), vision );
        ter_color = blended.color;
        ter_name = colorize( blended.name, ter_color );
    }

    if( where.z() != 0 ) {
        cataimgui::TextColoredParagraph( ter_color, ter_name );
        return;
    }

    const city_reference closest_cref = closest_known_city( where );

    if( !closest_cref ) {
        cataimgui::TextColoredParagraph( ter_color, ter_name );
        draw_origin_line();
        return;
    }

    const struct city &closest_city = *closest_cref.city;
    const std::string closest_city_name = colorize( closest_city.name, c_yellow );
    const direction dir = direction_from( closest_cref.abs_sm_pos, where );
    const std::string dir_name = colorize( direction_name( dir ), c_light_gray );

    const int sm_size = omt_to_sm_copy( closest_cref.city->size );
    const int sm_dist = closest_cref.distance;

    //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
    std::string format_string = pgettext( "terrain description", "%1$s %2$s from %3$s" );
    if( sm_dist <= 3 * sm_size / 4 ) {
        if( sm_size >= 16 ) {
            // The city is big enough to be split in districts.
            if( sm_dist <= sm_size / 4 ) {
                //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
                format_string = pgettext( "terrain description", "%1$s in central %3$s" );
            } else {
                //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
                format_string = pgettext( "terrain description", "%1$s in %2$s %3$s" );
            }
        } else {
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s in %3$s" );
        }
    } else if( sm_dist <= sm_size ) {
        if( sm_size >= 8 ) {
            // The city is big enough to have outskirts.
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s on the %2$s outskirts of %3$s" );
        } else {
            //~ First parameter is a terrain name, second parameter is a direction, and third parameter is a city name.
            format_string = pgettext( "terrain description", "%1$s in %3$s" );
        }
    }

    cataimgui::TextColoredParagraph( ter_color, string_format( format_string, ter_name, dir_name,
                                     closest_city_name ) );
    draw_origin_line();
}

void overmapbuffer::spawn_monster( const tripoint_abs_sm &p, bool spawn_nonlocal )
{
    point_abs_om omp;
    tripoint_om_sm current_submap_loc;
    std::tie( omp, current_submap_loc ) = project_remain<coords::om>( p );
    overmap &om = get( omp );
    std::vector<std::unordered_map<tripoint_abs_ms, horde_entity>*> monster_bucket =
        om.hordes.entity_group_at( current_submap_loc );
    if( monster_bucket.empty() ) {
        return;
    }
    map &here = get_map();

    struct queued_node {
        tripoint_abs_ms pos;
        horde_map::node_type node;
    };
    std::vector<queued_node> to_spawn;
    for( std::unordered_map<tripoint_abs_ms, horde_entity> *monster_tree : monster_bucket ) {
        for( auto it = monster_tree->begin(); it != monster_tree->end(); ) {
            auto cur = it++;
            tripoint_abs_ms pos = cur->first;
            to_spawn.push_back( queued_node{ pos, monster_tree->extract( cur ) } );
        }
    }
    om.hordes.clear_chunk( current_submap_loc );

    // Deterministic order, preserving bucket sequence as tie-break.
    std::stable_sort( to_spawn.begin(), to_spawn.end(),
    []( const queued_node & a, const queued_node & b ) {
        return a.pos < b.pos;
    } );

    for( queued_node &entry : to_spawn ) {
        const tripoint_bub_ms local = here.get_bub( entry.pos );
        if( !spawn_nonlocal ) {
            cata_assert( here.inbounds( local ) );
        }
        monster *placed = nullptr;
        if( entry.node.mapped().monster_data ) {
            placed = g->place_critter_around( make_shared_fast<monster>(
                                                  *entry.node.mapped().monster_data ),
                                              local, 1, true );
            // TODO: make sure entity data such as destination is synched
        } else {
            placed = g->place_critter_around( entry.node.mapped().type_id->id, local, 1 );
        }
        if( placed ) {
            placed->on_load();
        } else {
            om.hordes.insert( std::move( entry.node ) );
        }
    }
}

void overmapbuffer::spawn_mongroup( const tripoint_abs_sm &p, const mongroup_id &type, int count )
{
    point_abs_om omp;
    tripoint_om_sm submap_loc;
    std::tie( omp, submap_loc ) = project_remain<coords::om>( p );
    overmap &om = get( omp );
    om.spawn_mongroup( submap_loc, type, count );
}

void overmapbuffer::despawn_monster( const monster &critter )
{
    tripoint_abs_om omp = project_to<coords::om>( critter.pos_abs() );
    overmap &om = get( omp.xy() );
    // Store the monster using coordinates local to the overmap

    if( critter.is_nemesis() ) {
        //if the monster is the 'hunted' trait's nemesis, it becomes an overmap horde
        om.place_nemesis( critter.pos_abs_omt() );
    } else {
        om.hordes.spawn_entity( critter.pos_abs(), critter );
    }
}

horde_entity *overmapbuffer::entity_at( const tripoint_abs_ms &p )
{
    point_abs_om omp;
    tripoint_om_ms oms;
    std::tie( omp, oms ) = project_remain<coords::om>( p );
    overmap &om = get( omp );
    return om.entity_at( oms );
}

std::vector<std::unordered_map<tripoint_abs_ms, horde_entity>*> overmapbuffer::hordes_at(
    const tripoint_abs_omt &p, int filter )
{
    point_abs_om omp;
    tripoint_om_omt omt;
    std::tie( omp, omt ) = project_remain<coords::om>( p );
    overmap &om = get( omp );
    return om.hordes_at( omt, filter );
}

horde_entity &overmapbuffer::spawn_monster( const tripoint_abs_ms &p, mtype_id id )
{
    // Get the overmap coordinates and get the overmap, sm is now local to that overmap
    point_abs_om omp;
    tripoint_om_sm sm;
    std::tie( omp, sm ) = project_remain<coords::om>( project_to<coords::sm>( p ) );
    overmap &om = get( omp );
    return om.spawn_monster( p, id );
}

overmapbuffer::t_notes_vector overmapbuffer::get_notes( int z, std::string_view pattern )
{
    t_notes_vector result;
    for( auto &it : overmaps ) {
        const overmap &om = *it.second;
        for( int i = 0; i < OMAPX; i++ ) {
            for( int j = 0; j < OMAPY; j++ ) {
                tripoint_om_omt p( i, j, z );
                const std::string &note = om.note( p );
                if( note.empty() ) {
                    continue;
                }
                if( !lcmatch( note, pattern ) ) {
                    // pattern not found in note text
                    continue;
                }
                result.emplace_back(
                    project_combine( om.pos(), p.xy() ),
                    om.note( p )
                );
            }
        }
    }
    return result;
}

overmapbuffer::t_extras_vector overmapbuffer::get_extras( int z, std::string_view pattern )
{
    overmapbuffer::t_extras_vector result;
    for( auto &it : overmaps ) {
        const overmap &om = *it.second;
        for( int i = 0; i < OMAPX; i++ ) {
            for( int j = 0; j < OMAPY; j++ ) {
                tripoint_om_omt p( i, j, z );
                const map_extra_id &extra = om.extra( p );
                if( extra.is_null() ) {
                    continue;
                }
                const std::string &extra_text = extra.c_str();
                if( !lcmatch( extra_text, pattern ) ) {
                    // pattern not found in note text
                    continue;
                }
                result.emplace_back(
                    project_combine( om.pos(), p.xy() ),
                    om.extra( p )
                );
            }
        }
    }
    return result;
}

bool overmapbuffer::is_safe( const tripoint_abs_omt &p )
{
    for( mongroup *&mongrp : monsters_at( p ) ) {
        if( !mongrp->is_safe() ) {
            return false;
        }
    }
    return true;
}

bool overmapbuffer::is_in_city( const tripoint_abs_omt &p )
{
    point_abs_om overmap_pos;
    tripoint_om_omt potential_city_tile;
    std::tie( overmap_pos, potential_city_tile ) = project_remain<coords::om>( p );
    overmap &target_overmap = get( overmap_pos );
    return target_overmap.is_in_city( potential_city_tile );
}

std::optional<std::vector<tripoint_abs_omt>> overmapbuffer::place_special(
            const overmap_special &special, const tripoint_abs_omt &origin, om_direction::type dir,
            const bool must_be_unexplored, const bool force )
{
    const overmap_with_local_coords om_loc = get_om_global( origin );

    // Only place this special if we can actually place it per its criteria, or we're forcing
    // the placement, which is mostly a debug behavior, since a forced placement may not function
    // correctly (e.g. won't check correct underlying terrain).

    if( om_loc.om->can_place_special(
            special, om_loc.local, dir, must_be_unexplored ) || force ) {
        // Get the closest city that is within the overmap because
        // all of the overmap generation functions only function within
        // the single overmap. If future generation is hoisted up to the
        // buffer to spawn overmaps, then this can also be changed accordingly.
        const city c = om_loc.om->get_nearest_city( om_loc.local );
        std::vector<tripoint_abs_omt> result;
        for( const tripoint_om_omt &p : om_loc.om->place_special(
                 special, om_loc.local, dir, c, must_be_unexplored, force ) ) {
            result.push_back( project_combine( om_loc.om->pos(), p ) );
        }
        return result;
    }
    return std::nullopt;
}

bool overmapbuffer::place_special( const overmap_special_id &special_id,
                                   const tripoint_abs_omt &center, int radius )
{
    const int rad = radius ? radius : default_search_range;

    // First find the requested special. If it doesn't exist, we're done here.
    bool found = false;
    overmap_special special;
    for( const overmap_special &elem : overmap_specials::get_all() ) {
        if( elem.id == special_id ) {
            special = elem;
            found = true;
            break;
        }
    }
    if( !found ) {
        return false;
    }

    // Planned-placement specials are placed exclusively via planned landmarks on their
    // designated overmaps, never force-stamped onto arbitrary nearby overmaps.
    if( special.has_flag( "PLANNED_PLACEMENT" ) ) {
        return false;
    }

    // Force our special to occur just once when we're spawning it here.
    special.force_one_occurrence();

    // If our longest side is greater than the OMSPEC_FREQ, just use that instead.
    const int longest_side = std::min( special.longest_side(), OMSPEC_FREQ );

    // Predefine our sectors to search in.
    om_special_sectors sectors = get_sectors( longest_side );

    // Get all of the overmaps within the defined radius of the center.
    for( overmap * const &om : get_overmaps_near(
             project_to<coords::sm>( center ), omt_to_sm_copy( rad ) ) ) {

        // Build an overmap_special_batch for the special on this overmap.
        std::vector<const overmap_special *> specials;
        specials.push_back( &special );
        overmap_special_batch batch( om->pos(), specials );

        // Filter the sectors to those which are in range of our center point, so
        // that we don't end up creating specials in areas that are outside of our radius,
        // since the whole point is to create a special that is within the parameters.
        std::vector<point_om_omt> sector_points_in_range;
        std::copy_if( sectors.sectors.begin(), sectors.sectors.end(),
        std::back_inserter( sector_points_in_range ), [&]( point_om_omt & p ) {
            const point_abs_omt global_sector_point = project_combine( om->pos(), p );
            // We'll include this sector if it's within our radius. We reduce the radius by
            // the length of the longest side of our special so that we don't end up in a
            // scenario where one overmap terrain of the special is within the radius but the
            // rest of it is outside the radius (due to size, rotation, etc), which would
            // then result in us placing the special but then not finding it later if we
            // search using the same radius value we used in placing it.
            return square_dist( global_sector_point, center.xy() ) <= rad - longest_side;
        } );
        om_special_sectors sectors_in_range {sector_points_in_range, sectors.sector_width};

        // Attempt to place the specials using our batch and sectors. We
        // require they be placed in unexplored terrain right now.
        om->place_specials_pass( batch, sectors_in_range, true, true );

        // The place special pass will erase specials that have reached their
        // maximum number of instances so first check if its been erased.
        if( batch.empty() ) {
            return true;
        }

        // Hasn't been erased, so lets check placement counts.
        for( const overmap_special_placement &special_placement : batch ) {
            if( special_placement.instances_placed > 0 ) {
                // It was placed, lets get outta here.
                return true;
            }
        }
    }

    // If we got this far, we've failed to make the placement.
    return false;
}
