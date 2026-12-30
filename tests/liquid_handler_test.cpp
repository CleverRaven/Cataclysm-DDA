#include <optional>

#include "avatar.h"
#include "cached_options.h"
#include "cata_catch.h"
#include "cata_scope_helpers.h"
#include "character_attire.h"
#include "coordinates.h"
#include "enums.h"
#include "handle_liquid.h"
#include "item.h"
#include "item_contents.h"
#include "item_location.h"
#include "itype.h"
#include "map.h"
#include "map_helpers.h"
#include "map_selector.h"
#include "player_helpers.h"
#include "pocket_type.h"
#include "point.h"
#include "ret_val.h"
#include "type_id.h"
#include "units.h"
#include "veh_type.h"
#include "vehicle.h"
#include "vpart_position.h"
#include "vpart_range.h"

static const itype_id itype_backpack( "backpack" );
// *INDENT-OFF*
static const itype_id itype_test_liquid_1ml( "test_liquid_1ml" );
static const itype_id itype_test_watertight_open_container_10L( "test_watertight_open_container_10L" );
static const itype_id itype_test_watertight_open_sealed_container_250ml( "test_watertight_open_sealed_container_250ml" );
static const itype_id itype_water( "water" );
static const itype_id itype_water_clean( "water_clean" );
// *INDENT-ON*

static const ter_str_id ter_t_water_sh( "t_water_sh" );

static const vproto_id vehicle_prototype_test_liquid_tank( "test_liquid_tank" );

static item_location place_container_on_map( item &container,
        const tripoint_bub_ms &container_pos )
{
    map &here = get_map();
    here.add_item_or_charges( container_pos, container );
    map_stack items_at = here.i_at( container_pos );
    REQUIRE( !items_at.empty() );
    item_location cont_loc( map_cursor( container_pos ), &items_at.only_item() );
    REQUIRE( cont_loc.get_item() != nullptr );
    return cont_loc;
}

// handle_liquid should return false when a pre-set LD_ITEM target is full
// and pour_into fails. Before the fix, handle_item_target unconditionally
// returned true, causing infinite loops in callers like handle_liquid_or_spill.
TEST_CASE( "handle_liquid_returns_false_when_target_container_is_full",
           "[liquid][handler]" )
{
    avatar &dummy = get_avatar();

    clear_avatar();
    clear_map_without_vision();

    const tripoint_bub_ms player_pos = dummy.pos_bub();
    const tripoint_bub_ms container_pos = player_pos + tripoint::east;

    // Create a container and fill it to capacity
    item container( itype_test_watertight_open_sealed_container_250ml );
    item filler( itype_test_liquid_1ml );
    filler.charges = 250;
    REQUIRE( container.fill_with( filler, 250 ) > 0 );
    // Verify it's actually full
    REQUIRE( container.get_remaining_capacity_for_liquid( item( itype_test_liquid_1ml ), true ) == 0 );

    // Place the full container on the map and get an item_location for it
    item_location cont_loc = place_container_on_map( container, container_pos );

    // Create liquid to pour
    item liquid( itype_test_liquid_1ml );
    liquid.charges = 10;

    // Pre-set the liquid target to the full container
    liquid_dest_opt target;
    target.dest_opt = LD_ITEM;
    target.item_loc = cont_loc;

    const int moves_before = dummy.get_moves();
    const int charges_before = liquid.charges;

    bool result = liquid_handler::handle_liquid( liquid_wrapper( liquid ), target );

    CHECK_FALSE( result );
    CHECK( liquid.charges == charges_before );
    CHECK( dummy.get_moves() == moves_before );
}

// Regression guard: on_pickup with a spillable container should handle all
// liquid without hanging. Exercises the real item_pocket::on_pickup ->
// handle_liquid_or_spill production path.
TEST_CASE( "on_pickup_spillable_container_handles_all_liquid",
           "[liquid][spill]" )
{
    avatar &dummy = get_avatar();
    map &here = get_map();

    clear_avatar();
    dummy.clear_worn();
    dummy.i_add( item( itype_backpack ) );
    clear_map_without_vision();

    restore_on_out_of_scope<test_mode_spilling_action_t> restore_spill( test_mode_spilling_action );
    test_mode_spilling_action = test_mode_spilling_action_t::spill_all;

    // Create a spillable container with liquid
    item container( itype_test_watertight_open_sealed_container_250ml );
    item liquid( itype_test_liquid_1ml );
    liquid.charges = 5;
    REQUIRE( container.put_in( liquid, pocket_type::CONTAINER ).success() );
    REQUIRE( container.is_bucket_nonempty() );

    item_location container_loc = dummy.i_add( container, true, nullptr, nullptr, false, false );
    container_loc->set_owner( dummy );
    // Call the real on_pickup path
    container_loc->on_pickup( dummy );

    // All liquid should have been handled (spilled to ground in test mode)
    CHECK( container_loc->is_container_empty() );

    // Liquid should be on the ground at player position
    bool found_liquid = false;
    for( const item &ground_item : here.i_at( dummy.pos_bub() ) ) {
        if( ground_item.typeId() == itype_test_liquid_1ml ) {
            found_liquid = true;
            break;
        }
    }
    CHECK( found_liquid );
}

static liquid_dest_opt setup_liquid_destination( const item_location &loc )
{
    liquid_dest_opt destination_container;
    destination_container.dest_opt = LD_ITEM;
    destination_container.item_loc = loc;
    return destination_container;
}

// Regression guard: open container can be filled, but not in inventory
TEST_CASE( "open_container_can_be_filled",
           "[liquid][spill]" )
{
    avatar &dummy = get_avatar();
    map &here = get_map();

    clear_avatar();
    dummy.clear_worn();
    dummy.worn.wear_item( dummy, item( itype_backpack ), false, false );
    clear_map_without_vision();

    item container( itype_test_watertight_open_container_10L );

    GIVEN( "avatar fills open container on person from liquid source on ground" ) {
        const tripoint_bub_ms water_pos = dummy.pos_bub() + tripoint::east;
        here.ter_set( water_pos, ter_t_water_sh );
        item water_item = here.liquid_from( water_pos );

        WHEN( "avatar attempts to fill open container when wielded, succeeds" ) {
            REQUIRE( dummy.wield( container ) );
            item_location cont_loc( *dummy.as_character(), &container );
            REQUIRE( cont_loc.valid() );

            REQUIRE( water_item.typeId() == itype_water );

            CHECK( liquid_handler::handle_liquid( liquid_wrapper( here.get_abs( water_pos ), water_item ),
                                                  setup_liquid_destination( cont_loc ) ) );

            // no spillage
            REQUIRE( here.i_at( dummy.pos_bub() ).empty() );

            REQUIRE( !cont_loc->empty() );
            const item &moved_water = cont_loc->get_contents().only_item();
            CHECK( moved_water.typeId() == itype_water );
            CHECK( cont_loc->get_remaining_volume() == 0_ml );
        }
    }

    GIVEN( "avatar fills open container on ground from vehicle" ) {
        // Place the empty container on the map and get an item_location for it
        const tripoint_bub_ms container_pos = dummy.pos_bub();
        item_location cont_loc = place_container_on_map( container, container_pos );

        // vehicle exists and has enough liquid to fill the container
        const tripoint_bub_ms veh_pos = dummy.pos_bub() + tripoint::east;
        vehicle *test_liquid_tank = here.add_vehicle( vehicle_prototype_test_liquid_tank, veh_pos,
                                    0_degrees, 100, veh_spawn_status::PRISTINE );
        REQUIRE( test_liquid_tank != nullptr );
        const int liquid_tank_initial_charges = test_liquid_tank->fuel_left( here, itype_water_clean );
        REQUIRE( liquid_tank_initial_charges > 0 );
        const int container_capacity_charges = itype_water_clean->charges_per_volume(
                cont_loc->get_remaining_volume() );
        REQUIRE( liquid_tank_initial_charges >= container_capacity_charges );

        vehicle_part_with_feature_range tanks = test_liquid_tank->get_avail_parts(
                vpart_bitflags::VPFLAG_FLUIDTANK );
        REQUIRE( size( tanks ) == 1 );
        vpart_reference liquid_tank = *tanks.begin();

        CHECK( liquid_handler::handle_liquid( liquid_wrapper( liquid_tank ),
                                              setup_liquid_destination( cont_loc ) ) );

        REQUIRE( here.i_at( dummy.pos_bub() ).size() == 1 );
        REQUIRE( cont_loc.valid() );
        REQUIRE( !cont_loc->empty() );
        const item &moved_water = cont_loc->get_contents().only_item();
        CHECK( moved_water.typeId() == itype_water_clean );
        CHECK( cont_loc->get_remaining_volume() == 0_ml );
        CHECK( liquid_tank_initial_charges - test_liquid_tank->fuel_left( here,
                itype_water_clean ) == container_capacity_charges );
    }
}
