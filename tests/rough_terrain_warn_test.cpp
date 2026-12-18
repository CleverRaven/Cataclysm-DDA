#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "avatar.h"
#include "bodypart.h"
#include "cata_catch.h"
#include "coordinates.h"
#include "damage.h"
#include "enums.h"
#include "game.h"
#include "item.h"
#include "map.h"
#include "map_helpers.h"
#include "mapdata.h"
#include "player_helpers.h"
#include "point.h"
#include "type_id.h"

static const damage_type_id damage_bash( "bash" );
static const damage_type_id damage_cut( "cut" );

static const furn_str_id furn_f_rubble_volc( "f_rubble_volc" );
static const furn_str_id furn_f_wreckage( "f_wreckage" );

static const itype_id itype_test_rough_boots( "test_rough_boots" );
static const itype_id itype_test_rough_legguards( "test_rough_legguards" );
static const itype_id itype_test_sharp_full_armor( "test_sharp_full_armor" );

static const proficiency_id proficiency_prof_parkour( "prof_parkour" );

static const ter_str_id ter_t_grass( "t_grass" );
static const ter_str_id ter_t_shrub_blackberry( "t_shrub_blackberry" );

static bool has_sufficient_leg_bash_armor( const avatar &u )
{
    std::vector<bodypart_id> parts = u.get_all_body_parts_of_type( bp_type::leg );
    const std::vector<bodypart_id> feet = u.get_all_body_parts_of_type( bp_type::foot );
    parts.insert( parts.end(), feet.begin(), feet.end() );
    return std::all_of( parts.begin(), parts.end(), [&u]( const bodypart_id & bp ) {
        return u.get_armor_type( damage_bash, bp ) >= 5;
    } );
}

static bool is_immune_to_sharp_cut( const avatar &u )
{
    const std::vector<bodypart_id> all_bps = u.get_all_body_parts();
    return std::all_of( all_bps.begin(), all_bps.end(), [&u]( const bodypart_id & bp ) {
        return u.immune_to( bp, { damage_cut, 10 } );
    } );
}

TEST_CASE( "dangerous_terrain_rough_and_sharp_warnings", "[dangerous_terrain][map]" )
{
    clear_map();
    clear_avatar();

    map &here = get_map();
    avatar &u = get_avatar();

    const tripoint_bub_ms origin( 60, 60, 0 );
    const tripoint_bub_ms dest = origin + tripoint::east;

    here.ter_set( origin, ter_t_grass );
    here.furn_set( origin, furn_str_id::NULL_ID() );
    here.ter_set( dest, ter_t_grass );
    here.furn_set( dest, furn_str_id::NULL_ID() );
    u.setpos( here, origin );

    REQUIRE_FALSE( g->is_dangerous_tile( dest ) );

    SECTION( "rough terrain warning and bypasses" ) {
        here.furn_set( dest, furn_f_rubble_volc );
        REQUIRE( here.has_flag( ter_furn_flag::TFLAG_ROUGH, dest ) );
        REQUIRE_FALSE( here.has_flag( ter_furn_flag::TFLAG_SHARP, dest ) );

        SECTION( "warns unarmored character stepping from safe tile" ) {
            REQUIRE_FALSE( has_sufficient_leg_bash_armor( u ) );
            CHECK( g->is_dangerous_tile( dest ) );
        }

        SECTION( "does not warn when already standing on rough terrain" ) {
            here.furn_set( origin, furn_f_rubble_volc );
            CHECK_FALSE( g->is_dangerous_tile( dest ) );
        }

        SECTION( "still warns with parkour prof" ) {
            u.add_proficiency( proficiency_prof_parkour, true );
            CHECK( g->is_dangerous_tile( dest ) );
        }

        SECTION( "still warns when only feet are armored and legs are exposed" ) {
            u.wear_item( item( itype_test_rough_boots ), false );
            REQUIRE_FALSE( has_sufficient_leg_bash_armor( u ) );
            CHECK( g->is_dangerous_tile( dest ) );
        }

        SECTION( "does not warn when legs and feet have sufficient bash armor" ) {
            u.wear_item( item( itype_test_rough_boots ), false );
            u.wear_item( item( itype_test_rough_legguards ), false );
            REQUIRE( has_sufficient_leg_bash_armor( u ) );
            CHECK_FALSE( g->is_dangerous_tile( dest ) );
        }
    }

    SECTION( "sharp terrain warning and bypasses" ) {
        here.ter_set( dest, ter_t_shrub_blackberry );
        REQUIRE( here.has_flag( ter_furn_flag::TFLAG_SHARP, dest ) );
        REQUIRE_FALSE( here.has_flag( ter_furn_flag::TFLAG_ROUGH, dest ) );

        SECTION( "warns unarmored character stepping from safe tile" ) {
            REQUIRE_FALSE( is_immune_to_sharp_cut( u ) );
            CHECK( g->is_dangerous_tile( dest ) );
        }

        SECTION( "does not warn when already standing on sharp terrain" ) {
            here.ter_set( origin, ter_t_shrub_blackberry );
            CHECK_FALSE( g->is_dangerous_tile( dest ) );
        }

        SECTION( "still warn with parkour prof" ) {
            u.add_proficiency( proficiency_prof_parkour, true );
            CHECK( g->is_dangerous_tile( dest ) );
        }

        SECTION( "still warns when only legs and feet are armored" ) {
            u.wear_item( item( itype_test_rough_boots ), false );
            u.wear_item( item( itype_test_rough_legguards ), false );
            REQUIRE_FALSE( is_immune_to_sharp_cut( u ) );
            CHECK( g->is_dangerous_tile( dest ) );
        }

        SECTION( "does not warn when all body parts are immune to cut 10" ) {
            u.wear_item( item( itype_test_sharp_full_armor ), false );
            REQUIRE( is_immune_to_sharp_cut( u ) );
            CHECK_FALSE( g->is_dangerous_tile( dest ) );
        }
    }

    SECTION( "combined rough and sharp tile (metal wreckage)" ) {
        here.furn_set( dest, furn_f_wreckage );
        REQUIRE( here.has_flag( ter_furn_flag::TFLAG_ROUGH, dest ) );
        REQUIRE( here.has_flag( ter_furn_flag::TFLAG_SHARP, dest ) );

        SECTION( "warns unarmored character" ) {
            CHECK( g->is_dangerous_tile( dest ) );
        }

        SECTION( "falls through to sharp warning when only legs and feet are protected" ) {
            u.wear_item( item( itype_test_rough_boots ), false );
            u.wear_item( item( itype_test_rough_legguards ), false );
            REQUIRE( has_sufficient_leg_bash_armor( u ) );
            REQUIRE_FALSE( is_immune_to_sharp_cut( u ) );
            CHECK( g->is_dangerous_tile( dest ) );
        }

        SECTION( "does not warn when protected against both rough and sharp" ) {
            u.wear_item( item( itype_test_sharp_full_armor ), false );
            REQUIRE( has_sufficient_leg_bash_armor( u ) );
            REQUIRE( is_immune_to_sharp_cut( u ) );
            CHECK_FALSE( g->is_dangerous_tile( dest ) );
        }
    }
}
