#include "water_splash.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>

#include "avatar.h"
#include "cached_options.h"
#include "character.h"
#include "color.h"
#include "coordinates.h"
#include "creature_tracker.h"
#include "enums.h"
#include "game.h"
#include "item.h"
#include "map.h"
#include "mapdata.h"
#include "options.h"
#include "point.h"
#include "type_id.h"

static const json_character_flag json_flag_LEVITATION( "LEVITATION" );
static const json_character_flag json_flag_WATERWALKING( "WATERWALKING" );

bool has_splash_water( map &here, const tripoint_bub_ms &p )
{
    if( !here.has_flag_ter( ter_furn_flag::TFLAG_SHALLOW_WATER, p ) ||
        here.has_flag_furn( "BRIDGE", p ) ) {
        return false;
    }
    // Drained puddles keep their terrain, even when the last of the water is gone.
    if( here.has_flag_ter( ter_furn_flag::TFLAG_LIQUIDCONT, p ) ) {
        const map_stack items = here.i_at( p );
        return std::any_of( items.begin(), items.end(), []( const item & it ) {
            return it.made_of( phase_id::LIQUID );
        } );
    }
    return true;
}

bool is_wading( const Character &who )
{
    map &here = get_map();
    const tripoint_bub_ms pos = who.pos_bub( here );
    return has_splash_water( here, pos ) && !here.has_vehicle_floor( pos ) &&
           !who.is_mounted() && !who.has_flag( json_flag_LEVITATION ) &&
           !who.has_flag( json_flag_WATERWALKING );
}

void draw_water_splash( map &here, const tripoint_bub_ms &p, const tripoint_rel_ms &dp,
                        bool spray )
{
    const avatar &viewer = get_avatar();
    if( test_mode || !get_option<bool>( "ANIMATIONS" ) || viewer.posz() != p.z() ||
        !viewer.sees( here, p ) ) {
        return;
    }
    const auto draw_drop = [&]( const tripoint_bub_ms & pos ) {
        if( !get_creature_tracker().creature_at( pos, true ) ) {
            g->draw_async_anim( pos, "weather_rain_drop", spray ? "*" : ",", c_light_cyan );
        }
    };
    draw_drop( p );
    if( spray ) {
        const tripoint_rel_ms side( -dp.y(), dp.x(), 0 );
        for( const tripoint_bub_ms &adj : std::array{ p + side, p - side } ) {
            if( here.inbounds( adj ) && has_splash_water( here, adj ) &&
                !here.has_vehicle_floor( adj ) && viewer.sees( here, adj ) ) {
                draw_drop( adj );
            }
        }
    }
}
