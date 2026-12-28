#include "cata_utility.h"
#include "common_types.h"
#include "coordinates.h"
#include "debug.h"
#include "enum_conversions.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "generic_factory.h"
#include "hash_utils.h"
#include "imgui/imgui.h"
#include "json.h"

// IWYU pragma: begin_keep
#define JC_VORONOI_IMPLEMENTATION // NOLINT(clang-diagnostic-unused-macros)
// IWYU pragma: end_keep
#include "jc_voronoi/jc_voronoi.h"
#include "line.h"
#include "map_iterator.h"
#include "omdata.h"
#include "output.h"
#include "overmap.h"
#include "overmap_worldgen.h"
#include "overmapbuffer.h"
#include "regional_settings.h"
#include "rng.h"
#include "string_formatter.h"
#include "translations.h"
#include "units.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

static const dimension_region_layout_id dimension_region_layout_default( "default" );

void overmapbuffer::init_region_layout()
{
    const dimension_id current_dimension = g->get_dimension_prefix();
    const dimension_region_layout_id region_layout = current_dimension->get_region_layout();
    std::shared_ptr<dimension_region_layout_generator> layout_generator =
        region_layout->get_generator();
    if( !layout_generator ) {
        debugmsg( "no region layout generator defined/loaded for dimension %s",
                  current_dimension.str() );
        return;
    }
    layout_generator->init();
    if( !global_state.landmarks_planned ) {
        current_dimension->plan_dimension_landmarks(
            global_state, *layout_generator, g->get_seed() );
        global_state.landmarks_planned = true;
    }
}

void region_voronoi_point::deserialize( const JsonObject &jo )
{
    jo.read( "point", region_point );
    jo.read( "region", region );
}

// converts a JCV point to a CATA point
// generalize with template if needed beyond regions
static tripoint_abs_om jcv_to_cata_point( const jcv_point &loc )
{
    return tripoint_abs_om( static_cast<int>( loc.x ), -static_cast<int>( loc.y ), 0 );
}

static void generate_cata_voronoi_map( Region_map &placed_regions,
                                       const std::vector<region_voronoi_point> &region_points,
                                       const inclusive_cuboid<tripoint_abs_om> &generated_bounds )
{
    jcv_diagram diagram;
    memset( &diagram, 0, sizeof( jcv_diagram ) );
    std::vector<jcv_point> jcv_points;

    // temporary map for `region_points`
    std::unordered_map<tripoint_abs_om, region_settings_id> site_regions;
    // y is negated because jcvoronoi flips y-axis
    for( const region_voronoi_point &rv_point : region_points ) {
        const jcv_point temp_point = { static_cast<float>( rv_point.region_point.x() ),
                                       -static_cast<float>( rv_point.region_point.y() )
                                     };
        jcv_points.emplace_back( temp_point );
        site_regions.emplace( rv_point.region_point, rv_point.region );
    }

    const jcv_point bounds_min = { static_cast<float>( generated_bounds.p_min.x() ), static_cast<float>( generated_bounds.p_min.y() ) };
    const jcv_point bounds_max = { static_cast<float>( generated_bounds.p_max.x() ), static_cast<float>( generated_bounds.p_max.y() ) };
    const jcv_rect jcv_bounds = { bounds_min, bounds_max };

    jcv_diagram_generate( region_points.size(), &*jcv_points.begin(), &jcv_bounds, nullptr, &diagram );

    const jcv_site *sites = jcv_diagram_get_sites( &diagram );
    for( int i = 0; i < diagram.numsites; ++i ) {
        const jcv_site *site = &sites[i];
        const tripoint_abs_om site_point = jcv_to_cata_point( site->p );
        region_settings_id site_region = site_regions.at( site_point );

        // add all points contained in a cell polygon by drawing triangles
        // from the center point to the cell edges
        const jcv_graphedge *e = site->edges;
        while( e ) {
            std::vector<tripoint_abs_om> cell_points = points_in_triangle_2d(
                        site_point, jcv_to_cata_point( e->pos[0] ), jcv_to_cata_point( e->pos[1] ) );
            for( const tripoint_abs_om &cell_point : cell_points ) {
                if( !placed_regions.count( cell_point ) ) {
                    placed_regions[cell_point] = site_region;
                }
            }

            e = e->next;
        }
    }
}

void dimension_region_layout_generator_uniform::generate_dynamic(
    Region_map &placed_regions, const tripoint_abs_om &current_om )
{
    placed_regions.emplace( current_om, uniform_region );
}

void dimension_region_layout_generator_manual::generate_entire_layout(
    Region_map &placed_regions, const tripoint_abs_om & )
{
    std::vector<region_voronoi_point> region_points;
    for( const region_point_set &rps : region_point_sets ) {
        std::vector<region_voronoi_point> resolved_points = rps.resolve();
        for( const region_voronoi_point &rvp : resolved_points ) {
            region_points.emplace_back( rvp );
        }
    }
    generate_cata_voronoi_map( placed_regions, region_points, generated_bounds );
}

void dimension_region_layout_generator_random::generate_dynamic(
    Region_map &placed_regions, const tripoint_abs_om &current_om )
{
    placed_regions.emplace( current_om, *random_regions.pick() );
}

void dimension_region_layout_generator_angles::generate_dynamic(
    Region_map &placed_regions, const tripoint_abs_om &current_om )
{

    units::angle angle_diff = coord_to_angle( tripoint_abs_om::zero, current_om );
    // align sectors towards north
    angle_diff += angles_offset;

    const units::angle sector_size = units::from_degrees( 360.0f / static_cast<double>
                                     ( get_sector_count() ) );
    int sector_index = modulo( static_cast<int>( angle_diff / sector_size ),
                               get_sector_count() );
    placed_regions.emplace( current_om, angles_regions[sector_index] );
}

region_settings_id dimension_region_layout_static::get_overmap_region(
    const tripoint_abs_om &om_point )
{
    // in-bounds (static)
    if( overmap_in_bounds( om_point ) ) {
        if( overmap_buffer.global_state.placed_regions.empty() ) {
            generate_entire_layout( overmap_buffer.global_state.placed_regions, om_point );
        }
        return overmap_buffer.global_state.placed_regions[om_point];
    }
    // out-of-bounds (dynamic)
    else {
        return layout_out_of_bounds->get_generator()->get_overmap_region( om_point );
    }
}

region_settings_id dimension_region_layout_dynamic::get_overmap_region(
    const tripoint_abs_om &om_point )
{
    Region_map &placed_regions = overmap_buffer.global_state.placed_regions;
    const auto it = placed_regions.find( om_point );
    if( it != placed_regions.end() ) {
        return it->second;
    }
    generate_dynamic( placed_regions, om_point );
    return placed_regions[om_point];
}

region_settings_id overmapbuffer::get_overmap_region( tripoint_abs_om om_point )
{
    dimension_region_layout_id region_layout = g->get_dimension_prefix()->get_region_layout();

    const std::shared_ptr<dimension_region_layout_generator> &layout_generator =
        region_layout->get_generator();
    return layout_generator->get_overmap_region( om_point );
}

namespace io
{
template<>
std::string enum_to_string<regions_generation_mode>( regions_generation_mode data )
{
    switch( data ) {
        case regions_generation_mode::UNIFORM:
            return "UNIFORM";
        case regions_generation_mode::MANUAL_VORONOI:
            return "MANUAL_VORONOI";
        case regions_generation_mode::RANDOM:
            return "RANDOM";
        case regions_generation_mode::ANGLES:
            return "ANGLES";
        default:
            return "last";
    }
    cata_fatal( "Invalid regions_generation_mode" );
}
template<>
std::string enum_to_string<planned_landmark_status>( planned_landmark_status data )
{
    switch( data ) {
        case planned_landmark_status::PLANNED:
            return "PLANNED";
        case planned_landmark_status::PLACED:
            return "PLACED";
        case planned_landmark_status::FAILED:
            return "FAILED";
        case planned_landmark_status::SKIPPED:
            return "SKIPPED";
        case planned_landmark_status::LAST:
            return "LAST";
    }
    cata_fatal( "Invalid planned_landmark_status" );
}
} // namespace io

namespace
{
generic_factory<dimension_region_layout> dimension_regions_factory( "dimension_region_layout" );
generic_factory<dimension_world> dimension_factory( "dimension" );
generic_factory<overmap_landmark> overmap_landmark_factory( "overmap_landmark" );
} // namespace

template<>
const dimension_region_layout &string_id<dimension_region_layout>::obj() const
{
    return dimension_regions_factory.obj( *this );
}
template<>
const dimension_world &string_id<dimension_world>::obj() const
{
    return dimension_factory.obj( *this );
}
template<>
const overmap_landmark &string_id<overmap_landmark>::obj() const
{
    return overmap_landmark_factory.obj( *this );
}
template<>
bool string_id<dimension_region_layout>::is_valid() const
{
    return dimension_regions_factory.is_valid( *this );
}
template<>
bool string_id<dimension_world>::is_valid() const
{
    return dimension_factory.is_valid( *this );
}
template<>
bool string_id<overmap_landmark>::is_valid() const
{
    return overmap_landmark_factory.is_valid( *this );
}
void dimension_region_layout::load_dimension_regions( const JsonObject &jo,
        const std::string &src )
{
    dimension_regions_factory.load( jo, src );
}
void dimension_world::load_dimensions( const JsonObject &jo,
                                       const std::string &src )
{
    dimension_factory.load( jo, src );
}

void dimension_world::load( const JsonObject &jo, const std::string_view & )
{
    jo.read( "region_layout", region_layout );
    optional( jo, was_loaded, "landmarks", landmarks );
}

const std::vector<dimension_world> &dimension_world::get_all()
{
    return dimension_factory.get_all();
}

void dimension_world::finalize()
{
    if( !region_layout.is_valid() ) {
        debugmsg( "invalid region layout %s loaded for dimension %s; switching to default",
                  region_layout.str(), id.str() );
        region_layout = dimension_region_layout_default;
    }
}

void dimension_world::finalize_all()
{
    dimension_factory.finalize();
}

void dimension_world::check() const
{
    std::unordered_set<overmap_landmark_id> seen;
    for( const overmap_landmark_id &lm_id : landmarks ) {
        if( !lm_id.is_valid() ) {
            debugmsg( "dimension %s references invalid overmap_landmark %s",
                      id.str(), lm_id.str() );
        } else if( !seen.insert( lm_id ).second ) {
            debugmsg( "dimension %s lists duplicate overmap_landmark %s",
                      id.str(), lm_id.str() );
        }
    }
}

void dimension_world::check_consistency()
{
    dimension_factory.check();
}

template<typename T>
static void load_layout_generator( const JsonObject &jo,
                                   std::shared_ptr<dimension_region_layout_generator> &layout_generator )
{
    T generator;
    generator.deserialize( jo );
    layout_generator = std::make_unique<T>( generator );
}

void dimension_region_layout::load( const JsonObject &jo, const std::string_view & )
{

    jo.read( "generation_mode", generation_mode );
    switch( generation_mode ) {
        case regions_generation_mode::UNIFORM: {
            load_layout_generator<dimension_region_layout_generator_uniform>( jo, layout_generator );
            break;
        }
        case regions_generation_mode::MANUAL_VORONOI: {
            load_layout_generator<dimension_region_layout_generator_manual>( jo, layout_generator );
            break;
        }
        case regions_generation_mode::RANDOM: {
            load_layout_generator<dimension_region_layout_generator_random>( jo, layout_generator );
            break;
        }
        case regions_generation_mode::ANGLES: {
            load_layout_generator<dimension_region_layout_generator_angles>( jo, layout_generator );
            break;
        }
        default:
            break;
    }
}
namespace
{
struct om_rect_reader_normalize : generic_typed_reader<om_rect_reader_normalize> {
    inclusive_rectangle<point_abs_om> get_next( const JsonValue &jv ) const {
        const JsonObject jo = jv.get_object();
        point_abs_om raw_min;
        point_abs_om raw_max;
        mandatory( jo, false, "min", raw_min );
        mandatory( jo, false, "max", raw_max );

        const point_abs_om norm_min( std::min( raw_min.x(), raw_max.x() ),
                                     std::min( raw_min.y(), raw_max.y() ) );
        const point_abs_om norm_max( std::max( raw_min.x(), raw_max.x() ),
                                     std::max( raw_min.y(), raw_max.y() ) );
        return inclusive_rectangle<point_abs_om>( norm_min, norm_max );
    }
};
} // namespace

void overmap_landmark::load( const JsonObject &jo, std::string_view )
{
    mandatory( jo, was_loaded, "overmap_special_id", special_id );
    optional( jo, was_loaded, "allowed_regions", allowed_regions,
              auto_flags_reader<region_settings_id> {} );
    mandatory( jo, was_loaded, "allowed_areas", allowed_areas, om_rect_reader_normalize{} );
    optional( jo, was_loaded, "excluded_areas", excluded_areas, om_rect_reader_normalize{} );
    optional( jo, was_loaded, "max_water_fraction", max_water_fraction, 0.5f );
    optional( jo, was_loaded, "exclusive_overmap", exclusive_overmap, true );
    optional( jo, was_loaded, "max_placement_attempts", max_placement_attempts, 10 );
    optional( jo, was_loaded, "city_size_range", city_size_range );
    optional( jo, was_loaded, "city_spacing", city_spacing );
    optional( jo, was_loaded, "special_whitelist", special_whitelist,
              auto_flags_reader<overmap_special_id> {} );
    optional( jo, was_loaded, "exclusion_zone", exclusion_zone );
}

void landmark_exclusion_zone::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "radius", radius );
    optional( jo, false, "flags", flags );
    optional( jo, false, "specials", specials );
}

bool landmark_exclusion_zone::matches( const overmap_special &special ) const
{
    if( specials.count( special.id ) > 0 ) {
        return true;
    }
    return std::any_of( flags.begin(), flags.end(),
    [&]( const std::string & flag ) {
        return special.has_flag( flag );
    } );
}

void dimension_region_layout_generator_uniform::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "uniform_region", uniform_region );
}

void dimension_region_layout_generator_manual::deserialize( const JsonObject &jo )
{
    dimension_region_layout_static::deserialize( jo );
    mandatory( jo, false, "region_point_sets", region_point_sets );
}

void dimension_region_layout_generator_random::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "random_regions", random_regions );
}

void dimension_region_layout_generator_angles::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "angles_regions", angles_regions );
    optional( jo, false, "angles_offset", angles_offset );
    if( angles_regions.size() > 16 || angles_regions.size() < 2 ) {
        debugmsg( "ANGLES layout must have between 2 and 16 entries" );
    }
    if( angles_offset < 0_degrees || angles_offset >= 180_degrees ) {
        debugmsg( "ANGLES offset must be in range [0, 180)" );
    }
}

void dimension_region_layout_static::deserialize( const JsonObject &jo )
{
    tripoint_abs_om bounds_min;
    tripoint_abs_om bounds_max;
    mandatory( jo, false, "generated_bounds_min", bounds_min );
    mandatory( jo, false, "generated_bounds_max", bounds_max );
    generated_bounds = inclusive_cuboid<tripoint_abs_om>( bounds_min, bounds_max );
    mandatory( jo, false, "layout_out_of_bounds", layout_out_of_bounds );
}

void overmapbuffer::print_region_layout()
{
    const Region_map &placed_regions = overmap_buffer.global_state.placed_regions;
    // calculate bounds from placed regions
    std::vector<tripoint_abs_om> all_points;
    for( const auto &p : placed_regions ) {
        all_points.emplace_back( p.first );
    }

    tripoint_range<tripoint_abs_om> bounds( construct_min( all_points ), construct_max( all_points ) );

    std::unordered_set<region_settings_id> printed_regions;
    std::unordered_map<region_settings_id, char> printed_region_char;

    int x_delta = bounds.max().x() - bounds.min().x() + 1;

    std::string total_output;
    std::string line_output;
    for( const tripoint_abs_om &p : bounds ) {
        if( placed_regions.count( p ) ) {
            region_settings_id p_region = placed_regions.at( p );
            if( !printed_regions.count( p_region ) ) {
                printed_regions.insert( p_region );
                printed_region_char.emplace( p_region, static_cast<char>( 'A' + printed_region_char.size() ) );
            }

            line_output += printed_region_char[p_region];
        } else {
            line_output += ' ';
        }
        if( line_output.size() % x_delta == 0 ) {
            total_output += line_output + '\n';
            line_output.clear();
        }
    }

    for( const std::pair< const string_id<region_settings>, char> &region_char : printed_region_char ) {
        total_output += string_format( "%c = %s", region_char.second, region_char.first.str() ) + '\n';
    }

    //copy to clipboard
    ImGui::SetClipboardText( total_output.c_str() );
    popup( _( "Copied world region map to clipboard!" ) );
}

std::vector<region_voronoi_point> region_point_set::resolve() const
{
    std::vector<region_voronoi_point> returned_points;
    // make a copy of the weighted list to remove entries
    weighted_int_list<region_settings_id> regions_weighted_mod = regions_weighted;
    const int variance = region_point_variance;

    for( const tripoint_abs_om &original_point : region_points ) {
        region_voronoi_point new_rv_point;
        region_settings_id *selected_region_ptr = regions_weighted_mod.pick();
        region_settings_id selected_region = selected_region_ptr == nullptr ? default_region :
                                             *selected_region_ptr;
        if( remove_region ) {
            regions_weighted_mod.remove( selected_region );
        }
        new_rv_point.region_point = original_point + point_rel_om( rng( -variance, variance ),
                                    rng( -variance, variance ) );
        new_rv_point.region = selected_region;
        returned_points.emplace_back( new_rv_point );
    }
    return returned_points;
}

void region_point_set::deserialize( const JsonObject &jo )
{
    optional( jo, false, "region_points", region_points );
    optional( jo, false, "regions_weighted", regions_weighted );
    optional( jo, false, "remove_region", remove_region );
    optional( jo, false, "default_region", default_region );
    optional( jo, false, "region_point_variance", region_point_variance );
}
void planned_landmark::serialize( JsonOut &json ) const
{
    json.start_object();
    json.member( "id", id );
    json.member( "special_id", special );
    json.member( "location", location );
    json.member( "status", io::enum_to_string( status ) );
    json.end_object();
}

void planned_landmark::deserialize( const JsonObject &json )
{
    json.read( "id", id );
    json.read( "special_id", special );
    json.read( "location", location );
    json.read( "status", status );
}

void overmap_landmark::load_landmark( const JsonObject &jo, const std::string &src )
{
    overmap_landmark_factory.load( jo, src );
}

void overmap_landmark::reset()
{
    overmap_landmark_factory.reset();
}

const std::vector<overmap_landmark> &overmap_landmark::get_all()
{
    return overmap_landmark_factory.get_all();
}


static std::vector<point_abs_om> collect_candidate_overmaps( const overmap_landmark &lm )
{
    std::vector<point_abs_om> pts;
    for( const inclusive_rectangle<point_abs_om> &rect : lm.allowed_areas ) {
        for( int y = rect.p_min.y(); y <= rect.p_max.y(); ++y ) {
            for( int x = rect.p_min.x(); x <= rect.p_max.x(); ++x ) {
                const point_abs_om pt( x, y );
                const bool excluded = std::any_of( lm.excluded_areas.begin(),
                                                   lm.excluded_areas.end(),
                [&pt]( const inclusive_rectangle<point_abs_om> &ex ) {
                    return ex.contains( pt );
                } );
                if( !excluded ) {
                    pts.push_back( pt );
                }
            }
        }
    }
    std::sort( pts.begin(), pts.end() );
    pts.erase( std::unique( pts.begin(), pts.end() ), pts.end() );
    return pts;
}

void overmap_landmark::check() const
{
    if( !special_id.is_valid() ) {
        debugmsg( "overmap_landmark %s references invalid overmap_special %s",
                  id.str(), special_id.str() );
    } else if( !special_id->has_flag( "PLANNED_PLACEMENT" ) ) {
        debugmsg( "overmap_landmark %s references overmap_special %s without PLANNED_PLACEMENT flag",
                  id.str(), special_id.str() );
    }

    const bool special_requires_city = special_id.is_valid() && special_id->requires_city();

    if( !allowed_regions.empty() ) {
        bool any_valid_region = false;
        bool any_region_has_cities = false;
        for( const region_settings_id &reg_id : allowed_regions ) {
            if( !reg_id.is_valid() ) {
                debugmsg( "overmap_landmark %s references invalid region_settings %s "
                          "in allowed_regions",
                          id.str(), reg_id.str() );
            } else {
                any_valid_region = true;
                if( reg_id->city_spec.has_value() && reg_id->city_spec->is_valid() &&
                    reg_id->get_settings_city().city_size > 0 ) {
                    any_region_has_cities = true;
                }
            }
        }
        if( special_requires_city && any_valid_region && !any_region_has_cities ) {
            debugmsg( "overmap_landmark %s requires a city for overmap_special %s, "
                      "but none of its allowed_regions spawn cities",
                      id.str(), special_id.str() );
        }
    }

    if( city_size_range ) {
        const auto &[min_size, max_size] = *city_size_range;
        const bool disables_cities = min_size == 0 && max_size == 0;
        const bool valid_range = min_size >= 2 && max_size <= 55 && min_size <= max_size;
        if( !disables_cities && !valid_range ) {
            debugmsg( "overmap_landmark %s city_size_range [%d, %d] must be [0, 0] or 2 <= min <= max <= 55",
                      id.str(), min_size, max_size );
        } else if( special_requires_city ) {
            if( disables_cities ) {
                debugmsg( "overmap_landmark %s disables cities with city_size_range [0, 0], "
                          "but overmap_special %s requires a city",
                          id.str(), special_id.str() );
            } else {
                const numeric_interval<int> &sp_city = special_id->get_constraints().city_size;
                if( max_size < sp_city.min || min_size > sp_city.max ) {
                    debugmsg( "overmap_landmark %s city_size_range [%d, %d] does not overlap "
                              "overmap_special %s city_sizes [%d, %d]",
                              id.str(), min_size, max_size, special_id.str(),
                              sp_city.min, sp_city.max );
                }
            }
        }
    }

    if( city_spacing && ( *city_spacing < 0 || *city_spacing > 8 ) ) {
        debugmsg( "overmap_landmark %s city_spacing %d outside [0, 8]",
                  id.str(), *city_spacing );
    }

    for( const overmap_special_id &sp_id : special_whitelist ) {
        if( !sp_id.is_valid() ) {
            debugmsg( "overmap_landmark %s references invalid overmap_special %s in special_whitelist",
                      id.str(), sp_id.str() );
        }
    }

    if( max_water_fraction < 0.0f || max_water_fraction > 1.0f ) {
        debugmsg( "overmap_landmark %s has max_water_fraction %.2f outside [0.0, 1.0]",
                  id.str(), max_water_fraction );
    }

    if( max_placement_attempts <= 0 ) {
        debugmsg( "overmap_landmark %s has non-positive max_placement_attempts %d",
                  id.str(), max_placement_attempts );
    }

    for( const inclusive_rectangle<point_abs_om> &ex : excluded_areas ) {
        const bool overlaps_allowed = std::any_of( allowed_areas.begin(), allowed_areas.end(),
        [&ex]( const inclusive_rectangle<point_abs_om> &rect ) {
            return ex.overlaps( rect );
        } );
        if( !overlaps_allowed ) {
            debugmsg( "overmap_landmark %s has excluded_areas entry [%s, %s] "
                      "that does not overlap any allowed_areas",
                      id.str(), ex.p_min.to_string_writable(), ex.p_max.to_string_writable() );
        }
    }

    if( collect_candidate_overmaps( *this ).empty() ) {
        debugmsg( "overmap_landmark %s has no valid overmap coordinates after applying excluded_areas",
                  id.str() );
    }

    if( exclusion_zone ) {
        if( exclusion_zone->radius <= 0 ) {
            debugmsg( "overmap_landmark %s exclusion_zone radius (%d) must be nonzero positive integer",
                      id.str(), exclusion_zone->radius );
        }
        if( exclusion_zone->flags.empty() && exclusion_zone->specials.empty() ) {
            debugmsg( "overmap_landmark %s exclusion_zone must specify at least one flag or special",
                      id.str() );
        }
        for( const overmap_special_id &sp_id : exclusion_zone->specials ) {
            if( !sp_id.is_valid() ) {
                debugmsg( "overmap_landmark %s exclusion_zone has invalid overmap_special %s",
                          id.str(), sp_id.str() );
            }
        }
    }
}

void overmap_landmark::check_consistency()
{
    overmap_landmark_factory.check();

    std::unordered_set<overmap_special_id> referenced_specials;
    for( const overmap_landmark &lm : overmap_landmark_factory.get_all() ) {
        referenced_specials.insert( lm.special_id );
    }

    for( const overmap_special &special : overmap_specials::get_all() ) {
        if( special.has_flag( "PLANNED_PLACEMENT" ) &&
            !referenced_specials.count( special.id ) ) {
            debugmsg( "overmap_special %s has PLANNED_PLACEMENT flag but no overmap_landmark references it",
                      special.id.str() );
        }
    }
}

static region_settings_id get_region_at( const overmap_global_state &state,
        dimension_region_layout_generator &layout_generator,
        const point_abs_om &pt )
{
    tripoint_abs_om om( pt, 0 );
    const auto it = state.placed_regions.find( om );
    if( it != state.placed_regions.end() ) {
        return it->second;
    }
    return layout_generator.get_overmap_region( om );
}

void dimension_world::plan_dimension_landmarks( overmap_global_state &state,
        dimension_region_layout_generator &layout_generator,
        unsigned int world_seed ) const
{
    const std::vector<overmap_landmark_id> &landmark_ids = landmarks;
    if( landmark_ids.empty() ) {
        return;
    }

    std::size_t seed = world_seed;
    cata::hash_combine( seed, id.str() );
    // NOLINTNEXTLINE(cata-determinism)
    cata_default_random_engine rng(
        static_cast<cata_default_random_engine::result_type>( seed ) );

    struct landmark_candidates {
        const overmap_landmark *lm;
        std::vector<point_abs_om> candidates;
    };

    std::vector<landmark_candidates> entries;
    entries.reserve( landmark_ids.size() );

    for( const overmap_landmark_id &lm_id : landmark_ids ) {
        if( !lm_id.is_valid() ) {
            debugmsg( "Dimension %s references invalid overmap_landmark %s",
                      id.str(), lm_id.str() );
            continue;
        }
        const overmap_landmark &lm = *lm_id;

        std::vector<point_abs_om> pts = collect_candidate_overmaps( lm );

        if( !lm.allowed_regions.empty() ) {
            std::vector<point_abs_om> matching;
            for( const point_abs_om &pt : pts ) {
                if( lm.allowed_regions.count( get_region_at( state, layout_generator, pt ) ) > 0 ) {
                    matching.push_back( pt );
                }
            }
            pts = std::move( matching );
        }

        entries.push_back( landmark_candidates{ &lm, std::move( pts ) } );
    }

    // tie-break by exclusivity, overmap overrides then ID.
    std::sort( entries.begin(), entries.end(),
    []( const landmark_candidates & lhs, const landmark_candidates & rhs ) {
        return std::make_tuple( lhs.candidates.size(), !lhs.lm->exclusive_overmap,
                                !lhs.lm->has_overmap_overrides(), lhs.lm->id ) <
               std::make_tuple( rhs.candidates.size(), !rhs.lm->exclusive_overmap,
                                !rhs.lm->has_overmap_overrides(), rhs.lm->id );
    } );

    std::unordered_map<point_abs_om, const overmap_landmark *> occupied_by;
    std::unordered_set<point_abs_om> exclusive_occupied;

    //so worst-case scenario is capped at 64 x 900 =~ 57k noise evaluations per landmark. Could be higher but worst case cost rises exponentially.
    constexpr size_t max_water_samples =
        64;

    for( const landmark_candidates &entry : entries ) {
        const overmap_landmark &lm = *entry.lm;

        std::vector<point_abs_om> available;
        available.reserve( entry.candidates.size() );
        for( const point_abs_om &pt : entry.candidates ) {
            const auto occ_it = occupied_by.find( pt );
            if( occ_it != occupied_by.end() ) {
                if( lm.exclusive_overmap || exclusive_occupied.count( pt ) > 0 ||
                    !occ_it->second->compatible_overmap_overrides( lm ) ) {
                    continue;
                }
            }
            available.push_back( pt );
        }

        if( available.empty() ) {
            debugmsg( "No valid candidate overmaps for landmark %s in dimension %s",
                      lm.id.str(), id.str() );
            continue;
        }

        std::shuffle( available.begin(), available.end(), rng );

        const size_t sample_limit = std::min( available.size(), max_water_samples );
        point_abs_om chosen_loc = available.front();
        float best_water = std::numeric_limits<float>::infinity();

        for( size_t i = 0; i < sample_limit; ++i ) {
            const point_abs_om &poi = available[i];
            const region_settings_id effective_region = get_region_at( state, layout_generator, poi );

            if( !effective_region.is_valid() ) {
                debugmsg( "Invalid region_settings %s while planning landmark %s",
                          effective_region.str(), lm.id.str() );
                continue;
            }
            const float water_fraction = overmap::estimate_water_fraction( poi, *effective_region,
                                         world_seed );
            if( water_fraction < best_water ) {
                best_water = water_fraction;
                chosen_loc = poi;
            }
            if( water_fraction <= lm.max_water_fraction ) {
                break;
            }
        }

        planned_landmark planned;
        planned.id = lm.id;
        planned.special = lm.special_id;
        planned.location = chosen_loc;
        planned.status = planned_landmark_status::PLANNED;
        state.planned_landmarks.emplace( lm.id, planned );

        occupied_by.emplace( chosen_loc, &lm );
        if( lm.exclusive_overmap ) {
            exclusive_occupied.insert( chosen_loc );
        }
    }
}
