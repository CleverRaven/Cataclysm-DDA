#include <array>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "bodypart.h"
#include "cata_catch.h"
#include "character.h"
#include "coordinates.h"
#include "creature.h"
#include "enum_traits.h"
#include "mtype.h"
#include "npc.h"
#include "player_helpers.h"
#include "rng.h"
#include "test_statistics.h"
#include "type_id.h"

static const json_character_flag json_flag_LIMB_LOWER( "LIMB_LOWER" );
static const json_character_flag json_flag_LIMB_UPPER( "LIMB_UPPER" );

static const mtype_id mon_fish_rainbow_trout( "mon_fish_rainbow_trout" );
static const mtype_id mon_zombie( "mon_zombie" );
static const mtype_id mon_zombie_cop( "mon_zombie_cop" );

struct hit_weights {
    // expected weight when only lower body parts are attacked
    float weight_lower;
    // expected weight when both lower and upper body parts are attacked
    float weight_base;

    float max_weight_lower;
    float max_weight_base;

    // how many times this body part was actually hit in testing
    int actual_hits;

    float get_expected_weight( const bool can_attack_high, const bool max ) const;
};

float hit_weights::get_expected_weight( const bool can_attack_high, const bool max ) const
{
    if( max ) {
        if( can_attack_high ) {
            return max_weight_base;
        } else {
            return max_weight_lower;
        }
    } else {
        if( can_attack_high ) {
            return weight_base;
        } else {
            return weight_lower;
        }
    }
}

static void calculate_bodypart_distribution( const bool can_attack_high,
        const int hit_roll, const bool max )
{
    INFO( "hit roll = " << hit_roll );
    std::unordered_map<bodypart_id, hit_weights> expected_weights = {
        // { bodypart_id,   { weight_lower, weight_base, max_weight_lower, max_weight_base, actual_hits } }
        { body_part_torso,  { 36, 36, 3600, 3600, 0 } },
        { body_part_head,   { 0, 4, 0, 1004.75, 0 } },
        { body_part_eyes,   { 0, 0.5, 0, 99.77, 0 } },
        { body_part_mouth,  { 0, 0.5, 0, 99.77, 0 } },
        { body_part_arm_l,  { 13, 13, 1032.63, 1032.63, 0 } },
        { body_part_arm_r,  { 13, 13, 1032.63, 1032.63, 0 } },
        { body_part_hand_l, { 1.5, 1.5, 237.74, 237.74, 0 } },
        { body_part_hand_r, { 1.5, 1.5, 237.74, 237.74, 0 } },
        { body_part_leg_l,  { 39, 13, 2460.73, 820.24, 0 } },
        { body_part_leg_r,  { 39, 13, 2460.73, 820.24, 0 } },
        { body_part_foot_l, { 6, 2, 238.86, 79.62, 0 } },
        { body_part_foot_r, { 6, 2, 238.86, 79.62, 0 } }
    };

    npc &defender = spawn_npc( point_bub_ms::zero, "thug" );
    clear_character( defender );
    REQUIRE( defender.has_bodypart_with_flag( json_flag_LIMB_LOWER ) );
    REQUIRE( defender.has_bodypart_with_flag( json_flag_LIMB_UPPER ) );

    const int num_tests = 15000;

    for( int i = 0; i < num_tests; ++i ) {
        expected_weights[defender.select_body_part( -1, -1, can_attack_high, hit_roll )].actual_hits++;
    }

    float total_weight = 0.0f;
    for( const std::pair<const bodypart_id, hit_weights> &pair : expected_weights ) {
        total_weight += pair.second.get_expected_weight( can_attack_high, max );
    }

    int j = 0;
    for( const std::pair<const bodypart_id, hit_weights> &weight : expected_weights ) {
        INFO( body_part_name( weight.first ) );
        const float expected_weight = weight.second.get_expected_weight( can_attack_high, max );
        const double expected_proportion = expected_weight / total_weight;
        CHECK_THAT( weight.second.actual_hits, IsBinomialObservation( num_tests, expected_proportion ) );
        j++;
    }
}

TEST_CASE( "Check_distribution_of_attacks_to_body_parts_for_attackers_who_can_not_attack_upper_limbs",
           "[anatomy]" )
{
    rng_set_engine_seed( 4242424242 );

    calculate_bodypart_distribution( false, 0, false );
    calculate_bodypart_distribution( false, 1, false );
    calculate_bodypart_distribution( false, 100, true );
}

TEST_CASE( "Check_distribution_of_attacks_to_body_parts_for_attackers_who_can_attack_upper_limbs",
           "[anatomy]" )
{
    rng_set_engine_seed( 4242424242 );

    calculate_bodypart_distribution( true, 0, false );
    calculate_bodypart_distribution( true, 1, false );
    calculate_bodypart_distribution( true, 100, true );
}

TEST_CASE( "body_part_sorting_all", "[bodypart]" )
{
    std::vector<bodypart_id> expected = {
        body_part_head, body_part_eyes, body_part_mouth,
        body_part_torso,
        body_part_arm_l, body_part_hand_l,
        body_part_arm_r, body_part_hand_r,
        body_part_leg_l, body_part_foot_l,
        body_part_leg_r, body_part_foot_r
    };
    std::vector<bodypart_id> observed =
        get_player_character().get_all_body_parts( get_body_part_flags::sorted );
    CHECK( observed == expected );
}

TEST_CASE( "body_part_sorting_main", "[bodypart]" )
{
    std::vector<bodypart_id> expected = {
        body_part_head, body_part_torso,
        body_part_arm_l, body_part_arm_r,
        body_part_leg_l, body_part_leg_r
    };
    std::vector<bodypart_id> observed =
        get_player_character().get_all_body_parts(
            get_body_part_flags::sorted | get_body_part_flags::only_main );
    CHECK( observed == expected );
}

TEST_CASE( "mtype_species_test", "[monster]" )
{
    CHECK( mon_zombie->same_species( *mon_zombie ) );
    CHECK( mon_zombie->same_species( *mon_zombie_cop ) );
    CHECK( mon_zombie_cop->same_species( *mon_zombie ) );

    CHECK_FALSE( mon_zombie->same_species( *mon_fish_rainbow_trout ) );
    CHECK_FALSE( mon_fish_rainbow_trout->same_species( *mon_zombie ) );
}
