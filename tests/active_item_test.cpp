#include <algorithm>
#include <list>
#include <memory>
#include <optional>
#include <string>

#include "avatar.h"
#include "calendar.h"
#include "cata_catch.h"
#include "character.h"
#include "coordinates.h"
#include "enums.h"
#include "item.h"
#include "item_location.h"
#include "itype.h"
#include "map.h"
#include "map_helpers.h"
#include "player_helpers.h"
#include "pocket_type.h"
#include "point.h"
#include "ret_val.h"
#include "type_id.h"
#include "units.h"
#include "value_ptr.h"
#include "vehicle.h"
#include "vpart_position.h"

static const itype_id itype_chainsaw_on( "chainsaw_on" );
static const itype_id itype_debug_backpack( "debug_backpack" );
static const itype_id itype_flashlight_on( "flashlight_on" );
static const itype_id itype_gasoline_lantern_on( "gasoline_lantern_on" );
static const itype_id itype_medium_battery_cell( "medium_battery_cell" );

static const vproto_id vehicle_prototype_test_shopping_cart( "test_shopping_cart" );

TEST_CASE( "active_items_processed_regularly", "[active_item]" )
{
    clear_avatar();
    clear_map_without_vision();
    avatar &player_character = get_avatar();
    map &here = get_map();
    // An arbitrary active item that ticks every turn.
    item active_item( itype_chainsaw_on );
    active_item.active = true;

    item storage( itype_debug_backpack, calendar::turn_zero );
    std::optional<std::list<item>::iterator> wear_success = player_character.wear_item( storage );
    REQUIRE( wear_success );

    item_location inventory_item = player_character.try_add( active_item );
    REQUIRE( inventory_item != item_location::nowhere );

    bool wield_success = player_character.wield( active_item );
    REQUIRE( wield_success );

    here.add_item( player_character.pos_bub(), active_item );

    tripoint_bub_ms vehicle_pos = player_character.pos_bub() + tripoint::east;
    REQUIRE( here.add_vehicle( vehicle_prototype_test_shopping_cart, vehicle_pos, 0_degrees, 0,
                               veh_spawn_status::UNDAMAGED ) );
    std::optional<vpart_reference> cargo = here.veh_at( here.get_abs( vehicle_pos ) ).cargo();
    REQUIRE( cargo );
    item vehicle_active_item( itype_chainsaw_on );
    vehicle_active_item.active = true;
    cargo->vehicle().add_item( here, cargo->part(), vehicle_active_item );

    // Call item processing entry points.
    here.process_items();
    player_character.process_items( &here );

    // Each chainsaw was processed and turned off from lack of fuel
    CHECK( inventory_item->typeId().str() == "chainsaw_off" );
    CHECK( player_character.get_wielded_item()->typeId().str() == "chainsaw_off" );
    CHECK( here.i_at( player_character.pos_bub() ).only_item().typeId().str() == "chainsaw_off" );

    const vehicle_stack &vehicle_items = cargo->vehicle().get_items( cargo->part() );
    const auto it = std::find_if( vehicle_items.begin(), vehicle_items.end(), []( const item & it ) {
        return it.typeId().str() == "chainsaw_off";
    } );
    CHECK( it != vehicle_items.end() );
}

TEST_CASE( "non_energy_tool_power_consumption_rate", "[active_item]" )
{
    avatar &dummy = get_avatar();
    Character *who = &dummy;

    // Gasoline lantern without a battery, using gasoline instead
    item_location test_lantern_loc = who->i_add( item( itype_gasoline_lantern_on ) );
    item &test_lantern = *test_lantern_loc;
    const itype_id &default_ammo = test_lantern.ammo_default();
    const int ammo_capacity = test_lantern.ammo_capacity( default_ammo->ammo->type );
    test_lantern.ammo_set( default_ammo, ammo_capacity );
    REQUIRE_FALSE( test_lantern.uses_energy() );

    test_lantern.active = true;

    // Now process the tool until it runs out of fuel.
    int seconds_active = 0;
    map &here = get_map();
    // Must be captured before it's inactive and transforms
    int turns_per_charge = test_lantern.type->tool->turns_per_charge;
    REQUIRE( test_lantern.ammo_remaining( ) == ammo_capacity );
    do {
        calendar::turn += 1_seconds;
        test_lantern.process( here, who, tripoint_bub_ms::zero, test_lantern_loc );
        seconds_active++;
    } while( test_lantern.active );
    REQUIRE( test_lantern.ammo_remaining( ) == 0 );
    // Runtime vaguely in the bounds we expect.
    CHECK( seconds_active > ( turns_per_charge - 1 ) * ammo_capacity );
    CHECK( seconds_active < ( turns_per_charge + 1 ) * ammo_capacity );
}

TEST_CASE( "tool_power_consumption_rate", "[active_item]" )
{
    avatar &dummy = get_avatar();
    Character *who = &dummy;

    // Give the flashlight a fully charged battery, 56 kJ
    item test_battery( itype_medium_battery_cell );
    test_battery.ammo_set( test_battery.ammo_default(), 56 );
    REQUIRE( test_battery.energy_remaining() == 56_kJ );

    item_location tool_loc = who->i_add( item( itype_flashlight_on ) );
    item &tool = *tool_loc;
    tool.put_in( test_battery, pocket_type::MAGAZINE_WELL );
    REQUIRE( tool.energy_remaining() == 56_kJ );
    tool.active = true;

    // Now process the tool until it runs out of battery power, which should be about 10h.
    int seconds_of_discharge = 0;
    map &here = get_map();
    // Capture now because after the loop the tool will be an inactive tool with no power draw.
    units::energy minimum_energy = tool.type->tool->power_draw * 1_seconds;
    do {
        tool.process( here, who, tripoint_bub_ms::zero, tool_loc );
        seconds_of_discharge++;
    } while( tool.active );
    REQUIRE( tool.energy_remaining() < minimum_energy );
    // Just a loose check, 9 - 10 hours runtime, based on the product page.
    CHECK( seconds_of_discharge > to_seconds<int>( 9_hours + 30_minutes ) );
    CHECK( seconds_of_discharge < to_seconds<int>( 10_hours ) );
}
