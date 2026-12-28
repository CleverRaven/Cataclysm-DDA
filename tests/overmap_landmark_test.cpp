#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "avatar.h"
#include "cata_catch.h"
#include "cata_scope_helpers.h"
#include "character.h"
#include "city.h"
#include "coordinates.h"
#include "cuboid_rectangle.h"
#include "debug.h"
#include "dialogue.h"
#include "dialogue_helpers.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "json.h"
#include "json_loader.h"
#include "line.h"
#include "map_scale_constants.h"
#include "mission.h"
#include "omdata.h"
#include "overmap.h"
#include "overmap_worldgen.h"
#include "overmapbuffer.h"
#include "point.h"
#include "regional_settings.h"
#include "rng.h"
#include "talker.h"
#include "type_id.h"

static const dimension_id dimension_world_test_dim( "test_dim" );

static const overmap_landmark_id overmap_landmark_test_landmark_biome_override(
    "test_landmark_biome_override" );
static const overmap_landmark_id overmap_landmark_test_landmark_det_a( "test_landmark_det_a" );
static const overmap_landmark_id overmap_landmark_test_landmark_det_b( "test_landmark_det_b" );
static const overmap_landmark_id overmap_landmark_test_landmark_excl_a( "test_landmark_excl_a" );
static const overmap_landmark_id overmap_landmark_test_landmark_excl_b( "test_landmark_excl_b" );
static const overmap_landmark_id overmap_landmark_test_landmark_excl_radius(
    "test_landmark_excl_radius" );
static const overmap_landmark_id overmap_landmark_test_landmark_hole( "test_landmark_hole" );
static const overmap_landmark_id overmap_landmark_test_landmark_huge( "test_landmark_huge" );
static const overmap_landmark_id overmap_landmark_test_landmark_huge_rescue(
    "test_landmark_huge_rescue" );
static const overmap_landmark_id overmap_landmark_test_landmark_mutable( "test_landmark_mutable" );
static const overmap_landmark_id overmap_landmark_test_landmark_no_cities(
    "test_landmark_no_cities" );
static const overmap_landmark_id overmap_landmark_test_landmark_noreg( "test_landmark_noreg" );
static const overmap_landmark_id overmap_landmark_test_landmark_ocean( "test_landmark_ocean" );
static const overmap_landmark_id overmap_landmark_test_landmark_region_filter(
    "test_landmark_region_filter" );
static const overmap_landmark_id overmap_landmark_test_landmark_share_a( "test_landmark_share_a" );
static const overmap_landmark_id overmap_landmark_test_landmark_share_b( "test_landmark_share_b" );
static const overmap_landmark_id overmap_landmark_test_landmark_water_fallback(
    "test_landmark_water_fallback" );
static const overmap_landmark_id overmap_landmark_test_landmark_water_partial(
    "test_landmark_water_partial" );
static const overmap_landmark_id overmap_landmark_test_landmark_withreg( "test_landmark_withreg" );
static const overmap_landmark_id overmap_landmark_test_nonexistent_landmark(
    "test_nonexistent_landmark" );

static const overmap_special_id overmap_special_test_city_capped_planned_special(
    "test_city_capped_planned_special" );
static const overmap_special_id overmap_special_test_excl_allowed_special(
    "test_excl_allowed_special" );
static const overmap_special_id overmap_special_test_excl_blocked_special(
    "test_excl_blocked_special" );
static const overmap_special_id overmap_special_test_huge_planned_special(
    "test_huge_planned_special" );
static const overmap_special_id overmap_special_test_mutable_planned_special(
    "test_mutable_planned_special" );
static const overmap_special_id overmap_special_test_ocean_planned_special(
    "test_ocean_planned_special" );
static const overmap_special_id overmap_special_test_planned_special( "test_planned_special" );
static const overmap_special_id overmap_special_test_repeatable_planned_special(
    "test_repeatable_planned_special" );

static const region_settings_id region_settings_default( "default" );
static const region_settings_id region_settings_test_region_default_ocean(
    "test_region_default_ocean" );
static const region_settings_id region_settings_test_region_lakes_inverted(
    "test_region_lakes_inverted" );
static const region_settings_id region_settings_test_region_lakes_only(
    "test_region_lakes_only" );
static const region_settings_id region_settings_test_region_megacity( "test_region_megacity" );
static const region_settings_id region_settings_test_region_ocean_disabled(
    "test_region_ocean_disabled" );
static const region_settings_id region_settings_test_region_ocean_only(
    "test_region_ocean_only" );
static const region_settings_id region_settings_test_region_ocean_south(
    "test_region_ocean_south" );
static const region_settings_id region_settings_test_region_ravines( "test_region_ravines" );
static const region_settings_id region_settings_test_region_waterless( "test_region_waterless" );

namespace
{

// Arbitrary fixed world seed for tests whose outcome is constrained to one slot.
constexpr unsigned int test_seed = 42u;

class stub_region_layout_generator : public dimension_region_layout_generator
{
    public:
        explicit stub_region_layout_generator(
            const region_settings_id &region,
            std::unordered_map<tripoint_abs_om, region_settings_id> overrides = {} )
            : default_region( region )
            , region_overrides( std::move( overrides ) ) {
        }

        region_settings_id get_overmap_region( const tripoint_abs_om &om ) override {
            const auto it = region_overrides.find( om );
            return it != region_overrides.end() ? it->second : default_region;
        }
        bool is_static_generation() const override {
            return false;
        }
        void deserialize( const JsonObject & ) override {}

    private:
        region_settings_id default_region;
        std::unordered_map<tripoint_abs_om, region_settings_id> region_overrides;
};

template<typename T>
void round_trip_json( const T &src, T &dst )
{
    std::stringstream os;
    JsonOut jsout( os );
    src.serialize( jsout );
    const JsonValue jv = json_loader::from_string( os.str() );
    dst.deserialize( jv.get_object() );
}

// Build an in-memory dimension with the given landmarks without touching global data.
dimension_world make_test_dimension( const std::vector<overmap_landmark_id> &landmark_ids )
{
    std::stringstream os;
    JsonOut jsout( os );
    jsout.start_object();
    jsout.member( "region_layout", "default" );
    jsout.member( "landmarks", landmark_ids );
    jsout.end_object();

    dimension_world dim;
    dim.id = dimension_world_test_dim;
    const JsonValue jv = json_loader::from_string( os.str() );
    dim.load( jv.get_object(), "overmap_landmark_test" );
    return dim;
}


overmap_special copy_special_with_max_occurrences( const overmap_special_id &id, int max_occ )
{
    overmap_special copy = *id;
    copy.was_loaded = true;
    const JsonValue jv = json_loader::from_string(
                             R"({ "type": "overmap_special", "occurrences": [ 0, )" +
                             std::to_string( max_occ ) + " ] }" );
    copy.load( jv.get_object(), "overmap_landmark_test" );
    return copy;
}

// Pick an unsaved southern land overmap (avoid 0,0 saves, eastern ocean, NW forest).
// Done because of a need for cities.
point_abs_om find_unused_land_om()
{
    for( int offset = 20; offset < 200; ++offset ) {
        const point_abs_om candidate( -5, offset );
        if( !overmap_buffer.has( candidate ) ) {
            overmap_buffer.clear();
            return candidate;
        }
    }
    FAIL( "Could not find an unused land overmap coordinate" );
    return point_abs_om( -5, 20 );
}

int count_special_tiles( const overmap &om, const overmap_special_id &sp_id )
{
    int count = 0;
    for( int x = 0; x < OMAPX; ++x ) {
        for( int y = 0; y < OMAPY; ++y ) {
            if( om.check_overmap_special_type( sp_id, tripoint_om_omt( x, y, 0 ) ) ) {
                ++count;
            }
        }
    }
    return count;
}

std::optional<std::pair<point_abs_om, float>> find_om_in_water_range(
            const inclusive_rectangle<point_abs_om> &area,
            const region_settings &reg, unsigned int world_seed,
            float min_est, float max_est )
{
    overmap_buffer.clear();
    for( int y = area.p_min.y(); y <= area.p_max.y(); ++y ) {
        for( int x = area.p_min.x(); x <= area.p_max.x(); ++x ) {
            const point_abs_om cand( x, y );
            if( overmap_buffer.has( cand ) ) {
                continue;
            }
            const float est = overmap::estimate_water_fraction( cand, reg, world_seed );
            if( est >= min_est && est <= max_est ) {
                return std::make_pair( cand, est );
            }
        }
    }
    return std::nullopt;
}

void add_planned_landmark( const overmap_landmark_id &lm_id, const overmap_special_id &sp_id,
                           const point_abs_om &loc,
                           planned_landmark_status status = planned_landmark_status::PLANNED )
{
    overmap_buffer.global_state.planned_landmarks.emplace(
        lm_id,
        planned_landmark{ lm_id, sp_id, loc, status } );
}

const overmap &generate_custom_om_with_landmark(
    const point_abs_om &target_om,
    const overmap_landmark_id &lm_id,
    const overmap_special_id &sp_id,
    const std::optional<region_settings_id> &reg_id = std::nullopt )
{
    overmap_buffer.clear();
    overmap_buffer.global_state.landmarks_planned = true;
    if( reg_id ) {
        overmap_buffer.global_state.placed_regions.insert_or_assign(
            tripoint_abs_om( target_om, 0 ), *reg_id );
    }
    add_planned_landmark( lm_id, sp_id, target_om );
    overmap_special_batch empty_batch( target_om );
    overmap_buffer.create_custom_overmap( target_om, empty_batch );
    const overmap *om = overmap_buffer.get_existing( target_om );
    REQUIRE( om != nullptr );
    return *om;
}

mission_target_params parse_mission_target( std::string json )
{
    const JsonValue jv = json_loader::from_string( std::move( json ) );
    return mission_util::parse_mission_om_target( jv.get_object() );
}

planned_landmark_status landmark_status( const overmap_landmark_id &id )
{
    const planned_landmark *lm = overmap_buffer.get_planned_landmark( id );
    REQUIRE( lm != nullptr );
    return lm->status;
}

} // namespace

TEST_CASE( "overmap_landmark_load_normalizes_rectangles", "[overmap][landmark]" )
{
    const JsonValue jv_defaults = json_loader::from_string( R"({
        "overmap_special_id": "test_planned_special",
        "allowed_areas": [ { "min": [ 0, 0 ], "max": [ 0, 0 ] } ]
    })" );
    overmap_landmark lm_defaults;
    lm_defaults.load( jv_defaults.get_object(), "overmap_landmark_test" );
    CHECK( lm_defaults.allowed_regions.empty() );
    CHECK( lm_defaults.max_water_fraction == Approx( 0.5f ) );
    CHECK( lm_defaults.exclusive_overmap );
    CHECK( lm_defaults.max_placement_attempts == 10 );
    CHECK_FALSE( lm_defaults.city_size_range.has_value() );
    CHECK_FALSE( lm_defaults.city_spacing.has_value() );
    CHECK( lm_defaults.special_whitelist.empty() );
    CHECK_FALSE( lm_defaults.exclusion_zone.has_value() );

    const JsonValue jv = json_loader::from_string( R"({
        "overmap_special_id": "test_planned_special",
        "allowed_regions": [ "default" ],
        "allowed_areas": [ { "min": [ 3, 4 ], "max": [ 1, 2 ] } ],
        "excluded_areas": [ { "min": [ 2, 3 ], "max": [ 1, 2 ] } ],
        "max_water_fraction": 0.25,
        "exclusive_overmap": false,
        "max_placement_attempts": 7,
        "city_size_range": [ 2, 6 ],
        "city_spacing": 5,
        "special_whitelist": [ "test_excl_allowed_special" ],
        "exclusion_zone": {
            "radius": 20,
            "flags": [ "TEST_EXCL_RADIUS_FLAG" ],
            "specials": [ "test_excl_blocked_special" ]
        }
    })" );
    overmap_landmark lm;
    lm.load( jv.get_object(), "overmap_landmark_test" );

    CHECK( lm.allowed_regions.count( region_settings_default ) == 1 );
    REQUIRE( lm.allowed_areas.size() == 1 );
    CHECK( lm.allowed_areas.front() ==
           inclusive_rectangle<point_abs_om>( point_abs_om( 1, 2 ), point_abs_om( 3, 4 ) ) );
    REQUIRE( lm.excluded_areas.size() == 1 );
    CHECK( lm.excluded_areas.front() ==
           inclusive_rectangle<point_abs_om>( point_abs_om( 1, 2 ), point_abs_om( 2, 3 ) ) );
    CHECK( lm.max_water_fraction == Approx( 0.25f ) );
    CHECK_FALSE( lm.exclusive_overmap );
    CHECK( lm.max_placement_attempts == 7 );
    REQUIRE( lm.city_size_range.has_value() );
    CHECK( *lm.city_size_range == std::make_pair( 2, 6 ) );
    REQUIRE( lm.city_spacing.has_value() );
    CHECK( *lm.city_spacing == 5 );
    CHECK( lm.special_whitelist.count( overmap_special_test_excl_allowed_special ) == 1 );
    REQUIRE( lm.exclusion_zone.has_value() );
    CHECK( lm.exclusion_zone->radius == 20 );
    CHECK( lm.exclusion_zone->flags.count( "TEST_EXCL_RADIUS_FLAG" ) == 1 );
    CHECK( lm.exclusion_zone->specials.count( overmap_special_test_excl_blocked_special ) == 1 );

    const JsonValue jv_disjoint = json_loader::from_string( R"({
        "overmap_special_id": "test_planned_special",
        "allowed_areas": [ { "min": [ 0, 0 ], "max": [ 1, 1 ] } ],
        "excluded_areas": [ { "min": [ 5, 5 ], "max": [ 6, 6 ] } ]
    })" );
    overmap_landmark lm_disjoint;
    lm_disjoint.load( jv_disjoint.get_object(), "overmap_landmark_test" );
    const std::string disjoint_dmsg = capture_debugmsg_during( [&]() {
        lm_disjoint.check();
    } );
    CHECK( disjoint_dmsg.find( "does not overlap any allowed_areas" ) != std::string::npos );

    const JsonValue jv_no_cities_req = json_loader::from_string( R"({
        "overmap_special_id": "test_huge_planned_special",
        "city_size_range": [ 0, 0 ],
        "allowed_areas": [ { "min": [ 0, 0 ], "max": [ 0, 0 ] } ]
    })" );
    overmap_landmark lm_no_cities_req;
    lm_no_cities_req.load( jv_no_cities_req.get_object(), "overmap_landmark_test" );
    const std::string no_cities_dmsg = capture_debugmsg_during( [&]() {
        lm_no_cities_req.check();
    } );
    CHECK( no_cities_dmsg.find( "disables cities" ) != std::string::npos );

    const JsonValue jv_city_mismatch = json_loader::from_string( R"({
        "overmap_special_id": "test_city_capped_planned_special",
        "city_size_range": [ 20, 30 ],
        "allowed_areas": [ { "min": [ 0, 0 ], "max": [ 0, 0 ] } ]
    })" );
    overmap_landmark lm_city_mismatch;
    lm_city_mismatch.load( jv_city_mismatch.get_object(), "overmap_landmark_test" );
    const std::string city_mismatch_dmsg = capture_debugmsg_during( [&]() {
        lm_city_mismatch.check();
    } );
    CHECK( city_mismatch_dmsg.find( "does not overlap" ) != std::string::npos );
}

TEST_CASE( "plan_dimension_landmarks_is_deterministic", "[overmap][landmark]" )
{
    const dimension_world dim = make_test_dimension(
    { overmap_landmark_test_landmark_det_a, overmap_landmark_test_landmark_det_b } );
    stub_region_layout_generator layout( region_settings_default );

    constexpr unsigned int seed = 133742u;
    overmap_global_state state_first;
    // NOLINTNEXTLINE(cata-determinism)
    const cata_default_random_engine rng_before = rng_get_engine();
    dim.plan_dimension_landmarks( state_first, layout, seed );
    const bool rng_unchanged = rng_get_engine() == rng_before;
    CHECK( rng_unchanged );

    // Advance the global RNG to verify planning uses its own seeded RNG, not the global one.
    rng_get_engine().discard( 17 );
    overmap_global_state state_second;
    dim.plan_dimension_landmarks( state_second, layout, seed );

    REQUIRE( state_first.planned_landmarks.size() == 2 );
    REQUIRE( state_second.planned_landmarks.size() == 2 );
    for( const auto &entry : state_first.planned_landmarks ) {
        CAPTURE( entry.first );
        const planned_landmark &second_lm = state_second.planned_landmarks.at( entry.first );
        CHECK( second_lm.location == entry.second.location );
        CHECK( second_lm.status == planned_landmark_status::PLANNED );
    }

    bool saw_different_location = false;
    const point_abs_om baseline =
        state_first.planned_landmarks.at( overmap_landmark_test_landmark_det_a ).location;
    for( unsigned int alt_seed = seed + 1; alt_seed <= seed + 16; ++alt_seed ) {
        overmap_global_state alt_state;
        dim.plan_dimension_landmarks( alt_state, layout, alt_seed );
        if( alt_state.planned_landmarks.at( overmap_landmark_test_landmark_det_a ).location !=
            baseline ) {
            saw_different_location = true;
            break;
        }
    }
    CHECK( saw_different_location );
}

TEST_CASE( "plan_dimension_landmarks_enforces_constraints", "[overmap][landmark]" )
{
    stub_region_layout_generator layout( region_settings_default );

    SECTION( "excluded_areas and exclusive_overmap" ) {
        overmap_global_state hole_state;
        make_test_dimension( { overmap_landmark_test_landmark_hole } )
        .plan_dimension_landmarks( hole_state, layout, test_seed );
        CHECK( hole_state.planned_landmarks.at( overmap_landmark_test_landmark_hole ).location ==
               point_abs_om( 1, 1 ) );

        overmap_global_state excl_state;
        make_test_dimension(
        { overmap_landmark_test_landmark_excl_a, overmap_landmark_test_landmark_excl_b } )
        .plan_dimension_landmarks( excl_state, layout, test_seed );
        CHECK( excl_state.planned_landmarks.at( overmap_landmark_test_landmark_excl_a ).location ==
               point_abs_om( 0, 0 ) );
        CHECK( excl_state.planned_landmarks.at( overmap_landmark_test_landmark_excl_b ).location ==
               point_abs_om( 1, 0 ) );
    }

    SECTION( "city override sharing and conflict avoidance" ) {
        // share_a and share_b share city_size_range [2, 2] (differing city_spacing is allowed).
        overmap_global_state share_state;
        make_test_dimension(
        { overmap_landmark_test_landmark_share_a, overmap_landmark_test_landmark_share_b } )
        .plan_dimension_landmarks( share_state, layout, test_seed );
        CHECK( share_state.planned_landmarks.at( overmap_landmark_test_landmark_share_a ).location ==
               point_abs_om( 2, 2 ) );
        CHECK( share_state.planned_landmarks.at( overmap_landmark_test_landmark_share_b ).location ==
               point_abs_om( 2, 2 ) );
        CHECK( share_state.placed_regions.empty() );

        // noreg (no city_size_range) conflicts with withreg (city_size_range [2, 2]).
        overmap_global_state conflict_state;
        make_test_dimension(
        { overmap_landmark_test_landmark_noreg, overmap_landmark_test_landmark_withreg } )
        .plan_dimension_landmarks( conflict_state, layout, test_seed );
        CHECK( conflict_state.planned_landmarks.at( overmap_landmark_test_landmark_noreg ).location ==
               point_abs_om( 0, 0 ) );
        CHECK( conflict_state.planned_landmarks.at( overmap_landmark_test_landmark_withreg ).location ==
               point_abs_om( 1, 0 ) );
        CHECK( conflict_state.placed_regions.empty() );

    }

    SECTION( "water fraction filtering and driest fallback" ) {
        const region_settings &ocean_reg = region_settings_test_region_default_ocean.obj();
        stub_region_layout_generator ocean_layout( region_settings_test_region_default_ocean );
        const dimension_world partial_dim =
            make_test_dimension( { overmap_landmark_test_landmark_water_partial } );
        bool saw_nonzero_accepted = false;
        bool saw_partial_rejected = false;
        for( unsigned int seed = 1u; seed <= 8u; ++seed ) {
            CAPTURE( seed );
            for( int y = 0; y <= 9 && !saw_partial_rejected; ++y ) {
                for( int x = 10; x <= 12; ++x ) {
                    const float est =
                        overmap::estimate_water_fraction( point_abs_om( x, y ), ocean_reg, seed );
                    if( est > 0.2f && est < 0.95f ) {
                        saw_partial_rejected = true;
                        break;
                    }
                }
            }
            overmap_global_state state;
            partial_dim.plan_dimension_landmarks( state, ocean_layout, seed );
            const point_abs_om chosen =
                state.planned_landmarks.at( overmap_landmark_test_landmark_water_partial ).location;
            const float chosen_water = overmap::estimate_water_fraction( chosen, ocean_reg, seed );
            CAPTURE( chosen, chosen_water );
            CHECK( chosen_water <= 0.2f );
            if( chosen_water > 0.0f ) {
                saw_nonzero_accepted = true;
            }
        }
        CHECK( saw_nonzero_accepted );
        CHECK( saw_partial_rejected );

        // When all candidates exceed max_water_fraction, planning falls back to the driest one.
        const dimension_world fallback_dim =
            make_test_dimension( { overmap_landmark_test_landmark_water_fallback } );
        const std::vector<point_abs_om> candidates = {
            point_abs_om( 12, 0 ), point_abs_om( 12, 5 ), point_abs_om( 13, 0 )
        };
        for( unsigned int seed = 1u; seed <= 8u; ++seed ) {
            CAPTURE( seed );
            overmap_global_state state;
            fallback_dim.plan_dimension_landmarks( state, ocean_layout, seed );
            const point_abs_om chosen =
                state.planned_landmarks.at( overmap_landmark_test_landmark_water_fallback ).location;
            const float chosen_water = overmap::estimate_water_fraction( chosen, ocean_reg, seed );
            CAPTURE( chosen, chosen_water );
            CHECK( chosen_water > 0.15f );
            CHECK( chosen_water < 1.0f );
            for( const point_abs_om &cand : candidates ) {
                CHECK( chosen_water <= overmap::estimate_water_fraction( cand, ocean_reg, seed ) );
            }
        }

        // If a wilderness landmark falls back onto a 100% ocean overmap, placement fails cleanly.
        on_out_of_scope cleanup( []() {
            overmap_buffer.clear();
        } );
        const std::optional<std::pair<point_abs_om, float>> deep_ocean = find_om_in_water_range(
        { point_abs_om( 16, 20 ), point_abs_om( 20, 30 ) }, ocean_reg, g->get_seed(), 1.0f, 1.0f );
        REQUIRE( deep_ocean.has_value() );
        generate_custom_om_with_landmark( deep_ocean->first,
                                          overmap_landmark_test_landmark_water_fallback,
                                          overmap_special_test_planned_special,
                                          region_settings_test_region_default_ocean );
        CHECK( landmark_status( overmap_landmark_test_landmark_water_fallback ) ==
               planned_landmark_status::FAILED );
        CHECK_FALSE( overmap_buffer.contains_unique_special(
                         overmap_special_test_planned_special ) );
    }

    SECTION( "allowed_regions filters candidates by layout region" ) {
        stub_region_layout_generator multi_layout(
            region_settings_default,
        { { tripoint_abs_om( 1, 0, 0 ), region_settings_test_region_waterless } } );
        const dimension_world filter_dim =
            make_test_dimension( { overmap_landmark_test_landmark_region_filter } );

        overmap_global_state state;
        filter_dim.plan_dimension_landmarks( state, multi_layout, test_seed );
        CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_region_filter ).location ==
               point_abs_om( 1, 0 ) );
        CHECK( state.placed_regions.empty() );

        overmap_global_state mismatch_state;
        const std::string dmsg = capture_debugmsg_during( [&]() {
            filter_dim.plan_dimension_landmarks( mismatch_state, layout, test_seed );
        } );
        CHECK( dmsg.find( "No valid candidate overmaps" ) != std::string::npos );
        CHECK( mismatch_state.planned_landmarks.empty() );
    }
}

TEST_CASE( "estimate_water_fraction_is_deterministic_and_bounded", "[overmap][landmark]" )
{
    const region_settings &ocean_reg = region_settings_test_region_default_ocean.obj();

    SECTION( "determinism and region toggles" ) {
        constexpr unsigned int seed = 98765u;
        const region_settings &lakes_only = region_settings_test_region_lakes_only.obj();
        const region_settings &ocean_only = region_settings_test_region_ocean_only.obj();
        const region_settings &lakes_inverted = region_settings_test_region_lakes_inverted.obj();
        const region_settings &ocean_south = region_settings_test_region_ocean_south.obj();
        const region_settings &ocean_disabled = region_settings_test_region_ocean_disabled.obj();

        // NOLINTNEXTLINE(cata-determinism)
        const cata_default_random_engine rng_before = rng_get_engine();
        const float w_origin =
            overmap::estimate_water_fraction( point_abs_om( 0, 0 ), ocean_reg, seed );
        const bool rng_unchanged = rng_get_engine() == rng_before;
        CHECK( rng_unchanged );
        CHECK( w_origin >= 0.0f );
        CHECK( w_origin <= 1.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( 0, 0 ), ocean_reg, seed ) ==
               w_origin );

        const point_abs_om coast_probe( 11, 20 );
        const float coast_base = overmap::estimate_water_fraction( coast_probe, ocean_reg, seed );
        bool saw_seed_change = false;
        for( unsigned int alt_seed = seed + 1; alt_seed <= seed + 16; ++alt_seed ) {
            if( overmap::estimate_water_fraction( coast_probe, ocean_reg, alt_seed ) !=
                coast_base ) {
                saw_seed_change = true;
                break;
            }
        }
        CHECK( saw_seed_change );

        float w_waterless = -1.0f;
        const std::string dmsg = capture_debugmsg_during( [&]() {
            w_waterless = overmap::estimate_water_fraction(
                              point_abs_om( 25, 0 ), region_settings_test_region_waterless.obj(), seed );
        } );
        CHECK( dmsg.empty() );
        CHECK( w_waterless == 0.0f );

        // Ocean only is 0 just inside every ocean_start and 1 beyond
        CHECK( overmap::estimate_water_fraction( point_abs_om( 9, 0 ), ocean_only, seed ) == 0.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( 0, -499 ), ocean_only, seed ) == 0.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( -999, 0 ), ocean_only, seed ) == 0.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( 0, 1000 ), ocean_only, seed ) == 0.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( 14, 0 ), ocean_only, seed ) == 1.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( 0, -505 ), ocean_only, seed ) == 1.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( -1005, 0 ), ocean_only, seed ) == 1.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( 0, 4 ), ocean_south, seed ) == 0.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( 0, 9 ), ocean_south, seed ) == 1.0f );
        CHECK( overmap::estimate_water_fraction( point_abs_om( 25, 0 ), ocean_disabled, seed ) == 0.0f );

        // Archipelagos New England (why not?). Inverts lake noise so world is 95% water.
        for( const point_abs_om &pt : std::vector<point_abs_om> {
        point_abs_om( 0, 0 ), point_abs_om( -5, -5 ), point_abs_om( 25, 0 )
        } ) {
            const float normal = overmap::estimate_water_fraction( pt, lakes_only, seed );
            const float inverted = overmap::estimate_water_fraction( pt, lakes_inverted, seed );
            CHECK( normal + inverted == Approx( 1.0f ) );
        }
    }

    SECTION( "accuracy across water fractions" ) {
        on_out_of_scope cleanup( []() {
            overmap_buffer.clear();
        } );

        struct water_case {
            const char *label;
            region_settings_id reg_id;
            inclusive_rectangle<point_abs_om> area;
            float min_est;
            float max_est;
        };
        // Derived from gradient math in ocean_gradient_at().
        // test_ocean_default pins noise_threshold_ocean: 0.25 and ocean starts
        // at east: 10, north: 500, west: 1000.
        const std::vector<water_case> cases = {
            { "inland dry", region_settings_test_region_default_ocean, { point_abs_om( -15, 20 ), point_abs_om( 8, 40 ) }, 0.0f, 0.02f },
            { "inland lake", region_settings_test_region_default_ocean, { point_abs_om( -15, 20 ), point_abs_om( 8, 40 ) }, 0.05f, 0.95f },
            { "coastal ~20%", region_settings_test_region_default_ocean, { point_abs_om( 10, 20 ), point_abs_om( 13, 80 ) }, 0.15f, 0.25f },
            { "coastal ~50%", region_settings_test_region_default_ocean, { point_abs_om( 10, 20 ), point_abs_om( 13, 80 ) }, 0.45f, 0.55f },
            { "coastal ~80%", region_settings_test_region_default_ocean, { point_abs_om( 10, 20 ), point_abs_om( 13, 80 ) }, 0.75f, 0.85f },
            { "deep ocean", region_settings_test_region_default_ocean, { point_abs_om( 14, 20 ), point_abs_om( 20, 30 ) }, 0.98f, 1.0f },
            { "north coast", region_settings_test_region_default_ocean, { point_abs_om( -20, -503 ), point_abs_om( 40, -500 ) }, 0.20f, 0.80f },
            { "west coast", region_settings_test_region_default_ocean, { point_abs_om( -1003, -20 ), point_abs_om( -1000, 40 ) }, 0.20f, 0.80f },
            { "south coast", region_settings_test_region_ocean_south, { point_abs_om( -20, 5 ), point_abs_om( 40, 8 ) }, 0.20f, 0.80f },
            { "NE ocean corner", region_settings_test_region_default_ocean, { point_abs_om( 10, -502 ), point_abs_om( 12, -500 ) }, 0.10f, 0.95f },
            { "inverted lakes", region_settings_test_region_lakes_inverted, { point_abs_om( -15, 20 ), point_abs_om( 8, 40 ) }, 0.05f, 0.95f }
        };

        const unsigned int world_seed = g->get_seed();
        for( const water_case &c : cases ) {
            CAPTURE( c.label );
            const std::optional<std::pair<point_abs_om, float>> found =
                        find_om_in_water_range( c.area, c.reg_id.obj(), world_seed, c.min_est, c.max_est );
            REQUIRE( found.has_value() );

            overmap_buffer.clear();
            overmap_buffer.global_state.landmarks_planned = true;
            overmap_buffer.global_state.placed_regions.insert_or_assign(
                tripoint_abs_om( found->first, 0 ), c.reg_id );
            overmap_special_batch empty_batch( found->first );
            overmap_buffer.create_custom_overmap( found->first, empty_batch );
            const overmap *om = overmap_buffer.get_existing( found->first );
            REQUIRE( om != nullptr );

            int water_tiles = 0;
            for( int x = 0; x < OMAPX; ++x ) {
                for( int y = 0; y < OMAPY; ++y ) {
                    const oter_id t = om->ter( tripoint_om_omt( x, y, 0 ) );
                    if( t->is_lake() || t->is_lake_shore() || t->is_ocean() || t->is_ocean_shore() ) {
                        ++water_tiles;
                    }
                }
            }
            const float actual_water =
                static_cast<float>( water_tiles ) / static_cast<float>( OMAPX * OMAPY );
            CAPTURE( found->first, found->second, actual_water );
            CHECK( std::fabs( found->second - actual_water ) < 0.10f );
        }
    }
}

TEST_CASE( "planned_landmark_serialization_and_overmapbuffer_integration",
           "[overmap][landmark]" )
{
    SECTION( "serialization" ) {
        overmap_global_state original;
        original.landmarks_planned = true;
        original.planned_landmarks.emplace(
            overmap_landmark_test_landmark_det_a,
            planned_landmark{ overmap_landmark_test_landmark_det_a,
                              overmap_special_test_planned_special, point_abs_om( -3, 7 ),
                              planned_landmark_status::PLACED } );
        original.planned_landmarks.emplace(
            overmap_landmark_test_landmark_det_b,
            planned_landmark{ overmap_landmark_test_landmark_det_b,
                              overmap_special_test_planned_special, point_abs_om( 4, -2 ),
                              planned_landmark_status::SKIPPED } );

        overmap_global_state restored;
        round_trip_json( original, restored );

        CHECK( restored.landmarks_planned );
        REQUIRE( restored.planned_landmarks.size() == 2 );
        const planned_landmark &lm_a =
            restored.planned_landmarks.at( overmap_landmark_test_landmark_det_a );
        CHECK( lm_a.special == overmap_special_test_planned_special );
        CHECK( lm_a.location == point_abs_om( -3, 7 ) );
        CHECK( lm_a.status == planned_landmark_status::PLACED );
        const planned_landmark &lm_b =
            restored.planned_landmarks.at( overmap_landmark_test_landmark_det_b );
        CHECK( lm_b.location == point_abs_om( 4, -2 ) );
        CHECK( lm_b.status == planned_landmark_status::SKIPPED );

        const JsonValue legacy_jv = json_loader::from_string( "{}" );
        restored.deserialize( legacy_jv.get_object() );
        CHECK( restored.planned_landmarks.empty() );
        CHECK_FALSE( restored.landmarks_planned );
    }

    SECTION( "init_region_layout marks landmarks_planned and preserves existing plans" ) {
        on_out_of_scope cleanup( []() {
            overmap_buffer.clear();
        } );

        overmap_buffer.clear();
        CHECK_FALSE( overmap_buffer.global_state.landmarks_planned );

        overmap_buffer.init_region_layout();
        CHECK( overmap_buffer.global_state.landmarks_planned );

        add_planned_landmark( overmap_landmark_test_landmark_det_a,
                              overmap_special_test_planned_special, point_abs_om( -2, -2 ) );
        overmap_buffer.init_region_layout();
        const planned_landmark *kept =
            overmap_buffer.get_planned_landmark( overmap_landmark_test_landmark_det_a );
        REQUIRE( kept != nullptr );
        CHECK( kept->location == point_abs_om( -2, -2 ) );
    }

    SECTION( "overmap_buffer accessors and GLOBALLY_UNIQUE placement" ) {
        on_out_of_scope cleanup( []() {
            overmap_buffer.clear();
        } );

        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;

        const point_abs_om target_om( -5, -5 );
        add_planned_landmark( overmap_landmark_test_landmark_det_b,
                              overmap_special_test_planned_special, target_om );
        add_planned_landmark( overmap_landmark_test_landmark_det_a,
                              overmap_special_test_planned_special, target_om );

        CHECK( overmap_buffer.get_planned_landmark( overmap_landmark_test_nonexistent_landmark ) ==
               nullptr );
        const std::vector<const planned_landmark *> at_target =
            overmap_buffer.get_planned_landmarks_at( target_om );
        REQUIRE( at_target.size() == 2 );
        CHECK( at_target[0]->id == overmap_landmark_test_landmark_det_a );
        CHECK( at_target[1]->id == overmap_landmark_test_landmark_det_b );

        // Generating target_om places det_a without touching unique_special_decks,
        // and marks det_b SKIPPED because test_planned_special is GLOBALLY_UNIQUE.
        overmap_buffer.get( target_om );

        CHECK( landmark_status( overmap_landmark_test_landmark_det_a ) ==
               planned_landmark_status::PLACED );
        CHECK( landmark_status( overmap_landmark_test_landmark_det_b ) ==
               planned_landmark_status::SKIPPED );
        CHECK( overmap_buffer.contains_unique_special( overmap_special_test_planned_special ) );
        CHECK( overmap_buffer.global_state.unique_special_decks.count(
                   overmap_special_test_planned_special ) == 0 );
    }
}

TEST_CASE( "landmark_overmap_overrides_preserve_region", "[overmap][landmark][region]" )
{
    on_out_of_scope cleanup( []() {
        overmap_buffer.clear();
    } );

    SECTION( "allowed_regions with city and whitelist overrides preserves biome" ) {
        const Region_map biome_strip = {
            { tripoint_abs_om( 0, 45, 0 ), region_settings_default },
            { tripoint_abs_om( 1, 45, 0 ), region_settings_test_region_waterless },
            { tripoint_abs_om( 2, 45, 0 ), region_settings_test_region_waterless },
            { tripoint_abs_om( 3, 45, 0 ), region_settings_default }
        };
        stub_region_layout_generator layout( region_settings_default, biome_strip );

        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;
        overmap_buffer.global_state.placed_regions = biome_strip;

        make_test_dimension( { overmap_landmark_test_landmark_biome_override } )
        .plan_dimension_landmarks( overmap_buffer.global_state, layout, g->get_seed() );

        const planned_landmark *planned =
            overmap_buffer.get_planned_landmark( overmap_landmark_test_landmark_biome_override );
        REQUIRE( planned != nullptr );
        const point_abs_om chosen = planned->location;
        CHECK( ( chosen == point_abs_om( 1, 45 ) || chosen == point_abs_om( 2, 45 ) ) );
        CHECK( overmap_buffer.global_state.placed_regions == biome_strip );

        const point_abs_om sibling = chosen == point_abs_om( 1, 45 )
                                     ? point_abs_om( 2, 45 )
                                     : point_abs_om( 1, 45 );
        const overmap_special blocked_copy =
            copy_special_with_max_occurrences( overmap_special_test_excl_blocked_special, 5 );
        const overmap_special allowed_copy =
            copy_special_with_max_occurrences( overmap_special_test_excl_allowed_special, 3 );
        overmap_special_batch chosen_batch( chosen, { &blocked_copy, &allowed_copy } );
        overmap_buffer.create_custom_overmap( chosen, chosen_batch );
        overmap_special_batch empty_sibling( sibling );
        overmap_buffer.create_custom_overmap( sibling, empty_sibling );

        const overmap *chosen_om = overmap_buffer.get_existing( chosen );
        const overmap *sibling_om = overmap_buffer.get_existing( sibling );
        REQUIRE( chosen_om != nullptr );
        REQUIRE( sibling_om != nullptr );
        CHECK( chosen_om->get_settings().id == region_settings_test_region_waterless );
        CHECK( sibling_om->get_settings().id == region_settings_test_region_waterless );

        // Planned landmarks bypass special_whitelist; city_spacing: 4 + [2, 2] stay scoped to chosen.
        CHECK( count_special_tiles( *chosen_om, overmap_special_test_planned_special ) > 0 );
        CHECK( count_special_tiles( *chosen_om, overmap_special_test_excl_blocked_special ) == 0 );
        CHECK( count_special_tiles( *chosen_om, overmap_special_test_excl_allowed_special ) > 0 );
        REQUIRE_FALSE( chosen_om->cities.empty() );
        CHECK( chosen_om->cities.size() <= 10 );
        for( const city &c : chosen_om->cities ) {
            CHECK( c.size == 2 );
        }
        CHECK( sibling_om->cities.size() > 12 );
        CHECK( landmark_status( overmap_landmark_test_landmark_biome_override ) ==
               planned_landmark_status::PLACED );
    }

    SECTION( "city_size_range [0, 0] suppresses cities without changing region" ) {
        const point_abs_om target_om = find_unused_land_om();
        const overmap &om = generate_custom_om_with_landmark(
                                target_om, overmap_landmark_test_landmark_no_cities,
                                overmap_special_test_planned_special );
        CHECK( om.get_settings().id == region_settings_default );
        CHECK( om.cities.empty() );
        CHECK( landmark_status( overmap_landmark_test_landmark_no_cities ) ==
               planned_landmark_status::PLACED );
    }

    SECTION( "shared repeatable landmarks merge city_spacing via max" ) {
        const point_abs_om target_om = find_unused_land_om();
        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;
        // share_a (city_spacing: 2) sorts before share_b (city_spacing: 5); max(2, 5) = 5 -> 4..5 cities.
        add_planned_landmark( overmap_landmark_test_landmark_share_a,
                              overmap_special_test_repeatable_planned_special, target_om );
        add_planned_landmark( overmap_landmark_test_landmark_share_b,
                              overmap_special_test_repeatable_planned_special, target_om );

        overmap_special_batch empty_batch( target_om );
        overmap_buffer.create_custom_overmap( target_om, empty_batch );

        const overmap *om = overmap_buffer.get_existing( target_om );
        REQUIRE( om != nullptr );
        CHECK( om->get_settings().id == region_settings_default );
        REQUIRE_FALSE( om->cities.empty() );
        CHECK( om->cities.size() <= 5 );
        for( const city &c : om->cities ) {
            CHECK( c.size == 2 );
        }
        CHECK( landmark_status( overmap_landmark_test_landmark_share_a ) ==
               planned_landmark_status::PLACED );
        CHECK( landmark_status( overmap_landmark_test_landmark_share_b ) ==
               planned_landmark_status::PLACED );
        CHECK_FALSE( overmap_buffer.contains_unique_special(
                         overmap_special_test_repeatable_planned_special ) );
        CHECK( count_special_tiles( *om, overmap_special_test_repeatable_planned_special ) == 2 );
    }
}

TEST_CASE( "mission_util_om_landmark_lookup", "[overmap][landmark]" )
{
    on_out_of_scope cleanup( []() {
        overmap_buffer.clear();
    } );

    overmap_buffer.clear();
    overmap_buffer.global_state.landmarks_planned = true;

    dialogue d( get_talker_for( get_avatar() ), std::make_unique<talker>() );
    const point_abs_om player_om =
        project_to<coords::om>( get_player_character().pos_abs_omt().xy() );
    // Pin target_om to a waterless region so placement does not depend on default ocean bounds.
    const point_abs_om target_om = player_om + point_rel_om( -9, -9 );
    const point_abs_om mid_om = player_om + point_rel_om( -4, -4 );
    overmap_buffer.global_state.placed_regions.insert_or_assign(
        tripoint_abs_om( target_om, 0 ), region_settings_test_region_waterless );

    add_planned_landmark( overmap_landmark_test_landmark_det_a,
                          overmap_special_test_planned_special, target_om );

    SECTION( "invalid target combinations are rejected during parsing" ) {
        CHECK_THROWS_AS( parse_mission_target( R"({
            "om_landmark": "test_landmark_det_a",
            "om_special": "test_planned_special",
            "om_terrain": "test_planned_landmark_oter"
        })" ), JsonError );
        CHECK_THROWS_AS( parse_mission_target( R"({
            "om_special": "test_planned_special"
        })" ), JsonError );
    }

    SECTION( "empty om_terrain returns planned OM center without generating OM" ) {
        const mission_target_params params = parse_mission_target( R"({
            "om_landmark": "test_landmark_det_a",
            "z": 0
        })" );
        REQUIRE( params.overmap_landmark.has_value() );
        CHECK( params.overmap_landmark->evaluate( d ) == "test_landmark_det_a" );
        CHECK( mission_util::get_om_terrain_pos( params, d ) ==
               project_combine( target_om, tripoint_om_omt( OMAPX / 2, OMAPY / 2, 0 ) ) );
        CHECK_FALSE( overmap_buffer.has( target_om ) );
    }

    SECTION( "assign_mission_target generates only the planned OM, re-queries, and respects must_see" ) {
        mission_target_params params = parse_mission_target( R"({
            "om_landmark": "test_landmark_det_a",
            "om_terrain": "test_planned_landmark_oter",
            "z": 0
        })" );
        mission miss;
        params.mission_pointer = &miss;

        const std::optional<tripoint_abs_omt> result =
            mission_util::assign_mission_target( params, d );
        REQUIRE( result.has_value() );
        CHECK( miss.get_target() == *result );
        CHECK( project_to<coords::om>( result->xy() ) == target_om );
        CHECK( overmap_buffer.has( target_om ) );
        CHECK_FALSE( overmap_buffer.has( mid_om ) );
        CHECK( overmap_buffer.check_overmap_special_type_existing(
                   overmap_special_test_planned_special, *result ) );
        CHECK( landmark_status( overmap_landmark_test_landmark_det_a ) ==
               planned_landmark_status::PLACED );
        CHECK( mission_util::get_om_terrain_pos( params, d ) == *result );

        mission_target_params seen_params = parse_mission_target( R"({
            "om_landmark": "test_landmark_det_a",
            "om_terrain": "test_planned_landmark_oter",
            "must_see": true,
            "z": 0
        })" );
        mission seen_miss;
        seen_params.mission_pointer = &seen_miss;
        std::optional<tripoint_abs_omt> unseen_result;
        const std::string dmsg = capture_debugmsg_during( [&]() {
            unseen_result = mission_util::assign_mission_target( seen_params, d );
        } );
        CHECK( dmsg.empty() );
        CHECK_FALSE( unseen_result.has_value() );
    }

    SECTION( "SKIPPED, FAILED, and missing landmarks fall back without generating target OM" ) {
        overmap_buffer.get( target_om );
        REQUIRE( overmap_buffer.contains_unique_special( overmap_special_test_planned_special ) );

        // Keep skipped_om well outside target_om's 5x5 mandatory-special spillover area.
        const point_abs_om skipped_om = player_om + point_rel_om( -9, 9 );
        REQUIRE_FALSE( overmap_buffer.has( skipped_om ) );
        add_planned_landmark( overmap_landmark_test_landmark_det_b,
                              overmap_special_test_planned_special, skipped_om,
                              planned_landmark_status::SKIPPED );

        mission_target_params skipped_params = parse_mission_target( R"({
            "om_landmark": "test_landmark_det_b",
            "om_terrain": "test_planned_landmark_oter",
            "z": 0
        })" );
        mission miss;
        skipped_params.mission_pointer = &miss;
        const std::optional<tripoint_abs_omt> skipped_res =
            mission_util::assign_mission_target( skipped_params, d );
        REQUIRE( skipped_res.has_value() );
        CHECK( project_to<coords::om>( skipped_res->xy() ) == target_om );
        CHECK_FALSE( overmap_buffer.has( skipped_om ) );

        const point_abs_om failed_om = player_om + point_rel_om( -9, 0 );
        overmap_buffer.global_state.planned_landmarks.at( overmap_landmark_test_landmark_det_b ) =
            planned_landmark{ overmap_landmark_test_landmark_det_b,
                              overmap_special_test_planned_special, failed_om,
                              planned_landmark_status::FAILED };
        const mission_target_params failed_params = parse_mission_target( R"({
            "om_landmark": "test_landmark_det_b",
            "om_terrain": "field",
            "z": 0
        })" );
        const tripoint_abs_omt fallback = mission_util::get_om_terrain_pos( failed_params, d );
        CHECK_FALSE( overmap_buffer.has( failed_om ) );
        CHECK( project_to<coords::om>( fallback.xy() ) != failed_om );

        const mission_target_params missing_params = parse_mission_target( R"({
            "om_landmark": "test_nonexistent_landmark",
            "z": 0
        })" );
        CHECK( mission_util::get_om_terrain_pos( missing_params, d ) ==
               tripoint_abs_omt( get_player_character().pos_abs_omt().xy(), 0 ) );
    }

    SECTION( "om_special targeting a PLANNED_PLACEMENT special resolves via its planned landmark" ) {
        overmap &player_om_ref = overmap_buffer.get( player_om );
        REQUIRE( count_special_tiles( player_om_ref, overmap_special_test_planned_special ) == 0 );
        REQUIRE_FALSE( overmap_buffer.has( target_om ) );

        mission_target_params unseen_params = parse_mission_target( R"({
            "om_special": "test_planned_special",
            "om_terrain": "test_planned_landmark_oter",
            "must_see": true
        })" );
        mission unseen_miss;
        unseen_params.mission_pointer = &unseen_miss;
        std::optional<tripoint_abs_omt> unseen_res;
        const std::string unseen_dmsg = capture_debugmsg_during( [&]() {
            unseen_res = mission_util::assign_mission_target( unseen_params, d );
        } );
        CHECK( unseen_dmsg.empty() );
        CHECK_FALSE( unseen_res.has_value() );
        CHECK_FALSE( overmap_buffer.has( target_om ) );
        CHECK( count_special_tiles( player_om_ref, overmap_special_test_planned_special ) == 0 );

        // Omit "z" to verify multi-z matching through overmap_special_placements.
        mission_target_params params = parse_mission_target( R"({
            "om_special": "test_planned_special",
            "om_terrain": "test_planned_landmark_oter"
        })" );
        mission miss;
        params.mission_pointer = &miss;
        const std::optional<tripoint_abs_omt> result =
            mission_util::assign_mission_target( params, d );
        REQUIRE( result.has_value() );
        CHECK( miss.get_target() == *result );
        CHECK( project_to<coords::om>( result->xy() ) == target_om );
        CHECK( count_special_tiles( player_om_ref, overmap_special_test_planned_special ) == 0 );
        CHECK( overmap_buffer.has( target_om ) );
        CHECK_FALSE( overmap_buffer.has( mid_om ) );
        CHECK( landmark_status( overmap_landmark_test_landmark_det_a ) ==
               planned_landmark_status::PLACED );

        std::optional<tripoint_abs_omt> placed_unseen_res;
        const std::string placed_unseen_dmsg = capture_debugmsg_during( [&]() {
            placed_unseen_res = mission_util::assign_mission_target( unseen_params, d );
        } );
        CHECK( placed_unseen_dmsg.empty() );
        CHECK_FALSE( placed_unseen_res.has_value() );
    }

    SECTION( "om_special picks the closest active planned landmark when multiple share a special" ) {
        overmap_buffer.global_state.planned_landmarks.clear();
        const point_abs_om near_om = player_om + point_rel_om( -5, -5 );
        const point_abs_om far_om = player_om + point_rel_om( -12, -12 );
        overmap_buffer.global_state.placed_regions.insert_or_assign(
            tripoint_abs_om( near_om, 0 ), region_settings_test_region_waterless );
        overmap_buffer.global_state.placed_regions.insert_or_assign(
            tripoint_abs_om( far_om, 0 ), region_settings_test_region_waterless );

        add_planned_landmark( overmap_landmark_test_landmark_det_a,
                              overmap_special_test_planned_special, far_om );
        add_planned_landmark( overmap_landmark_test_landmark_det_b,
                              overmap_special_test_planned_special, near_om );

        mission_target_params params = parse_mission_target( R"({
            "om_special": "test_planned_special",
            "om_terrain": "test_planned_landmark_oter"
        })" );
        mission miss;
        params.mission_pointer = &miss;
        const std::optional<tripoint_abs_omt> result =
            mission_util::assign_mission_target( params, d );
        REQUIRE( result.has_value() );
        CHECK( project_to<coords::om>( result->xy() ) == near_om );
        CHECK( overmap_buffer.has( near_om ) );
        CHECK_FALSE( overmap_buffer.has( far_om ) );
    }

    SECTION( "place_special and assign_mission_target never force-place PLANNED_PLACEMENT specials" ) {
        overmap &player_om_ref = overmap_buffer.get( player_om );
        overmap_buffer.global_state.planned_landmarks.clear();

        CHECK_FALSE( overmap_buffer.place_special(
                         overmap_special_test_planned_special,
                         get_player_character().pos_abs_omt(), OMAPX ) );
        CHECK_FALSE( overmap_buffer.contains_unique_special( overmap_special_test_planned_special ) );
        CHECK( count_special_tiles( player_om_ref, overmap_special_test_planned_special ) == 0 );

        mission_target_params params = parse_mission_target( R"({
            "om_special": "test_planned_special",
            "om_terrain": "test_planned_landmark_oter"
        })" );
        mission miss;
        params.mission_pointer = &miss;
        std::optional<tripoint_abs_omt> res;
        const std::string dmsg = capture_debugmsg_during( [&]() {
            res = mission_util::assign_mission_target( params, d );
        } );
        CHECK( dmsg.find( "Unable to find and assign mission target" ) != std::string::npos );
        CHECK_FALSE( res.has_value() );
        CHECK_FALSE( overmap_buffer.contains_unique_special( overmap_special_test_planned_special ) );
        CHECK( count_special_tiles( player_om_ref, overmap_special_test_planned_special ) == 0 );

        add_planned_landmark( overmap_landmark_test_landmark_det_a,
                              overmap_special_test_planned_special, target_om,
                              planned_landmark_status::FAILED );
        std::optional<tripoint_abs_omt> failed_res;
        const std::string failed_dmsg = capture_debugmsg_during( [&]() {
            failed_res = mission_util::assign_mission_target( params, d );
        } );
        CHECK( failed_dmsg.find( "Unable to find and assign mission target" ) != std::string::npos );
        CHECK_FALSE( failed_res.has_value() );
        CHECK_FALSE( overmap_buffer.has( target_om ) );
        CHECK_FALSE( overmap_buffer.contains_unique_special( overmap_special_test_planned_special ) );
        CHECK( count_special_tiles( player_om_ref, overmap_special_test_planned_special ) == 0 );
    }
}

TEST_CASE( "landmark_exclusion_zone_matches_and_blocks_specials", "[overmap][landmark]" )
{
    SECTION( "matching" ) {
        landmark_exclusion_zone id_only;
        id_only.deserialize( json_loader::from_string( R"({
            "radius": 10,
            "specials": [ "test_excl_blocked_special" ]
        })" ).get_object() );
        CHECK( id_only.radius == 10 );
        CHECK( id_only.matches( *overmap_special_test_excl_blocked_special ) );
        CHECK_FALSE( id_only.matches( *overmap_special_test_excl_allowed_special ) );

        landmark_exclusion_zone flag_only;
        flag_only.deserialize( json_loader::from_string( R"({
            "radius": 10,
            "flags": [ "TEST_EXCL_RADIUS_FLAG" ]
        })" ).get_object() );
        CHECK( flag_only.matches( *overmap_special_test_excl_blocked_special ) );
        CHECK_FALSE( flag_only.matches( *overmap_special_test_excl_allowed_special ) );
    }

    SECTION( "place_specials enforces exclusion zone radius while allowing non-matching specials" ) {
        on_out_of_scope cleanup( []() {
            overmap_buffer.clear();
        } );

        const point_abs_om target_om = find_unused_land_om();
        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;
        add_planned_landmark( overmap_landmark_test_landmark_excl_radius,
                              overmap_special_test_planned_special, target_om );

        const overmap_special blocked_copy =
            copy_special_with_max_occurrences( overmap_special_test_excl_blocked_special, 20 );
        const overmap_special allowed_copy =
            copy_special_with_max_occurrences( overmap_special_test_excl_allowed_special, 3 );
        overmap_special_batch batch( target_om, { &blocked_copy, &allowed_copy } );
        overmap_buffer.create_custom_overmap( target_om, batch );

        const overmap *om = overmap_buffer.get_existing( target_om );
        REQUIRE( om != nullptr );

        std::optional<point_om_omt> landmark_pos;
        std::vector<point_om_omt> blocked_positions;
        bool found_allowed = false;
        for( int x = 0; x < OMAPX; ++x ) {
            for( int y = 0; y < OMAPY; ++y ) {
                const tripoint_om_omt p( x, y, 0 );
                if( om->check_overmap_special_type( overmap_special_test_planned_special, p ) ) {
                    landmark_pos = p.xy();
                }
                if( om->check_overmap_special_type( overmap_special_test_excl_blocked_special, p ) ) {
                    blocked_positions.push_back( p.xy() );
                }
                if( om->check_overmap_special_type( overmap_special_test_excl_allowed_special, p ) ) {
                    found_allowed = true;
                }
            }
        }
        REQUIRE( landmark_pos.has_value() );
        CHECK( found_allowed );
        REQUIRE_FALSE( blocked_positions.empty() );
        for( const point_om_omt &pos : blocked_positions ) {
            CAPTURE( pos, *landmark_pos );
            CHECK( trig_dist( pos.raw(), landmark_pos->raw() ) > 45.0f );
        }
    }
}

TEST_CASE( "large_planned_landmarks_place_reliably", "[overmap][landmark]" )
{
    const std::set<tripoint_abs_omt> saved_camps = get_player_character().camps;
    on_out_of_scope cleanup( [&saved_camps]() {
        get_player_character().camps = saved_camps;
        overmap_buffer.clear();
    } );

    SECTION( "12x12 planned landmark on full overmap generation" ) {
        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;
        stub_region_layout_generator layout( region_settings_default );
        make_test_dimension( { overmap_landmark_test_landmark_huge } )
        .plan_dimension_landmarks( overmap_buffer.global_state, layout, g->get_seed() );

        const planned_landmark *planned =
            overmap_buffer.get_planned_landmark( overmap_landmark_test_landmark_huge );
        REQUIRE( planned != nullptr );
        const point_abs_om target_om = planned->location;
        overmap_buffer.get( target_om );

        CAPTURE( target_om );
        CHECK( landmark_status( overmap_landmark_test_landmark_huge ) ==
               planned_landmark_status::PLACED );
        CHECK( overmap_buffer.contains_unique_special( overmap_special_test_huge_planned_special ) );
        const overmap *om = overmap_buffer.get_existing( target_om );
        REQUIRE( om != nullptr );
        CHECK( count_special_tiles( *om, overmap_special_test_huge_planned_special ) == 144 );
    }

    SECTION( "12x12 planned landmark with ravines and coastal water" ) {
        const std::optional<std::pair<point_abs_om, float>> found = find_om_in_water_range(
        { point_abs_om( 10, -3 ), point_abs_om( 12, 10 ) },
        region_settings_test_region_ravines.obj(), g->get_seed(), 0.20f, 0.40f );
        REQUIRE( found.has_value() );
        const point_abs_om target_om = found->first;

        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;
        overmap_buffer.global_state.placed_regions.insert_or_assign(
            tripoint_abs_om( target_om, 0 ), region_settings_test_region_ravines );
        add_planned_landmark( overmap_landmark_test_landmark_huge,
                              overmap_special_test_huge_planned_special, target_om );
        overmap_buffer.get( target_om );

        const overmap *om = overmap_buffer.get_existing( target_om );
        REQUIRE( om != nullptr );
        CHECK( om->get_settings().id == region_settings_test_region_ravines );

        int ravine_tiles = 0;
        int water_tiles = 0;
        for( int x = 0; x < OMAPX; ++x ) {
            for( int y = 0; y < OMAPY; ++y ) {
                const oter_id t = om->ter( tripoint_om_omt( x, y, 0 ) );
                if( t->is_ravine() || t->is_ravine_edge() ) {
                    ++ravine_tiles;
                }
                if( t->is_lake() || t->is_lake_shore() || t->is_ocean() || t->is_ocean_shore() ) {
                    ++water_tiles;
                }
            }
        }
        CAPTURE( target_om, ravine_tiles, water_tiles );
        CHECK( ravine_tiles > 0 );
        CHECK( water_tiles > 0 );
        CHECK( landmark_status( overmap_landmark_test_landmark_huge ) ==
               planned_landmark_status::PLACED );
        CHECK( count_special_tiles( *om, overmap_special_test_huge_planned_special ) == 144 );
    }

    SECTION( "max vanilla urban density" ) {
        const region_settings &ocean_reg = region_settings_test_region_default_ocean.obj();
        const unsigned int world_seed = g->get_seed();

        // Napkin calculations on high city density
        const std::optional<std::pair<point_abs_om, float>> found = find_om_in_water_range(
        { point_abs_om( 4, 8 ), point_abs_om( 8, 14 ) }, ocean_reg, world_seed, 0.0f, 0.25f );
        REQUIRE( found.has_value() );
        const point_abs_om huge_om = found->first;

        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;
        overmap_buffer.global_state.placed_regions.insert_or_assign(
            tripoint_abs_om( huge_om, 0 ), region_settings_test_region_default_ocean );
        add_planned_landmark( overmap_landmark_test_landmark_huge,
                              overmap_special_test_huge_planned_special, huge_om );
        overmap_buffer.get( huge_om );
        const overmap *huge_ptr = overmap_buffer.get_existing( huge_om );
        REQUIRE( huge_ptr != nullptr );
        CAPTURE( huge_om, huge_ptr->cities.size() );
        CHECK( huge_ptr->cities.size() >= 25 );
        CHECK( landmark_status( overmap_landmark_test_landmark_huge ) ==
               planned_landmark_status::PLACED );
        CHECK( count_special_tiles( *huge_ptr, overmap_special_test_huge_planned_special ) == 144 );
    }

    SECTION( "megacity blocks city-capped landmark and landmark overlay rescues it" ) {
        // Megacity forces all 5 cities to size 40. Fun!
        const point_abs_om crowded_om = find_unused_land_om();
        const overmap &crowded = generate_custom_om_with_landmark(
                                     crowded_om, overmap_landmark_test_landmark_det_a,
                                     overmap_special_test_city_capped_planned_special,
                                     region_settings_test_region_megacity );
        CHECK( crowded.cities.size() == 5 );
        CHECK( landmark_status( overmap_landmark_test_landmark_det_a ) ==
               planned_landmark_status::FAILED );
        CHECK_FALSE( overmap_buffer.contains_unique_special(
                         overmap_special_test_city_capped_planned_special ) );

        // Landmark city overrides rescue the special without replacing the megacity region itself.
        const overmap &rescued = generate_custom_om_with_landmark(
                                     crowded_om, overmap_landmark_test_landmark_huge_rescue,
                                     overmap_special_test_city_capped_planned_special,
                                     region_settings_test_region_megacity );
        CHECK( rescued.get_settings().id == region_settings_test_region_megacity );
        REQUIRE_FALSE( rescued.cities.empty() );
        for( const city &c : rescued.cities ) {
            CHECK( c.size >= 4 );
            CHECK( c.size <= 8 );
        }
        CHECK( landmark_status( overmap_landmark_test_landmark_huge_rescue ) ==
               planned_landmark_status::PLACED );
        CHECK( overmap_buffer.contains_unique_special(
                   overmap_special_test_city_capped_planned_special ) );
        CHECK( count_special_tiles( rescued, overmap_special_test_city_capped_planned_special ) ==
               1 );
    }

    SECTION( "mutable and ocean landmarks" ) {
        const region_settings &ocean_reg = region_settings_test_region_default_ocean.obj();
        const unsigned int world_seed = g->get_seed();

        const std::optional<std::pair<point_abs_om, float>> land_found = find_om_in_water_range(
        { point_abs_om( -2, 3 ), point_abs_om( 2, 9 ) }, ocean_reg, world_seed, 0.0f, 0.20f );
        REQUIRE( land_found.has_value() );
        const overmap &mut_om = generate_custom_om_with_landmark(
                                    land_found->first, overmap_landmark_test_landmark_mutable,
                                    overmap_special_test_mutable_planned_special,
                                    region_settings_test_region_default_ocean );
        CAPTURE( land_found->first );
        CHECK( landmark_status( overmap_landmark_test_landmark_mutable ) ==
               planned_landmark_status::PLACED );
        CHECK( overmap_buffer.contains_unique_special(
                   overmap_special_test_mutable_planned_special ) );
        CHECK( count_special_tiles( mut_om, overmap_special_test_mutable_planned_special ) >= 5 );

        const std::optional<std::pair<point_abs_om, float>> ocean_found = find_om_in_water_range(
        { point_abs_om( 14, 20 ), point_abs_om( 20, 30 ) }, ocean_reg, world_seed, 0.99f, 1.0f );
        REQUIRE( ocean_found.has_value() );
        const overmap &ocean_om = generate_custom_om_with_landmark(
                                      ocean_found->first, overmap_landmark_test_landmark_ocean,
                                      overmap_special_test_ocean_planned_special,
                                      region_settings_test_region_default_ocean );
        CAPTURE( ocean_found->first );
        CHECK( landmark_status( overmap_landmark_test_landmark_ocean ) ==
               planned_landmark_status::PLACED );
        CHECK( overmap_buffer.contains_unique_special(
                   overmap_special_test_ocean_planned_special ) );
        CHECK( count_special_tiles( ocean_om, overmap_special_test_ocean_planned_special ) == 16 );
    }
}

TEST_CASE( "reveal_route_bounds_overmap_generation", "[overmap][landmark]" )
{
    on_out_of_scope cleanup( []() {
        overmap_buffer.clear();
    } );

    const oter_id road_id( "road_nesw" );
    const oter_id field_id( "field" );

    SECTION( "out-of-range destination bails without generating overmaps" ) {
        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;

        const point_abs_om source_om( 0, 0 );
        const point_abs_om far_om( 5, 0 );
        const tripoint_abs_omt src =
            project_combine( source_om, tripoint_om_omt( 90, 90, 0 ) );
        const tripoint_abs_omt dst =
            project_combine( far_om, tripoint_om_omt( 90, 90, 0 ) );

        const int count_before = overmap_buffer.global_state.overmap_count;
        CHECK_FALSE( overmap_buffer.reveal_route( src, dst, 1, true ) );
        CHECK( overmap_buffer.global_state.overmap_count == count_before );
        CHECK_FALSE( overmap_buffer.has( source_om ) );
        CHECK_FALSE( overmap_buffer.has( point_abs_om( 1, 0 ) ) );
        CHECK_FALSE( overmap_buffer.has( far_om ) );
    }

    SECTION( "disconnected road keeps generation bounded to corridor" ) {
        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;

        for( int x = -3; x <= 5; ++x ) {
            for( int y = -5; y <= 3; ++y ) {
                overmap_buffer.global_state.placed_regions.insert_or_assign(
                    tripoint_abs_om( x, y, 0 ), region_settings_test_region_waterless );
            }
        }

        const point_abs_om source_om( 0, 0 );
        const point_abs_om dest_om( 2, -2 );
        overmap &src_om_ref = overmap_buffer.get( source_om );
        overmap &dst_om_ref = overmap_buffer.get( dest_om );

        for( int x = 90; x < OMAPX; ++x ) {
            src_om_ref.ter_set( tripoint_om_omt( x, 90, 0 ), road_id );
        }
        src_om_ref.ter_set( tripoint_om_omt( 89, 90, 0 ), field_id );
        src_om_ref.ter_set( tripoint_om_omt( 90, 89, 0 ), field_id );
        src_om_ref.ter_set( tripoint_om_omt( 90, 91, 0 ), field_id );

        dst_om_ref.ter_set( tripoint_om_omt( 90, 90, 0 ), road_id );
        dst_om_ref.ter_set( tripoint_om_omt( 89, 90, 0 ), field_id );
        dst_om_ref.ter_set( tripoint_om_omt( 91, 90, 0 ), field_id );
        dst_om_ref.ter_set( tripoint_om_omt( 90, 89, 0 ), field_id );
        dst_om_ref.ter_set( tripoint_om_omt( 90, 91, 0 ), field_id );

        const tripoint_abs_omt src =
            project_combine( source_om, tripoint_om_omt( 90, 90, 0 ) );
        const tripoint_abs_omt dst =
            project_combine( dest_om, tripoint_om_omt( 90, 90, 0 ) );

        CHECK_FALSE( overmap_buffer.reveal_route( src, dst, 1, true ) );
        CHECK_FALSE( overmap_buffer.has( point_abs_om( -3, 0 ) ) );
        CHECK_FALSE( overmap_buffer.has( point_abs_om( 0, 3 ) ) );
        CHECK_FALSE( overmap_buffer.has( point_abs_om( 5, -2 ) ) );
        CHECK_FALSE( overmap_buffer.has( point_abs_om( 2, -5 ) ) );
    }

    SECTION( "connected road on same overmap reveals route" ) {
        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;

        const point_abs_om source_om( 0, 0 );
        overmap_buffer.global_state.placed_regions.insert_or_assign(
            tripoint_abs_om( source_om, 0 ), region_settings_test_region_waterless );
        overmap &src_om_ref = overmap_buffer.get( source_om );

        for( int x = 90; x <= 100; ++x ) {
            src_om_ref.ter_set( tripoint_om_omt( x, 90, 0 ), road_id );
        }

        const tripoint_abs_omt src =
            project_combine( source_om, tripoint_om_omt( 90, 90, 0 ) );
        const tripoint_abs_omt dst =
            project_combine( source_om, tripoint_om_omt( 100, 90, 0 ) );
        const tripoint_abs_omt mid =
            project_combine( source_om, tripoint_om_omt( 95, 90, 0 ) );

        CHECK( overmap_buffer.reveal_route( src, dst, 1, true ) );
        CHECK( overmap_buffer.seen( mid ) != om_vision_level::unseen );
    }
}
