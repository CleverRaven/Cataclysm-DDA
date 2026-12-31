#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "avatar.h"
#include "cata_assert.h"
#include "character.h"
#include "city.h"
#include "coordinates.h"
#include "debug.h"
#include "dialogue.h"
#include "dialogue_helpers.h"
#include "enum_conversions.h"
#include "enums.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "generic_factory.h"
#include "map_iterator.h"
#include "map_scale_constants.h"
#include "mapgen_functions.h"
#include "math_parser_diag_value.h"
#include "messages.h"
#include "mission.h"
#include "npc.h"
#include "omdata.h"
#include "overmap.h"
#include "overmap_worldgen.h"
#include "overmapbuffer.h"
#include "point.h"
#include "rng.h"
#include "talker.h"
#include "translations.h"
#include "type_id.h"

static tripoint_abs_omt reveal_destination( const std::string &type )
{
    const tripoint_abs_omt your_pos = get_player_character().pos_abs_omt();
    const tripoint_abs_omt center_pos =
        overmap_buffer.find_random( your_pos, type, rng( 40, 80 ), false );

    if( !center_pos.is_invalid() ) {
        overmap_buffer.reveal( center_pos, 2 );
        return center_pos;
    }

    return tripoint_abs_omt::invalid;
}

static void reveal_route( mission *miss, const tripoint_abs_omt &destination )
{
    const npc *p = g->find_npc( miss->get_npc_id() );
    if( p == nullptr ) {
        debugmsg( "couldn't find an NPC!" );
        return;
    }

    const tripoint_abs_omt source = get_player_character().pos_abs_omt();

    const tripoint_abs_omt source_road = overmap_buffer.find_closest( source, "road", 3, false );
    const tripoint_abs_omt dest_road = overmap_buffer.find_closest( destination, "road", 3, false );

    if( overmap_buffer.reveal_route( source_road, dest_road ) ) {
        add_msg( _( "%s also marks the road that leads to it…" ), p->get_name() );
    }
}

static void reveal_target( mission *miss, const std::string &omter_id )
{
    const npc *p = g->find_npc( miss->get_npc_id() );
    if( p == nullptr ) {
        debugmsg( "couldn't find an NPC!" );
        return;
    }

    const tripoint_abs_omt destination = reveal_destination( omter_id );
    if( !destination.is_invalid() ) {
        const oter_id oter = overmap_buffer.ter( destination );
        add_msg( _( "%s has marked the only %s known to them on your map." ), p->get_name(),
                 oter->get_name( om_vision_level::full ) );
        miss->set_target( destination );
        if( one_in( 3 ) ) {
            reveal_route( miss, destination );
        }
    }
}

static void reveal_any_target( mission *miss, const std::vector<std::string> &omter_ids )
{
    reveal_target( miss, random_entry( omter_ids ) );
}

bool mission_util::reveal_road( const tripoint_abs_omt &source, const tripoint_abs_omt &dest,
                                overmapbuffer &omb )
{
    const tripoint_abs_omt source_road = overmap_buffer.find_closest( source, "road", 3, false );
    const tripoint_abs_omt dest_road = overmap_buffer.find_closest( dest, "road", 3, false );
    return omb.reveal_route( source_road, dest_road );
}

/**
 * Reveal the cloest overmap terrain of a type and return the its location
 */
tripoint_abs_omt mission_util::reveal_om_ter( tripoint_abs_omt origin, const std::string &omter,
        int reveal_rad,
        bool must_see, int target_z )
{
    // Missions are normally on z-level 0, but allow an optional argument.
    origin.z() = target_z;
    const tripoint_abs_omt place = overmap_buffer.find_closest( origin, omter, 0, must_see );
    if( !place.is_invalid() && reveal_rad >= 0 ) {
        overmap_buffer.reveal( place, reveal_rad );
    }
    return place;
}

/**
 * Given a (valid!) city reference, select a random house within the city borders.
 * @return global overmap terrain coordinates of the house.
 */
static tripoint_abs_omt random_house_in_city( const city_reference &cref )
{
    const tripoint_abs_omt city_center_omt =
        project_to<coords::omt>( cref.abs_sm_pos );
    std::vector<tripoint_abs_omt> valid;
    for( const tripoint_abs_omt &p : points_in_radius( city_center_omt, cref.city->size ) ) {
        if( overmap_buffer.check_ot( "house", ot_match_type::prefix, p ) ) {
            valid.push_back( p );
        }
    }
    return random_entry( valid, city_center_omt ); // center of the city is a good fallback
}

tripoint_abs_omt mission_util::random_house_in_closest_city()
{
    Character &player_character = get_player_character();
    const tripoint_abs_sm center = player_character.pos_abs_sm();
    const city_reference cref = overmap_buffer.closest_city( center );
    if( !cref ) {
        debugmsg( "could not find closest city" );
        return player_character.pos_abs_omt();
    }
    return random_house_in_city( cref );
}

namespace
{
enum class landmark_resolve_status {
    found,
    placed_no_match,
    must_see_unloaded,
    skipped,
    failed
};

struct landmark_resolve_result {
    landmark_resolve_status status = landmark_resolve_status::failed;
    std::optional<tripoint_abs_omt> pos;
    overmap_special_id special;
};
} // namespace

static landmark_resolve_result resolve_planned_landmark(
    const planned_landmark &planned, const tripoint_abs_omt &origin_pos,
    const mission_target_params &params, const std::string &ter_name, const int min_dist )
{
    if( planned.status == planned_landmark_status::FAILED ) {
        return { landmark_resolve_status::failed, std::nullopt, planned.special };
    }
    if( planned.status == planned_landmark_status::SKIPPED ) {
        return { landmark_resolve_status::skipped, std::nullopt, planned.special };
    }

    const point_abs_om planned_loc = planned.location;
    const overmap_special_id planned_special = planned.special;
    const int target_z = origin_pos.z();

    if( ter_name.empty() ) {
        // No specific terrain requested so return the planned overmap's center
        // without generating the overmap
        return {
            landmark_resolve_status::found,
            project_combine( planned_loc, tripoint_om_omt( OMAPX / 2, OMAPY / 2, target_z ) ),
            planned_special
        };
    }

    if( params.must_see && !overmap_buffer.has( planned_loc ) ) {
        return { landmark_resolve_status::must_see_unloaded, std::nullopt, planned_special };
    }

    // Generate only the planned overmap.
    overmap &om = overmap_buffer.get( planned_loc );
    if( planned.status == planned_landmark_status::SKIPPED ) {
        return { landmark_resolve_status::skipped, std::nullopt, planned_special };
    }
    if( planned.status == planned_landmark_status::FAILED ) {
        return { landmark_resolve_status::failed, std::nullopt, planned_special };
    }

    std::vector<tripoint_abs_omt> matches;
    for( const auto &[local, placed_id] : om.get_overmap_special_placements() ) {
        if( placed_id != planned_special ) {
            continue;
        }
        if( params.z.has_value() && local.z() != target_z ) {
            continue;
        }
        if( !om.check_ot( ter_name, params.overmap_terrain_match_type, local ) ) {
            continue;
        }
        if( params.must_see && om.seen( local ) == om_vision_level::unseen ) {
            continue;
        }
        if( params.cant_see && om.seen( local ) != om_vision_level::unseen ) {
            continue;
        }
        const tripoint_abs_omt abs_pos = project_combine( planned_loc, local );
        if( min_dist > 0 && square_dist( origin_pos.xy(), abs_pos.xy() ) < min_dist ) {
            continue;
        }
        matches.push_back( abs_pos );
    }
    if( !matches.empty() ) {
        std::sort( matches.begin(), matches.end() );
        if( params.random ) {
            return { landmark_resolve_status::found, random_entry( matches ), planned_special };
        }
        return {
            landmark_resolve_status::found,
            *std::min_element( matches.begin(), matches.end(),
                               [&origin_pos]( const tripoint_abs_omt & lhs, const tripoint_abs_omt & rhs )
            {
                return square_dist( lhs, origin_pos ) < square_dist( rhs, origin_pos );
            } ),
            planned_special
        };
    }
    if( planned.status == planned_landmark_status::PLACED ) {
        return { landmark_resolve_status::placed_no_match, std::nullopt, planned_special };
    }
    return { landmark_resolve_status::failed, std::nullopt, planned_special };
}

static std::optional<tripoint_abs_omt> find_or_create_om_terrain(
    const tripoint_abs_omt &origin_pos, const mission_target_params &params, dialogue &d )
{
    tripoint_abs_omt target_pos = tripoint_abs_omt::invalid;

    if( params.target_var.has_value() ) {
        return project_to<coords::omt>( read_var_value( *params.target_var, d ).tripoint() );
    }

    const std::string ter_name = params.overmap_terrain.evaluate( d );
    const int min_dist = params.min_distance.evaluate( d );

    std::optional<overmap_special_id> skipped_landmark_special;
    if( params.overmap_landmark.has_value() ) {
        const overmap_landmark_id lm_id( ( *params.overmap_landmark ).evaluate( d ) );
        const planned_landmark *planned = overmap_buffer.get_planned_landmark( lm_id );
        if( planned != nullptr ) {
            const landmark_resolve_result res =
                resolve_planned_landmark( *planned, origin_pos, params, ter_name, min_dist );
            switch( res.status ) {
                case landmark_resolve_status::found:
                    return res.pos;
                case landmark_resolve_status::placed_no_match:
                case landmark_resolve_status::must_see_unloaded:
                    return std::nullopt;
                case landmark_resolve_status::skipped:
                    skipped_landmark_special = res.special;
                    break;
                case landmark_resolve_status::failed:
                    break;
            }
        }

        if( ter_name.empty() ) {
            return std::nullopt;
        }
    } else if( params.overmap_special.has_value() ) {
        const overmap_special_id special_id( ( *params.overmap_special ).evaluate( d ) );
        const std::vector<const planned_landmark *> planned_list =
            overmap_buffer.get_planned_landmarks_for_special( special_id );
        if( !planned_list.empty() ) {
            std::vector<const planned_landmark *> active;
            bool any_skipped = false;
            for( const planned_landmark *lm : planned_list ) {
                if( lm->status == planned_landmark_status::SKIPPED ) {
                    any_skipped = true;
                } else if( lm->status != planned_landmark_status::FAILED ) {
                    active.push_back( lm );
                }
            }
            if( params.random ) {
                std::shuffle( active.begin(), active.end(), rng_get_engine() );
            } else {
                const point_abs_om origin_om = project_to<coords::om>( origin_pos.xy() );
                std::sort( active.begin(), active.end(),
                [&origin_om]( const planned_landmark * lhs, const planned_landmark * rhs ) {
                    return std::make_tuple( square_dist( origin_om, lhs->location ), lhs->id ) <
                           std::make_tuple( square_dist( origin_om, rhs->location ), rhs->id );
                } );
            }

            bool any_placed_no_match = false;
            bool any_must_see_unloaded = false;
            for( const planned_landmark *lm : active ) {
                const landmark_resolve_result res =
                    resolve_planned_landmark( *lm, origin_pos, params, ter_name, min_dist );
                switch( res.status ) {
                    case landmark_resolve_status::found:
                        return res.pos;
                    case landmark_resolve_status::skipped:
                        skipped_landmark_special = res.special;
                        break;
                    case landmark_resolve_status::placed_no_match:
                        any_placed_no_match = true;
                        break;
                    case landmark_resolve_status::must_see_unloaded:
                        any_must_see_unloaded = true;
                        break;
                    case landmark_resolve_status::failed:
                        break;
                }
                if( skipped_landmark_special.has_value() ) {
                    break;
                }
            }

            if( !skipped_landmark_special.has_value() ) {
                if( any_placed_no_match || any_must_see_unloaded ) {
                    return std::nullopt;
                }
                if( any_skipped ) {
                    skipped_landmark_special = special_id;
                }
            }
        }
    }

    omt_find_params find_params;
    std::vector<std::pair<std::string, ot_match_type>> temp_types;
    std::pair<std::string, ot_match_type> temp_pair;
    temp_pair.first = ter_name;
    temp_pair.second = params.overmap_terrain_match_type;
    temp_types.push_back( temp_pair );
    find_params.types = temp_types;
    find_params.search_range = params.search_range.evaluate( d );
    find_params.min_distance = min_dist;
    find_params.must_see = params.must_see;
    find_params.cant_see = params.cant_see;
    find_params.existing_only = true;

    const std::optional<overmap_special_id> target_special_id = skipped_landmark_special.has_value()
            ? skipped_landmark_special
            : ( params.overmap_special.has_value()
                ? std::optional<overmap_special_id>( ( *params.overmap_special ).evaluate( d ) )
                : std::nullopt );
    if( target_special_id.has_value() ) {
        const overmap_special_id special_id = *target_special_id;
        find_params.om_special = special_id;

        if( overmap_buffer.contains_unique_special( special_id ) ) {
            target_pos = overmap_buffer.find_existing_globally_unique( origin_pos, find_params );
            if( target_pos.is_invalid() ) {
                debugmsg( "Couldn't find placed overmap special %s???", special_id.str() );
                return std::nullopt;
            }
            return target_pos;
        }
    }
    auto get_target_position = [&]() {
        // Either find a random or closest match, based on the criteria.
        if( params.random ) {
            target_pos = overmap_buffer.find_random( origin_pos, find_params );
        } else {
            target_pos = overmap_buffer.find_closest( origin_pos, find_params );
        }

        // If we didn't find a match, and we're allowed to create new terrain, and the player didn't
        // have to see the location beforehand, then we can attempt to create the new terrain.
        if( target_pos.is_invalid() && params.create_if_necessary &&
            !params.must_see ) {
            // If this terrain is part of an overmap special...
            if( params.overmap_special ) {
                // ...then attempt to place the whole special.
                const overmap_special_id special_id( ( *params.overmap_special ).evaluate( d ) );
                if( !special_id.is_valid() || !special_id->has_flag( "PLANNED_PLACEMENT" ) ) {
                    const bool placed = overmap_buffer.place_special( special_id, origin_pos,
                                        params.search_range.evaluate( d ) );
                    // If we succeeded in placing the special, then try and find the particular location
                    // we're interested in.
                    if( placed ) {
                        find_params.must_see = false;
                        target_pos = overmap_buffer.find_closest( origin_pos, find_params );
                    }
                }
            } else if( params.replaceable_overmap_terrain ) {
                // This terrain wasn't part of an overmap special, but we do have a replacement
                // terrain specified. Find a random location of that replacement type.
                find_params.must_see = false;
                find_params.types.front().first = ( *params.replaceable_overmap_terrain ).evaluate( d );
                target_pos = overmap_buffer.find_random( origin_pos, find_params );

                // We didn't find it, so allow this search to create new overmaps and try again.
                find_params.existing_only = true;
                if( target_pos.is_invalid() ) {
                    target_pos = overmap_buffer.find_random( origin_pos, find_params );
                }

                // We found a match, so set this position (which was our replacement terrain)
                // to our desired mission terrain.
                if( !target_pos.is_invalid() ) {
                    overmap_buffer.ter_set( target_pos, oter_id( params.overmap_terrain.evaluate( d ) ) );
                }
            }
        }
    };

    // First try to get the position where we only allow existing overmaps.
    get_target_position();

    if( target_pos.is_invalid() ) {
        // If it's invalid, then that means we couldn't find it or create it (if allowed) on
        // our current overmap. We'll now go ahead and try again but allow it to create new overmaps.
        find_params.existing_only = false;
        get_target_position();
    }

    // If we got here and this is still invalid, it means that we couldn't find it nor create it
    // on any overmap (new or existing) within the allowed search range.
    if( target_pos.is_invalid() ) {
        debugmsg( "Unable to find and assign mission target %s within %d tiles.",
                  params.overmap_terrain.evaluate( d ), find_params.search_range );
        return std::nullopt;
    }
    return target_pos;
}

static tripoint_abs_omt get_mission_om_origin( const mission_target_params &params, dialogue &d )
{
    // use the player or NPC's current position, adjust for the z value if any
    tripoint_abs_omt origin_pos = get_player_character().pos_abs_omt();
    if( !params.origin_u ) {
        npc *guy = nullptr;

        if( params.guy ) {
            guy = params.guy;
        } else if( params.mission_pointer ) {
            guy = g->find_npc( params.mission_pointer->get_npc_id() );
        }
        if( guy ) {
            origin_pos = guy->pos_abs_omt();
        }
    }
    if( params.z ) {
        origin_pos.z() = ( *params.z ).evaluate( d );
    }
    return origin_pos;
}

std::optional<tripoint_abs_omt> mission_util::assign_mission_target(
    const mission_target_params &params, dialogue &d )
{
    // use the player or NPC's current position, adjust for the z value if any
    tripoint_abs_omt origin_pos = get_mission_om_origin( params, d );

    std::optional<tripoint_abs_omt> target_pos = find_or_create_om_terrain( origin_pos, params, d );
    if( target_pos ) {
        if( params.offset ) {
            *target_pos += *params.offset;
        }

        // If we specified a reveal radius, then go ahead and reveal around our found position.
        if( params.reveal_radius ) {
            overmap_buffer.reveal( *target_pos, ( *params.reveal_radius ).evaluate( d ) );
        }

        // Set the mission target to our found position.
        params.mission_pointer->set_target( *target_pos );
    }

    return target_pos;
}

tripoint_abs_omt mission_util::get_om_terrain_pos( const mission_target_params &params,
        dialogue &d )
{
    // use the player or NPC's current position, adjust for the z value if any
    tripoint_abs_omt origin_pos = get_mission_om_origin( params, d );
    tripoint_abs_omt target_pos = origin_pos;
    if( !params.overmap_terrain.evaluate( d ).empty() || params.overmap_landmark.has_value() ) {
        std::optional<tripoint_abs_omt> temp_pos = find_or_create_om_terrain( origin_pos, params, d );
        if( temp_pos ) {
            target_pos = *temp_pos;
        }
    }

    if( params.offset ) {
        target_pos += *params.offset;
    }

    // If we specified a reveal radius, then go ahead and reveal around our found position.
    if( params.reveal_radius ) {
        overmap_buffer.reveal( target_pos, ( *params.reveal_radius ).evaluate( d ) );
    }

    return target_pos;
}

/**
 * Set target of mission to closest overmap terrain of that type,
 * reveal the area around it (uses reveal with reveal_rad),
 * and returns the mission target.
*/
tripoint_abs_omt mission_util::target_om_ter(
    tripoint_abs_omt origin, const std::string &omter, int reveal_rad, mission *miss, bool must_see,
    int target_z )
{
    const tripoint_abs_omt place = reveal_om_ter( origin, omter, reveal_rad, must_see, target_z );
    miss->set_target( place );
    return place;
}

tripoint_abs_omt mission_util::target_om_ter_random( const std::string &omter, int reveal_rad,
        mission *miss, bool must_see, int range, tripoint_abs_omt loc )
{
    Character &player_character = get_player_character();
    if( loc.is_invalid() ) {
        loc = player_character.pos_abs_omt();
    }

    auto places = overmap_buffer.find_all( loc, omter, range, must_see );
    if( places.empty() ) {
        return player_character.pos_abs_omt();
    }
    const overmap *loc_om = overmap_buffer.get_existing_om_global( loc ).om;
    cata_assert( loc_om );

    std::vector<tripoint_abs_omt> places_om;
    for( auto &i : places ) {
        if( loc_om == overmap_buffer.get_existing_om_global( i ).om ) {
            places_om.push_back( i );
        }
    }

    const tripoint_abs_omt place = random_entry( places_om );
    if( reveal_rad >= 0 ) {
        overmap_buffer.reveal( place, reveal_rad );
    }
    miss->set_target( place );
    return place;
}

mission_target_params mission_util::parse_mission_om_target( const JsonObject &jo )
{
    mission_target_params p;
    optional( jo, false, "om_terrain", p.overmap_terrain );
    if( jo.has_member( "om_terrain_match_type" ) ) {
        p.overmap_terrain_match_type = jo.get_enum_value<ot_match_type>( "om_terrain_match_type" );
    }
    if( jo.get_bool( "origin_npc", false ) ) {
        p.origin_u = false;
    }
    optional( jo, false, "om_terrain_replace", p.replaceable_overmap_terrain );
    optional( jo, false, "om_special", p.overmap_special );
    optional( jo, false, "om_landmark", p.overmap_landmark );
    if( p.overmap_landmark.has_value() && p.overmap_special.has_value() ) {
        jo.throw_error_at( "om_landmark",
                           "om_landmark and om_special cannot both be specified." );
    }
    if( p.overmap_special.has_value() && !jo.has_member( "om_terrain" ) ) {
        jo.throw_error_at( "om_special",
                           "om_special requires om_terrain to be specified." );
    }
    optional( jo, false, "reveal_radius", p.reveal_radius );
    if( jo.has_member( "must_see" ) ) {
        p.must_see = jo.get_bool( "must_see" );
    }
    if( jo.has_member( "cant_see" ) ) {
        p.cant_see = jo.get_bool( "cant_see" );
    }
    if( jo.has_member( "exclude_seen" ) ) {
        p.random = jo.get_bool( "exclude" );
    }
    if( jo.has_member( "random" ) ) {
        p.random = jo.get_bool( "random" );
    }
    if( !p.random && jo.has_member( "search_range" ) ) {
        jo.throw_error_at( "search_range",
                           "There's no reason to change max search range if your search isn't random." );
    }
    optional( jo, false, "search_range", p.search_range, OMAPX * 3 );
    optional( jo, false, "min_distance", p.min_distance );

    if( jo.has_member( "offset_x" ) || jo.has_member( "offset_y" ) || jo.has_member( "offset_z" ) ) {
        tripoint_rel_omt offset;
        if( jo.has_member( "offset_x" ) ) {
            offset.x() = jo.get_int( "offset_x" );
        }
        if( jo.has_member( "offset_y" ) ) {
            offset.y() = jo.get_int( "offset_y" );
        }
        if( jo.has_member( "offset_z" ) ) {
            offset.z() = jo.get_int( "offset_z" );
        }
        p.offset = offset;
    }
    optional( jo, false, "z", p.z );
    optional( jo, false, "var", p.target_var );
    return p;
}

void mission_util::set_reveal( const std::string &terrain,
                               std::vector<std::function<void( mission *miss )>> &funcs )
{
    auto mission_func = [ terrain ]( mission * miss ) {
        reveal_target( miss, terrain );
    };
    funcs.emplace_back( std::move( mission_func ) );
}

void mission_util::set_reveal_any( const JsonArray &ja,
                                   std::vector<std::function<void( mission *miss )>> &funcs )
{
    std::vector<std::string> terrains;
    for( const std::string terrain : ja ) {
        terrains.push_back( terrain );
    }
    auto mission_func = [ terrains = std::move( terrains ) ]( mission * miss ) {
        reveal_any_target( miss, terrains );
    };
    funcs.emplace_back( std::move( mission_func ) );
}

void mission_util::set_assign_om_target( const JsonObject &jo,
        std::vector<std::function<void( mission *miss )>> &funcs )
{
    mission_target_params p = parse_mission_om_target( jo );
    if( !jo.has_member( "om_terrain" ) && !p.overmap_landmark.has_value() &&
        !p.target_var.has_value() ) {
        jo.throw_error(
            "assign_mission_target must specify at least one of om_terrain, om_landmark, or var." );
    }
    auto mission_func = [p = std::move( p )]( mission * miss ) mutable {
        p.mission_pointer = miss;
        dialogue d( get_talker_for( get_avatar() ), nullptr );
        assign_mission_target( p, d );
    };
    funcs.emplace_back( std::move( mission_func ) );
}

bool mission_util::set_update_mapgen( const JsonObject &jo,
                                      std::vector<std::function<void( mission *miss )>> &funcs )
{
    bool defer = false;
    mapgen_update_func update_map = add_mapgen_update_func( jo, defer );
    if( defer ) {
        jo.allow_omitted_members();
        return false;
    }

    if( jo.has_member( "om_terrain" ) ) {
        const std::string om_terrain = jo.get_string( "om_terrain" );
        auto mission_func = [update_map = std::move( update_map ), om_terrain]( mission * miss ) {
            tripoint_abs_omt update_pos3 = mission_util::reveal_om_ter( miss->has_target() ? miss->get_target()
                                           : get_player_character().pos_abs_omt(), om_terrain, 1, false );
            update_map( update_pos3, miss );
        };
        funcs.emplace_back( std::move( mission_func ) );
    } else {
        auto mission_func = [update_map = std::move( update_map )]( mission * miss ) {
            tripoint_abs_omt update_pos3 = miss->get_target();
            update_map( update_pos3, miss );
        };
        funcs.emplace_back( std::move( mission_func ) );
    }
    return true;
}

bool mission_util::load_funcs( const JsonObject &jo,
                               std::vector<std::function<void( mission *miss )>> &funcs )
{
    if( jo.has_string( "reveal_om_ter" ) ) {
        const std::string target_terrain = jo.get_string( "reveal_om_ter" );
        set_reveal( target_terrain, funcs );
    } else if( jo.has_member( "reveal_om_ter" ) ) {
        set_reveal_any( jo.get_array( "reveal_om_ter" ), funcs );
    } else if( jo.has_member( "assign_mission_target" ) ) {
        JsonObject mission_target = jo.get_object( "assign_mission_target" );
        set_assign_om_target( mission_target, funcs );
    }

    if( jo.has_object( "update_mapgen" ) ) {
        JsonObject update_mapgen = jo.get_object( "update_mapgen" );
        if( !set_update_mapgen( update_mapgen, funcs ) ) {
            return false;
        }
    } else {
        for( JsonObject update_mapgen : jo.get_array( "update_mapgen" ) ) {
            if( !set_update_mapgen( update_mapgen, funcs ) ) {
                return false;
            }
        }
    }

    return true;
}

bool mission_type::parse_funcs( const JsonObject &jo, std::string_view src,
                                std::function<void( mission * )> &phase_func )
{
    std::vector<std::function<void( mission *miss )>> funcs;
    if( !mission_util::load_funcs( jo, funcs ) ) {
        return false;
    }

    /* this is a kind of gross hijack of the dialogue responses effect system, but I don't want to
     * write that code in two places so here it goes.
     */
    talk_effect_t talk_effects;
    talk_effects.load_effect( jo, "effect", src );
    phase_func = [ funcs, talk_effects ]( mission * miss ) {
        npc *beta_npc = g->find_npc( miss->get_npc_id() );
        ::dialogue d( get_talker_for( get_avatar() ),
                      beta_npc == nullptr ? nullptr : get_talker_for( beta_npc ) );
        for( const talk_effect_fun_t &effect : talk_effects.effects ) {
            effect( d );
        }
        for( const auto &mission_function : funcs ) {
            mission_function( miss );
        }
    };

    for( talk_effect_fun_t &effect : talk_effects.effects ) {
        talk_effect_fun_t::likely_rewards_t rewards = effect.get_likely_rewards();
        if( !rewards.empty() ) {
            likely_rewards.insert( likely_rewards.end(), rewards.begin(), rewards.end() );
        }
    }

    return true;
}
