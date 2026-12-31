#include <cmath>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "activity_actor_definitions.h"
#include "avatar.h"
#include "bodypart.h"
#include "calendar.h"
#include "cata_catch.h"
#include "cata_scope_helpers.h"
#include "coordinates.h"
#include "damage.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "item.h"
#include "json.h"
#include "json_loader.h"
#include "map.h"
#include "map_helpers.h"
#include "math_parser_diag_value.h"
#include "options_helpers.h"
#include "player_helpers.h"
#include "type_id.h"
#include "wound.h"

static const damage_type_id damage_bash( "bash" );
static const damage_type_id damage_cut( "cut" );
static const damage_type_id damage_test_wound_dmg( "test_wound_dmg" );
static const damage_type_id damage_test_wound_dmg_derived( "test_wound_dmg_derived" );
static const damage_type_id damage_test_wound_dmg_second( "test_wound_dmg_second" );

static const efftype_id effect_incorporeal( "incorporeal" );
static const efftype_id effect_narcosis( "narcosis" );

static const flag_id json_flag_NO_PASSIVE_PROGRESS( "NO_PASSIVE_PROGRESS" );
static const flag_id json_flag_TEST_WOUND_EXCLUDED( "TEST_WOUND_EXCLUDED" );

static const itype_id itype_test_wound_armor( "test_wound_armor" );
static const itype_id itype_test_wound_bandage( "test_wound_bandage" );

static const limb_score_id limb_score_manip( "manip" );
static const limb_score_id limb_score_move_speed( "move_speed" );

static const trait_id trait_test_wound_flag_trait( "test_wound_flag_trait" );

static const wound_fix_id wound_fix_test_wound_bandage_fix( "test_wound_bandage_fix" );
static const wound_fix_id
wound_fix_test_wound_multi_applicable_fix( "test_wound_multi_applicable_fix" );
static const wound_fix_id wound_fix_test_wound_replace_fix( "test_wound_replace_fix" );
static const wound_fix_id
wound_fix_test_wound_stage_2_bandage_fix( "test_wound_stage_2_bandage_fix" );
static const wound_fix_id wound_fix_test_wound_z_bandage_fix( "test_wound_z_bandage_fix" );

static const wound_timer_flag_id json_flag_BANDAGED( "BANDAGED" );
static const wound_timer_flag_id json_flag_CLEANED( "CLEANED" );

static const wound_type_id wound_test_wound_armor_pen( "test_wound_armor_pen" );
static const wound_type_id wound_test_wound_armor_pen_end( "test_wound_armor_pen_end" );
static const wound_type_id wound_test_wound_bleeding( "test_wound_bleeding" );
static const wound_type_id wound_test_wound_chance_zero( "test_wound_chance_zero" );
static const wound_type_id wound_test_wound_dual_timers( "test_wound_dual_timers" );
static const wound_type_id wound_test_wound_dual_timers_rev( "test_wound_dual_timers_rev" );
static const wound_type_id wound_test_wound_eoc_delete( "test_wound_eoc_delete" );
static const wound_type_id wound_test_wound_from_dmg_arm_only( "test_wound_from_dmg_arm_only" );
static const wound_type_id wound_test_wound_from_dmg_heavy( "test_wound_from_dmg_heavy" );
static const wound_type_id
wound_test_wound_from_dmg_leg_flagged( "test_wound_from_dmg_leg_flagged" );
static const wound_type_id wound_test_wound_from_dmg_light( "test_wound_from_dmg_light" );
static const wound_type_id wound_test_wound_multi_prog( "test_wound_multi_prog" );
static const wound_type_id wound_test_wound_no_passive( "test_wound_no_passive" );
static const wound_type_id wound_test_wound_perm_end( "test_wound_perm_end" );
static const wound_type_id wound_test_wound_perm_healing( "test_wound_perm_healing" );
static const wound_type_id wound_test_wound_stage_1( "test_wound_stage_1" );
static const wound_type_id wound_test_wound_stage_2( "test_wound_stage_2" );
static const wound_type_id wound_test_wound_tie_timers( "test_wound_tie_timers" );
static const wound_type_id wound_test_wound_untreated( "test_wound_untreated" );
static const wound_type_id wound_test_wound_zero_prog( "test_wound_zero_prog" );

TEST_CASE( "wound_hp_retention_and_stage_handoff", "[wound]" )
{
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *bp = you.get_part( body_part_arm_l );
    REQUIRE( bp != nullptr );

    // test_wound_stage_2 (10h) -> test_wound_stage_1 (20h) => hp_retention = 20 / 30 = 2/3
    constexpr float initial_dmg = 25.f;
    constexpr float expected_ret = 2.f / 3.f;
    REQUIRE( wound_test_wound_stage_2->get_hp_retention() == Approx( expected_ret ) );
    REQUIRE( wound_test_wound_stage_1->get_hp_retention() == Approx( 0.f ) );

    bp->add_wound( wound_test_wound_stage_2, you, initial_dmg );
    bp->set_hp_cur( bp->get_hp_max() - static_cast<int>( initial_dmg ) );
    REQUIRE( bp->get_wounds().size() == 1 );

    const float stage1_dur = to_seconds<float>( bp->get_wounds().front().get_healing_time() );
    REQUIRE( stage1_dur == Approx( to_seconds<float>( 10_hours ) ) );

    // Halfway through stage 2: HP damage interpolates halfway from 25.0 to 16.6667
    you.mod_wounds( stage1_dur * 0.5f, wound_timer_filter{} );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().type == wound_test_wound_stage_2 );
    CHECK( bp->get_wounds().front().get_hp_damage() ==
           Approx( initial_dmg * ( 1.f - 0.5f * ( 1.f - expected_ret ) ) ).margin( 0.01f ) );

    // Should hand off exactly 25 * 2/3 = 16.6667
    you.mod_wounds( stage1_dur * 0.5f + 1.f, wound_timer_filter{} );
    REQUIRE( bp->get_wounds().size() == 1 );
    const wound &stage1 = bp->get_wounds().front();
    CHECK( stage1.type == wound_test_wound_stage_1 );
    CHECK( stage1.get_hp_damage() == Approx( initial_dmg * expected_ret ).margin( 0.01f ) );
    CHECK( bp->get_hp_cur() == bp->get_hp_max() - bp->get_wound_hp_damage() );

    // Interpolates smoothly to 0 and restore remaining limb HP on last stage
    const float stage2_dur = to_seconds<float>( stage1.get_healing_time() );
    REQUIRE( stage2_dur == Approx( to_seconds<float>( 20_hours ) ) );

    you.mod_wounds( stage2_dur * 0.5f, wound_timer_filter{} );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().get_hp_damage() ==
           Approx( initial_dmg * expected_ret * 0.5f ).margin( 0.01f ) );

    you.mod_wounds( stage2_dur * 0.5f + 1.f, wound_timer_filter{} );
    CHECK( bp->get_wounds().empty() );
    CHECK( bp->get_hp_cur() == bp->get_hp_max() );
}

TEST_CASE( "passive_wound_healing_restores_hp", "[wound]" )
{
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *bp = you.get_part( body_part_arm_l );
    REQUIRE( bp != nullptr );

    SECTION( "passive_ticks_restore_wound_hp_without_drift" ) {
        // 15 dmg over 20h = 0.75 HP/tick so ticks cross fractional rounding boundaries
        constexpr int initial_dmg = 15;
        bp->add_wound( wound_test_wound_stage_1, you, static_cast<float>( initial_dmg ) );
        bp->set_hp_cur( bp->get_hp_max() - initial_dmg );
        REQUIRE( bp->get_wounds().size() == 1 );

        // Tick passively in 1-hour increments across the 20-hour wound
        for( int h = 0; h < 10; h++ ) {
            bp->update_wounds( you, 1_hours );
        }
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_hp_cur() == bp->get_hp_max() - bp->get_wound_hp_damage() );
        CHECK( bp->get_hp_cur() == bp->get_hp_max() - 8 );

        for( int h = 0; h < 10; h++ ) {
            bp->update_wounds( you, 1_hours );
        }
        CHECK( bp->get_wounds().empty() );
        CHECK( bp->get_hp_cur() == bp->get_hp_max() );
        CHECK( bp->get_healed_total() == initial_dmg );
    }

    SECTION( "passive_wound_healing_does_not_revive_broken_limb" ) {
        bp->add_wound( wound_test_wound_stage_1, you, 20.f );
        bp->set_hp_cur( 0 );

        bp->update_wounds( you, 20_hours );
        CHECK( bp->get_wounds().empty() );
        CHECK( bp->get_hp_cur() == 0 );
    }

    SECTION( "regen_does_not_deal_negative_healing_when_hp_exceeds_wound_cap" ) {
        bp->add_wound( wound_test_wound_stage_1, you, 20.f );
        const int full_hp = bp->get_hp_max();
        REQUIRE( bp->get_hp_cur() == full_hp );

        you.regen( 1 );
        CHECK( bp->get_hp_cur() == full_hp );
    }
}

TEST_CASE( "wound_pain_interpolation_and_narcosis", "[wound]" )
{
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *bp = you.get_part( body_part_arm_l );
    REQUIRE( bp != nullptr );

    SECTION( "multi_stage_pain_scales_and_survives_narcosis" ) {
        // test_wound_stage_2 (pain 20) -> test_wound_stage_1 (pain 10) => pain_retention = 0.5
        REQUIRE( wound_test_wound_stage_2->get_pain_retention() == Approx( 0.5f ) );

        bp->add_wound( wound_test_wound_stage_2, you, 25.f );
        REQUIRE( bp->get_wounds().size() == 1 );

        const float initial_pain = bp->get_wounds().front().get_pain_raw();
        REQUIRE( initial_pain > 0.f );

        const float dur = to_seconds<float>( 10_hours );
        you.mod_wounds( dur * 0.5f, wound_timer_filter{} );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().get_pain_scaled() == Approx( initial_pain * 0.75f ).margin(
                   0.01f ) );

        // Narcosis kills pain
        you.add_effect( effect_narcosis, 1_hours );
        CHECK( bp->get_wounds().front().get_pain( &you ) == 0 );
        CHECK( bp->get_wounds().front().get_pain_scaled() > 0.f );

        you.mod_wounds( dur * 0.5f + 1.f, wound_timer_filter{} );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().type == wound_test_wound_stage_1 );
        CHECK( bp->get_wounds().front().get_pain_raw() == Approx( initial_pain * 0.5f ).margin( 0.01f ) );
        CHECK( bp->get_wounds().front().get_pain( &you ) == 0 );

        // Once narcosis ends, real pain returns
        you.remove_effect( effect_narcosis );
        CHECK( bp->get_wounds().front().get_pain( &you ) ==
               static_cast<int>( std::lround( initial_pain * 0.5f ) ) );
    }

    SECTION( "permanent_end_state_keeps_permanent_pain_and_limb_penalty" ) {
        // test_wound_perm_healing (pain 50, manip 0.9) --> test_wound_perm_end (pain 10, manip 0.5, no timer)
        REQUIRE( wound_test_wound_perm_healing->get_hp_retention() == Approx( 0.f ) );
        REQUIRE( wound_test_wound_perm_healing->get_pain_retention() == Approx( 0.2f ) );

        bp->add_wound( wound_test_wound_perm_healing, you, 20.f );
        REQUIRE( bp->get_wounds().size() == 1 );
        const float initial_pain = bp->get_wounds().front().get_pain_raw();
        REQUIRE( initial_pain > 0.f );

        // Halfway through healing stage: interpolates toward permanent end-state (pain 0.6x, manip 0.7)
        you.mod_wounds( to_seconds<float>( 5_hours ), wound_timer_filter{} );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().get_pain_scaled() == Approx( initial_pain * 0.6f ).margin(
                   0.01f ) );
        CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_manip ).second ==
               Approx( 0.7f ).margin( 0.005f ) );

        you.mod_wounds( to_seconds<float>( 5_hours ) + 1.f, wound_timer_filter{} );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().type == wound_test_wound_perm_end );
        CHECK( bp->get_wounds().front().get_pain_raw() == Approx( initial_pain * 0.2f ).margin( 0.01f ) );
        CHECK( bp->get_wounds().front().get_hp_damage() == Approx( 0.f ) );
        CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_manip ).second ==
               Approx( 0.5f ) );

        // Advancing time further on the permanent wound does not decay its maluses
        you.mod_wounds( to_seconds<float>( 100_hours ), wound_timer_filter{} );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().get_pain_raw() == Approx( initial_pain * 0.2f ).margin( 0.01f ) );
        CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_manip ).second ==
               Approx( 0.5f ) );
    }
}

TEST_CASE( "wound_limb_score_interpolation", "[wound]" )
{
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *bp = you.get_part( body_part_leg_l );
    REQUIRE( bp != nullptr );

    // test_wound_stage_2 (manip 0.3, move_speed 0.4) -> test_wound_stage_1 (manip 0.1, move_speed 0.2)
    // Keep limb at 100% HP (with 0.f hp_damage) to verify wounds apply full penalties on healthy limbs
    bp->add_wound( wound_test_wound_stage_2, you, 0.f );
    REQUIRE( bp->get_hp_cur() == bp->get_hp_max() );
    REQUIRE( bp->get_wounds().size() == 1 );

    const float dur = to_seconds<float>( 10_hours );
    const float base_move_score = body_part_leg_l->get_limb_score( limb_score_move_speed );

    CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_manip ).second ==
           Approx( 0.3f ) );
    CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_move_speed ).second ==
           Approx( 0.4f ) );
    CHECK( bp->get_limb_score( you, limb_score_move_speed ) ==
           Approx( base_move_score * 0.6f ).margin( 0.005f ) );

    // Halfway through stage 2: manip -> 0.20, move_speed -> 0.30
    you.mod_wounds( dur * 0.5f, wound_timer_filter{} );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_manip ).second ==
           Approx( 0.2f ).margin( 0.005f ) );
    CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_move_speed ).second ==
           Approx( 0.3f ).margin( 0.005f ) );
    CHECK( bp->get_limb_score( you, limb_score_move_speed ) ==
           Approx( base_move_score * 0.7f ).margin( 0.005f ) );

    // After transitioning to stage 1: starts continuously at manip 0.10, move_speed 0.20
    you.mod_wounds( dur * 0.5f + 1.f, wound_timer_filter{} );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().type == wound_test_wound_stage_1 );
    CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_manip ).second ==
           Approx( 0.1f ) );
    CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_move_speed ).second ==
           Approx( 0.2f ) );
    CHECK( bp->get_limb_score( you, limb_score_move_speed ) ==
           Approx( base_move_score * 0.8f ).margin( 0.005f ) );

    // Halfway through stage 1: manip -> 0.05, move_speed -> 0.10
    you.mod_wounds( to_seconds<float>( 10_hours ), wound_timer_filter{} );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_manip ).second ==
           Approx( 0.05f ).margin( 0.002f ) );
    CHECK( bp->get_wounds().front().get_limb_score_penalty( limb_score_move_speed ).second ==
           Approx( 0.1f ).margin( 0.002f ) );
    CHECK( bp->get_limb_score( you, limb_score_move_speed ) ==
           Approx( base_move_score * 0.9f ).margin( 0.005f ) );
}

TEST_CASE( "wound_fix_handles_multiple_identical_wounds", "[wound]" )
{
    clear_map_without_vision();
    clear_avatar();
    avatar &you = get_avatar();
    map &here = get_map();
    bodypart *bp = you.get_part( body_part_arm_l );
    REQUIRE( bp != nullptr );

    auto count_bandages_on_ground = [&]() {
        int count = 0;
        for( const item &it : here.i_at( you.pos_bub() ) ) {
            if( it.typeId() == itype_test_wound_bandage ) {
                ++count;
            }
        }
        return count;
    };

    SECTION( "timer_fix_bandages_all_copies_and_skips_already_treated" ) {
        bp->add_wound( wound_test_wound_stage_1, you, 5.f );
        bp->add_wound( wound_test_wound_stage_1, you, 6.f );
        bp->add_wound( wound_test_wound_stage_1, you, 7.f );
        REQUIRE( bp->get_wounds().size() == 3 );

        for( int i = 0; i < 5; ++i ) {
            here.add_item( you.pos_bub(), item( itype_test_wound_bandage ) );
        }
        you.invalidate_crafting_inventory();

        // Treat 1 of 3 first
        you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                             wound_test_wound_stage_1, wound_fix_test_wound_bandage_fix, 1 ) );
        process_activity( you );

        int bandaged = 0;
        for( const wound &wd : bp->get_wounds() ) {
            if( wd.has_timer_flag( json_flag_BANDAGED ) && wd.has_timer_flag( json_flag_CLEANED ) ) {
                ++bandaged;
            }
        }
        CHECK( bandaged == 1 );
        CHECK( count_bandages_on_ground() == 4 );

        // Treat the remaining 2 copies
        you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                             wound_test_wound_stage_1, wound_fix_test_wound_bandage_fix, 2 ) );
        process_activity( you );

        bandaged = 0;
        for( const wound &wd : bp->get_wounds() ) {
            if( wd.has_timer_flag( json_flag_BANDAGED ) && wd.has_timer_flag( json_flag_CLEANED ) ) {
                ++bandaged;
            }
        }
        CHECK( bandaged == 3 );
        CHECK( count_bandages_on_ground() == 2 );
        CHECK_FALSE( bp->has_fixable_wound() );

        // Re-running when all copies are already treated should consume nothing
        you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                             wound_test_wound_stage_1, wound_fix_test_wound_bandage_fix, 1 ) );
        process_activity( you );
        CHECK( count_bandages_on_ground() == 2 );
    }

    SECTION( "replacement_fix_preserves_individual_hp_damage" ) {
        bp->add_wound( wound_test_wound_untreated, you, 15.f );
        bp->add_wound( wound_test_wound_untreated, you, 18.f );
        bp->add_wound( wound_test_wound_untreated, you, 12.f );
        REQUIRE( bp->get_wounds().size() == 3 );

        you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                             wound_test_wound_untreated, wound_fix_test_wound_replace_fix, 3 ) );
        process_activity( you );

        REQUIRE( bp->get_wounds().size() == 3 );
        CHECK( bp->get_wounds()[0].type == wound_test_wound_stage_1 );
        CHECK( bp->get_wounds()[1].type == wound_test_wound_stage_1 );
        CHECK( bp->get_wounds()[2].type == wound_test_wound_stage_1 );
        CHECK( bp->get_wounds()[0].get_hp_damage() == Approx( 15.f ) );
        CHECK( bp->get_wounds()[1].get_hp_damage() == Approx( 18.f ) );
        CHECK( bp->get_wounds()[2].get_hp_damage() == Approx( 12.f ) );
    }

    SECTION( "timer_fix_handles_multi_type_wounds_applicable" ) {
        bp->add_wound( wound_test_wound_stage_2, you, 20.f );
        bp->add_wound( wound_test_wound_stage_1, you, 10.f );
        REQUIRE( bp->get_wounds().size() == 2 );

        for( int i = 0; i < 3; ++i ) {
            here.add_item( you.pos_bub(), item( itype_test_wound_bandage ) );
        }
        you.invalidate_crafting_inventory();

        you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                             wound_test_wound_stage_2, wound_fix_test_wound_multi_applicable_fix, 2 ) );
        process_activity( you );

        REQUIRE( bp->get_wounds().size() == 2 );
        CHECK( bp->get_wounds()[0].has_timer_flag( json_flag_CLEANED ) );
        CHECK( bp->get_wounds()[1].has_timer_flag( json_flag_CLEANED ) );
        CHECK( count_bandages_on_ground() == 1 );
    }
}

TEST_CASE( "wound_bandaging_speed_carryover_and_grace_period", "[wound]" )
{
    clear_map_without_vision();
    clear_avatar();
    avatar &you = get_avatar();
    map &here = get_map();
    bodypart *bp = you.get_part( body_part_arm_l );
    REQUIRE( bp != nullptr );

    bp->add_wound( wound_test_wound_stage_2, you, 24.f );
    REQUIRE( bp->get_wounds().size() == 1 );

    for( int i = 0; i < 4; ++i ) {
        here.add_item( you.pos_bub(), item( itype_test_wound_bandage ) );
    }
    you.invalidate_crafting_inventory();

    // First clean only (CLEANED), then upgrade to BANDAGED+CLEANED (12h, 3h grace)
    // Upgrading must replace the superseded CLEANED timer rather than leaving both active
    you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                         wound_test_wound_stage_2, wound_fix_test_wound_multi_applicable_fix, 1 ) );
    process_activity( you );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().progress_timer.size() == 2 );

    you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                         wound_test_wound_stage_2, wound_fix_test_wound_stage_2_bandage_fix, 1 ) );
    process_activity( you );

    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().progress_timer.size() == 2 );
    CHECK( bp->get_wounds().front().has_timer_flag( json_flag_BANDAGED ) );
    CHECK( bp->get_wounds().front().has_timer_flag( json_flag_CLEANED ) );
    CHECK_FALSE( wound_fix_test_wound_stage_2_bandage_fix->timer_allows_fix(
                     bp->get_wounds().front() ) );
    CHECK_FALSE( bp->get_wounds().front().is_fixable() );

    // 2h passive with BANDAGED (2x speed) advances 10h stage 2 by 4h (40%)
    bp->update_wounds( you, 2_hours );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().type == wound_test_wound_stage_2 );
    CHECK( bp->get_wounds().front().get_healing_progress() ==
           Approx( to_seconds<float>( 4_hours ) ).margin( 1.f ) );
    // 10h left on bandage (> 3h grace): still not re-fixable
    CHECK_FALSE( wound_fix_test_wound_stage_2_bandage_fix->timer_allows_fix(
                     bp->get_wounds().front() ) );
    CHECK_FALSE( bp->get_wounds().front().is_fixable() );

    // +3h passive (5h total elapsed): finishes stage 2 (10h/10h) and transitions to stage 1
    // Dynamic bandage timer must carry over with 5h progress already elapsed (7h left)
    bp->update_wounds( you, 3_hours );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().type == wound_test_wound_stage_1 );
    CHECK( bp->get_wounds().front().has_timer_flag( json_flag_BANDAGED ) );
    CHECK( bp->get_wounds().front().has_timer_flag( json_flag_CLEANED ) );
    CHECK_FALSE( wound_fix_test_wound_stage_2_bandage_fix->timer_allows_fix(
                     bp->get_wounds().front() ) );
    CHECK_FALSE( bp->get_wounds().front().is_fixable() );

    // +4h 1m passive (9h 1m elapsed on bandage => 2h 59m left <= 3h grace period)
    // Stage 1 (20h) also heals at 2x speed => ~8h 2m progress
    bp->update_wounds( you, 4_hours + 1_minutes );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().type == wound_test_wound_stage_1 );
    CHECK( bp->get_wounds().front().get_healing_progress() ==
           Approx( to_seconds<float>( 8_hours + 2_minutes ) ).margin( 1.f ) );
    CHECK( wound_fix_test_wound_stage_2_bandage_fix->timer_allows_fix(
               bp->get_wounds().front() ) );
    CHECK( bp->get_wounds().front().is_fixable() );

    // Re-bandaging during grace period with a different stage-1 fix replaces the inherited timer
    // instead of leaving duplicate BANDAGED+CLEANED timers side-by-side
    you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                         wound_test_wound_stage_1, wound_fix_test_wound_bandage_fix, 1 ) );
    process_activity( you );
    REQUIRE( bp->get_wounds().size() == 1 );
    CHECK( bp->get_wounds().front().progress_timer.size() == 2 );
    CHECK_FALSE( wound_fix_test_wound_bandage_fix->timer_allows_fix(
                     bp->get_wounds().front() ) );
    CHECK_FALSE( wound_fix_test_wound_stage_2_bandage_fix->timer_allows_fix(
                     bp->get_wounds().front() ) );
    CHECK_FALSE( bp->get_wounds().front().is_fixable() );
}

TEST_CASE( "wound_delete_timer_eoc_and_hp_restore", "[wound]" )
{
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *arm_bp = you.get_part( body_part_arm_l );
    bodypart *hand_bp = you.get_part( body_part_hand_l );
    REQUIRE( arm_bp != nullptr );
    REQUIRE( hand_bp != nullptr );

    // Put EOC+DELETE_WOUND wound on sub-part hand_l to exercise both old_type copy and main_part re-fetch
    hand_bp->add_wound( wound_test_wound_eoc_delete, you, 15.f );
    arm_bp->set_hp_cur( arm_bp->get_hp_max() - 15 );
    REQUIRE( hand_bp->get_wounds().size() == 1 );

    hand_bp->update_wounds( you, 4_hours );

    CHECK( hand_bp->get_wounds().empty() );
    CHECK( you.get_value( "test_wound_eoc_wound_id" ) == "test_wound_eoc_delete" );
    CHECK( you.get_value( "test_wound_eoc_bp_id" ) == "hand_l" );
    CHECK( arm_bp->get_hp_cur() == arm_bp->get_hp_max() );
}

TEST_CASE( "wound_serialize_deserialize_roundtrip", "[wound]" )
{
    clear_map_without_vision();
    clear_avatar();
    avatar &you = get_avatar();
    map &here = get_map();
    bodypart *bp = you.get_part( body_part_arm_l );
    REQUIRE( bp != nullptr );

    restore_on_out_of_scope<int> restore_ver( savegame_loading_version );
    savegame_loading_version = savegame_version;

    // Create wound with fractional hp_damage, non-zero progress, and an active dynamic timer
    bp->add_wound( wound_test_wound_stage_2, you, 17.5f );
    here.add_item( you.pos_bub(), item( itype_test_wound_bandage ) );
    you.invalidate_crafting_inventory();
    you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                         wound_test_wound_stage_2, wound_fix_test_wound_stage_2_bandage_fix, 1 ) );
    process_activity( you );
    bp->update_wounds( you, 2_hours );

    REQUIRE( bp->get_wounds().size() == 1 );
    const wound &orig = bp->get_wounds().front();
    REQUIRE( orig.get_healing_progress() > 0.f );
    REQUIRE( orig.has_timer_flag( json_flag_BANDAGED ) );

    std::ostringstream ss;
    JsonOut jsout( ss );
    orig.serialize( jsout );

    wound restored;
    restored.deserialize( json_loader::from_string( ss.str() ).get_object() );

    CHECK( restored.type == orig.type );
    CHECK( restored.get_pain_raw() == Approx( orig.get_pain_raw() ) );
    CHECK( restored.get_pain_scaled() == Approx( orig.get_pain_scaled() ) );
    CHECK( restored.get_hp_damage() == Approx( orig.get_hp_damage() ) );
    CHECK( restored.get_healing_time() == orig.get_healing_time() );
    CHECK( restored.get_healing_progress() == Approx( orig.get_healing_progress() ) );
    REQUIRE( orig.progress_timer.size() == 2 );
    REQUIRE( restored.progress_timer.size() == orig.progress_timer.size() );
    for( const prog_timer_instance &entry : orig.progress_timer ) {
        REQUIRE( restored.progress_timer.count( entry.first ) == 1 );
        const wound_progress_timer &restored_timer = restored.progress_timer.at( entry.first );
        CHECK( restored_timer.duration == entry.second.duration );
        CHECK( restored_timer.progress == Approx( entry.second.progress ) );
    }
    CHECK( restored.has_timer_flag( json_flag_BANDAGED ) );
    CHECK( restored.has_timer_flag( json_flag_CLEANED ) );
}

TEST_CASE( "wound_mod_wounds_edge_cases", "[wound]" )
{
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *arm_l = you.get_part( body_part_arm_l );
    bodypart *arm_r = you.get_part( body_part_arm_r );
    REQUIRE( arm_l != nullptr );
    REQUIRE( arm_r != nullptr );

    SECTION( "no_passive_progress_requires_mod_wounds" ) {
        arm_l->add_wound( wound_test_wound_no_passive, you, 20.f );
        arm_l->set_hp_cur( arm_l->get_hp_max() - 20 );

        // Passive updates do not touch NO_PASSIVE_PROGRESS timers
        you.update_wounds( 20_hours );
        REQUIRE( arm_l->get_wounds().size() == 1 );
        CHECK( arm_l->get_wounds().front().get_healing_progress() == Approx( 0.f ) );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() - 20 );

        // mod_wounds advances it, restores HP, and reports exact seconds_used
        const float used1 = you.mod_wounds( to_seconds<float>( 5_hours ), wound_timer_filter{} );
        CHECK( used1 == Approx( to_seconds<float>( 5_hours ) ) );
        REQUIRE( arm_l->get_wounds().size() == 1 );
        CHECK( arm_l->get_wounds().front().get_healing_progress() ==
               Approx( to_seconds<float>( 5_hours ) ) );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() - 10 );

        const float used2 = you.mod_wounds( to_seconds<float>( 20_hours ), wound_timer_filter{} );
        CHECK( used2 == Approx( to_seconds<float>( 5_hours ) ) );
        CHECK( arm_l->get_wounds().empty() );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() );
    }

    SECTION( "negative_duration_rewinds_and_clamps_at_zero_without_reverting" ) {
        arm_l->add_wound( wound_test_wound_stage_2, you, 24.f );
        arm_l->set_hp_cur( arm_l->get_hp_max() - 24 );

        you.mod_wounds( to_seconds<float>( 5_hours ), wound_timer_filter{} );
        const int hp_after_heal = arm_l->get_hp_cur();
        REQUIRE( arm_l->get_wounds().front().get_healing_progress() ==
                 Approx( to_seconds<float>( 5_hours ) ) );

        // Rewind by 3h to 2h progress, HP is not removed
        const float rewound1 = you.mod_wounds( -to_seconds<float>( 3_hours ), wound_timer_filter{} );
        CHECK( rewound1 == Approx( to_seconds<float>( 3_hours ) ) );
        CHECK( arm_l->get_wounds().front().get_healing_progress() ==
               Approx( to_seconds<float>( 2_hours ) ) );
        CHECK( arm_l->get_hp_cur() == hp_after_heal );

        // Overshooting rewind clamps at 0
        const float rewound2 = you.mod_wounds( -to_seconds<float>( 10_hours ), wound_timer_filter{} );
        CHECK( rewound2 == Approx( to_seconds<float>( 2_hours ) ) );
        CHECK( arm_l->get_wounds().front().get_healing_progress() == Approx( 0.f ) );
        CHECK( arm_l->get_wounds().front().type == wound_test_wound_stage_2 );

        // Negative rewind at 0 does not revert to stage 2
        you.mod_wounds( to_seconds<float>( 10_hours ) + 1.f, wound_timer_filter{} );
        REQUIRE( arm_l->get_wounds().size() == 1 );
        REQUIRE( arm_l->get_wounds().front().type == wound_test_wound_stage_1 );

        const float rewound3 = you.mod_wounds( -to_seconds<float>( 5_hours ), wound_timer_filter{} );
        CHECK( rewound3 == Approx( 0.f ) );
        CHECK( arm_l->get_wounds().front().type == wound_test_wound_stage_1 );
        CHECK( arm_l->get_wounds().front().get_healing_progress() == Approx( 0.f ) );
    }

    SECTION( "max_targets_priority_order_and_same_limb_erasure" ) {
        // Deliberately add lowest priority first on the same limb
        CHECK_FALSE( you.is_bleeding( body_part_arm_l ) );
        arm_l->add_wound( wound_test_wound_stage_1, you, 5.f );    // idx 0: MINOR, 5 dmg
        arm_l->add_wound( wound_test_wound_stage_1, you, 15.f );   // idx 1: MINOR, 15 dmg
        arm_l->add_wound( wound_test_wound_no_passive, you, 5.f ); // idx 2: MAJOR, 5 dmg
        CHECK_FALSE( you.is_bleeding( body_part_arm_l ) );
        arm_l->add_wound( wound_test_wound_bleeding, you, 2.f );   // idx 3: bleeding MINOR, 2 dmg
        CHECK( you.is_bleeding( body_part_arm_l ) );
        REQUIRE( arm_l->get_wounds().size() == 4 );

        // max_targets = 1 picks bleeding first
        you.mod_wounds( to_seconds<float>( 1_hours ), wound_timer_filter{}, 1 );
        CHECK( arm_l->get_wounds()[0].get_healing_progress() == Approx( 0.f ) );
        CHECK( arm_l->get_wounds()[1].get_healing_progress() == Approx( 0.f ) );
        CHECK( arm_l->get_wounds()[2].get_healing_progress() == Approx( 0.f ) );
        CHECK( arm_l->get_wounds()[3].get_healing_progress() == Approx( to_seconds<float>( 1_hours ) ) );

        // max_targets = 2 picks bleeding + MAJOR
        you.mod_wounds( to_seconds<float>( 2_hours ), wound_timer_filter{}, 2 );
        CHECK( arm_l->get_wounds()[0].get_healing_progress() == Approx( 0.f ) );
        CHECK( arm_l->get_wounds()[1].get_healing_progress() == Approx( 0.f ) );
        CHECK( arm_l->get_wounds()[2].get_healing_progress() == Approx( to_seconds<float>( 2_hours ) ) );
        CHECK( arm_l->get_wounds()[3].get_healing_progress() == Approx( to_seconds<float>( 3_hours ) ) );

        // Completing both targets (idx 3 needs 7h, idx 2 needs 8h) erases both safely on the same limb
        const float used = you.mod_wounds( to_seconds<float>( 15_hours ), wound_timer_filter{}, 2 );
        CHECK( used == Approx( to_seconds<float>( 15_hours ) ) );
        REQUIRE( arm_l->get_wounds().size() == 2 );
        CHECK( arm_l->get_wounds()[0].get_hp_damage() == Approx( 5.f ) );
        CHECK( arm_l->get_wounds()[1].get_hp_damage() == Approx( 15.f ) );

        // Between two identical MINOR wounds, higher hp_damage wins priority
        you.mod_wounds( to_seconds<float>( 20_hours ), wound_timer_filter{}, 1 );
        REQUIRE( arm_l->get_wounds().size() == 1 );
        CHECK( arm_l->get_wounds().front().get_hp_damage() == Approx( 5.f ) );
        CHECK( arm_l->get_wounds().front().get_healing_progress() == Approx( 0.f ) );
    }

    SECTION( "filters_whitelist_timer_excluded_wound_and_bodypart" ) {
        arm_l->add_wound( wound_test_wound_stage_1, you, 10.f );
        arm_l->add_wound( wound_test_wound_no_passive, you, 10.f );
        arm_r->add_wound( wound_test_wound_stage_1, you, 10.f );

        // Whitelist NO_PASSIVE_PROGRESS timer only
        wound_timer_filter passive_only;
        passive_only.whitelist_timer_flags.push_back( json_flag_NO_PASSIVE_PROGRESS );
        you.mod_wounds( to_seconds<float>( 1_hours ), passive_only );
        CHECK( arm_l->get_wounds()[0].get_healing_progress() == Approx( 0.f ) );
        CHECK( arm_l->get_wounds()[1].get_healing_progress() == Approx( to_seconds<float>( 1_hours ) ) );
        CHECK( arm_r->get_wounds()[0].get_healing_progress() == Approx( 0.f ) );

        // Exclude TEST_WOUND_EXCLUDED wound flag
        wound_timer_filter skip_excluded;
        skip_excluded.excluded_wound_flags.push_back( json_flag_TEST_WOUND_EXCLUDED );
        you.mod_wounds( to_seconds<float>( 2_hours ), skip_excluded );
        CHECK( arm_l->get_wounds()[0].get_healing_progress() == Approx( to_seconds<float>( 2_hours ) ) );
        CHECK( arm_l->get_wounds()[1].get_healing_progress() == Approx( to_seconds<float>( 1_hours ) ) );
        CHECK( arm_r->get_wounds()[0].get_healing_progress() == Approx( to_seconds<float>( 2_hours ) ) );

        // Bodypart filter restricts to arm_r only
        you.mod_wounds( to_seconds<float>( 3_hours ), wound_timer_filter{}, 0,
                        std::vector<bodypart_id> { body_part_arm_r } );
        CHECK( arm_l->get_wounds()[0].get_healing_progress() == Approx( to_seconds<float>( 2_hours ) ) );
        CHECK( arm_l->get_wounds()[1].get_healing_progress() == Approx( to_seconds<float>( 1_hours ) ) );
        CHECK( arm_r->get_wounds()[0].get_healing_progress() == Approx( to_seconds<float>( 5_hours ) ) );

        // Empty bodypart list matches nothing
        CHECK( you.mod_wounds( to_seconds<float>( 3_hours ), wound_timer_filter{}, 0,
                               std::vector<bodypart_id> {} ) == Approx( 0.f ) );
    }
}

TEST_CASE( "wound_progression_and_armor_penalty_safety", "[wound]" )
{
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *bp = you.get_part( body_part_arm_l );
    REQUIRE( bp != nullptr );

    SECTION( "multi_progression_worsens_at_most_one_wound_without_crashing" ) {
        dealt_damage_instance ddi;
        ddi.set_damage( damage_bash, 5 );

        int worsened_single = 0;
        for( int i = 0; i < 40; ++i ) {
            bp->remove_all_wounds();
            bp->add_wound( wound_test_wound_multi_prog, you, 10.f );
            // Partially heal to 50% (5.f remaining dmg) so worsening tests scaled operator+=
            you.mod_wounds( to_seconds<float>( 5_hours ), wound_timer_filter{} );
            bp->add_or_worsen_wound( wound_test_wound_multi_prog, &you, ddi );

            if( bp->get_wounds().size() == 1 ) {
                // Worsened once into stage 2 with remaining 5.f + new 5.f = 10.f (not raw 10 + 5 = 15)
                CHECK( bp->get_wounds().front().type == wound_test_wound_stage_2 );
                CHECK( bp->get_wounds().front().get_hp_damage() == Approx( 10.f ).margin( 0.01f ) );
                ++worsened_single;
            } else {
                REQUIRE( bp->get_wounds().size() == 2 );
                CHECK( bp->get_wounds()[0].type == wound_test_wound_multi_prog );
                CHECK( bp->get_wounds()[1].type == wound_test_wound_multi_prog );
            }
        }
        CHECK( worsened_single > 0 );

        // With 2 copies present a single hit still worsens at most 1 copy of wound
        int worsened_double = 0;
        for( int i = 0; i < 40; ++i ) {
            bp->remove_all_wounds();
            bp->add_wound( wound_test_wound_multi_prog, you, 10.f );
            bp->add_wound( wound_test_wound_multi_prog, you, 10.f );
            bp->add_or_worsen_wound( wound_test_wound_multi_prog, &you, ddi );

            if( bp->get_wounds().size() == 2 ) {
                CHECK( bp->get_wounds()[0].type == wound_test_wound_multi_prog );
                CHECK( bp->get_wounds()[1].type == wound_test_wound_stage_2 );
                ++worsened_double;
            } else {
                REQUIRE( bp->get_wounds().size() == 3 );
            }
        }
        CHECK( worsened_double > 0 );
    }

    SECTION( "failed_progression_roll_still_adds_incoming_wound" ) {
        dealt_damage_instance ddi;
        ddi.set_damage( damage_bash, 5 );

        bp->add_wound( wound_test_wound_zero_prog, you, 10.f );
        for( int i = 0; i < 20; ++i ) {
            bp->add_or_worsen_wound( wound_test_wound_zero_prog, &you, ddi );
        }
        CHECK( bp->get_wounds().size() == 21 );
    }

    SECTION( "armor_penalty_handles_missing_damage_type_and_interpolates_stages" ) {
        // test_wound_armor_pen (bash 4, 10h) -> test_wound_armor_pen_end (bash 2, 10h)
        bp->add_wound( wound_test_wound_armor_pen, you, 10.f );
        bp->add_wound( wound_test_wound_stage_1, you, 10.f );
        REQUIRE( bp->get_wounds().size() == 2 );

        CHECK( bp->get_wounds()[0].get_armor_penalty( damage_bash ) == Approx( 4.f ) );
        CHECK( bp->get_wounds()[0].get_armor_penalty( damage_cut ) == Approx( 0.f ) );
        CHECK( bp->get_wounds()[1].get_armor_penalty( damage_bash ) == Approx( 0.f ) );
        CHECK( bp->get_wounds()[1].get_armor_penalty( damage_cut ) == Approx( 0.f ) );

        // Halfway through stage 1: smoothly interpolates 4 -> 2 (3.0, not 2.0)
        you.mod_wounds( to_seconds<float>( 5_hours ), wound_timer_filter{} );
        CHECK( bp->get_wounds()[0].get_armor_penalty( damage_bash ) == Approx( 3.f ).margin( 0.01f ) );
        CHECK( bp->get_wounds()[0].get_armor_penalty( damage_cut ) == Approx( 0.f ) );

        // Transitions to end stage cleanly at 2.0 (no snapback), then halfway to 1.0
        you.mod_wounds( to_seconds<float>( 5_hours ) + 1.f, wound_timer_filter{} );
        REQUIRE( bp->get_wounds().size() == 2 );
        // End stage was appended after stage_1 during advance_wounds()
        const wound &end_wd = bp->get_wounds().back();
        REQUIRE( end_wd.type == wound_test_wound_armor_pen_end );
        CHECK( end_wd.get_armor_penalty( damage_bash ) == Approx( 2.f ).margin( 0.01f ) );

        you.mod_wounds( to_seconds<float>( 5_hours ), wound_timer_filter{} );
        CHECK( bp->get_wounds().back().get_armor_penalty( damage_bash ) == Approx( 1.f ).margin( 0.01f ) );
    }

    SECTION( "remove_wound_matches_exact_instance_by_damage_and_timers" ) {
        bp->add_wound( wound_test_wound_stage_1, you, 5.f );
        bp->add_wound( wound_test_wound_stage_1, you, 15.f );
        REQUIRE( bp->get_wounds().size() == 2 );

        const wound target_copy = bp->get_wounds()[1];
        bp->remove_wound( target_copy );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().get_hp_damage() == Approx( 5.f ) );
    }
}

TEST_CASE( "wound_timer_completion_ordering_and_reset", "[wound]" )
{
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *bp = you.get_part( body_part_arm_l );
    REQUIRE( bp != nullptr );

    SECTION( "failed_chance_timer_resets_without_deleting" ) {
        bp->add_wound( wound_test_wound_chance_zero, you, 10.f );
        REQUIRE( bp->get_wounds().size() == 1 );

        bp->update_wounds( you, 1_hours );
        CHECK( bp->get_wounds().front().get_healing_progress() ==
               Approx( to_seconds<float>( 1_hours ) ) );

        // Completing a 0%-chance timer resets progress to 0 and keeps both wound and timer alive
        bp->update_wounds( you, 1_hours );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().type == wound_test_wound_chance_zero );
        CHECK( bp->get_wounds().front().get_healing_time() == 2_hours );
        CHECK( bp->get_wounds().front().get_healing_progress() == Approx( 0.f ) );
    }

    SECTION( "expiring_bandage_sorting_after_main_timer_does_not_drop_transition" ) {
        bp->add_wound( wound_test_wound_stage_2, you, 24.f );
        you.assign_activity( fix_wound_activity_actor( 1_seconds, body_part_arm_l,
                             wound_test_wound_stage_2, wound_fix_test_wound_z_bandage_fix, 1 ) );
        process_activity( you );
        REQUIRE( bp->get_wounds().size() == 1 );
        REQUIRE( bp->get_wounds().front().has_timer_flag( json_flag_BANDAGED ) );

        // Single jump completes both MAIN_TIMER (5h at 2x) and z_bandage_fix (12h)
        bp->update_wounds( you, 24_hours );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().type == wound_test_wound_stage_1 );
        CHECK_FALSE( bp->get_wounds().front().has_timer_flag( json_flag_BANDAGED ) );
    }

    SECTION( "earliest_deleting_timer_wins_regardless_of_id_order_or_main_flag" ) {
        // test_dual_z_early (4h, MAIN_TIMER) finishes before test_dual_a_late (10h + EoC)
        bp->add_wound( wound_test_wound_dual_timers, you, 10.f );
        bp->update_wounds( you, 12_hours );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().type == wound_test_wound_stage_1 );
        CHECK_FALSE( you.maybe_get_value( "test_wound_eoc_wound_id" ) );

        // Reverse cause
        bp->remove_all_wounds();
        bp->add_wound( wound_test_wound_dual_timers_rev, you, 10.f );
        bp->update_wounds( you, 12_hours );
        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().type == wound_test_wound_stage_1 );
    }

    SECTION( "exact_tie_runs_non_deleting_eoc_and_deleting_transition" ) {
        bp->add_wound( wound_test_wound_tie_timers, you, 10.f );
        bp->update_wounds( you, 4_hours );

        REQUIRE( bp->get_wounds().size() == 1 );
        CHECK( bp->get_wounds().front().type == wound_test_wound_stage_1 );
        CHECK( you.get_value( "test_wound_eoc_wound_id" ) == "test_wound_tie_timers" );
        CHECK( you.get_value( "test_wound_eoc_bp_id" ) == "arm_l" );
    }
}

TEST_CASE( "wound_applied_from_damage", "[wound]" )
{
    clear_map_without_vision();
    clear_avatar();
    avatar &you = get_avatar();
    bodypart *arm_l = you.get_part( body_part_arm_l );
    bodypart *arm_r = you.get_part( body_part_arm_r );
    bodypart *leg_l = you.get_part( body_part_leg_l );
    bodypart *hand_l = you.get_part( body_part_hand_l );
    REQUIRE( arm_l != nullptr );
    REQUIRE( arm_r != nullptr );
    REQUIRE( leg_l != nullptr );
    REQUIRE( hand_l != nullptr );

    SECTION( "damage_thresholds_derived_type_and_hp_damage_match_dealt_damage" ) {
        // Below damage_required [5, 14]: deals HP damage without applying a wound
        you.deal_damage( nullptr, body_part_arm_l, damage_instance( damage_test_wound_dmg, 4.f ) );
        CHECK( arm_l->get_wounds().empty() );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() - 4 );

        // Within light range [5, 14]: applies light wound with exact dealt damage and pain
        you.deal_damage( nullptr, body_part_arm_l, damage_instance( damage_test_wound_dmg, 10.f ) );
        REQUIRE( arm_l->get_wounds().size() == 1 );
        CHECK( arm_l->get_wounds()[0].type == wound_test_wound_from_dmg_light );
        CHECK( arm_l->get_wounds()[0].get_hp_damage() == Approx( 10.f ) );
        CHECK( arm_l->get_wounds()[0].get_pain_raw() > 0.f );

        // Within heavy range [15, 30]: applies heavy wound with exact dealt damage
        you.deal_damage( nullptr, body_part_arm_l, damage_instance( damage_test_wound_dmg, 20.f ) );
        REQUIRE( arm_l->get_wounds().size() == 2 );
        CHECK( arm_l->get_wounds()[1].type == wound_test_wound_from_dmg_heavy );
        CHECK( arm_l->get_wounds()[1].get_hp_damage() == Approx( 20.f ) );

        // Above maximum (35 > 30): no wound applied
        you.deal_damage( nullptr, body_part_arm_r, damage_instance( damage_test_wound_dmg, 35.f ) );
        CHECK( arm_r->get_wounds().empty() );

        // Derived damage type automatically inherits parent damage type's wounds
        you.deal_damage( nullptr, body_part_leg_l,
                         damage_instance( damage_test_wound_dmg_derived, 10.f ) );
        REQUIRE( leg_l->get_wounds().size() == 1 );
        CHECK( leg_l->get_wounds().front().type == wound_test_wound_from_dmg_light );
        CHECK( leg_l->get_wounds().front().get_hp_damage() == Approx( 10.f ) );
    }

    SECTION( "wound_limit_caps_copies_per_bodypart" ) {
        // test_wound_from_dmg_light has limit: 2
        for( int i = 0; i < 3; ++i ) {
            you.deal_damage( nullptr, body_part_arm_l, damage_instance( damage_test_wound_dmg, 10.f ) );
        }
        CHECK( arm_l->get_wounds().size() == 2 );

        // Limit is per bodypart: arm_r can still receive the wound
        you.deal_damage( nullptr, body_part_arm_r, damage_instance( damage_test_wound_dmg, 10.f ) );
        CHECK( arm_r->get_wounds().size() == 1 );
    }

    SECTION( "bodypart_whitelist_and_multi_damage_type_hit" ) {
        // test_wound_from_dmg_arm_only whitelists bp_type "arm": ignored on leg_l
        you.deal_damage( nullptr, body_part_leg_l,
                         damage_instance( damage_test_wound_dmg_second, 10.f ) );
        CHECK( leg_l->get_wounds().empty() );

        // Single hit with two damage types applies one wound per damage type on arm_l
        damage_instance combined;
        combined.add_damage( damage_test_wound_dmg, 10.f );
        combined.add_damage( damage_test_wound_dmg_second, 7.f );
        you.deal_damage( nullptr, body_part_arm_l, combined );

        REQUIRE( arm_l->get_wounds().size() == 2 );
        CHECK( arm_l->has_wound( wound_test_wound_from_dmg_light ) );
        CHECK( arm_l->has_wound( wound_test_wound_from_dmg_arm_only ) );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() - 17 );
        CHECK( you.get_wound_hp_damage( body_part_arm_l ) == 17 );
    }

    SECTION( "sub_part_damage_roundtrip_heals_main_part_hp_and_tracks_healed_total" ) {
        REQUIRE( body_part_hand_l->main_part == body_part_arm_l );

        // Damage to arm_l and hand_l both deduct HP from arm_l while each limb holds its own wound
        you.deal_damage( nullptr, body_part_arm_l, damage_instance( damage_test_wound_dmg, 10.f ) );
        you.deal_damage( nullptr, body_part_hand_l, damage_instance( damage_test_wound_dmg, 12.f ) );

        REQUIRE( arm_l->get_wounds().size() == 1 );
        REQUIRE( hand_l->get_wounds().size() == 1 );
        CHECK( hand_l->get_wounds().front().type == wound_test_wound_from_dmg_light );
        CHECK( hand_l->get_wounds().front().get_hp_damage() == Approx( 12.f ) );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() - 22 );
        CHECK( you.get_wound_hp_damage( body_part_arm_l ) == 22 );
        CHECK( you.get_wound_hp_damage( body_part_hand_l ) == 22 );

        // Healing only hand_l restores arm_l HP up to the cap left by arm_l's own wound
        hand_l->update_wounds( you, 10_hours );
        CHECK( hand_l->get_wounds().empty() );
        CHECK( you.get_wound_hp_damage( body_part_arm_l ) == 10 );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() - 10 );
        CHECK( arm_l->get_healed_total() == 12 );

        // Healing arm_l restores the rest
        arm_l->update_wounds( you, 10_hours );
        CHECK( arm_l->get_wounds().empty() );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() );
        CHECK( arm_l->get_healed_total() == 22 );
    }

    SECTION( "armor_blocks_or_reduces_damage_before_wound_selection" ) {
        item armor( itype_test_wound_armor );
        REQUIRE( armor.resist( damage_test_wound_dmg, false, body_part_arm_l ) == Approx( 10.f ) );
        REQUIRE( you.wear_item( armor, false, false ).has_value() );

        // 10 damage fully absorbed by armor => 0 HP lost, no wound
        you.deal_damage( nullptr, body_part_arm_l, damage_instance( damage_test_wound_dmg, 10.f ) );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() );
        CHECK( arm_l->get_wounds().empty() );

        // 13 damage reduced to 3 (below [5, 14] threshold) => 3 HP lost, still no wound
        you.deal_damage( nullptr, body_part_arm_l, damage_instance( damage_test_wound_dmg, 13.f ) );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() - 3 );
        CHECK( arm_l->get_wounds().empty() );

        // 18 damage reduced to 8 => applies light (not heavy) with post-armor hp_damage == 8
        you.deal_damage( nullptr, body_part_arm_l, damage_instance( damage_test_wound_dmg, 18.f ) );
        CHECK( arm_l->get_hp_cur() == arm_l->get_hp_max() - 11 );
        REQUIRE( arm_l->get_wounds().size() == 1 );
        CHECK( arm_l->get_wounds().front().type == wound_test_wound_from_dmg_light );
        CHECK( arm_l->get_wounds().front().get_hp_damage() == Approx( 8.f ) );

        // Unarmored leg_l still takes the full unmitigated hit
        you.deal_damage( nullptr, body_part_leg_l, damage_instance( damage_test_wound_dmg, 10.f ) );
        REQUIRE( leg_l->get_wounds().size() == 1 );
        CHECK( leg_l->get_wounds().front().get_hp_damage() == Approx( 10.f ) );
    }

    SECTION( "character_flags_and_disable_wounds_block_application" ) {
        // Without TEST_WOUND_CHAR_FLAG: whitelist_flags blocks leg wound
        you.deal_damage( nullptr, body_part_leg_l,
                         damage_instance( damage_test_wound_dmg_second, 10.f ) );
        CHECK( leg_l->get_wounds().empty() );

        // With TEST_WOUND_CHAR_FLAG: whitelist allows leg wound, blacklist blocks arm wound
        you.set_mutation( trait_test_wound_flag_trait );
        you.deal_damage( nullptr, body_part_leg_l,
                         damage_instance( damage_test_wound_dmg_second, 10.f ) );
        REQUIRE( leg_l->get_wounds().size() == 1 );
        CHECK( leg_l->get_wounds().front().type == wound_test_wound_from_dmg_leg_flagged );

        you.deal_damage( nullptr, body_part_arm_l,
                         damage_instance( damage_test_wound_dmg_second, 10.f ) );
        CHECK( arm_l->get_wounds().empty() );

        // Incorporeal prevents damage and wounds
        const int hp_before = arm_r->get_hp_cur();
        you.add_effect( effect_incorporeal, 1_hours );
        you.deal_damage( nullptr, body_part_arm_r, damage_instance( damage_test_wound_dmg, 10.f ) );
        CHECK( arm_r->get_hp_cur() == hp_before );
        CHECK( arm_r->get_wounds().empty() );
        you.remove_effect( effect_incorporeal );

        // DISABLE_WOUNDS still deals HP damage while suppressing wounds
        override_option disable_wounds( "DISABLE_WOUNDS", "true" );
        you.deal_damage( nullptr, body_part_arm_r, damage_instance( damage_test_wound_dmg, 10.f ) );
        CHECK( arm_r->get_hp_cur() == hp_before - 10 );
        CHECK( arm_r->get_wounds().empty() );
    }
}
