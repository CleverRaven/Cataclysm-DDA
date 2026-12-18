#include "cata_catch.h"

#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "avatar.h"
#include "cata_scope_helpers.h"
#include "character.h"
#include "city.h"
#include "coordinates.h"
#include "cuboid_rectangle.h"
#include "debug.h"
#include "dialogue.h"
#include "flexbuffer_json.h"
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

static const dimension_id dimension_test_dim_det( "test_dim_det" );
static const dimension_id dimension_test_dim_excl( "test_dim_excl" );
static const dimension_id dimension_test_dim_exhaust( "test_dim_exhaust" );
static const dimension_id dimension_test_dim_hole( "test_dim_hole" );
static const dimension_id dimension_test_dim_override( "test_dim_override" );
static const dimension_id dimension_test_dim_reg_alt( "test_dim_reg_alt" );
static const dimension_id dimension_test_dim_reg_conflict( "test_dim_reg_conflict" );
static const dimension_id dimension_test_dim_reg_conflict_rev( "test_dim_reg_conflict_rev" );
static const dimension_id dimension_test_dim_share( "test_dim_share" );
static const dimension_id dimension_test_dim_water( "test_dim_water" );

static const overmap_landmark_id overmap_landmark_test_landmark_det_a( "test_landmark_det_a" );
static const overmap_landmark_id overmap_landmark_test_landmark_det_b( "test_landmark_det_b" );
static const overmap_landmark_id overmap_landmark_test_landmark_excl_a( "test_landmark_excl_a" );
static const overmap_landmark_id overmap_landmark_test_landmark_excl_b( "test_landmark_excl_b" );
static const overmap_landmark_id overmap_landmark_test_landmark_excl_radius(
    "test_landmark_excl_radius" );
static const overmap_landmark_id overmap_landmark_test_landmark_hole( "test_landmark_hole" );
static const overmap_landmark_id overmap_landmark_test_landmark_noreg( "test_landmark_noreg" );
static const overmap_landmark_id overmap_landmark_test_landmark_noreg_second(
    "test_landmark_noreg_second" );
static const overmap_landmark_id overmap_landmark_test_landmark_override_om(
    "test_landmark_override_om" );
static const overmap_landmark_id overmap_landmark_test_landmark_reg_alt( "test_landmark_reg_alt" );
static const overmap_landmark_id overmap_landmark_test_landmark_reg_first(
    "test_landmark_reg_first" );
static const overmap_landmark_id overmap_landmark_test_landmark_share_a( "test_landmark_share_a" );
static const overmap_landmark_id overmap_landmark_test_landmark_share_b( "test_landmark_share_b" );
static const overmap_landmark_id overmap_landmark_test_landmark_water_avoid(
    "test_landmark_water_avoid" );
static const overmap_landmark_id overmap_landmark_test_landmark_withreg( "test_landmark_withreg" );
static const overmap_landmark_id overmap_landmark_test_nonexistent( "test_nonexistent_landmark" );

static const overmap_special_id overmap_special_test_excl_allowed_special(
    "test_excl_allowed_special" );
static const overmap_special_id overmap_special_test_excl_blocked_special(
    "test_excl_blocked_special" );
static const overmap_special_id overmap_special_test_planned_special( "test_planned_special" );

static const region_settings_id region_settings_default( "default" );
static const region_settings_id region_settings_test_region_landmark_override(
    "test_region_landmark_override" );
static const region_settings_id region_settings_test_region_waterless( "test_region_waterless" );

namespace
{

// Arbitrary fixed world seed for tests whose outcome is constrained to one slot.
constexpr unsigned int test_seed = 42u;

// Minimal layout generator that always returns one fixed region.
class stub_region_layout_generator : public dimension_region_layout_generator
{
    public:
        explicit stub_region_layout_generator( const region_settings_id &region )
            : default_region( region ) {
        }

        region_settings_id get_overmap_region( const tripoint_abs_om & ) override {
            return default_region;
        }
        bool is_static_generation() const override {
            return false;
        }
        void deserialize( const JsonObject & ) override {}

    private:
        region_settings_id default_region;
};

// Serialize src to JSON and deserialize it back into dst to verify save/load.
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
dimension_world make_test_dimension( const dimension_id &dim_id,
                                     const std::vector<overmap_landmark_id> &landmark_ids )
{
    std::stringstream os;
    JsonOut jsout( os );
    jsout.start_object();
    jsout.member( "region_layout", "default" );
    jsout.member( "landmarks", landmark_ids );
    jsout.end_object();

    dimension_world dim;
    dim.id = dim_id;
    const JsonValue jv = json_loader::from_string( os.str() );
    dim.load( jv.get_object(), "overmap_landmark_test" );
    return dim;
}

// TEST_DATA specials use occurrences [0, 0] so they never spawn in other tests.
// Copy one locally and override min/max for a custom batch (min = 0 avoids spillover to neighbor OMs).
overmap_special copy_special_with_occurrences( const overmap_special_id &id,
        int min_occ, int max_occ )
{
    overmap_special copy = *id;
    const_cast<int &>( copy.get_constraints().occurrences.min ) = min_occ;
    const_cast<int &>( copy.get_constraints().occurrences.max ) = max_occ;
    return copy;
}

// Pick an unsaved southern land overmap (avoids leftover o.0.0 saves, eastern ocean, and dense NW forest).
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

} // namespace

TEST_CASE( "overmap_landmark_load_normalizes_rectangles", "[overmap][landmark]" )
{
    const JsonValue jv = json_loader::from_string( R"({
        "overmap_special_id": "test_planned_special",
        "allowed_areas": [ { "min": [ 3, 4 ], "max": [ 1, 2 ] } ],
        "excluded_areas": [ { "min": [ 2, 3 ], "max": [ 1, 2 ] } ],
        "max_water_fraction": 0.25,
        "exclusive_overmap": false,
        "max_placement_attempts": 7,
        "exclusion_zone": {
            "radius": 20,
            "flags": [ "TEST_EXCL_RADIUS_FLAG" ],
            "specials": [ "test_excl_blocked_special" ]
        }
    })" );

    const JsonValue jv_defaults = json_loader::from_string( R"({
        "overmap_special_id": "test_planned_special",
        "allowed_areas": [ { "min": [ 0, 0 ], "max": [ 0, 0 ] } ]
    })" );
    overmap_landmark lm_defaults;
    lm_defaults.load( jv_defaults.get_object(), "overmap_landmark_test" );
    CHECK( lm_defaults.max_water_fraction == Approx( 0.5f ) );
    CHECK( lm_defaults.exclusive_overmap );
    CHECK( lm_defaults.max_placement_attempts == 10 );
    CHECK_FALSE( lm_defaults.region_settings.has_value() );
    CHECK_FALSE( lm_defaults.exclusion_zone.has_value() );

    overmap_landmark lm;
    lm.load( jv.get_object(), "overmap_landmark_test" );

    REQUIRE( lm.allowed_areas.size() == 1 );
    CHECK( lm.allowed_areas.front() ==
           inclusive_rectangle<point_abs_om>( point_abs_om( 1, 2 ), point_abs_om( 3, 4 ) ) );
    REQUIRE( lm.excluded_areas.size() == 1 );
    CHECK( lm.excluded_areas.front() ==
           inclusive_rectangle<point_abs_om>( point_abs_om( 1, 2 ), point_abs_om( 2, 3 ) ) );
    CHECK( lm.max_water_fraction == Approx( 0.25f ) );
    CHECK_FALSE( lm.exclusive_overmap );
    CHECK( lm.max_placement_attempts == 7 );
    REQUIRE( lm.exclusion_zone.has_value() );
    CHECK( lm.exclusion_zone->radius == 20 );
    CHECK( lm.exclusion_zone->flags.count( "TEST_EXCL_RADIUS_FLAG" ) == 1 );
    CHECK( lm.exclusion_zone->specials.count( overmap_special_test_excl_blocked_special ) == 1 );
}

TEST_CASE( "plan_dimension_landmarks_is_deterministic", "[overmap][landmark]" )
{
    const dimension_world dim = make_test_dimension(
                                    dimension_test_dim_det,
    { overmap_landmark_test_landmark_det_a, overmap_landmark_test_landmark_det_b } );
    stub_region_layout_generator layout( region_settings_default );

    constexpr unsigned int seed = 133742u;
    overmap_global_state state_first;
    const cata_default_random_engine rng_before = rng_get_engine();
    dim.plan_dimension_landmarks( state_first, layout, seed );
    const bool rng_unchanged = ( rng_get_engine() == rng_before );
    CHECK( rng_unchanged );

    // Advance the global RNG to verify planning uses its own seeded RNG, not the global one.
    rng_get_engine().discard( 17 );
    overmap_global_state state_second;
    dim.plan_dimension_landmarks( state_second, layout, seed );

    REQUIRE( state_first.planned_landmarks.size() == 2 );
    REQUIRE( state_second.planned_landmarks.size() == 2 );
    for( const auto &entry : state_first.planned_landmarks ) {
        CAPTURE( entry.first );
        REQUIRE( state_second.planned_landmarks.count( entry.first ) == 1 );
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

    SECTION( "excluded_areas carves out disallowed coordinates" ) {
        const dimension_world dim = make_test_dimension(
                                        dimension_test_dim_hole, { overmap_landmark_test_landmark_hole } );
        overmap_global_state state;
        dim.plan_dimension_landmarks( state, layout, test_seed );

        REQUIRE( state.planned_landmarks.count( overmap_landmark_test_landmark_hole ) == 1 );
        CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_hole ).location ==
               point_abs_om( 1, 1 ) );
    }

    SECTION( "exclusive_overmap prevents another landmark from sharing the slot" ) {
        const dimension_world dim = make_test_dimension(
                                        dimension_test_dim_excl,
        { overmap_landmark_test_landmark_excl_a, overmap_landmark_test_landmark_excl_b } );
        overmap_global_state state;
        dim.plan_dimension_landmarks( state, layout, test_seed );

        CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_excl_a ).location ==
               point_abs_om( 0, 0 ) );
        CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_excl_b ).location ==
               point_abs_om( 1, 0 ) );
    }

    SECTION( "non-exclusive landmarks with identical region_settings can share an overmap" ) {
        const dimension_world dim = make_test_dimension(
                                        dimension_test_dim_share,
        { overmap_landmark_test_landmark_share_a, overmap_landmark_test_landmark_share_b } );
        overmap_global_state state;
        dim.plan_dimension_landmarks( state, layout, test_seed );

        CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_share_a ).location ==
               point_abs_om( 2, 2 ) );
        CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_share_b ).location ==
               point_abs_om( 2, 2 ) );
        const auto reg_it = state.placed_regions.find( tripoint_abs_om( 2, 2, 0 ) );
        REQUIRE( reg_it != state.placed_regions.end() );
        CHECK( reg_it->second == region_settings_default );
    }

    SECTION( "region_settings override does not share with an unoverridden occupied overmap" ) {
        const dimension_world dim = make_test_dimension(
                                        dimension_test_dim_reg_conflict,
        { overmap_landmark_test_landmark_noreg, overmap_landmark_test_landmark_withreg } );
        overmap_global_state state;
        dim.plan_dimension_landmarks( state, layout, test_seed );

        CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_noreg ).location ==
               point_abs_om( 0, 0 ) );
        CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_withreg ).location ==
               point_abs_om( 1, 0 ) );
        const auto reg_it = state.placed_regions.find( tripoint_abs_om( 1, 0, 0 ) );
        REQUIRE( reg_it != state.placed_regions.end() );
        CHECK( reg_it->second == region_settings_default );
    }

    SECTION( "unoverridden landmark does not share with an overridden occupied overmap" ) {
        const dimension_world dim = make_test_dimension(
                                        dimension_test_dim_reg_conflict_rev,
        { overmap_landmark_test_landmark_reg_first, overmap_landmark_test_landmark_noreg_second } );
        for( unsigned int seed = 1u; seed <= 16u; ++seed ) {
            CAPTURE( seed );
            overmap_global_state state;
            dim.plan_dimension_landmarks( state, layout, seed );

            CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_reg_first ).location ==
                   point_abs_om( 0, 0 ) );
            CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_noreg_second ).location ==
                   point_abs_om( 1, 0 ) );
        }
    }

    SECTION( "distinct region_settings overrides do not share an overmap" ) {
        const dimension_world dim = make_test_dimension(
                                        dimension_test_dim_reg_alt,
        { overmap_landmark_test_landmark_reg_first, overmap_landmark_test_landmark_reg_alt } );
        for( unsigned int seed = 1u; seed <= 16u; ++seed ) {
            CAPTURE( seed );
            overmap_global_state state;
            dim.plan_dimension_landmarks( state, layout, seed );

            CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_reg_first ).location ==
                   point_abs_om( 0, 0 ) );
            CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_reg_alt ).location ==
                   point_abs_om( 1, 0 ) );
            CHECK( state.placed_regions.at( tripoint_abs_om( 0, 0, 0 ) ) == region_settings_default );
            CHECK( state.placed_regions.at( tripoint_abs_om( 1, 0, 0 ) ) ==
                   region_settings_test_region_landmark_override );
        }
    }

    SECTION( "water fraction filtering avoids ocean overmaps" ) {
        const dimension_world dim = make_test_dimension(
                                        dimension_test_dim_water, { overmap_landmark_test_landmark_water_avoid } );
        for( unsigned int seed = 1u; seed <= 16u; ++seed ) {
            CAPTURE( seed );
            overmap_global_state state;
            dim.plan_dimension_landmarks( state, layout, seed );

            REQUIRE( state.planned_landmarks.count( overmap_landmark_test_landmark_water_avoid ) == 1 );
            CHECK( state.planned_landmarks.at( overmap_landmark_test_landmark_water_avoid ).location ==
                   point_abs_om( 0, 0 ) );
        }
    }

    SECTION( "exhausted candidate slots report debugmsg without crashing" ) {
        const dimension_world dim = make_test_dimension(
                                        dimension_test_dim_exhaust,
        { overmap_landmark_test_landmark_excl_a, overmap_landmark_test_landmark_excl_radius } );
        overmap_global_state state;
        const std::string dmsg = capture_debugmsg_during( [&]() {
            dim.plan_dimension_landmarks( state, layout, test_seed );
        } );

        CHECK( dmsg.find( "No valid candidate overmaps" ) != std::string::npos );
        CHECK( state.planned_landmarks.size() == 1 );
    }
}

TEST_CASE( "estimate_water_fraction_is_deterministic_and_bounded", "[overmap][landmark]" )
{
    REQUIRE( region_settings_default.is_valid() );
    REQUIRE( region_settings_test_region_waterless.is_valid() );
    const region_settings &default_reg = region_settings_default.obj();
    constexpr unsigned int seed = 98765u;

    const cata_default_random_engine rng_before = rng_get_engine();
    const float w_origin =
        overmap::estimate_water_fraction( point_abs_om( 0, 0 ), default_reg, seed );
    const bool rng_unchanged = ( rng_get_engine() == rng_before );
    CHECK( rng_unchanged );
    CHECK( w_origin >= 0.0f );
    CHECK( w_origin <= 1.0f );
    CHECK( overmap::estimate_water_fraction( point_abs_om( 0, 0 ), default_reg, seed ) ==
           w_origin );

    // Default region starts the eastern ocean at x = 10, so (25, 0) is deep ocean.
    const float w_ocean =
        overmap::estimate_water_fraction( point_abs_om( 25, 0 ), default_reg, seed );
    CHECK( w_ocean > 0.5f );

    // A region with both lakes and ocean disabled returns 0 without debugmsg errors.
    float w_waterless = -1.0f;
    const std::string dmsg = capture_debugmsg_during( [&]() {
        w_waterless = overmap::estimate_water_fraction(
                          point_abs_om( 25, 0 ), region_settings_test_region_waterless.obj(), seed );
    } );
    CHECK( dmsg.empty() );
    CHECK( w_waterless == 0.0f );
}

TEST_CASE( "planned_landmark_serialization_and_overmapbuffer_integration",
           "[overmap][landmark]" )
{
    SECTION( "planned_landmark round-trips with and without region_override" ) {
        planned_landmark with_reg{
            overmap_landmark_test_landmark_det_a,
            overmap_special_test_planned_special,
            point_abs_om( -3, 7 ),
            region_settings_default,
            planned_landmark_status::PLACED
        };
        planned_landmark loaded;
        round_trip_json( with_reg, loaded );

        CHECK( loaded.id == with_reg.id );
        CHECK( loaded.special == with_reg.special );
        CHECK( loaded.location == with_reg.location );
        CHECK( loaded.region_override == with_reg.region_override );
        CHECK( loaded.status == planned_landmark_status::PLACED );

        // Deserializing an entry without region_override must clear 
        planned_landmark no_reg{
            overmap_landmark_test_landmark_det_b,
            overmap_special_test_planned_special,
            point_abs_om( 4, -2 ),
            std::nullopt,
            planned_landmark_status::SKIPPED
        };
        round_trip_json( no_reg, loaded );

        CHECK( loaded.id == no_reg.id );
        CHECK( loaded.location == no_reg.location );
        CHECK_FALSE( loaded.region_override.has_value() );
        CHECK( loaded.status == planned_landmark_status::SKIPPED );
    }

    SECTION( "overmap_global_state round-trips and handles legacy saves cleanly" ) {
        overmap_global_state original;
        original.landmarks_planned = true;
        original.planned_landmarks.emplace(
            overmap_landmark_test_landmark_det_a,
            planned_landmark{
                overmap_landmark_test_landmark_det_a,
                overmap_special_test_planned_special,
                point_abs_om( 1, 2 ),
                region_settings_default,
                planned_landmark_status::PLANNED
            } );

        overmap_global_state restored;
        round_trip_json( original, restored );

        CHECK( restored.landmarks_planned );
        REQUIRE( restored.planned_landmarks.size() == 1 );
        const planned_landmark &lm =
            restored.planned_landmarks.at( overmap_landmark_test_landmark_det_a );
        CHECK( lm.special == overmap_special_test_planned_special );
        CHECK( lm.location == point_abs_om( 1, 2 ) );
        CHECK( lm.region_override == region_settings_default );
        CHECK( lm.status == planned_landmark_status::PLANNED );

        // Legacy JSON missing planned_landmarks 
        const JsonValue legacy_jv = json_loader::from_string( "{}" );
        restored.deserialize( legacy_jv.get_object() );
        CHECK( restored.planned_landmarks.empty() );
        CHECK_FALSE( restored.landmarks_planned );
    }

    SECTION( "init_region_layout marks landmarks_planned" ) {
        on_out_of_scope cleanup( []() {
            overmap_buffer.clear();
        } );

        overmap_buffer.clear();
        CHECK_FALSE( overmap_buffer.global_state.landmarks_planned );

        overmap_buffer.init_region_layout();
        CHECK( overmap_buffer.global_state.landmarks_planned );

        overmap_buffer.global_state.planned_landmarks.emplace(
            overmap_landmark_test_landmark_det_a,
            planned_landmark{
                overmap_landmark_test_landmark_det_a,
                overmap_special_test_planned_special,
                point_abs_om( -2, -2 ),
                std::nullopt,
                planned_landmark_status::PLANNED
            } );
        overmap_buffer.init_region_layout();
        CHECK( overmap_buffer.global_state.landmarks_planned );
        const planned_landmark *kept =
            overmap_buffer.get_planned_landmark( overmap_landmark_test_landmark_det_a );
        REQUIRE( kept != nullptr );
        CHECK( kept->location == point_abs_om( -2, -2 ) );
    }

    SECTION( "overmap_buffer accessors sort deterministically and place_specials respects PLANNED_PLACEMENT" ) {
        on_out_of_scope cleanup( []() {
            overmap_buffer.clear();
        } );

        overmap_buffer.clear();
        overmap_buffer.global_state.landmarks_planned = true;

        const point_abs_om target_om( -5, -5 );
        overmap_buffer.global_state.planned_landmarks.emplace(
            overmap_landmark_test_landmark_det_b,
            planned_landmark{
                overmap_landmark_test_landmark_det_b,
                overmap_special_test_planned_special,
                target_om,
                std::nullopt,
                planned_landmark_status::PLANNED
            } );
        overmap_buffer.global_state.planned_landmarks.emplace(
            overmap_landmark_test_landmark_det_a,
            planned_landmark{
                overmap_landmark_test_landmark_det_a,
                overmap_special_test_planned_special,
                target_om,
                std::nullopt,
                planned_landmark_status::PLANNED
            } );

        CHECK( overmap_buffer.get_planned_landmark( overmap_landmark_test_nonexistent ) == nullptr );
        const std::vector<const planned_landmark *> at_target =
            overmap_buffer.get_planned_landmarks_at( target_om );
        REQUIRE( at_target.size() == 2 );
        CHECK( at_target[0]->id == overmap_landmark_test_landmark_det_a );
        CHECK( at_target[1]->id == overmap_landmark_test_landmark_det_b );

        // Generating target_om should place det_a via place_planned_landmarks without touching unique_special_decks,
        // and mark det_b as SKIPPED because test_planned_special is GLOBALLY_UNIQUE.
        overmap_buffer.get( target_om );

        const planned_landmark *lm_a =
            overmap_buffer.get_planned_landmark( overmap_landmark_test_landmark_det_a );
        const planned_landmark *lm_b =
            overmap_buffer.get_planned_landmark( overmap_landmark_test_landmark_det_b );
        REQUIRE( lm_a != nullptr );
        REQUIRE( lm_b != nullptr );
        CHECK( lm_a->status == planned_landmark_status::PLACED );
        CHECK( lm_b->status == planned_landmark_status::SKIPPED );
        CHECK( overmap_buffer.contains_unique_special( overmap_special_test_planned_special ) );
        CHECK( overmap_buffer.global_state.unique_special_decks.count(
                   overmap_special_test_planned_special ) == 0 );
    }
}

TEST_CASE( "landmark_region_override_applies_whitelist_and_city_size_range",
           "[overmap][landmark][region]" )
{
    on_out_of_scope cleanup( []() {
        overmap_buffer.clear();
    } );

    overmap_buffer.clear();
    overmap_buffer.global_state.landmarks_planned = true;

    const dimension_world dim = make_test_dimension(
                                    dimension_test_dim_override, { overmap_landmark_test_landmark_override_om } );
    stub_region_layout_generator layout( region_settings_default );
    dim.plan_dimension_landmarks( overmap_buffer.global_state, layout, test_seed );

    // test_landmark_override_om is planned at (0, 25)
    // guarantees cities exist so it proves city_size_range [2, 2] caps them all to size 2.
    const point_abs_om target_om =
        overmap_buffer.global_state.planned_landmarks.at(
            overmap_landmark_test_landmark_override_om ).location;
    REQUIRE_FALSE( overmap_buffer.has( target_om ) );
    const overmap_special blocked_copy =
        copy_special_with_occurrences( overmap_special_test_excl_blocked_special, 0, 5 );
    const overmap_special allowed_copy =
        copy_special_with_occurrences( overmap_special_test_excl_allowed_special, 0, 3 );

    overmap_special_batch batch( target_om, { &blocked_copy, &allowed_copy } );
    overmap_buffer.create_custom_overmap( target_om, batch );

    const overmap *om = overmap_buffer.get_existing( target_om );
    REQUIRE( om != nullptr );
    CHECK( om->get_settings().id == region_settings_test_region_landmark_override );

    bool found_landmark = false;
    bool found_blocked = false;
    bool found_allowed = false;
    for( int x = 0; x < OMAPX; ++x ) {
        for( int y = 0; y < OMAPY; ++y ) {
            const tripoint_om_omt p( x, y, 0 );
            if( om->check_overmap_special_type( overmap_special_test_planned_special, p ) ) {
                found_landmark = true;
            }
            if( om->check_overmap_special_type( overmap_special_test_excl_blocked_special, p ) ) {
                found_blocked = true;
            }
            if( om->check_overmap_special_type( overmap_special_test_excl_allowed_special, p ) ) {
                found_allowed = true;
            }
        }
    }
    // Planned landmarks bypass special_whitelist
    CHECK( found_landmark );
    CHECK_FALSE( found_blocked );
    CHECK( found_allowed );

    REQUIRE_FALSE( om->cities.empty() );
    for( const city &c : om->cities ) {
        CHECK( c.size == 2 );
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
    // target's far NW (away from eastern ocean) with mid_om between player and target
    // to verify intermediate overmaps are not generated.
    const point_abs_om target_om = player_om + point_rel_om( -9, -9 );
    const point_abs_om mid_om = player_om + point_rel_om( -4, -4 );

    overmap_buffer.global_state.planned_landmarks.emplace(
        overmap_landmark_test_landmark_det_a,
        planned_landmark{
            overmap_landmark_test_landmark_det_a,
            overmap_special_test_planned_special,
            target_om,
            std::nullopt,
            planned_landmark_status::PLANNED
        } );

    SECTION( "parse_mission_om_target parses om_landmark and empty om_terrain does not generate OM" ) {
        const JsonValue jv = json_loader::from_string( R"({
            "om_landmark": "test_landmark_det_a",
            "z": 0
        })" );
        const mission_target_params params = mission_util::parse_mission_om_target( jv.get_object() );
        REQUIRE( params.overmap_landmark.has_value() );
        CHECK( params.overmap_landmark->evaluate( d ) == "test_landmark_det_a" );

        const tripoint_abs_omt approx = mission_util::get_om_terrain_pos( params, d );
        CHECK( approx == project_combine( target_om, tripoint_om_omt( OMAPX / 2, OMAPY / 2, 0 ) ) );
        CHECK_FALSE( overmap_buffer.has( target_om ) );
    }

    SECTION( "assign_mission_target generates only the planned OM, re-queries cleanly, and respects must_see" ) {
        const JsonValue jv = json_loader::from_string( R"({
            "om_landmark": "test_landmark_det_a",
            "om_terrain": "test_planned_landmark_oter",
            "z": 0
        })" );
        mission_target_params params = mission_util::parse_mission_om_target( jv.get_object() );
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

        const planned_landmark *lm =
            overmap_buffer.get_planned_landmark( overmap_landmark_test_landmark_det_a );
        REQUIRE( lm != nullptr );
        CHECK( lm->status == planned_landmark_status::PLACED );

        // Re-querying an already PLACED landmark returns the same placed tile
        const tripoint_abs_omt repeated = mission_util::get_om_terrain_pos( params, d );
        CHECK( repeated == *result );

        // must_see on an unseen PLACED landmark returns nullopt cleanly without debugmsg
        const JsonValue jv_seen = json_loader::from_string( R"({
            "om_landmark": "test_landmark_det_a",
            "om_terrain": "test_planned_landmark_oter",
            "must_see": true,
            "z": 0
        })" );
        mission_target_params seen_params =
            mission_util::parse_mission_om_target( jv_seen.get_object() );
        mission seen_miss;
        seen_params.mission_pointer = &seen_miss;
        std::optional<tripoint_abs_omt> unseen_result;
        const std::string dmsg = capture_debugmsg_during( [&]() {
            unseen_result = mission_util::assign_mission_target( seen_params, d );
        } );
        CHECK( dmsg.empty() );
        CHECK_FALSE( unseen_result.has_value() );
    }

    SECTION( "SKIPPED landmark falls back to existing globally unique special without om_special" ) {
        overmap_buffer.get( target_om );
        REQUIRE( overmap_buffer.contains_unique_special( overmap_special_test_planned_special ) );

        // Keep skipped_om well outside target_om's 5x5 mandatory-special spillover area.
        const point_abs_om skipped_om = player_om + point_rel_om( -9, 9 );
        REQUIRE_FALSE( overmap_buffer.has( skipped_om ) );
        overmap_buffer.global_state.planned_landmarks.emplace(
            overmap_landmark_test_landmark_det_b,
            planned_landmark{
                overmap_landmark_test_landmark_det_b,
                overmap_special_test_planned_special,
                skipped_om,
                std::nullopt,
                planned_landmark_status::SKIPPED
            } );

        const JsonValue jv = json_loader::from_string( R"({
            "om_landmark": "test_landmark_det_b",
            "om_terrain": "test_planned_landmark_oter",
            "z": 0
        })" );
        mission_target_params params = mission_util::parse_mission_om_target( jv.get_object() );
        mission miss;
        params.mission_pointer = &miss;

        const std::optional<tripoint_abs_omt> result =
            mission_util::assign_mission_target( params, d );
        REQUIRE( result.has_value() );
        CHECK( project_to<coords::om>( result->xy() ) == target_om );
        CHECK( overmap_buffer.check_overmap_special_type_existing(
                   overmap_special_test_planned_special, *result ) );
        CHECK_FALSE( overmap_buffer.has( skipped_om ) );
    }

    SECTION( "FAILED or missing landmark falls back cleanly without generating target OM" ) {
        overmap_buffer.global_state.planned_landmarks.emplace(
            overmap_landmark_test_landmark_det_b,
            planned_landmark{
                overmap_landmark_test_landmark_det_b,
                overmap_special_test_planned_special,
                target_om,
                std::nullopt,
                planned_landmark_status::FAILED
            } );

        const JsonValue jv_failed = json_loader::from_string( R"({
            "om_landmark": "test_landmark_det_b",
            "om_terrain": "field",
            "z": 0
        })" );
        const mission_target_params failed_params =
            mission_util::parse_mission_om_target( jv_failed.get_object() );
        const tripoint_abs_omt fallback = mission_util::get_om_terrain_pos( failed_params, d );
        CHECK_FALSE( overmap_buffer.has( target_om ) );
        CHECK( project_to<coords::om>( fallback.xy() ) != target_om );

        const JsonValue jv_missing = json_loader::from_string( R"({
            "om_landmark": "test_nonexistent_landmark",
            "z": 0
        })" );
        const mission_target_params missing_params =
            mission_util::parse_mission_om_target( jv_missing.get_object() );
        const tripoint_abs_omt no_ter = mission_util::get_om_terrain_pos( missing_params, d );
        CHECK( no_ter == tripoint_abs_omt( get_player_character().pos_abs_omt().xy(), 0 ) );
        CHECK_FALSE( overmap_buffer.has( target_om ) );
    }
}

TEST_CASE( "landmark_exclusion_zone_matches_and_blocks_specials", "[overmap][landmark]" )
{
    REQUIRE( overmap_special_test_excl_blocked_special.is_valid() );
    REQUIRE( overmap_special_test_excl_allowed_special.is_valid() );

    SECTION( "deserialize and matches by special id and flag" ) {
        const JsonValue jv_both = json_loader::from_string( R"({
            "radius": 25,
            "flags": [ "TEST_EXCL_RADIUS_FLAG" ],
            "specials": [ "test_excl_allowed_special" ]
        })" );
        landmark_exclusion_zone zone;
        zone.deserialize( jv_both.get_object() );
        CHECK( zone.radius == 25 );
        CHECK( zone.matches( *overmap_special_test_excl_blocked_special ) );
        CHECK( zone.matches( *overmap_special_test_excl_allowed_special ) );

        const JsonValue jv_id_only = json_loader::from_string( R"({
            "radius": 10,
            "specials": [ "test_excl_blocked_special" ]
        })" );
        landmark_exclusion_zone id_only;
        id_only.deserialize( jv_id_only.get_object() );
        CHECK( id_only.matches( *overmap_special_test_excl_blocked_special ) );
        CHECK_FALSE( id_only.matches( *overmap_special_test_excl_allowed_special ) );

        const JsonValue jv_flag_only = json_loader::from_string( R"({
            "radius": 10,
            "flags": [ "TEST_EXCL_RADIUS_FLAG" ]
        })" );
        landmark_exclusion_zone flag_only;
        flag_only.deserialize( jv_flag_only.get_object() );
        CHECK( flag_only.matches( *overmap_special_test_excl_blocked_special ) );
        CHECK_FALSE( flag_only.matches( *overmap_special_test_excl_allowed_special ) );

        const JsonValue jv_unmatched = json_loader::from_string( R"({
            "radius": 10,
            "flags": [ "NONEXISTENT_TEST_FLAG" ]
        })" );
        landmark_exclusion_zone unmatched;
        unmatched.deserialize( jv_unmatched.get_object() );
        CHECK_FALSE( unmatched.matches( *overmap_special_test_excl_blocked_special ) );
        CHECK_FALSE( unmatched.matches( *overmap_special_test_excl_allowed_special ) );
    }

    SECTION( "place_specials enforces exclusion zone radius while allowing non-matching specials" ) {
        on_out_of_scope cleanup( []() {
            overmap_buffer.clear();
        } );

        overmap_buffer.clear();
        const point_abs_om target_om = find_unused_land_om();
        overmap_buffer.global_state.landmarks_planned = true;

        // Matching specials should still spawn outside radius 45, never at or inside it,
        // while non-matching specials remain unaffected.
        overmap_buffer.global_state.planned_landmarks.emplace(
            overmap_landmark_test_landmark_excl_radius,
            planned_landmark{
                overmap_landmark_test_landmark_excl_radius,
                overmap_special_test_planned_special,
                target_om,
                std::nullopt,
                planned_landmark_status::PLANNED
            } );

        const overmap_special blocked_copy =
            copy_special_with_occurrences( overmap_special_test_excl_blocked_special, 0, 20 );
        const overmap_special allowed_copy =
            copy_special_with_occurrences( overmap_special_test_excl_allowed_special, 0, 3 );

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
            CAPTURE( pos );
            CAPTURE( *landmark_pos );
            CHECK( trig_dist( pos.raw(), landmark_pos->raw() ) > 45.0f );
        }
    }
}
