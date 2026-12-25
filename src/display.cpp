#include "display.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "avatar.h"
#include "basecamp.h"
#include "bodygraph.h"
#include "calendar.h"
#include "cata_utility.h"
#include "character.h"
#include "creature.h"
#include "debug.h"
#include "effect.h"
#include "enums.h"
#include "faction.h"
#include "game.h"
#include "game_constants.h"
#include "map.h"
#include "mood_face.h"
#include "move_mode.h"
#include "mtype.h"
#include "npc.h"
#include "omdata.h"
#include "options.h"
#include "output.h"
#include "overmap.h"
#include "overmapbuffer.h"
#include "string_formatter.h"
#include "subbodypart.h"
#include "tileray.h"
#include "timed_event.h"
#include "translation.h"
#include "translations.h"
#include "type_id.h"
#include "units.h"
#include "units_utility.h"
#include "vehicle.h"
#include "vpart_position.h"
#include "weather.h"
#include "weather_type.h"
#include "widget.h"

static const efftype_id effect_bite( "bite" );
static const efftype_id effect_bleed( "bleed" );
static const efftype_id effect_got_checked( "got_checked" );
static const efftype_id effect_hunger_blank( "hunger_blank" );
static const efftype_id effect_hunger_engorged( "hunger_engorged" );
static const efftype_id effect_hunger_famished( "hunger_famished" );
static const efftype_id effect_hunger_full( "hunger_full" );
static const efftype_id effect_hunger_hungry( "hunger_hungry" );
static const efftype_id effect_hunger_near_starving( "hunger_near_starving" );
static const efftype_id effect_hunger_satisfied( "hunger_satisfied" );
static const efftype_id effect_hunger_starving( "hunger_starving" );
static const efftype_id effect_hunger_very_hungry( "hunger_very_hungry" );
static const efftype_id effect_infected( "infected" );

static const flag_id json_flag_THERMOMETER( "THERMOMETER" );

static const itype_id fuel_type_battery( "battery" );
static const itype_id fuel_type_muscle( "muscle" );

// Cache for the overmap widget string
static disp_overmap_cache disp_om_cache;
// Cache for the bodygraph widget string
static std::unordered_map<std::string, disp_bodygraph_cache> disp_bg_cache;

disp_overmap_cache::disp_overmap_cache()
{
    _center = tripoint_abs_omt::invalid;
    _mission = tripoint_abs_omt::invalid;
    _width = 0;
}

void display::invalidate_overmap_cache()
{
    disp_om_cache.invalidate();
}

disp_bodygraph_cache::disp_bodygraph_cache( bodygraph_var var )
{
    _var = var;
    _bp_cur_max.clear();
    _graph_id.clear();
}

bool disp_bodygraph_cache::is_valid_for( const Character &u, const std::string &graph_id ) const
{
    if( graph_id != _graph_id ) {
        return false;
    }
    std::vector<bodypart_id> cur_parts = u.get_all_body_parts( get_body_part_flags::none );
    for( const auto &bp : _bp_cur_max ) {
        if( std::find( cur_parts.begin(), cur_parts.end(), bp.first ) == cur_parts.end() ) {
            // cached bodypart no longer on character
            return false;
        }
    }
    for( const bodypart_id &bp : cur_parts ) {
        auto prev_color = _bp_cur_max.find( bp );
        if( prev_color == _bp_cur_max.end() ) {
            // uncached bodypart
            return false;
        }
        if( prev_color->second != display::get_bodygraph_bp_color( u, bp, _var ).to_int() ) {
            // values differ
            return false;
        }
    }
    return true;
}

void disp_bodygraph_cache::rebuild( const Character &u, const std::string &graph_id,
                                    const std::string &bg_wgt_str )
{
    _bp_cur_max.clear();
    _graph_id = graph_id;
    for( const bodypart_id &bp : u.get_all_body_parts( get_body_part_flags::none ) ) {
        _bp_cur_max.emplace( bp, display::get_bodygraph_bp_color( u, bp, _var ).to_int() );
    }
    _graph_wgt_str = bg_wgt_str;
}

std::string disp_bodygraph_cache::get_cache_id( bodygraph_id bid, bodygraph_var bmode )
{
    return bid.str() + io::enum_to_string( bmode );
}

void disp_bodygraph_cache::clear( bodygraph_id bid, bodygraph_var bmode )
{
    const std::string bg_cache_key = get_cache_id( bid, bmode );
    if( disp_bg_cache.count( bg_cache_key ) ) {
        disp_bg_cache.erase( bg_cache_key );
    }
}

void disp_bodygraph_cache::clear_all()
{
    disp_bg_cache.clear();
}

// Get remotely controlled vehicle, or vehicle character is inside of
vehicle *display::vehicle_driven( const Character &u )
{
    vehicle *veh = g->remoteveh();
    if( veh == nullptr && u.in_vehicle ) {
        veh = veh_pointer_or_null( get_map().veh_at( u.pos_bub() ) );
    }
    return veh;
}

std::string display::get_temp( const Character &u )
{
    std::string temp;
    if( u.cache_has_item_with( json_flag_THERMOMETER ) ||
        u.has_flag( json_flag_THERMOMETER ) ) {
        temp = print_temperature( get_weather().get_temperature( u.pos_bub() ) );
    }
    if( temp.empty() ) {
        return "-";
    }
    return temp;
}

std::string display::time_approx( const time_point &turn )
{
    const int iHour = hour_of_day<int>( turn );
    if( iHour >= 23 || iHour == 0 ) {
        return _( "Around midnight" );
    } else if( is_dawn( turn ) ) {
        return _( "Around dawn" );
    } else if( is_dusk( turn ) ) {
        return _( "Around dusk" );
    } else if( iHour <= 3 && is_night( turn ) ) {
        return _( "Dead of night" );
    } else if( is_night( turn ) ) {
        return _( "Night" );
    } else if( iHour <= 7 ) {
        return _( "Early morning" );
    } else if( iHour <= 10 ) {
        return _( "Morning" );
    } else if( iHour <= 12 ) {
        return _( "Around noon" );
    } else if( iHour <= 16 ) {
        return _( "Afternoon" );
    } else if( iHour <= 18 ) {
        return _( "Early evening" );
    } else if( iHour <= 20 ) {
        return _( "Evening" );
    }
    return _( "Night" );
}

std::string display::time_approx()
{
    return time_approx( calendar::turn );
}

std::string display::date_string()
{
    if( calendar::year_length() != 364_days || !get_option<bool>( "SHOW_MONTHS" ) ) {
        const std::string season = calendar::name_season( season_of_year( calendar::turn ) );
        const int day_num = day_of_season<int>( calendar::turn ) + 1;
        return string_format( _( "%s, day %d" ), season, day_num );
    }
    const std::pair<month, int> month_day = month_and_day( calendar::turn );
    const weekdays day = day_of_week( calendar::turn );
    //~ 1: day (Monday,Tuesday,etc) 2: Month, 3: day of Month .e.g. Thursday, March 8
    return string_format( _( "%1$s, %2$s %3$d" ), to_string( day ), to_string( month_day.first ),
                          month_day.second );
}

std::string display::time_string( const Character &u )
{
    // Return exact time if character has a watch, or approximate time if can see the sky
    if( u.has_watch() ) {
        return to_string_time_of_day( calendar::turn );
    } else if( can_creature_see_sky( u ) ) {
        return display::time_approx();
    } else {
        // NOLINTNEXTLINE(cata-text-style): the question mark does not end a sentence
        return _( "???" );
    }
}

std::string display::sundial_time_text_color( const Character &u, int width )
{
    // Return exact time if character has a watch, or approximate time if can see the sky
    if( u.has_watch() ) {
        return to_string_time_of_day( calendar::turn );
    } else if( can_creature_see_sky( u ) ) {
        return display::sundial_text_color( u, width );
    } else {
        // NOLINTNEXTLINE(cata-text-style): the question mark does not end a sentence
        return _( "???" );
    }
}

std::string display::sundial_text_color( const Character &u, int width )
{
    // Not using "correct" symbols, 🌖 and so forth, because they're not in unifont.
    const std::vector<std::string > moon_phases { "○", "☽", "◑", "◕", "●", "◕", "◐", "☾" };
    auto left_right_highlight_index = []( int azm_idx, int covers, int width ) {
        // Indexes to cover `covers` places centered around `azm_idx` but slide the cover indexes
        // so that they stay within 0 to `width`. Use this to color the sky proportional to how much
        // illumination it's providing to the player.
        const int max_index = width - 1;
        if( covers <= 0 ) {
            return std::make_pair( -1, -1 );
        } else if( covers >= width ) {
            return std::make_pair( 0, max_index );
        }
        int left = azm_idx - covers / 2;
        int right = left + covers - 1;
        if( left < 0 ) {
            right -= left;
            left = 0;
        }
        if( right > max_index ) {
            left -= right - max_index;
            right = max_index;
        }
        return std::make_pair( left, right );
    };

    width -= 2;

    std::string ret = "[";
    const int range_day = std::min( u.sight_range( default_daylight_level() ), u.unimpaired_range() );
    if( !can_creature_see_sky( u ) || range_day <= 0 ) {
        ret += ( width > 0 ? std::string( width, '?' ) : "" );
        return ret + "]";
    }

    std::pair<units::angle, units::angle> sun_pos = sun_azimuth_altitude( calendar::turn );
    float azm_sun = to_degrees( sun_pos.first );
    azm_sun += 180.f; // Show south, i.e. midday, as center of the sundial.
    if( azm_sun >= 360.f ) {
        azm_sun -= 360.f;
    }
    const units::angle alt_sun = sun_pos.second;
    // TODO: moonrise and moonset. It seems that the moon magically stays overhead currently.
    float azm_moon = azm_sun + 180.0f;
    if( azm_moon >= 360.f ) {
        azm_moon -= 360.f;
    }

    const float scale = 360.f / ( width - 1 );
    const int sun_pos_idx = static_cast<int>( std::round( azm_sun / scale ) );
    const int moon_pos_idx = static_cast<int>( std::round( azm_moon / scale ) );

    weather_manager &weather = get_weather();

    // Sunlight that makes it through the weather is highlighted blue in proportion to sight_range
    const float incident_sun_light = incident_sunlight( weather.weather_id, calendar::turn );
    const int sun_highlight = u.sight_range( incident_sun_light ) * width / range_day;
    int sun_left_highlight_idx;
    int sun_right_highlight_idx;
    std::tie( sun_left_highlight_idx,
              sun_right_highlight_idx ) = left_right_highlight_index( sun_pos_idx,
                                          sun_highlight, width );

    // Sunlight ignoring the weather will be covered by weather symbols to show the light reduction
    const float ideal_sun_light = sun_light_at( calendar::turn );
    const int sun_weather_highlight = u.sight_range( ideal_sun_light ) * width / range_day;
    int sun_left_idx;
    int sun_right_idx;
    std::tie( sun_left_idx, sun_right_idx ) = left_right_highlight_index( sun_pos_idx,
            sun_weather_highlight, width );

    // Same for moonlight; illumination after weather is highlighted yellow
    const float incident_moon_light = incident_moonlight( weather.weather_id, calendar::turn );
    const int moon_highlight = u.sight_range( incident_moon_light ) * width / range_day;
    int moon_left_highlight_idx;
    int moon_right_highlight_idx;
    std::tie( moon_left_highlight_idx,
              moon_right_highlight_idx ) = left_right_highlight_index( moon_pos_idx, moon_highlight,
                                           width );

    // Moonlight ignoring weather shows weather glyphs to hint at the cloud cover
    const float ideal_moon_light = moon_light_at( calendar::turn );
    const int moon_weather_highlight = u.sight_range( ideal_moon_light ) * width / range_day;
    int moon_left_idx;
    int moon_right_idx;
    std::tie( moon_left_idx, moon_right_idx ) = left_right_highlight_index( moon_pos_idx,
            moon_weather_highlight, width );

    nc_color current_clr = c_white;
    std::string chars;
    for( int i = 0; i < width; i++ ) {
        std::string ch = " ";
        nc_color clr = c_white;

        if( i == sun_pos_idx ) {
            if( is_twilight( calendar::turn ) ) {
                ch = "_";
                clr = c_red;
            } else if( alt_sun >= -6_degrees && alt_sun <= 60_degrees ) {
                ch = weather.weather_id->get_sun_symbol();
                clr = c_yellow;
            } else if( alt_sun > 60_degrees ) {
                ch = weather.weather_id->get_sun_symbol();
            }
        } else if( i == moon_pos_idx ) {
            ch = moon_phases[get_moon_phase( calendar::turn )];
        }

        if( i >= sun_left_highlight_idx && i <= sun_right_highlight_idx ) {
            clr = hilite( clr );
        } else if( i >= moon_left_highlight_idx && i <= moon_right_highlight_idx ) {
            clr = yellow_background( clr );
        } else if( ( i >= sun_left_idx && i <= sun_right_idx ) ||
                   ( i >= moon_left_idx && i <= moon_right_idx ) ) {
            ch = weather.weather_id->get_symbol();
            clr = weather.weather_id->color;
        }

        if( clr != current_clr ) {
            if( !chars.empty() ) {
                ret += colorize( chars, current_clr );
            }
            current_clr = clr;
            chars = "";
        }
        chars += ch;
    }
    if( !chars.empty() ) {
        ret += colorize( chars, current_clr );
    }
    return ret + "]";
}

std::pair<std::string, nc_color> display::morale_face_color( const avatar &u )
{
    const mood_face_id &face = u.character_mood_face();
    if( face.is_null() ) {
        return std::make_pair( "ERR", c_white );
    }

    const int morale_int = u.get_morale_level();
    return morale_emotion( morale_int, face.obj() );
}

static std::pair<bodypart_id, bodypart_id> temp_delta( const Character &u )
{
    bodypart_id current_bp_extreme = u.get_all_body_parts().front();
    bodypart_id conv_bp_extreme = current_bp_extreme;
    for( const bodypart_id &bp : u.get_all_body_parts() ) {
        if( units::abs( u.get_part_temp_cur( bp ) - BODYTEMP_NORM ) >
            units::abs( u.get_part_temp_cur( current_bp_extreme ) - BODYTEMP_NORM ) ) {
            current_bp_extreme = bp;
        }
        if( units::abs( u.get_part_temp_conv( bp ) - BODYTEMP_NORM ) >
            units::abs( u.get_part_temp_conv( conv_bp_extreme ) - BODYTEMP_NORM ) ) {
            conv_bp_extreme = bp;
        }
    }
    return std::make_pair( current_bp_extreme, conv_bp_extreme );
}

std::pair<std::string, nc_color> display::temp_text_color( const Character &u,
        const bodypart_str_id &bp )
{
    /// Find hottest/coldest bodypart
    // Calculate the most extreme body temperatures
    const bodypart_id current_bp_extreme = bp.is_null() ? temp_delta( u ).first : bp;

    // printCur the hottest/coldest bodypart
    std::string temp_string;
    nc_color temp_color = c_yellow;
    if( u.get_part_temp_cur( current_bp_extreme ) > BODYTEMP_SCORCHING ) {
        temp_color = c_red;
        temp_string = _( "Scorching!" );
    } else if( u.get_part_temp_cur( current_bp_extreme ) > BODYTEMP_VERY_HOT ) {
        temp_color = c_light_red;
        temp_string = _( "Very hot!" );
    } else if( u.get_part_temp_cur( current_bp_extreme ) > BODYTEMP_HOT ) {
        temp_color = c_yellow;
        temp_string = _( "Warm" );
    } else if( u.get_part_temp_cur( current_bp_extreme ) > BODYTEMP_COLD ) {
        temp_color = c_green;
        temp_string = _( "Comfortable" );
    } else if( u.get_part_temp_cur( current_bp_extreme ) > BODYTEMP_VERY_COLD ) {
        temp_color = c_light_blue;
        temp_string = _( "Chilly" );
    } else if( u.get_part_temp_cur( current_bp_extreme ) > BODYTEMP_FREEZING ) {
        temp_color = c_cyan;
        temp_string = _( "Very cold!" );
    } else if( u.get_part_temp_cur( current_bp_extreme ) <= BODYTEMP_FREEZING ) {
        temp_color = c_blue;
        temp_string = _( "Freezing!" );
    }
    return std::make_pair( temp_string, temp_color );
}

std::pair<std::string, nc_color> display::morale_emotion( const int morale_cur,
        const mood_face &face )
{
    std::string current_face;
    nc_color current_color;

    for( const mood_face_value &face_value : face.values() ) {
        current_face = remove_color_tags( face_value.face() );
        current_color = get_color_from_tag( face_value.face() ).color;
        if( face_value.value() <= morale_cur ) {
            return std::make_pair( current_face, current_color );
        }
    }

    // Return the last value found
    if( !current_face.empty() ) {
        return std::make_pair( current_face, current_color );
    }

    debugmsg( "morale_emotion no matching face found for: %s", face.getId().str() );
    return std::make_pair( "ERR", c_light_gray );
}

std::pair<std::string, nc_color> display::power_text_color( const Character &u )
{
    nc_color c_pwr = c_red;
    std::string s_pwr;
    if( !u.has_max_power() ) {
        s_pwr = "--";
        c_pwr = c_light_gray;
    } else {
        if( u.get_power_level() >= u.get_max_power_level() / 2 ) {
            c_pwr = c_light_blue;
        } else if( u.get_power_level() >= u.get_max_power_level() / 3 ) {
            c_pwr = c_yellow;
        } else if( u.get_power_level() >= u.get_max_power_level() / 4 ) {
            c_pwr = c_light_red;
        }

        if( u.get_power_level() < 1_J ) {
            s_pwr = std::to_string( units::to_millijoule( u.get_power_level() ) ) +
                    pgettext( "energy unit: millijoule", "mJ" );
        } else if( u.get_power_level() < 1_kJ ) {
            s_pwr = std::to_string( units::to_joule( u.get_power_level() ) ) +
                    pgettext( "energy unit: joule", "J" );
        } else {
            s_pwr = std::to_string( units::to_kilojoule( u.get_power_level() ) ) +
                    pgettext( "energy unit: kilojoule", "kJ" );
        }
    }
    return std::make_pair( s_pwr, c_pwr );
}

std::pair<std::string, nc_color> display::power_balance_text_color( const avatar &u )
{
    nc_color c_pwr = c_red;
    std::string s_pwr;

    units::energy balance = u.power_balance;
    units::energy abs_balance = units::from_millijoule( std::abs( balance.value() ) );

    if( balance < -1_kJ ) {
        c_pwr = c_red;
    } else if( balance <= -10_J ) {
        c_pwr = c_light_red;
    } else if( balance <= -1_mJ ) {
        c_pwr = c_yellow;
    } else if( balance <= 1_mJ ) {
        c_pwr = c_white;
    } else if( balance < 10_J ) {
        c_pwr = c_light_green;
    } else if( balance < 1_kJ ) {
        c_pwr = c_green;
    } else {
        c_pwr = c_light_blue;
    }

    std::string suffix;
    if( balance > 0_kJ ) {
        suffix = "+";
    }

    if( abs_balance < 1_J ) {
        s_pwr = suffix + std::to_string( units::to_millijoule( balance ) ) +
                pgettext( "energy unit: millijoule", "mJ" );
    } else if( abs_balance < 1_kJ ) {
        s_pwr = suffix + std::to_string( units::to_joule( balance ) ) +
                pgettext( "energy unit: joule", "J" );
    } else {
        s_pwr = suffix + std::to_string( units::to_kilojoule( balance ) ) +
                pgettext( "energy unit: kilojoule", "kJ" );
    }

    return std::make_pair( s_pwr, c_pwr );
}

std::pair<std::string, nc_color> display::safe_mode_text_color( const bool classic_mode )
{
    // "classic" mode used by draw_limb2 and draw_health_classic are "SAFE" or (empty)
    // draw_stat_narrow and draw_stat_wide display "On" or "Off" value
    std::string s_text;
    if( classic_mode ) {
        if( g->safe_mode || get_option<bool>( "AUTOSAFEMODE" ) ) {
            s_text = _( "SAFE" );
        }
    } else {
        s_text = g->safe_mode ? _( "On" ) : _( "Off" );
    }

    // By default, color is green if safe, red otherwise
    nc_color s_color = g->safe_mode ? c_green : c_red;
    // If auto-safe-mode is enabled, go to light red, yellow, and green as the turn limit approaches
    if( g->safe_mode == SAFE_MODE_OFF && get_option<bool>( "AUTOSAFEMODE" ) ) {
        time_duration s_return = time_duration::from_turns( get_option<int>( "AUTOSAFEMODETURNS" ) );
        int iPercent = g->turnssincelastmon * 100 / s_return;
        if( iPercent >= 100 ) {
            s_color = c_green;
        } else if( iPercent >= 75 ) {
            s_color = c_yellow;
        } else if( iPercent >= 50 ) {
            s_color = c_light_red;
        } else if( iPercent >= 25 ) {
            s_color = c_red;
        }
    }

    return std::make_pair( s_text, s_color );
}

std::pair<std::string, nc_color> display::weariness_text_color( const Character &u )
{
    std::pair<translation, nc_color> trans_color = display::weariness_text_color( u.weariness_level() );
    return std::make_pair( trans_color.first.translated(), trans_color.second );
}

std::pair<translation, nc_color> display::weariness_text_color( size_t weariness )
{
    static const std::array<std::pair<translation, nc_color>, 6> weary_descriptions { {
            {to_translation( "weariness description", "Fresh" ), c_green},
            {to_translation( "weariness description", "Light" ), c_yellow },
            {to_translation( "weariness description", "Moderate" ), c_light_red},
            {to_translation( "weariness description", "Weary" ), c_light_red },
            {to_translation( "weariness description", "Very" ), c_red },
            {to_translation( "weariness description", "Extreme" ), c_red }
        } };
    // We can have more than level 5, but we don't really care about it
    if( weariness >= weary_descriptions.size() ) {
        weariness = 5;
    }
    return weary_descriptions[weariness];
}

std::pair<std::string, nc_color> display::weary_malus_text_color( const Character &u )
{
    const float act_level = u.instantaneous_activity_level();
    nc_color act_color;
    if( u.exertion_adjusted_move_multiplier( act_level ) < 1.0 ) {
        act_color = c_red;
    } else {
        act_color = c_light_gray;
    }
    return std::make_pair( display::activity_malus_str( u ), act_color );
}

std::string display::activity_level_str( float level )
{
    // This is either dead code, or we have two activity widgets.
    // You're probably looking for data/json/ui/activity.json
    static const std::map<float, translation> activity_descriptions_map {
        { SLEEP_EXERCISE, to_translation( "activity description", "None" ), },
        { NO_EXERCISE, to_translation( "activity description", "None" ), },
        { LIGHT_EXERCISE, to_translation( "activity description", "Light" ), },
        { MODERATE_EXERCISE, to_translation( "activity description", "Moderate" ), },
        { BRISK_EXERCISE, to_translation( "activity description", "Brisk" ), },
        { ACTIVE_EXERCISE, to_translation( "activity description", "Active" ), },
        { EXTRA_EXERCISE, to_translation( "activity description", "Extreme" ), },
        { COMBAT_EXERCISE, to_translation( "activity description", "Combat" ), }
    };

    std::string retval = activity_descriptions_map.begin()->second.translated();

    for( const std::pair<const float, translation> &pair : activity_descriptions_map ) {
        if( level >= pair.first ) {
            retval = pair.second.translated();
        }
    }
    return retval;
}

std::string display::activity_malus_str( const Character &u )
{
    const float act_level = u.instantaneous_activity_level();
    const float exertion_mult = u.exertion_adjusted_move_multiplier( act_level ) ;
    const int malus_value = ( 1 / exertion_mult ) * 100 - 100;
    return string_format( "+%3d%%", malus_value );
}

std::pair<std::string, nc_color> display::activity_text_color( const Character &u )
{
    const float act_level = u.instantaneous_activity_level();
    const std::string act_text = display::activity_level_str( act_level );

    nc_color act_color;
    if( u.exertion_adjusted_move_multiplier( act_level ) < 1.0 ) {
        act_color = c_red;
    } else {
        act_color = c_light_gray;
    }

    return std::make_pair( _( act_text ), act_color );
}

std::pair<std::string, nc_color> display::thirst_text_color( const Character &u )
{
    // some delay from water in stomach is desired, but there needs to be some visceral response
    int thirst = u.get_instant_thirst();
    std::string hydration_string;
    nc_color hydration_color = c_white;
    if( thirst > 520 ) {
        hydration_color = c_light_red;
        hydration_string = translate_marker( "Parched" );
    } else if( thirst > 240 ) {
        hydration_color = c_light_red;
        hydration_string = translate_marker( "Dehydrated" );
    } else if( thirst > 80 ) {
        hydration_color = c_yellow;
        hydration_string = translate_marker( "Very thirsty" );
    } else if( thirst > 40 ) {
        hydration_color = c_yellow;
        hydration_string = translate_marker( "Thirsty" );
    } else if( thirst < -60 ) {
        hydration_color = c_green;
        hydration_string = translate_marker( "Turgid" );
    } else if( thirst < -20 ) {
        hydration_color = c_green;
        hydration_string = translate_marker( "Hydrated" );
    } else if( thirst < 0 ) {
        hydration_color = c_green;
        hydration_string = translate_marker( "Slaked" );
    }
    return std::make_pair( _( hydration_string ), hydration_color );
}

std::pair<std::string, nc_color> display::hunger_text_color( const Character &u )
{
    // NPCs who do not need food have no hunger
    if( !u.needs_food() ) {
        return std::make_pair( _( "Without Hunger" ), c_white );
    }
    static const std::array<std::tuple<const efftype_id *, translation, nc_color>, 9> hunger_states{ {
            { &effect_hunger_engorged, to_translation( "Engorged" ), c_red },
            { &effect_hunger_full, to_translation( "hunger state", "Full" ), c_yellow },
            { &effect_hunger_satisfied, to_translation( "Satisfied" ), c_green },
            { &effect_hunger_blank, no_translation( "" ), c_white },
            { &effect_hunger_hungry, to_translation( "Peckish" ), c_light_gray },
            { &effect_hunger_very_hungry, to_translation( "Hungry" ), c_yellow },
            { &effect_hunger_near_starving, to_translation( "Near starving" ), c_red },
            { &effect_hunger_starving, to_translation( "Starving!" ), c_red },
            { &effect_hunger_famished, to_translation( "Famished" ), c_light_red }
        }
    };
    for( const auto &hunger_state : hunger_states ) {
        if( u.has_effect( *std::get<0>( hunger_state ) ) ) {
            return std::make_pair( std::get<1>( hunger_state ).translated(),
                                   std::get<2>( hunger_state ) );
        }
    }
    return std::make_pair( _( "ERROR!" ), c_light_red );
}

std::pair<std::string, nc_color> display::weight_text_color( const Character &u )
{
    // Remove after 0.J.
    // NPCs with the default mod should always be spawned at healthy weight. But some older saves had NPCs generated without normal weight.
    // Just in case, debug mode always shows the real value.
    if( !u.needs_food() && !debug_mode ) {
        return { _( translate_marker( "Normal" ) ), c_light_gray };
    }
    const float bmi = u.get_bmi_fat();
    std::string weight_string;
    nc_color weight_color = c_light_gray;
    if( get_option<bool>( "CRAZY" ) ) {
        if( bmi > character_weight_category::morbidly_obese + 10.0f ) {
            weight_string = translate_marker( "AW HELL NAH" );
            weight_color = c_red;
        } else if( bmi > character_weight_category::morbidly_obese + 5.0f ) {
            weight_string = translate_marker( "DAYUM" );
            weight_color = c_red;
        } else if( bmi > character_weight_category::morbidly_obese ) {
            weight_string = translate_marker( "Fluffy" );
            weight_color = c_red;
        } else if( bmi > character_weight_category::very_obese ) {
            weight_string = translate_marker( "Husky" );
            weight_color = c_red;
        } else if( bmi > character_weight_category::obese ) {
            weight_string = translate_marker( "Healthy" );
            weight_color = c_light_red;
        } else if( bmi > character_weight_category::overweight ) {
            weight_string = translate_marker( "Big" );
            weight_color = c_yellow;
        } else if( bmi > character_weight_category::normal ) {
            weight_string = translate_marker( "Normal" );
            weight_color = c_light_gray;
        } else if( bmi > character_weight_category::underweight ) {
            weight_string = translate_marker( "Bean Pole" );
            weight_color = c_yellow;
        } else if( bmi > character_weight_category::emaciated ) {
            weight_string = translate_marker( "Emaciated" );
            weight_color = c_light_red;
        } else {
            weight_string = translate_marker( "Spooky Scary Skeleton" );
            weight_color = c_red;
        }
    } else {
        if( bmi > character_weight_category::morbidly_obese ) {
            weight_string = translate_marker( "Morbidly Obese" );
            weight_color = c_red;
        } else if( bmi > character_weight_category::very_obese ) {
            weight_string = translate_marker( "Very Obese" );
            weight_color = c_red;
        } else if( bmi > character_weight_category::obese ) {
            weight_string = translate_marker( "Obese" );
            weight_color = c_light_red;
        } else if( bmi > character_weight_category::overweight ) {
            weight_string = translate_marker( "Overweight" );
            weight_color = c_light_gray;
        } else if( bmi > character_weight_category::normal ) {
            weight_string = translate_marker( "Normal" );
            weight_color = c_light_gray;
        } else if( bmi > character_weight_category::underweight ) {
            weight_string = translate_marker( "Underweight" );
            weight_color = c_yellow;
        } else if( bmi > character_weight_category::emaciated ) {
            weight_string = translate_marker( "Emaciated" );
            weight_color = c_light_red;
        } else {
            weight_string = translate_marker( "Skeletal" );
            weight_color = c_red;
        }
    }
    return std::make_pair( _( weight_string ), weight_color );
}

std::pair<std::string, nc_color> display::health_text_color( const Character &u )
{
    const int health = u.get_lifestyle();
    std::string health_string;
    nc_color health_color = c_light_gray;

    if( health > character_health_category::great ) {
        health_string = translate_marker( "Feel Great" );
        health_color = c_green;
    } else if( health > character_health_category::very_good ) {
        health_string = translate_marker( "Feel Very Good" );
        health_color = c_green;
    } else if( health > character_health_category::good ) {
        health_string = translate_marker( "Feel Good" );
        health_color = c_green;
    } else if( health > character_health_category::fine ) {
        health_string = translate_marker( "Feel Fine" );
        health_color = c_light_gray;
    } else if( health > character_health_category::bad ) {
        health_string = translate_marker( "Feel Bad" );
        health_color = c_red;
    } else if( health > character_health_category::very_bad ) {
        health_string = translate_marker( "Feel Very Bad" );
        health_color = c_red;
    } else {
        health_string = translate_marker( "Feel Awful" );
        health_color = c_red;
    }
    return std::make_pair( _( health_string ), health_color );
}

std::string display::weight_long_description( const Character &u )
{
    const float bmi = u.get_bmi_fat();
    if( bmi > character_weight_category::morbidly_obese ) {
        return _( "You have far more fat than is healthy or useful.  It is causing you major problems." );
    } else if( bmi > character_weight_category::very_obese ) {
        return _( "You have too much fat.  It impacts your day-to-day health and wellness." );
    } else if( bmi > character_weight_category::obese ) {
        return _( "You've definitely put on a lot of extra weight.  Although helpful in times of famine, this is too much and is impacting your health." );
    } else if( bmi > character_weight_category::overweight ) {
        return _( "You've put on some extra pounds.  Nothing too excessive, but it's starting to impact your health and waistline a bit." );
    } else if( bmi > character_weight_category::normal ) {
        return _( "You look to be a pretty healthy weight, with some fat to last you through the winter, but nothing excessive." );
    } else if( bmi > character_weight_category::underweight ) {
        return _( "You are thin, thinner than is healthy.  You are less resilient to going without food." );
    } else if( bmi > character_weight_category::emaciated ) {
        return _( "You are very unhealthily underweight, nearing starvation." );
    } else {
        return _( "You have very little meat left on your bones.  You appear to be starving." );
    }
}

std::string display::weight_string( const Character &u )
{
    std::pair<std::string, nc_color> weight_pair = display::weight_text_color( u );
    return colorize( weight_pair.first, weight_pair.second );
}

std::string display::health_string( const Character &u )
{
    std::pair<std::string, nc_color> health_pair = display::health_text_color( u );
    return colorize( health_pair.first, health_pair.second );
}

std::pair<std::string, nc_color> display::sleepiness_text_color( const Character &u )
{
    int sleepiness = u.get_sleepiness();
    std::string sleepiness_string;
    nc_color sleepiness_color = c_white;
    if( sleepiness >= sleepiness_levels::EXHAUSTED ) {
        sleepiness_color = c_red;
        sleepiness_string = translate_marker( "Exhausted" );
    } else if( sleepiness >= sleepiness_levels::DEAD_TIRED ) {
        sleepiness_color = c_light_red;
        sleepiness_string = translate_marker( "Dead Tired" );
    } else if( sleepiness >= sleepiness_levels::TIRED ) {
        sleepiness_color = c_yellow;
        sleepiness_string = translate_marker( "Tired" );
    }
    return std::make_pair( _( sleepiness_string ), sleepiness_color );
}

std::pair<std::string, nc_color> display::pain_text_color( const Creature &c )
{
    float scale = c.get_perceived_pain() / 10.f;
    std::string pain_string;
    nc_color pain_color = c_yellow;
    if( scale > 7 ) {
        pain_string = _( "Severe pain" );
    } else if( scale > 6 ) {
        pain_string = _( "Intense pain" );
    } else if( scale > 5 ) {
        pain_string = _( "Unmanageable pain" );
    } else if( scale > 4 ) {
        pain_string = _( "Distressing pain" );
    } else if( scale > 3 ) {
        pain_string = _( "Distracting pain" );
    } else if( scale > 2 ) {
        pain_string = _( "Moderate pain" );
    } else if( scale > 1 ) {
        pain_string = _( "Mild pain" );
    } else if( scale > 0 ) {
        pain_string = _( "Minimal pain" );
    } else {
        pain_string = _( "No pain" );
        pain_color = c_white;
    }
    return std::make_pair( pain_string, pain_color );
}

std::pair<std::string, nc_color> display::pain_text_color( const Character &u )
{
    // Get base Creature pain text to start with
    const std::pair<std::string, nc_color> pain = display::pain_text_color(
                static_cast<const Creature &>( u ) );
    nc_color pain_color = pain.second;
    std::string pain_string;
    // get pain color
    int perceived_pain = u.get_perceived_pain();
    if( perceived_pain >= 60 ) {
        pain_color = c_red;
    } else if( perceived_pain >= 40 ) {
        pain_color = c_light_red;
    }
    // get pain string
    if( u.has_effect( effect_got_checked ) && perceived_pain > 0 ) {
        pain_string = string_format( "%s %d", _( "Pain " ), perceived_pain );
    } else if( perceived_pain > 0 ) {
        pain_string = pain.first;
    }
    return std::make_pair( pain_string, pain_color );
}

std::pair<std::string, nc_color> display::faction_text( const Character &u )
{
    std::string display_name = _( "None" );
    nc_color display_color = c_white;
    std::optional<basecamp *> bcp = overmap_buffer.find_camp( u.pos_abs_omt().xy() );
    if( !bcp ) {
        return std::pair( display_name, display_color );
    }
    basecamp *actual_camp = *bcp;
    const faction_id &owner = actual_camp->get_owner();
    if( owner->limited_area_claim && u.pos_abs_omt() != actual_camp->camp_omt_pos() ) {
        return std::pair( display_name, display_color );
    }
    display_name = owner->get_name();

    if( owner->guaranteed_hostile() ) {
        display_color = c_red;
    } else if( u.get_faction()->id == owner ) {
        display_color = c_blue;
    } else if( owner->likes_u > 10 ) {
        display_color = c_green;
    }
    return std::pair( display_name, display_color );
}

nc_color display::bodytemp_color( const Character &u, const bodypart_id &bp )
{
    nc_color color = c_light_gray; // default
    const units::temperature temp_conv = u.get_part_temp_conv( bp );
    if( bp->has_type( bp_type::sensor ) ) {
        color = c_light_gray;    // Eyes don't count towards warmth
    } else if( temp_conv  > BODYTEMP_SCORCHING ) {
        color = c_red;
    } else if( temp_conv  > BODYTEMP_VERY_HOT ) {
        color = c_light_red;
    } else if( temp_conv  > BODYTEMP_HOT ) {
        color = c_yellow;
    } else if( temp_conv  > BODYTEMP_COLD ) {
        color = c_green;
    } else if( temp_conv  > BODYTEMP_VERY_COLD ) {
        color = c_light_blue;
    } else if( temp_conv  > BODYTEMP_FREEZING ) {
        color = c_cyan;
    } else {
        color = c_blue;
    }
    return color;
}

nc_color display::encumb_color( const int level )
{
    if( level < 0 ) {
        return c_green;
    }
    if( level < 10 ) {
        return c_light_gray;
    }
    if( level < 40 ) {
        return c_yellow;
    }
    if( level < 70 ) {
        return c_light_red;
    }
    return c_red;
}

nc_color display::limb_color( const Character &u, const bodypart_id &bp, bool bleed, bool bite,
                              bool infect )
{
    if( bp == bodypart_str_id::NULL_ID() ) {
        return c_light_gray;
    }
    nc_color i_color = c_light_gray;
    const int intense = u.get_effect_int( effect_bleed, bp );
    const bool bleeding = bleed && intense > 0;
    const bool bitten = bite && u.has_effect( effect_bite, bp.id() );
    const bool infected = infect && u.has_effect( effect_infected, bp.id() );

    // Handle worst cases first
    if( bleeding && infected ) {
        // Red and green make yellow
        if( intense < 21 ) {
            i_color = c_yellow;
        } else {
            i_color = c_yellow_red;
        }
    } else if( bleeding && bitten ) {
        // Red and blue make magenta
        if( intense < 21 ) {
            i_color = c_magenta;
        } else {
            i_color = c_magenta_red;
        }
    } else if( infected ) {
        i_color = c_green; // Green is very bad
    } else if( bitten ) {
        i_color = c_blue; // Blue is also bad
    } else if( bleeding ) {
        // Blood is some shade of red, naturally
        i_color = colorize_bleeding_intensity( intense );
    }

    return i_color;
}

std::string display::vehicle_azimuth_text( const Character &u )
{
    vehicle *veh = display::vehicle_driven( u );
    if( veh ) {
        return veh->face.to_string_azimuth_from_north();
    }
    return "";
}

std::pair<std::string, nc_color> display::vehicle_cruise_text_color( const Character &u )
{
    map &here = get_map();

    // Defaults in case no vehicle is found
    std::string vel_text;
    nc_color vel_color = c_light_gray;

    // Show target velocity and current velocity, with units.
    // For example:
    //     25 < 10 mph : accelerating towards 25 mph
    //     25 < 25 mph : cruising at 25 mph
    //     10 < 25 mph : decelerating toward 10
    // Text color indicates how much the engine is straining beyond its safe velocity.
    vehicle *veh = display::vehicle_driven( u );
    if( veh ) {
        const double target = convert_velocity( veh->cruise_velocity, VU_VEHICLE );
        const double current = convert_velocity( veh->velocity, VU_VEHICLE );
        vel_text = string_format( "%s < %s %s", three_digit_display( target ),
                                  three_digit_display( current ), velocity_units( VU_VEHICLE ) );

        const float strain = veh->strain( here );
        if( strain <= 0 ) {
            vel_color = c_light_blue;
        } else if( strain <= 0.2 ) {
            vel_color = c_yellow;
        } else if( strain <= 0.4 ) {
            vel_color = c_light_red;
        } else {
            vel_color = c_red;
        }
    }
    return std::make_pair( vel_text, vel_color );
}

std::pair<std::string, nc_color> display::vehicle_fuel_percent_text_color( const Character &u )
{
    map &here = get_map();

    // Defaults in case no vehicle is found
    std::string fuel_text;
    nc_color fuel_color = c_light_gray;

    vehicle *veh = display::vehicle_driven( u );
    if( veh ) {
        itype_id fuel_type = itype_id::NULL_ID();
        // FIXME: Move this to a vehicle helper function like get_active_engine
        for( const int p : veh->engines ) {
            const vehicle_part &vp = veh->part( p );
            if( veh->is_engine_on( vp )
                && !veh->is_perpetual_type( vp )
                && !veh->is_engine_type( vp, fuel_type_battery )
                && !veh->is_engine_type( vp, fuel_type_muscle ) ) {
                // Get the fuel type of the first engine that is turned on
                fuel_type = vp.fuel_current();
            }
        }
        int max_fuel = veh->fuel_capacity( here, fuel_type );
        int cur_fuel = veh->fuel_left( here, fuel_type );
        if( max_fuel != 0 ) {
            int percent = cur_fuel * 100 / max_fuel;
            // Simple percent indicator, yellow under 25%, red under 10%
            fuel_text = string_format( "%d %%", percent );
            fuel_color = percent < 10 ? c_red : ( percent < 25 ? c_yellow : c_green );
        }
    }

    return std::make_pair( fuel_text, fuel_color );
}

std::pair<std::string, nc_color> display::vehicle_battery_percent_text_color( const Character &u )
{
    map &here = get_map();

    // Defaults in case no vehicle is found
    std::string battery_text;
    nc_color battery_color = c_light_gray;

    const vehicle *veh = vehicle_driven( u );
    if( veh ) {
        const int max_battery = veh->fuel_capacity( here, fuel_type_battery );
        const int cur_battery = veh->fuel_left( here, fuel_type_battery );
        if( max_battery != 0 ) {
            int percent = cur_battery * 100 / max_battery;
            // Simple percent indicator, yellow under 25%, red under 10%
            battery_text = string_format( "%d %%", percent );
            battery_color = percent < 10 ? c_red : ( percent < 25 ? c_yellow : c_green );
        }
    }

    return std::make_pair( battery_text, battery_color );
}

// Single-letter move mode (W, R, C, P)
std::pair<std::string, nc_color> display::move_mode_letter_color( const Character &u )
{
    const std::string mm_text = std::string( 1, u.current_movement_mode()->panel_letter() );
    const nc_color mm_color = u.current_movement_mode()->panel_color();
    return std::make_pair( mm_text, mm_color );
}

// Movement counter and mode letter, like "50(R)" or "100(W)"
std::pair<std::string, nc_color> display::move_count_and_mode_text_color( const avatar &u )
{
    std::pair<std::string, nc_color> mode_pair = display::move_mode_letter_color( u );
    std::string count_and_mode = string_format( "%d(%s)", u.movecounter, mode_pair.first );
    return std::make_pair( count_and_mode, mode_pair.second );
}

// Weight carried, relative to capacity, in %, like "90%".
std::pair<std::string, nc_color> display::carry_weight_text_color( const avatar &u )
{
    int carry_wt;

    if( u.weight_capacity() > 0_gram ) {
        carry_wt = ( 100 * u.weight_carried() ) / u.weight_capacity();
    } else {
        carry_wt = 100;
    }

    std::string weight_text = string_format( "%d%%", carry_wt );

    nc_color weight_color = c_green;
    if( carry_wt > 100 ) {
        weight_color = c_white_red;
    } else if( carry_wt > 75 ) {
        weight_color = c_light_red;
    } else if( carry_wt > 50 ) {
        weight_color = c_yellow;
    } else if( carry_wt > 25 ) {
        weight_color = c_light_green;
    } else {
        weight_color = c_green;
    }

    return std::make_pair( weight_text, weight_color );
}

// Weight carried, formatted as "current/max" in kg
std::pair<std::string, nc_color> display::carry_weight_value_color( const avatar &ava )
{
    float carry_wt = convert_weight( ava.weight_carried() );
    float max_wt = convert_weight( ava.weight_capacity() );

    // Create a string showing "current_weight / max_weight"
    std::string weight_text = string_format( "%.1f/%.1f %s", carry_wt, max_wt, weight_units() );

    // Set the color based on carry weight
    nc_color weight_color = c_green;  // Default color

    if( max_wt > 0 ) {
        if( carry_wt > max_wt ) {
            weight_color = c_red;  // Exceeds capacity
        } else if( carry_wt > 0.75 * max_wt ) {
            weight_color = c_light_red;  // Approaching capacity (75%)
        } else if( carry_wt > 0.5 * max_wt ) {
            weight_color = c_yellow;  // At half capacity (50%)
        } else if( carry_wt > 0.25 * max_wt ) {
            weight_color = c_light_green;  // Below half capacity (25%)
        } else {
            weight_color = c_green;  // Light load
        }
    }

    return std::make_pair( weight_text, weight_color );
}

std::pair<std::string, nc_color> display::overmap_note_symbol_color( std::string_view
        note_text )
{
    std::string ter_sym = "N";
    nc_color ter_color = c_yellow;

    // Parse note text for : (symbol) and ; (color) separators
    int symbolIndex = note_text.find( ':' );
    int colorIndex = note_text.find( ';' );

    bool symbolFirst = symbolIndex < colorIndex;

    // Both color and symbol
    if( colorIndex > -1 && symbolIndex > -1 ) {
        if( symbolFirst ) {
            if( colorIndex > 4 ) {
                colorIndex = -1;
            }
            if( symbolIndex > 1 ) {
                symbolIndex = -1;
                colorIndex = -1;
            }
        } else {
            if( symbolIndex > 4 ) {
                symbolIndex = -1;
            }
            if( colorIndex > 2 ) {
                colorIndex = -1;
            }
        }
    } else if( colorIndex > 2 ) {
        colorIndex = -1;
    } else if( symbolIndex > 1 ) {
        symbolIndex = -1;
    }

    if( symbolIndex > -1 ) {
        int symbolStart = 0;
        if( colorIndex > -1 && !symbolFirst ) {
            symbolStart = colorIndex + 1;
        }
        ter_sym = note_text.substr( symbolStart, symbolIndex - symbolStart );
    }

    if( colorIndex > -1 ) {

        int colorStart = 0;

        if( symbolIndex > -1 && symbolFirst ) {
            colorStart = symbolIndex + 1;
        }

        std::string_view sym = note_text.substr( colorStart, colorIndex - colorStart );

        if( sym.length() == 2 ) {
            if( sym == "br" ) {
                ter_color = c_brown;
            } else if( sym == "lg" ) {
                ter_color = c_light_gray;
            } else if( sym == "dg" ) {
                ter_color = c_dark_gray;
            }
        } else {
            char colorID = sym[0];
            if( colorID == 'r' ) {
                ter_color = c_light_red;
            } else if( colorID == 'R' ) {
                ter_color = c_red;
            } else if( colorID == 'g' ) {
                ter_color = c_light_green;
            } else if( colorID == 'G' ) {
                ter_color = c_green;
            } else if( colorID == 'b' ) {
                ter_color = c_light_blue;
            } else if( colorID == 'B' ) {
                ter_color = c_blue;
            } else if( colorID == 'W' ) {
                ter_color = c_white;
            } else if( colorID == 'C' ) {
                ter_color = c_cyan;
            } else if( colorID == 'c' ) {
                ter_color = c_light_cyan;
            } else if( colorID == 'P' ) {
                ter_color = c_pink;
            } else if( colorID == 'm' ) {
                ter_color = c_magenta;
            }
        }
    }
    return std::make_pair( ter_sym, ter_color );
}

std::string display::colorized_overmap_text( const avatar &u, const int width, const int height )
{
    std::string overmap_text;
    map &here = get_map();

    // Map is roughly centered around this point
    const tripoint_abs_omt &center_xyz = u.pos_abs_omt();
    const tripoint_abs_omt &mission_xyz = u.get_active_mission_target();
    // Retrieve cached string instead of constantly rebuilding it
    if( disp_om_cache.is_valid_for( center_xyz, mission_xyz, width ) ) {
        return disp_om_cache.get_val();
    }

    // Figure out extents of the map area, so we know where the edges are
    const int left = -( width / 2 );
    const int right = width + left - 1;
    const int top = -( height / 2 );
    const int bottom = height + top - 1;

    oter_display_options opts( center_xyz,
                               u.overmap_modified_sight_range( g->light_level( u.posz() ) ) );
    opts.showhordes = true;
    if( !mission_xyz.is_invalid() ) {
        opts.mission_target = mission_xyz;
    }
    opts.mission_inbounds = ( mission_xyz.x() >= center_xyz.x() + left &&
                              mission_xyz.x() <= center_xyz.x() + right &&
                              mission_xyz.y() >= center_xyz.y() + top &&
                              mission_xyz.y() <= center_xyz.y() + bottom );
    opts.hilite_pc = true;
    opts.hilite_mission = true;

    // Scan each row of overmap tiles
    for( int row = top; row <= bottom; row++ ) {
        // Scan across the width of the row
        for( int col = left; col <= right; col++ ) {
            // Is this point along the border of the overmap text area we have to work with?
            // If so, overmap_tile_symbol_color may draw a mission indicator at this point.
            // Get colorized symbol for this point
            const tripoint_abs_omt omt( center_xyz.xy() + point( col, row ), here.get_abs_sub().z() );

            oter_display_args args( overmap_buffer.seen( omt ) );
            args.edge_tile = ( row == top || row == bottom || col == left || col == right );

            std::pair<std::string, nc_color> sym_color = oter_symbol_and_color( omt, args, opts );

            // Append the colorized symbol for this point to the map
            overmap_text += colorize( sym_color.first, sym_color.second );
        }
        overmap_text += "\n";
    }

    // Rebuild the cache so we can reuse it if nothing changes
    disp_om_cache.rebuild( center_xyz, mission_xyz, width, overmap_text );

    return overmap_text;
}

std::string display::overmap_position_text( const tripoint_abs_omt &loc )
{
    return loc.to_string();
}

std::string display::current_position_text( const tripoint_abs_omt &loc )
{
    if( const timed_event *e = get_timed_events().get( timed_event_type::OVERRIDE_PLACE ) ) {
        return e->string_id;
    }
    om_vision_level seen = overmap_buffer.seen( loc );
    return overmap_buffer.ter( loc )->get_name( seen );
}

// Return (x, y) position of mission target, relative to avatar location, within an overmap of the
// given width and height.
point display::mission_arrow_offset( const avatar &you, int width, int height )
{
    // FIXME: Use tripoint for curs
    const point_abs_omt curs = you.pos_abs_omt().xy();
    const tripoint_abs_omt targ = you.get_active_mission_target();
    const point mid( width / 2, height / 2 );

    // If x-coordinates are the same, mission is either due north or due south
    // Use an extreme slope rather than dividing by zero
    double slope = curs.x() == targ.x() ? 1000 :
                   static_cast<double>( targ.y() - curs.y() ) / ( targ.x() - curs.x() );

    if( std::fabs( slope ) > 12 ) {
        // For any near-vertical slope, center the marker
        if( targ.y() > curs.y() ) {
            // Target is due south
            return point( mid.x, height - 1 );
            //mvwputch( w_minimap, point( mid.x + start_x, height - 1 + start_y ), c_red, '*' );
        } else if( targ.y() < curs.y() ) {
            // Target is due north
            return point( mid.x, 1 );
            //mvwputch( w_minimap, point( mid.x + start_x, 1 + start_y ), c_red, '*' );
        } else {
            // Target is right here
            return mid;
        }
    } else {
        // For non-vertical slope, calculate where it intersects the edge of the map
        point arrow( point::north_west );
        if( std::fabs( slope ) >= 1. ) {
            // If target to the north or south, arrow on top or bottom edge of minimap
            if( targ.y() > curs.y() ) {
                arrow.x = static_cast<int>( ( 1. + ( 1. / slope ) ) * mid.x );
                arrow.y = height - 1;
            } else {
                arrow.x = static_cast<int>( ( 1. - ( 1. / slope ) ) * mid.x );
                arrow.y = 0;
            }
            // Clip to left/right edges
            arrow.x = std::max( arrow.x, 0 );
            arrow.x = std::min( arrow.x, width - 1 );
        } else {
            // If target to the east or west, arrow on left or right edge of minimap
            if( targ.x() > curs.x() ) {
                arrow.x = width - 1;
                arrow.y = static_cast<int>( ( 1. + slope ) * mid.y );
            } else {
                arrow.x = 0;
                arrow.y = static_cast<int>( ( 1. - slope ) * mid.y );
            }
            // Clip to top/bottom edges
            arrow.y = std::max( arrow.y, 0 );
            arrow.y = std::min( arrow.y, height - 1 );
        }
        return arrow;
        //mvwputch( w_minimap, arrow + point( start_x, start_y ), c_red, glyph );
    }
}

static std::string get_compass_for_direction( const cardinal_direction dir, int max_width )
{
    const int d = static_cast<int>( dir );
    const monster_visible_info &mon_visible = get_avatar().get_mon_visible();
    std::vector<std::pair<std::string, nc_color>> syms;
    for( npc *n : mon_visible.unique_types[d] ) {
        switch( n->get_attitude() ) {
            case NPCATT_KILL:
                syms.emplace_back( "@", c_red );
                break;
            case NPCATT_FOLLOW:
                syms.emplace_back( "@", c_light_green );
                break;
            default:
                syms.emplace_back( "@", c_pink );
                break;
        }
    }
    for( const std::pair<const mtype *, int> &m : mon_visible.unique_mons[d] ) {
        syms.emplace_back( m.first->sym, m.first->color );
    }

    std::string ret;
    for( int i = 0; i < static_cast<int>( syms.size() ); i++ ) {
        if( i >= max_width - 1 ) {
            ret += colorize( "+", c_white );
            break;
        }
        ret += colorize( syms[i].first, syms[i].second );
    }
    return ret;
}

std::string display::colorized_compass_text( const cardinal_direction dir, int width )
{
    if( dir == cardinal_direction::num_cardinal_directions ) {
        return "";
    }
    return get_compass_for_direction( dir, width );
}

std::string display::colorized_compass_legend_text( int width, int max_height, int &height )
{
    const monster_visible_info &mon_visible = get_avatar().get_mon_visible();
    std::vector<std::string> names;
    for( const std::vector<npc *> &nv : mon_visible.unique_types ) {
        for( const npc *n : nv ) {
            std::string name;
            switch( n->get_attitude() ) {
                case NPCATT_KILL:
                    name = colorize( "@", c_red );
                    break;
                case NPCATT_FOLLOW:
                    name = colorize( "@", c_light_green );
                    break;
                default:
                    name = colorize( "@", c_pink );
                    break;
            }
            name = string_format( "%s %s", name, n->get_name() );
            names.emplace_back( name );
        }
    }
    std::map<const mtype *, int> mlist;
    for( const auto &mv : mon_visible.unique_mons ) {
        for( const std::pair<const mtype *, int> &m : mv ) {
            mlist[m.first] += m.second;
        }
    }
    for( const auto &m : mlist ) {
        nc_color danger = c_dark_gray;
        if( m.first->get_total_difficulty() >= 30 ) {
            danger = c_red;
        } else if( m.first->get_total_difficulty() >= 16 ) {
            danger = c_light_red;
        } else if( m.first->get_total_difficulty() >= 8 ) {
            danger = c_white;
        } else if( m.first->agro > 0 ) {
            danger = c_light_gray;
        }
        std::string name = m.second > 1 ? string_format( "%d ", m.second ) : "";
        name += m.first->nname( m.second );
        name = string_format( "%s %s", colorize( m.first->sym, m.first->color ), colorize( name, danger ) );
        names.emplace_back( name );
    }
    return format_widget_multiline( names, max_height, width, height );
}

static std::pair<std::string, nc_color> get_bodygraph_bp_sym_color( const Character &u,
        const bodygraph_part &bgp, const bodygraph_var var )
{
    const bodypart_id &bid = bgp.sub_bodyparts.empty() ?
                             bgp.bodyparts.front() : bgp.sub_bodyparts.front()->parent.id();
    return { bgp.sym, display::get_bodygraph_bp_color( u, bid, var ) };
}

nc_color display::get_bodygraph_bp_color( const Character &u, const bodypart_id &bid,
        const bodygraph_var var )
{
    if( !u.has_part( bid, body_part_filter::equivalent ) ) {
        return c_black; // character is missing this part
    }

    switch( var ) {
        case bodygraph_var::hp: {
            const int cur_hp = u.get_part_hp_cur( bid );
            const int max_hp = u.get_part_hp_max( bid );
            const float cur_hp_pcnt = cur_hp / static_cast<float>( max_hp );
            if( cur_hp_pcnt < 0.125f ) {
                return c_red;
            } else if( cur_hp_pcnt < 0.375f ) {
                return c_light_red;
            } else if( cur_hp_pcnt < 0.625f ) {
                return c_yellow;
            } else if( cur_hp_pcnt < 0.875f ) {
                return c_light_green;
            }
            return c_green;
        }
        case bodygraph_var::temp: {
            return display::bodytemp_color( u, bid );
        }
        case bodygraph_var::encumb: {
            int level = u.get_part_encumbrance( bid );
            return display::encumb_color( level );
        }
        case bodygraph_var::status: {
            return display::limb_color( u, bid, true, true, true );
        }
        case bodygraph_var::wet: {
            const int cur_wet = u.get_part_wetness( bid );
            if( cur_wet == 0 ) {
                return c_light_gray; // dry
            } else {
                const float cur_wet = u.get_part_wetness_percentage( bid );
                if( cur_wet < BODYWET_PERCENT_WET ) {
                    return c_light_cyan;
                } else if( cur_wet < BODYWET_PERCENT_SOAKED ) {
                    return c_light_blue;
                } else {
                    return c_blue; // maximum wetness
                }
            }
        }
        // Fall-through - invalid
        case bodygraph_var::last:
            break;
    }
    cata_fatal( "Invalid widget_var" );
}

static const std::vector<std::string> bodygraph_var_labels = { "Health", "Temperature", "Encumbrance", "Status", "Wet" };

std::string display::colorized_bodygraph_text( const Character &u, const std::string &graph_id,
        const bodygraph_var var, int width, int max_height, int &height,
        bool blink_selected, const std::optional<std::string> &selected_part )
{
    bodygraph_id graph( graph_id );
    const std::string bg_cache_key = disp_bodygraph_cache::get_cache_id( graph, var );

    if( disp_bg_cache.count( bg_cache_key ) ) {
        const disp_bodygraph_cache &dbg_cache = disp_bg_cache.at( bg_cache_key );
        if( dbg_cache.is_valid_for( u, graph_id ) ) {
            return dbg_cache.get_val();
        }
    }

    if( graph.is_null() || !graph.is_valid() || ( graph->rows.empty() &&
            !graph->mirror.has_value() ) ) {
        height = 1;
        return "";
    }

    auto process_sym = [&u, selected_part, var, blink_selected]( const bodygraph_part * bgp,
    const std::string & sym ) {
        if( !bgp ) {
            return sym;
        }
        bool selected_graph = false;
        if( selected_part.has_value() && blink_selected ) {
            selected_graph = bgp->has_bodypart( *selected_part );
        }
        std::string sym_blink = sym;
        if( sym_blink != " " && blink_selected && selected_graph ) {
            sym_blink = ".";
        }
        std::pair<std::string, nc_color> sym_col = get_bodygraph_bp_sym_color( u, *bgp, var );
        return colorize( sym_blink, sym_col.second );
    };

    std::vector<std::string> rows = get_bodygraph_lines( u, process_sym, graph, width, max_height,
                                    bodygraph_var_labels[ int( var ) ] );
    height = rows.size();

    std::string ret;
    std::string sep;
    for( const std::string &row : rows ) {
        ret.append( sep );
        ret.append( row );
        sep = "\n";
    }

    // Rebuild bodygraph text cache
    disp_bodygraph_cache new_cache( var );
    new_cache.rebuild( u, graph_id, ret );
    disp_bg_cache[bg_cache_key] = new_cache;

    return ret;
}

std::pair<std::string, nc_color> display::snow_depth_text_color( const Character &u )
{
    if( u.posz() < 0 ) {
        return std::make_pair( std::string(), c_light_gray );
    }
    const map &here = get_map();
    if( !here.is_outside( u.pos_bub() ) || here.is_roofed( u.pos_bub() ) ) {
        return std::make_pair( std::string(), c_light_gray );
    }
    const double depth = get_weather().get_snow_depth_mm( u.pos_abs_omt() );
    if( depth < 1.0 ) {
        return std::make_pair( std::string(), c_light_gray );
    }
    std::string text;
    nc_color color;
    if( depth >= 500 ) {
        text = _( "Deep snow" );
        color = c_white;
    } else if( depth >= 250 ) {
        text = _( "Snow" );
        color = c_light_blue;
    } else if( depth >= 100 ) {
        text = _( "Light snow" );
        color = c_light_cyan;
    } else {
        text = _( "Dusting" );
        color = c_cyan;
    }
    return std::make_pair( text, color );
}

std::pair<std::string, nc_color> display::weather_text_color( const Character &u )
{
    if( u.posz() < 0 ) {
        return std::make_pair( _( "Underground" ), c_light_gray );
    } else {
        weather_manager &weather = get_weather();
        std::string weather_text = weather.weather_id->name.translated();
        nc_color weather_color = weather.weather_id->color;
        return std::make_pair( weather_text, weather_color );
    }
}

std::pair<std::string, nc_color> display::wind_text_color( const Character &u )
{
    const oter_id &cur_om_ter = overmap_buffer.ter( u.pos_abs_omt() );
    weather_manager &weather = get_weather();
    double windpower = get_local_windpower( weather.windspeed, cur_om_ter,
                                            u.pos_abs(), weather.winddirection, g->is_sheltered( u.pos_bub() ) );

    // Wind descriptor followed by a directional arrow
    const std::string wind_text = get_wind_desc( windpower ) + " " + get_wind_arrow(
                                      weather.winddirection );

    return std::make_pair( wind_text, get_wind_color( windpower ) );
}

namespace io
{
template<>
std::string enum_to_string<bodygraph_var>( bodygraph_var bgvar )
{
    switch( bgvar ) {
        case bodygraph_var::hp:
            return _( "Hit Points" );
        case bodygraph_var::temp:
            return _( "Temperature" );
        case bodygraph_var::encumb:
            return _( "Encumbrance" );
        case bodygraph_var::status:
            return _( "Status" );
        case bodygraph_var::wet:
            return _( "Wetness" );
        default:
            cata_fatal( "Invalid based_on_type in enum_to_string" );
    }
}
} // namespace io
