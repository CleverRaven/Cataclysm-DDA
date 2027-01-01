#include "weather.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "body_part_set.h"
#include "bodypart.h"
#include "calendar.h"
#include "character.h"
#include "character_attire.h"
#include "city.h"
#include "coordinates.h"
#include "creature.h"
#include "debug.h"
#include "effect_on_condition.h"
#include "enums.h"
#include "game.h"
#include "item.h"
#include "item_contents.h"
#include "item_location.h"
#include "itype.h"
#include "line.h"
#include "map.h"
#include "map_scale_constants.h"
#include "mapdata.h"
#include "math_defines.h"
#include "messages.h"
#include "omdata.h"
#include "options.h"
#include "overmap.h"
#include "overmap_ui.h"
#include "overmapbuffer.h"
#include "pocket_type.h"
#include "point.h"
#include "regional_settings.h"
#include "ret_val.h"
#include "rng.h"
#include "sounds.h"
#include "string_formatter.h"
#include "translations.h"
#include "trap.h"
#include "uistate.h"
#include "units.h"
#include "value_ptr.h"
#include "weather_gen.h"

static const activity_id ACT_WAIT_WEATHER( "ACT_WAIT_WEATHER" );

static const efftype_id effect_glare( "glare" );
static const efftype_id effect_sleep( "sleep" );
static const efftype_id effect_snow_glare( "snow_glare" );

static const flag_id json_flag_RAINPROOF( "RAINPROOF" );
static const flag_id json_flag_RAIN_PROTECT( "RAIN_PROTECT" );
static const flag_id json_flag_SUN_GLASSES( "SUN_GLASSES" );

static const itype_id itype_water( "water" );

static const json_character_flag json_flag_GLARE_RESIST( "GLARE_RESIST" );
static const json_character_flag json_flag_HIGH_GLARE( "HIGH_GLARE" );
static const json_character_flag json_flag_RAIN_IMMUNE( "RAIN_IMMUNE" );

static const oter_type_str_id oter_type_forest( "forest" );
static const oter_type_str_id oter_type_forest_water( "forest_water" );

static const ter_str_id ter_t_greenhouse( "t_greenhouse" );
static const ter_str_id ter_t_greenhouse_tilled( "t_greenhouse_tilled" );

static const trait_id trait_FEATHERS( "FEATHERS" );

/**
 * \defgroup Weather "Weather and its implications."
 * @{
 */

bool is_creature_outside( const Creature &target )
{
    map &here = get_map();
    const tripoint_bub_ms pos = target.pos_bub( here );

    return here.is_outside( tripoint_bub_ms( pos.xy(), here.get_abs_sub().z() ) ) &&
           here.get_abs_sub().z() >= 0;
}

weather_type_id get_bad_weather()
{
    weather_type_id bad_weather = WEATHER_NULL;
    for( const weather_type_id &weather_type : get_weather().get_cur_weather_gen().sorted_weather ) {
        if( weather_type->precip == precip_class::heavy ) {
            bad_weather = weather_type;
        }
    }
    return bad_weather;
}

/**
 * Glare.
 * Causes glare effect to player's eyes if they are not wearing applicable eye protection.
 * @param intensity Level of sun brightness
 */
void glare( const weather_type_id &w )
{
    Character &player_character = get_player_character();//todo npcs, also
    //General prerequisites for glare
    if( g->is_sheltered( player_character.pos_bub() ) ||
        player_character.in_sleep_state() ||
        player_character.worn_with_flag( json_flag_SUN_GLASSES ) ||
        player_character.has_flag( json_flag_GLARE_RESIST ) ||
        player_character.is_blind() ) {
        return;
    }

    time_duration dur = 0_turns;
    const efftype_id *effect = nullptr;
    season_type season = season_of_year( calendar::turn );
    if( season == WINTER &&
        incident_sun_irradiance( w, calendar::turn ) > irradiance::moderate ) {
        // Winter snow glare happens at lower irradiance
        effect = &effect_snow_glare;
        dur = player_character.has_effect( *effect ) ? 10_turns : 20_turns;
    } else if( incident_sun_irradiance( w, calendar::turn ) > irradiance::high ) {
        effect = &effect_glare;
        dur = player_character.has_effect( *effect ) ? 10_turns : 20_turns;
    }

    //apply final glare effect
    if( dur > 0_turns && effect != nullptr ) {
        //enhance/reduce by some traits
        if( player_character.has_flag( json_flag_HIGH_GLARE ) ) {
            dur = dur * 2;
        }
        // Glare in all your eyes
        for( bodypart_id &bp : player_character.get_all_body_parts_of_type(
                 bp_type::sensor ) ) {
            player_character.add_effect( *effect, dur, bp );
        }
    }
}

////// food vs weather

float incident_sunlight( const weather_type_id &wtype, const time_point &t )
{
    return std::max<float>( 0.0f, sun_light_at( t ) * wtype->light_multiplier + wtype->light_modifier );
}

float incident_moonlight( const weather_type_id &wtype, const time_point &t )
{
    return std::max<float>( 0.0f, moon_light_at( t ) * wtype->light_multiplier +
                            wtype->light_modifier );
}

float incident_sun_irradiance( const weather_type_id &wtype, const time_point &t )
{
    return std::max<float>( 0.0f, sun_irradiance( t ) * wtype->sun_multiplier );
}

static void proc_weather_sum( const weather_type_id &wtype, weather_sum &data,
                              const time_point &t, const time_duration &tick_size )
{
    int amount = 0;
    if( wtype->rains ) {
        switch( wtype->precip ) {
            case precip_class::very_light:
                amount = 1 * to_turns<int>( tick_size );
                break;
            case precip_class::light:
                amount = 4 * to_turns<int>( tick_size );
                break;
            case precip_class::heavy:
                amount = 8 * to_turns<int>( tick_size );
                break;
            default:
                break;
        }
    }
    data.rain_amount += amount;

    // TODO: Change this sunlight "sampling" here into a proper interpolation
    const float tick_sunlight = incident_sunlight( wtype, t );
    data.sunlight += tick_sunlight * to_turns<int>( tick_size );
    const float tick_irradiance = incident_sun_irradiance( wtype, t );
    data.radiant_exposure += tick_irradiance * to_seconds<int>( tick_size );
}

weather_type_id current_weather( const tripoint_abs_ms &location, const time_point &t )
{
    weather_manager &weather = get_weather();
    const weather_generator wgen = weather.get_cur_weather_gen();
    if( weather.weather_override != WEATHER_NULL ) {
        return weather.weather_override;
    }
    return wgen.get_weather_conditions( location, t, g->get_seed() );
}

////// Funnels.
weather_sum sum_conditions( const time_point &start, const time_point &end,
                            const tripoint_abs_ms &location )
{
    time_duration tick_size = 0_turns;
    weather_sum data;

    weather_manager &weather = get_weather();
    for( time_point t = start; t < end; t += tick_size ) {
        const time_duration diff = end - t;
        if( diff < 10_turns ) {
            tick_size = 1_turns;
        } else if( diff > 7_days ) {
            tick_size = 1_hours;
        } else {
            tick_size = 1_minutes;
        }

        weather_type_id wtype = current_weather( location, t );
        proc_weather_sum( wtype, data, t, tick_size );
        data.wind_amount += get_local_windpower( weather.windspeed,
                            overmap_buffer.ter( project_to<coords::omt>( location ) ),
                            location,
                            weather.winddirection, false ) * to_turns<int>( tick_size );
    }
    return data;
}

/**
 * Determine what a funnel has filled out of game, using funnelcontainer.bday as a starting point.
 */
void retroactively_fill_from_funnel( item &it, const trap &tr, const time_point &start,
                                     const time_point &end, const tripoint_abs_ms &pos )
{
    if( start > end || !tr.is_funnel() ) {
        return;
    }

    // bday == last fill check
    it.set_birthday( end );
    weather_sum data = sum_conditions( start, end, pos );

    // Technically 0.0 division is OK, but it will be cleaner without it
    if( data.rain_amount > 0 ) {
        const int rain = roll_remainder( 1.0 / tr.funnel_turns_per_charge( data.rain_amount ) );
        it.add_rain_to_container( rain );
        // add_msg_debug( "Retroactively adding %d water from turn %d to %d", rain, startturn, endturn);
    }
}

/**
 * Add charge(s) of rain to given container, possibly contaminating it.
 */
void item::add_rain_to_container( int charges )
{
    if( charges <= 0 ) {
        return;
    }
    item ret( itype_water, calendar::turn );
    const int capa = get_remaining_capacity_for_liquid( ret, true );
    ret.charges = std::min( charges, capa );
    if( contents.can_contain( ret ).success() ) {
        // This is easy. Just add 1 charge of the rain liquid to the container.
        put_in( ret, pocket_type::CONTAINER );
    } else {
        item *found_liq = contents.get_item_with( [&]( const item & liquid ) {
            return liquid.typeId() == itype_water;
        } );
        if( found_liq == nullptr ) {
            debugmsg( "Rainwater failed to add to container" );
            return;
        }
        // The container already has a liquid.
        item &liq = *found_liq;
        int added = std::min( charges, capa );
        if( capa > 0 ) {
            liq.charges += added;
        }
    }
}

double funnel_charges_per_turn( const double surface_area_mm2, const double rain_depth_mm_per_hour )
{
    // 1mm rain on 1m^2 == 1 liter water == 1000ml
    // 1 liter == 4 volume
    // 1 volume == 250ml: containers
    // 1 volume == 200ml: water
    // How many charges of water can we collect in a turn (usually <1.0)?
    if( rain_depth_mm_per_hour == 0.0 ) {
        return 0.0;
    }

    // Calculate once, because that part is expensive
    static const item water( itype_water, calendar::turn_zero );
    // 250ml
    static const double charge_ml = static_cast<double>( to_gram( water.weight() ) ) /
                                    water.charges;

    const double vol_mm3_per_hour = surface_area_mm2 * rain_depth_mm_per_hour;
    const double vol_mm3_per_turn = vol_mm3_per_hour / to_turns<int>( 1_hours );

    const double ml_to_mm3 = 1000;
    const double charges_per_turn = vol_mm3_per_turn / ( charge_ml * ml_to_mm3 );

    return charges_per_turn;
}

double trap::funnel_turns_per_charge( double rain_depth_mm_per_hour ) const
{
    // 1mm rain on 1m^2 == 1 liter water == 1000ml
    // 1 liter == 4 volume
    // 1 volume == 250ml: containers
    // 1 volume == 200ml: water
    // How many turns should it take for us to collect 1 charge of rainwater?
    // "..."
    if( rain_depth_mm_per_hour == 0.0 ) {
        return 0.0;
    }

    const double surface_area_mm2 = M_PI * ( funnel_radius_mm * funnel_radius_mm );
    const double charges_per_turn = funnel_charges_per_turn( surface_area_mm2, rain_depth_mm_per_hour );

    if( charges_per_turn > 0.0 ) {
        return 1.0 / charges_per_turn;
    }

    return 0.0;
}

/**
 * Main routine for filling funnels from weather effects.
 */
static void fill_funnels( int rain_depth_mm_per_hour, const trap &tr )
{
    const double turns_per_charge = tr.funnel_turns_per_charge( rain_depth_mm_per_hour );
    map &here = get_map();
    // Give each funnel on the map a chance to collect the rain.
    const std::vector<tripoint_bub_ms> &funnel_locs = here.trap_locations( tr.loadid );
    for( const tripoint_bub_ms &loc : funnel_locs ) {
        units::volume maxcontains = 0_ml;
        if( one_in( turns_per_charge ) ) {
            // FIXME:
            //add_msg("%d mm/h %d tps %.4f: fill",int(calendar::turn),rain_depth_mm_per_hour,turns_per_charge);
            // This funnel has collected some rain! Put the rain in the largest
            // container here which is either empty or contains some water
            map_stack items = here.i_at( loc );
            auto container = items.end();
            for( auto candidate_container = items.begin(); candidate_container != items.end();
                 ++candidate_container ) {
                if( candidate_container->is_funnel_container( maxcontains ) ) {
                    container = candidate_container;
                }
            }

            if( container != items.end() ) {
                container->add_rain_to_container( 1 );
                container->set_age( 0_turns );
            }
        }
    }
}

/**
 * Fill funnels and makeshift funnels from weather effects.
 * @see fill_funnels
 */
static void fill_water_collectors( int mmPerHour )
{
    for( const trap * const &e : trap::get_funnels() ) {
        fill_funnels( mmPerHour, *e );
    }
}

/**
 * Main routine for wet effects caused by weather.
 * Drenching the player is applied after checks against worn and held items.
 *
 * The warmth of armor is considered when determining how much drench happens per tick.
 *
 * Note that this is not the only place where drenching can happen.
 * For example, moving or swimming into water tiles will also cause drenching.
 * @see fill_water_collectors
 * @see map::decay_fields_and_scent
 * @see player::drench
 */
void wet_character( Character &target, int amount )
{
    if( target.has_flag( json_flag_RAIN_IMMUNE ) ) {
        return;
    }

    item_location weapon = target.get_wielded_item();
    if( amount <= 0 || target.has_trait( trait_FEATHERS ) ||
        ( weapon && weapon->has_flag( json_flag_RAIN_PROTECT ) ) ||
        ( !one_in( 50 ) && target.worn_with_flag( json_flag_RAINPROOF ) ) ) {
        return;
    }
    // Coarse correction to get us back to previously intended soaking rate.
    if( !calendar::once_every( 6_seconds ) ) {
        return;
    }
    const std::map<bodypart_id, int> warmth_bp = target.worn.warmth( target );

    int warmth_delay = 0;

    const auto torso = std::find_if( warmth_bp.begin(),
    warmth_bp.end(), []( const std::pair<bodypart_id, int> &p ) {
        return p.first->has_type( bp_type::torso );
    } );

    if( torso != warmth_bp.end() ) {
        warmth_delay += torso->second * 0.8;
    }

    const auto head = std::find_if( warmth_bp.begin(),
    warmth_bp.end(), []( const std::pair<bodypart_id, int> &p ) {
        return p.first->has_type( bp_type::head );
    } );

    if( head != warmth_bp.end() ) {
        warmth_delay += head->second * 0.2;
    }

    if( rng( 0, 100 - amount + warmth_delay ) > 10 ) {
        // Thick clothing slows down (but doesn't cap) soaking
        return;
    }

    // Start drenching the upper half of the body
    body_part_set drenched_parts = target.get_drenching_body_parts( true, true, false );
    // When the head is 50% saturated begin drenching the legs as well
    if( target.get_part_wetness_percentage( target.get_root_body_part() ) >= 0.5f ) {
        drenched_parts = target.get_drenching_body_parts();
    }

    target.drench( amount, drenched_parts, false );
}

void weather_sound( const translation &sound_message, std::string_view sound_effect )
{
    Character &player_character = get_player_character();
    map &here = get_map();
    if( !player_character.has_effect( effect_sleep ) && !player_character.is_deaf() ) {
        if( here.get_abs_sub().z() >= 0 ) {
            add_msg( sound_message );
            if( !sound_effect.empty() ) {
                sfx::play_variant_sound( "environment", sound_effect, 80, random_direction() );
            }
        } else if( one_in( std::max( roll_remainder( 2.0f * here.get_abs_sub().z() /
                                     player_character.hearing_ability() ), 1 ) ) ) {
            add_msg( sound_message );
            if( !sound_effect.empty() ) {
                sfx::play_variant_sound(
                    "environment", sound_effect,
                    ( 80 * player_character.hearing_ability() ),
                    random_direction() );
            }
        }
    }
}

double precip_mm_per_hour( precip_class const p )
// Precipitation rate expressed as the rainfall equivalent if all
// the precipitation were rain (rather than snow).
{
    return
        p == precip_class::very_light ? 0.5 :
        p == precip_class::light ? 1.5 :
        p == precip_class::heavy ? 3   :
        0;
}

void handle_weather_effects( const weather_type_id &w )
{
    //Possible TODO, make npc/monsters affected
    map &here = get_map();
    Character &target = get_player_character();
    if( w->rains && w->precip != precip_class::none ) {
        fill_water_collectors( precip_mm_per_hour( w->precip ) );
        int wetness = 0;
        time_duration decay_time = 60_turns;
        if( w->precip == precip_class::very_light ) {
            wetness = 5;
            decay_time = 5_turns;
        } else if( w->precip == precip_class::light ) {
            wetness = 30;
            decay_time = 15_turns;
        } else if( w->precip == precip_class::heavy ) {
            decay_time = 45_turns;
            wetness = 60;
        }
        here.decay_fields_and_scent( decay_time );
        // Coarse correction to get us back to previously intended soaking rate.
        // Precipitation is vertical - only roofs/floors block it, not walls.
        // is_roofed() walks upward through all z-levels for a complete check.
        if( calendar::once_every( 6_seconds ) && !here.is_roofed( target.pos_bub() ) ) {
            wet_character( target, wetness );
        }
    }
    glare( w );

    for( Creature &c : g->all_creatures() ) {
        here.maybe_apply_field_effect( w->passive_effect, c );
    }

    get_weather().lightning_active = false;
}

std::string to_string( const weekdays &d )
{
    static const std::array<std::string, 7> weekday_names = {{
            translate_marker( "Sunday" ), translate_marker( "Monday" ),
            translate_marker( "Tuesday" ), translate_marker( "Wednesday" ),
            translate_marker( "Thursday" ), translate_marker( "Friday" ),
            translate_marker( "Saturday" )
        }
    };
    static_assert( static_cast<int>( weekdays::SUNDAY ) == 0,
                   "weekday_names array is out of sync with weekdays enumeration values" );
    return _( weekday_names[ static_cast<int>( d ) ] );
}

static std::string print_time_just_hour( const time_point &p )
{
    const int hour = to_hours<int>( time_past_midnight( p ) );
    int hour_param = hour % 12;
    if( hour_param == 0 ) {
        hour_param = 12;
    }
    return string_format( hour < 12 ? _( "%d AM" ) : _( "%d PM" ), hour_param );
}

// Script from Wikipedia:
// Current time
// The current time is hour/minute Eastern Standard Time
// Local conditions
// At 8 AM in Falls City, it was sunny. The temperature was 60 degrees, the dewpoint 59,
// and the relative humidity 97%. The wind was west at 6 miles (9.7 km) an hour.
// The pressure was 30.00 inches (762 mm) and steady.
// Regional conditions
// Across eastern Nebraska, southwest Iowa, and northwest Missouri, skies ranged from
// sunny to mostly sunny. It was 60 at Beatrice, 59 at Lincoln, 59 at Nebraska City, 57 at Omaha,
// 59 at Red Oak, and 62 at St. Joseph."
// Forecast
// TODAY...MOSTLY SUNNY. HIGHS IN THE LOWER 60S. NORTHEAST WINDS 5 TO 10 MPH WITH GUSTS UP TO 25 MPH.
// TONIGHT...MOSTLY CLEAR. LOWS IN THE UPPER 30S. NORTHEAST WINDS 5 TO 10 MPH.
// MONDAY...MOSTLY SUNNY. HIGHS IN THE LOWER 60S. NORTHEAST WINDS 10 TO 15 MPH.
// MONDAY NIGHT...PARTLY CLOUDY. LOWS AROUND 40. NORTHEAST WINDS 5 TO 10 MPH.

// 0% - No mention of precipitation
// 10% - No mention of precipitation, or isolated/slight chance
// 20% - Isolated/slight chance
// 30% - (Widely) scattered/chance
// 40% or 50% - Scattered/chance
// 60% or 70% - Numerous/likely
// 80%, 90% or 100% - No additional modifiers (i.e. "showers and thunderstorms")
/**
 * Generate textual weather forecast for the specified radio tower.
 */
std::string weather_forecast( const point_abs_sm &abs_sm_pos )
{
    std::string weather_report;
    // Local conditions
    const city_reference cref = overmap_buffer.closest_city( tripoint_abs_sm( abs_sm_pos, 0 ) );
    const std::string city_name = cref ? cref.city->name : std::string( _( "middle of nowhere" ) );
    weather_manager &weather = get_weather();
    // Current time
    weather_report += string_format(
                          //~ %1$s: time of day, %2$s: hour of day, %3$s: city name, %4$s: weather name, %5$s: temperature value
                          _( "The current time is %1$s Eastern Standard Time.  At %2$s in %3$s, it was %4$s.  The temperature was %5$s. " ),
                          to_string_time_of_day( calendar::turn ), print_time_just_hour( calendar::turn ),
                          city_name,
                          weather.weather_id->name, print_temperature( get_weather().temperature )
                      );

    //weather_report += ", the dewpoint ???, and the relative humidity ???.  ";
    //weather_report += "The wind was <direction> at ? mi/km an hour.  ";
    //weather_report += "The pressure was ??? in/mm and steady/rising/falling.";

    // Regional conditions (simulated by choosing a random range containing the current conditions).
    // Adjusted for weather volatility based on how many weather changes are coming up.
    //weather_report += "Across <region>, skies ranged from <cloudiest> to <clearest>.  ";
    // TODO: Add fake reports for nearby cities

    // TODO: weather forecast
    // forecasting periods are divided into 12-hour periods, day (6-18) and night (19-5)
    // Accumulate percentages for each period of various weather statistics, and report that
    // (with fuzz) as the weather chances.
    // int weather_proportions[NUM_WEATHER_TYPES] = {0};
    units::temperature high = 0_K;
    units::temperature low = 1000_K;
    const tripoint_abs_ms abs_ms_pos( project_to<coords::ms>( abs_sm_pos ), 0 );
    w_point weatherPoint = *weather.weather_precise;
    // TODO: wind direction and speed
    const time_point last_hour = calendar::turn - ( calendar::turn - calendar::turn_zero ) %
                                 1_hours;
    for( int d = 0; d < 6; d++ ) {
        weather_type_id forecast = WEATHER_NULL;
        const weather_generator wgen = get_weather().get_cur_weather_gen();
        for( time_point i = last_hour + d * 12_hours; i < last_hour + ( d + 1 ) * 12_hours; i += 1_hours ) {
            w_point w = wgen.get_weather( abs_ms_pos, i, g->get_seed() );
            *weather.weather_precise = w;
            forecast = std::max( forecast, wgen.get_weather_conditions( w ) );
            high = std::max( high, w.temperature );
            low = std::min( low, w.temperature );
        }
        std::string day;
        bool started_at_night;
        const time_point c = last_hour + 12_hours * d;
        if( d == 0 && is_night( c ) ) {
            day = _( "Tonight" );
            started_at_night = true;
        } else {
            day = _( "Today" );
            started_at_night = false;
        }
        if( d > 0 && static_cast<int>( started_at_night ) != d % 2 ) {
            day = string_format( pgettext( "Mon Night", "%s Night" ), to_string( day_of_week( c ) ) );
        } else {
            day = to_string( day_of_week( c ) );
        }
        weather_report += string_format(
                              _( "%s… %s. Highs of %s. Lows of %s. " ),
                              day, forecast->name,
                              print_temperature( high ),
                              print_temperature( low )
                          );
    }
    *weather.weather_precise = weatherPoint;
    return weather_report;
}

/**
 * Print temperature (and convert to Celsius if Celsius display is enabled.)
 */
std::string print_temperature( units::temperature temperature, int decimals )
{
    const auto text = [&]( const double value ) {
        return string_format( "%.*f", decimals, value );
    };

    if( get_option<std::string>( "USE_CELSIUS" ) == "celsius" ) {
        return string_format( pgettext( "temperature in Celsius", "%sC" ),
                              text( units::to_celsius( temperature ) ) );
    } else if( get_option<std::string>( "USE_CELSIUS" ) == "kelvin" ) {
        return string_format( pgettext( "temperature in Kelvin", "%sK" ),
                              text( units::to_kelvin( temperature ) ) );
    } else {
        return string_format( pgettext( "temperature in Fahrenheit", "%sF" ),
                              text( units::to_fahrenheit( temperature ) ) );
    }
}

/**
 * Print relative humidity (no conversions.)
 */
std::string print_humidity( double humidity, int decimals )
{
    const std::string ret = string_format( "%.*f", decimals, humidity );
    return string_format( pgettext( "humidity in percent", "%s%%" ), ret );
}

/**
 * Print pressure (no conversions.)
 */
std::string print_pressure( double pressure, int decimals )
{
    const std::string ret = string_format( "%.*f", decimals, pressure / 10 );
    return string_format( pgettext( "air pressure in kPa", "%s kPa" ), ret );
}

units::temperature_delta get_local_windchill( units::temperature temperature, double humidity,
        double wind_mph )
{
    double windchill_k = 0;

    const double temperature_c = units::to_celsius( temperature );

    if( temperature_c < 10 ) {
        /// Model 1, cold wind chill (only valid for temps below 50F/10C)
        /// Is also used as a standard in North America.

        if( wind_mph < 3 ) {
            // This model fails when wind is less than 3 mph
            return units::from_kelvin_delta( 0 );
        }

        // Temperature is removed at the end, because get_local_windchill is meant to calculate the difference.
        // Source : http://en.wikipedia.org/wiki/Wind_chill#North_American_and_United_Kingdom_wind_chill_index
        double wind_km_per_h = wind_mph * 0.44704 * 3.6;
        windchill_k = 13.12 + 0.6215 * temperature_c - 11.37 * std::pow( wind_km_per_h,
                      0.16 ) + 0.3965 * temperature_c * std::pow( wind_km_per_h, 0.16 ) - temperature_c;
    } else {
        /// Model 2, warm wind chill

        // Source : http://en.wikipedia.org/wiki/Wind_chill#Australian_Apparent_Temperature
        // Convert to meters per second.

        // Cap the vapor pressure term to 50C of extra heat, as this term
        // otherwise grows logistically to an asymptotic value of about 2e7
        // for large values of temperature. This is presumably due to the
        // model being designed for reasonable ambient temperature values,
        // rather than extremely high ones.
        double wind_meters_per_sec = wind_mph * 0.44704;
        windchill_k = 0.33 * std::min<float>( 150.00, humidity / 100.00 * 6.105 *
                                              std::exp( 17.27 * temperature_c / ( 237.70 + temperature_c ) ) ) - 0.70 *
                      wind_meters_per_sec - 4.00;
    }

    return units::from_kelvin_delta( windchill_k );
}

nc_color get_wind_color( double windpower )
{
    nc_color windcolor;
    if( windpower < 3 ) {
        windcolor = c_dark_gray;
    } else if( windpower < 12 ) {
        windcolor = c_light_gray;
    } else if( windpower < 24 ) {
        windcolor = c_blue;
    } else if( windpower < 38 ) {
        windcolor = c_light_blue;
    } else if( windpower < 54 ) {
        windcolor = c_cyan;
    } else if( windpower < 72 ) {
        windcolor = c_light_cyan;
    } else {
        windcolor = c_white;
    }
    return windcolor;
}

std::string get_shortdirstring( int angle )
{
    std::string dirstring;
    int dirangle = angle;
    if( dirangle <= 23 || dirangle > 338 ) {
        dirstring = _( "N" );
    } else if( dirangle <= 68 ) {
        dirstring = _( "NE" );
    } else if( dirangle <= 113 ) {
        dirstring = _( "E" );
    } else if( dirangle <= 158 ) {
        dirstring = _( "SE" );
    } else if( dirangle <= 203 ) {
        dirstring = _( "S" );
    } else if( dirangle <= 248 ) {
        dirstring = _( "SW" );
    } else if( dirangle <= 293 ) {
        dirstring = _( "W" );
    } else {
        dirstring = _( "NW" );
    }
    return dirstring;
}

std::string get_dirstring( int angle )
{
    // Convert angle to cardinal directions
    std::string dirstring;
    int dirangle = angle;
    if( dirangle <= 23 || dirangle > 338 ) {
        dirstring = _( "North" );
    } else if( dirangle <= 68 ) {
        dirstring = _( "North-East" );
    } else if( dirangle <= 113 ) {
        dirstring = _( "East" );
    } else if( dirangle <= 158 ) {
        dirstring = _( "South-East" );
    } else if( dirangle <= 203 ) {
        dirstring = _( "South" );
    } else if( dirangle <= 248 ) {
        dirstring = _( "South-West" );
    } else if( dirangle <= 293 ) {
        dirstring = _( "West" );
    } else {
        dirstring = _( "North-West" );
    }
    return dirstring;
}

std::string get_wind_arrow( int dirangle )
{
    std::string wind_arrow;
    if( dirangle < 0 || dirangle >= 360 ) {
        wind_arrow.clear();
    } else if( dirangle <= 23 || dirangle > 338 ) {
        wind_arrow = "\u21D3";
    } else if( dirangle <= 68 ) {
        wind_arrow = "\u21D9";
    } else if( dirangle <= 113 ) {
        wind_arrow = "\u21D0";
    } else if( dirangle <= 158 ) {
        wind_arrow = "\u21D6";
    } else if( dirangle <= 203 ) {
        wind_arrow = "\u21D1";
    } else if( dirangle <= 248 ) {
        wind_arrow = "\u21D7";
    } else if( dirangle <= 293 ) {
        wind_arrow = "\u21D2";
    } else {
        wind_arrow = "\u21D8";
    }
    return wind_arrow;
}

int get_local_humidity( double humidity, const weather_type_id &weather, bool sheltered )
{
    int tmphumidity = humidity;
    if( sheltered ) {
        // Norm for a house?
        tmphumidity = humidity * ( 100 - humidity ) / 100 + humidity;
    } else if( weather->rains &&
               weather->precip >= precip_class::light ) {
        tmphumidity = 100;
    }

    return tmphumidity;
}

int get_local_windpower( int windpower, const oter_id &omter, const tripoint_abs_ms &location,
                         const int &winddirection, bool sheltered )
{
    /**
    *  A player is sheltered if he is underground, in a car, or indoors.
    **/
    if( sheltered ) {
        return 0;
    }
    rl_vec2d windvec = convert_wind_to_coord( winddirection );
    const tripoint_bub_ms triblocker( get_map().get_bub( location ) + point( windvec.x,
                                      windvec.y ) );
    // Over map terrain may modify the effect of wind.
    if( ( omter->get_type_id() == oter_type_forest ) ||
        ( omter->get_type_id() == oter_type_forest_water ) ) {
        windpower = windpower / 2;
    }
    if( location.z() > 0 ) {
        windpower = windpower + ( location.z() * std::min( 5, windpower ) );
    }
    // An adjacent wall will block wind
    if( is_wind_blocker( triblocker ) ) {
        windpower = windpower / 10;
    }
    return windpower;
}

bool is_wind_blocker( const tripoint_bub_ms &location )
{
    return get_map().has_flag( ter_furn_flag::TFLAG_BLOCK_WIND, location );
}

// Description of Wind Speed - https://en.wikipedia.org/wiki/Beaufort_scale
std::string get_wind_desc( double windpower )
{
    std::string winddesc;
    if( windpower < 1 ) {
        winddesc = _( "Calm" );
    } else if( windpower <= 3 ) {
        winddesc = _( "Light Air" );
    } else if( windpower <= 7 ) {
        winddesc = _( "Light Breeze" );
    } else if( windpower <= 12 ) {
        winddesc = _( "Gentle Breeze" );
    } else if( windpower <= 18 ) {
        winddesc = _( "Moderate Breeze" );
    } else if( windpower <= 24 ) {
        winddesc = _( "Fresh Breeze" );
    } else if( windpower <= 31 ) {
        winddesc = _( "Strong Breeze" );
    } else if( windpower <= 38 ) {
        winddesc = _( "Moderate Gale" );
    } else if( windpower <= 46 ) {
        winddesc = _( "Gale" );
    } else if( windpower <= 54 ) {
        winddesc = _( "Strong Gale" );
    } else if( windpower <= 63 ) {
        winddesc = _( "Whole Gale" );
    } else if( windpower <= 72 ) {
        winddesc = _( "Violent Storm" );
    } else if( windpower > 72 ) {
        // Anything above Whole Gale is very unlikely to happen and has no additional effects.
        winddesc = _( "Hurricane" );
    }
    return winddesc;
}

rl_vec2d convert_wind_to_coord( const int angle )
{
    static const std::array<std::pair<int, rl_vec2d>, 9> outputs = {{
            { 330, rl_vec2d( 0, -1 ) },
            { 301, rl_vec2d( -1, -1 ) },
            { 240, rl_vec2d( -1, 0 ) },
            { 211, rl_vec2d( -1, 1 ) },
            { 150, rl_vec2d( 0, 1 ) },
            { 121, rl_vec2d( 1, 1 ) },
            { 60, rl_vec2d( 1, 0 ) },
            { 31, rl_vec2d( 1, -1 ) },
            { 0, rl_vec2d( 0, -1 ) }
        }
    };
    for( const std::pair<int, rl_vec2d> &val : outputs ) {
        if( angle >= val.first ) {
            return val.second;
        }
    }
    return rl_vec2d( 0, 0 );
}

static units::temperature highest_temp_on_day( time_point &base_date, const tripoint_abs_omt &pos,
        const weather_generator &weather_gen )
{
    units::temperature highest_temp = 0_C;
    // we search a 24 hour period around the base_date, the base_date is exactly in the center
    const time_duration search_radius = 12_hours;
    // how long between each check. The performance on this shouldn't be a problem, but if we want more/less granularity this is a simple lever.
    const time_duration check_interval = 15_minutes;

    // Iterate through the search window, checking temp each check_interval. Highest found value in the entire range is what ends up being returned.
    time_point check_date = base_date - search_radius;
    while( check_date <= base_date + search_radius ) {
        const w_point &w = weather_gen.get_weather( project_to<coords::ms>( pos ), check_date,
                           g->get_seed() );
        const units::temperature checked_temp = w.temperature;
        highest_temp = std::max( highest_temp, checked_temp );
        check_date = check_date + check_interval;
    }

    return highest_temp;
}

static bool has_sunlight_access( const tripoint_bub_ms &pos )
{
    tripoint_bub_ms checked_pnt = pos;
    const map &here = get_map();
    while( checked_pnt.z() < OVERMAP_HEIGHT ) {
        const tripoint_bub_ms pnt_above = {checked_pnt.xy(), checked_pnt.z() + 1 };
        const bool should_check_above = pnt_above.z() < OVERMAP_HEIGHT;
        // If checking above would take us outside of game bounds, just assume that it's all open air up there.
        const bool transparent_roof = should_check_above ?
                                      here.has_flag_ter( "NO_FLOOR", pnt_above ) || here.has_flag_ter( "TRANSPARENT_FLOOR", pnt_above ) :
                                      true;
        if( !here.is_outside( checked_pnt ) && !transparent_roof ) {
            return false;
        }
        checked_pnt = pnt_above;
    }
    return true;
}

bool can_creature_see_sky( const Creature &target )
{
    map &here = get_map();
    const tripoint_bub_ms pos = target.pos_bub( here );
    if( has_sunlight_access( pos ) ) {
        return true;
    }

    std::array<direction, 8> adjacentDir = {
        direction::NORTH, direction::NORTHEAST, direction::EAST,
        direction::SOUTHEAST, direction::SOUTH, direction::SOUTHWEST,
        direction::WEST, direction::NORTHWEST
    };
    for( direction &elem : adjacentDir ) {
        tripoint_rel_ms apos = tripoint_rel_ms( point_rel_ms( displace_XY( elem ) ), 0 );

        // Don't check adjacent sky lights to save CPU cycles.
        if( here.inbounds( pos + apos ) && here.is_outside( pos + apos ) ) {
            return true;
        }
    }

    return false;
}

ret_val<void> warm_enough_to_plant( const tripoint_bub_ms &pos, const itype_id &it )
{
    std::map<time_point, units::temperature> planting_times;

    if( !has_sunlight_access( pos ) ) {
        return ret_val<void>::make_failure( _( "Plants need sunlight to grow!  You can't plant there." ) );
    }

    const ter_str_id &tid = get_map().ter( pos ).id();
    if( tid == ter_t_greenhouse_tilled || tid == ter_t_greenhouse ) {
        return ret_val<void>::make_success();
    }


    const tripoint_abs_ms abs = get_map().get_abs( pos );
    const tripoint_abs_omt checked_omt = project_to<coords::omt>( abs );

    const std::vector<std::pair<flag_id, time_duration>> &growth_stages = it->seed->get_growth_stages();
    // we will iterate a copy of the weather into the future to see if they'll be plantable then as well.
    const weather_generator weather_gen = get_weather().get_cur_weather_gen();
    // initialize the first...
    time_point check_date = calendar::turn;
    planting_times[check_date] = highest_temp_on_day( check_date, checked_omt, weather_gen );
    for( const auto &pair : growth_stages ) {
        // TODO: Replace epoch checks with data from a farmer's almanac
        check_date = check_date + pair.second;
        // The [] operator in std::map inserts an entry if it doesn't already exist.
        planting_times[check_date] = highest_temp_on_day( check_date, checked_omt, weather_gen );
    }
    for( const std::pair<const time_point, units::temperature> &pair : planting_times ) {
        // This absolutely needs to be a time point.
        add_msg_debug( debugmode::DF_MAP,
                       "Checking plant time %s, highest temperature %s…",
                       //NOLINTNEXTLINE(cata-translations-in-debug-messages)
                       to_string( pair.first ), print_temperature( pair.second, 2 ) );
        if( pair.second < it->seed->get_growth_temp() ) {
            add_msg_debug( debugmode::DF_MAP, "Planting failure!  %s needs temperature of %s but found only %s",
                           it->nname( 1 ), print_temperature( it->seed->get_growth_temp(), 2 ),
                           print_temperature( pair.second, 2 ) );
            return ret_val<void>::make_failure(
                       _( "If you plant now, the cold will kill this plant before it can be harvested!" ) );
        }
    }
    return ret_val<void>::make_success();
}

weather_manager::weather_manager()
{
    lightning_active = false;
    weather_override = WEATHER_NULL;
    nextweather = calendar::before_time_starts;
    temperature = 0_K;
    weather_id = WEATHER_CLEAR;
}

const weather_generator &weather_manager::get_cur_weather_gen() const
{
    const overmap &om = g->get_cur_om();
    return om.get_settings().get_settings_weather();
}

void weather_manager::on_game_start()
{
    if( get_option<std::string>( "ETERNAL_WEATHER" ) != "normal" ) {
        weather_override = static_cast<weather_type_id>
                           ( get_option<std::string>( "ETERNAL_WEATHER" ) );
        set_nextweather( calendar::turn );
    } else {
        weather_override = WEATHER_NULL;
        set_nextweather( calendar::turn );
    }
}

void weather_manager::update_weather()
{
    Character &player_character = get_player_character();
    weather_changed = false;
    if( weather_id == WEATHER_NULL || calendar::turn >= nextweather ) {
        w_point &w = *weather_precise;
        const weather_generator &weather_gen = get_cur_weather_gen();
        w = weather_gen.get_weather( player_character.pos_abs(), calendar::turn,
                                     g->get_seed() );
        weather_type_id old_weather = weather_id;
        std::string eternal_weather_option = get_option<std::string>( "ETERNAL_WEATHER" );
        if( eternal_weather_option != "normal" ) {
            weather_id = static_cast<weather_type_id>( eternal_weather_option );
        } else if( weather_override == WEATHER_NULL ) {
            weather_id = weather_gen.get_weather_conditions( w );
        } else {
            weather_id = weather_override;
        }
        weather_changed = weather_id != old_weather;

        sfx::do_ambient();
        temperature = w.temperature;
        winddirection = wind_direction_override ? *wind_direction_override : w.winddirection;
        windspeed = windspeed_override ? *windspeed_override : w.windpower;
        lightning_active = false;
        nextweather = calendar::turn + rng( weather_id->duration_min, weather_id->duration_max );
        map &here = get_map();
        if( uistate.distraction_weather_change &&
            weather_changed && weather_id->dangerous &&
            here.get_abs_sub().z() >= 0 && here.is_outside( player_character.pos_bub() )
            && !player_character.has_activity( ACT_WAIT_WEATHER ) ) {
            g->cancel_activity_or_ignore_query( distraction_type::weather_change,
                                                string_format( _( "The weather changed to %s!" ), weather_id->name ) );
        }

        if( weather_changed ) {
            effect_on_conditions::process_reactivate();
        }
    }
    update_snow_depth();
}

// Maximum time delta to apply in a single catch-up update (1 hour).
// Beyond this, weather has certainly changed and the approximation is too coarse.
static constexpr time_duration max_snow_catchup = 1_hours;
// Snow-water equivalent ratio: 1mm liquid precipitation = 12mm snow depth
static constexpr double snow_water_ratio = 12.0;
// Melt rate in mm snow per degree-C above freezing per hour.
// Derived from degree-day factor ~4 mm SWE/C/day at 12:1 ratio:
// 4/24 * 12 = 2.0.  Real-world range is 1.5-3.0 for open ground.
static constexpr double melt_rate_per_deg_per_hour = 2.0;
// Maximum snow depth in mm
static constexpr double max_snow_depth = 800.0;

// Snow depth is tracked at z=0 only; weather is uniform across z-levels.
static tripoint_abs_omt ground_level_omt( const tripoint_abs_omt &omt )
{
    return tripoint_abs_omt( omt.x(), omt.y(), 0 );
}

void weather_manager::update_snow_depth()
{
    if( !calendar::once_every( 1_minutes ) ) {
        return;
    }

    // Prune dead entries once per hour
    if( calendar::once_every( 1_hours ) ) {
        for( auto it = snow_depth_map.begin(); it != snow_depth_map.end(); ) {
            if( it->second.depth_mm <= 0.001 &&
                calendar::turn - it->second.last_update > 6_hours ) {
                it = snow_depth_map.erase( it );
            } else {
                ++it;
            }
        }
    }

    if( weather_id == WEATHER_NULL ) {
        // No valid weather yet - just keep timestamps current
        for( auto &pair : snow_depth_map ) {
            pair.second.last_update = calendar::turn;
        }
        return;
    }

    // Ensure the player's current OMT is tracked, seeded from nearest neighbor
    const tripoint_abs_omt player_omt = ground_level_omt(
                                            get_player_character().pos_abs_omt() );
    if( snow_depth_map.find( player_omt ) == snow_depth_map.end() ) {
        omt_snow_state seeded;
        seeded.depth_mm = get_snow_depth_mm( player_omt );
        seeded.last_update = calendar::turn;
        snow_depth_map[player_omt] = seeded;
    }

    const bool is_snowing = weather_id->precip != precip_class::none && !weather_id->rains;
    const double accum_rate = is_snowing ?
                              precip_mm_per_hour( weather_id->precip ) * snow_water_ratio : 0.0;
    const bool is_melting = temperature > 0_C;
    const double melt_rate = is_melting ?
                             melt_rate_per_deg_per_hour * units::to_celsius( temperature ) : 0.0;

    for( auto &pair : snow_depth_map ) {
        omt_snow_state &state = pair.second;

        time_duration dt = calendar::turn - state.last_update;
        if( dt > max_snow_catchup ) {
            dt = max_snow_catchup;
        }
        if( dt <= 0_seconds ) {
            state.last_update = calendar::turn;
            continue;
        }

        const double hours = to_seconds<double>( dt ) / 3600.0;

        if( accum_rate > 0 ) {
            state.depth_mm += accum_rate * hours;
        }
        if( is_melting && state.depth_mm > 0 ) {
            state.depth_mm -= melt_rate * hours;
        }

        state.depth_mm = std::clamp( state.depth_mm, 0.0, max_snow_depth );
        state.last_update = calendar::turn;
    }
}

double weather_manager::get_snow_depth_mm( const tripoint_abs_omt &omt_pos ) const
{
    const tripoint_abs_omt ground_pos = ground_level_omt( omt_pos );
    auto it = snow_depth_map.find( ground_pos );
    if( it != snow_depth_map.end() ) {
        return it->second.depth_mm;
    }
    // Seed from nearest neighbor that has data
    double best_depth = 0.0;
    int best_dist = INT_MAX;
    for( const auto &pair : snow_depth_map ) {
        const int dist = square_dist( ground_pos, pair.first );
        if( dist < best_dist ) {
            best_dist = dist;
            best_depth = pair.second.depth_mm;
        }
    }
    return best_depth;
}

void weather_manager::set_nextweather( time_point t )
{
    nextweather = t;
    update_weather();
}

units::temperature weather_manager::get_temperature( const tripoint_bub_ms &location )
{
    if( forced_temperature ) {
        return *forced_temperature;
    }

    const auto &cached = temperature_cache.find( location );
    if( cached != temperature_cache.end() ) {
        return cached->second;
    }

    //underground temperature = average New England temperature = 43F/6C
    units::temperature temp = location.z() < 0 ? units::from_celsius(
                                  get_cur_weather_gen().base_temperature ) : temperature;

    if( !g->new_game && !g->swapping_dimensions ) {
        units::temperature_delta temp_mod;
        temp_mod = get_heat_radiation( location );
        temp_mod += get_convection_temperature( location );
        temp_mod += get_map().get_temperature_mod( location );
        temp_mod += weather_id->temperature_modifier;

        temp += temp_mod;
    }

    temperature_cache.emplace( location, temp );
    return temp;
}

units::temperature weather_manager::get_area_temperature( const tripoint_abs_omt &location ) const
{
    return location.z() < 0 ? units::from_celsius(
               get_weather().get_cur_weather_gen().base_temperature ) : temperature;
}

void weather_manager::clear_temp_cache()
{
    temperature_cache.clear();
}

const weather_manager &get_weather_const()
{
    return const_cast<const weather_manager &>( get_weather() );
}

///@}
