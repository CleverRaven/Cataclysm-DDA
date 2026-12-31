#include <algorithm>
#include <imgui/imgui.h>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "activity_actor_definitions.h"
#include "body_status_ui.h"
#include "bodypart.h"
#include "calendar.h"
#include "cata_imgui.h"
#include "catacharset.h"
#include "character.h"
#include "character_attire.h"
#include "color.h"
#include "coordinates.h"
#include "debug.h"
#include "display.h"
#include "effect.h"
#include "enum_conversions.h"
#include "flag.h"
#include "game.h"
#include "game_constants.h"
#include "item.h"
#include "item_location.h"
#include "math_parser_diag_value.h"
#include "output.h"
#include "proficiency.h"
#include "requirements.h"
#include "skill.h"
#include "string_formatter.h"
#include "translation.h"
#include "translations.h"
#include "type_id.h"
#include "uilist.h"
#include "units.h"
#include "units_utility.h"
#include "weighted_list.h"
#include "wound.h"

static const efftype_id effect_bite( "bite" );
static const efftype_id effect_bleed( "bleed" );
static const efftype_id effect_infected( "infected" );
static const efftype_id effect_mending( "mending" );

static const json_character_flag json_flag_BIONIC_LIMB( "BIONIC_LIMB" );
static const json_character_flag json_flag_PAIN_IMMUNE( "PAIN_IMMUNE" );

static const trait_id trait_DEBUG_HS( "DEBUG_HS" );
static const trait_id trait_SUNLIGHT_DEPENDENT( "SUNLIGHT_DEPENDENT" );

class temp_crafting_inventory;

static std::string coloured_stat_display( int statCur, int statMax )
{
    nc_color cstatus;
    if( statCur <= 0 ) {
        cstatus = c_dark_gray;
    } else if( statCur < statMax / 2 ) {
        cstatus = c_red;
    } else if( statCur < statMax ) {
        cstatus = c_light_red;
    } else if( statCur == statMax ) {
        cstatus = c_white;
    } else if( statCur < statMax * 1.5 ) {
        cstatus = c_light_green;
    } else {
        cstatus = c_green;
    }
    std::string cur = colorize( string_format( _( "%2d" ), statCur ), cstatus );
    return string_format( _( "%s (%d)" ), cur, statMax );
}

std::string medical_ui::get_limb_effects( const Character &you, const bodypart_id &part )
{
    std::string description;

    const int bleed_intensity = you.get_effect_int( effect_bleed, part );
    const bool bleeding = bleed_intensity > 0;
    const bool bitten = you.has_effect( effect_bite, part );
    const bool infected = you.has_effect( effect_infected, part );

    // BLEEDING block
    if( bleeding ) {
        const effect bleed_effect = you.get_effect( effect_bleed, part );
        const nc_color bleeding_color = colorize_bleeding_intensity( bleed_intensity );
        description += string_format( "[ %s ] - %s\n",
                                      colorize( bleed_effect.get_speed_name(), bleeding_color ),
                                      string_format( bleed_effect.disp_short_desc(), body_part_name( part ) ) );
    }

    // BITTEN block
    if( bitten ) {
        const effect bite_effect = you.get_effect( effect_bite, part );
        description += string_format( "[ %s ] - %s\n",
                                      colorize( bite_effect.get_speed_name(), c_yellow ),
                                      string_format( bite_effect.disp_short_desc(), body_part_name( part ) ) );
    }

    // INFECTED block
    if( infected ) {
        const effect infected_effect = you.get_effect( effect_infected, part );
        description += string_format( "[ %s ] - %s\n",
                                      colorize( infected_effect.get_speed_name(), c_pink ),
                                      string_format( infected_effect.disp_short_desc(), body_part_name( part ) ) );
    }

    // rest of effects
    for( const effect &eff : you.get_effects_from_bp( part ) ) {
        if( eff.get_id() != effect_bleed &&
            eff.get_id() != effect_bite &&
            eff.get_id() != effect_infected ) {
            description += string_format( "[ %s ] - %s\n", colorize( eff.get_speed_name(), c_bold ),
                                          string_format( eff.disp_short_desc(), body_part_name( part ) ) );
        }
    }

    return description.empty() ? _( "None" ) : description;
}

std::string medical_ui::get_limb_wounds( const Character &you, const bodypart_id &part )
{

    std::string detail_str;
    const bodypart *bp = you.get_part( part );

    // for existing wounds
    std::vector<wound> wds = bp->get_wounds();

    std::sort( wds.begin(), wds.end(), []( wound & wd_a, wound & wd_b ) {
        // todo: sort by wound categories as well, later, when they will be added
        return wd_a.type->severity > wd_b.type->severity;
    } );

    if( !wds.empty() ) {
        detail_str += _( "Current wounds" );
        detail_str += ":\n";
        for( const wound &wd : wds ) {

            nc_color severity_color;
            switch( wd.type->severity ) {
                case wound_severity::MINOR:
                    severity_color = c_cyan;
                    break;
                case wound_severity::MAJOR:
                    severity_color = c_light_red;
                    break;
                case wound_severity::CRITICAL:
                    severity_color = c_red;
                    break;
                default:
                    severity_color = c_cyan;
            }

            detail_str +=
                string_format( "%s - %s\n", colorize( wd.type->get_name(), severity_color ),
                               wd.type->get_description() );

            std::set<wound_timer_flag_id> shown_flags;
            for( const prog_timer_instance &t : wd.progress_timer ) {
                for( const wound_timer_flag_id &fl : t.second.get()->provides_flags ) {
                    // guard against flags that are not defined in json
                    // and, therefore, do not have info
                    if( shown_flags.insert( fl ).second && fl.is_valid() && !fl->info().empty() ) {
                        detail_str += string_format( " - %s\n", fl->info() );
                    }
                }
            }
        }
    }

    return detail_str.empty() ? _( "None" ) : detail_str;
}

void medical_ui::print_debug_wound_info( const Character &you, const bodypart_id &part )
{
    const bodypart *bp = you.get_part( part );

    if( !bp->get_wounds().empty() ) {

        ImGui::BeginTable( "Debug wound info", 8,
                           ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Borders | ImGuiTableFlags_HighlightHoveredColumn |
                           ImGuiTableFlags_Hideable );
        ImGui::TableSetupColumn( "id" );
        ImGui::TableSetupColumn( "heal time" );
        ImGui::TableSetupColumn( "heal progr" );
        ImGui::TableSetupColumn( "heal %" );
        ImGui::TableSetupColumn( "heal spd mult" );
        ImGui::TableSetupColumn( "pain" );
        ImGui::TableSetupColumn( "damage" );
        ImGui::TableSetupColumn( "misc" );
        ImGui::TableHeadersRow();
        ImGui::TableNextColumn();

        for( const wound &wd : bp->get_wounds() ) {

            // id
            cataimgui::draw_colored_text( wd.type.str() );
            ImGui::TableNextColumn();
            // healing_time
            cataimgui::draw_colored_text( to_string( wd.get_healing_time(), true ) );
            ImGui::TableNextColumn();
            // healing progress
            cataimgui::draw_colored_text( to_string( time_duration::from_seconds(
                                              wd.get_healing_progress() ), true ) );
            ImGui::TableNextColumn();
            // healing percentage
            cataimgui::draw_colored_text( string_format( "%.3f%%", wd.healing_percentage() ) );
            ImGui::TableNextColumn();
            // healing speed multiplier
            cataimgui::draw_colored_text( string_format( "%.3fx", wd.get_wound_healing_modifier( &you ) ) );
            ImGui::TableNextColumn();
            // pain
            cataimgui::draw_colored_text( string_format( "%d (raw %.1f)", wd.get_pain( &you ),
                                          wd.get_pain_raw() ) );
            ImGui::TableNextColumn();
            // damage
            cataimgui::draw_colored_text( string_format( "%.1f (raw %.1f)", wd.get_hp_damage(),
                                          wd.hp_damage ) );
            ImGui::TableNextColumn();
            // mics
            cataimgui::draw_colored_text( "[hover]" );
            if( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) ) {
                std::string tooltip;

                if( !wd.progress_timer.empty() ) {
                    tooltip += "progresses:\n";
                    for( const prog_timer_instance &wpt_pair : wd.progress_timer ) {
                        const wound_progress_timer &wpt = wpt_pair.second;
                        tooltip += string_format( "%s: %s/%s (%.2f%%)\n", wpt.id,
                                                  to_string( time_duration::from_seconds( wpt.progress ), true ),
                                                  to_string( wpt.duration, true ),
                                                  wpt.progress / to_seconds<float>( wpt.duration ) * 100.f );
                    }
                    tooltip += "-----\n";
                }

                if( !wd.type->get_limb_scores().empty() ) {
                    tooltip += "limb scores applied:\n";
                    for( const wound_limb_score &s : wd.type->get_limb_scores() ) {
                        const auto [cur_val, cur_mod] = wd.get_limb_score_penalty( s.score );
                        tooltip += string_format( "%s: %s%s\n", s.score.str(),
                                                  cur_val != 0.f ? string_format( "%.2f", cur_val ) : "",
                                                  cur_mod != 0.f ? string_format( "%.2f", cur_mod ) : "" );

                    }
                    tooltip += "-----\n";
                }


                if( !wd.type->get_modify_values().empty() ) {
                    tooltip += "mod_values:\n";
                    for( const wound_mod_values &mv : wd.type->get_modify_values() ) {
                        tooltip += string_format( "%s%s, %d every %s\n",
                                                  io::enum_to_string( mv.type ),
                                                  mv.vitamin.has_value() ? string_format( " (%s)", mv.vitamin->str() ) : "",
                                                  mv.amount,
                                                  to_string( mv.rate ) );
                    }
                    tooltip += "-----\n";
                }

                if( !wd.type->armor_penalty.empty() ) {
                    tooltip += "armor penalty applied:\n";
                    for( const std::pair<const damage_type_id, float> &res : wd.type->armor_penalty ) {
                        tooltip += string_format( "%s: %.0f\n", res.first.str(), wd.get_armor_penalty( res.first ) );
                    }
                    tooltip += "-----\n";
                }

                ImGui::SetTooltip( "%s", tooltip.c_str() );
            }

            ImGui::TableNextColumn();
        }
        ImGui::EndTable();

        ImGui::Separator();
    }

    if( !bp->get_id()->potential_wounds.empty() ) {

        ImGui::BeginTable( "Possible wounds", 4,
                           ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_Borders | ImGuiTableFlags_HighlightHoveredColumn |
                           ImGuiTableFlags_Hideable );
        ImGui::TableSetupColumn( "id" );
        ImGui::TableSetupColumn( "weight" );
        ImGui::TableSetupColumn( "damage type" );
        ImGui::TableSetupColumn( "damage amt" );
        ImGui::TableHeadersRow();
        ImGui::TableNextColumn();

        for( const std::pair<bp_wounds, int> &wd : bp->get_id()->potential_wounds ) {
            std::string damage_types;

            // id
            cataimgui::draw_colored_text( wd.first.id.str() );
            ImGui::TableNextColumn();
            // weight
            cataimgui::draw_colored_text( std::to_string( wd.second ) );
            ImGui::TableNextColumn();
            // damage type
            cataimgui::draw_colored_text( enumerate_as_string( wd.first.damage_type, [](
            const damage_type_id & dt ) {
                return dt.str();
            },
            enumeration_conjunction::none ) );
            ImGui::TableNextColumn();
            // damage amt
            cataimgui::draw_colored_text(
                string_format( "%d - %d", wd.first.damage_required.first, wd.first.damage_required.second ) );
            ImGui::TableNextColumn();
        }
        ImGui::EndTable();
    }
}

std::string medical_ui::get_limb_scores_and_modifiers( const Character &you,
        const bodypart_id &part )
{
    const bodypart *bp = you.get_part( part );
    std::string detail_str;
    for( const limb_score &sc : limb_score::get_all() ) {
        if( !part->has_limb_score( sc.getId() ) ) {
            continue;
        }

        float injury_score = bp->get_limb_score( you, sc.getId() );
        float max_score = part->get_limb_score( sc.getId() );

        if( !debug_mode ) {
            std::pair<std::string, nc_color> score_c;
            if( injury_score < max_score * 0.4f ) {
                score_c.first = _( "Crippled" );
                score_c.second = c_red;
            } else if( injury_score < max_score * 0.6f ) {
                score_c.first = _( "Impaired" );
                score_c.second = c_light_red;
            } else if( injury_score < max_score * 0.75f ) {
                score_c.first = _( "Weakened" );
                score_c.second = c_yellow;
            } else if( injury_score < max_score * 0.9f ) {
                score_c.first = _( "Weakened" );
                score_c.second = c_dark_gray;
            } else {
                score_c.first = _( "OK" );
                score_c.second = c_dark_gray;
            }
            detail_str += string_format( _( "%s: %s\n" ), sc.name().translated(), colorize( score_c.first,
                                         score_c.second ) );
        } else {
            detail_str += string_format( _( "%s: %.2f/%.2f\n" ), sc.getId().str(), injury_score, max_score );
        }
    }

    return detail_str;
}

static std::string hp_feeling( const float cur_hp_pcnt )
{
    if( cur_hp_pcnt < 0.125f ) {
        return colorize( _( "Very Bad" ), c_red );
    } else if( cur_hp_pcnt < 0.375f ) {
        return colorize( _( "Bad" ), c_light_red );
    } else if( cur_hp_pcnt < 0.625f ) {
        return colorize( _( "So-so" ), c_yellow );
    } else if( cur_hp_pcnt < 0.875f ) {
        return colorize( _( "Okay" ), c_light_green );
    } else {
        return colorize( _( "Good" ), c_green );
    }
}

static nc_color colorize_bleeding_wound( const wound_severity severity )
{
    switch( severity ) {
        case wound_severity::MINOR:
            return c_white;
        case wound_severity::MAJOR:
            return c_light_red;
        case wound_severity::CRITICAL:
            return c_red;
        case wound_severity::LAST:
            return c_unset;
    }
    return c_unset;
}

std::string medical_ui::get_modified_limb_name( const Character &you,
        const bodypart_id &part )
{
    std::string header; // Bodypart Title
    std::string hp_str; // Bodypart HP, later merged into the header
    std::string detail; // additional info, like [ BLEEDING ]

    const int bleed_intensity = you.get_effect_int( effect_bleed, part );
    const bool bleeding = bleed_intensity > 0;
    const bool bleeding_wound = you.has_bleeding_wound( part );
    const bool bitten = you.has_effect( effect_bite, part );
    const bool infected = you.has_effect( effect_infected, part );
    const bool wounded = you.has_wounds( part );
    const bool has_tourniquet = you.has_tourniquet_applied( part );
    const bool no_feeling = you.has_flag( json_flag_PAIN_IMMUNE );
    const int maximal_hp = you.get_part_hp_max( part );
    const int current_hp = you.get_part_hp_cur( part );
    const bool limb_is_broken = you.is_limb_broken( part );
    const bool limb_is_mending = you.worn_with_flag( flag_SPLINT, part );

    if( limb_is_mending ) {
        detail += string_format( _( "[ %s ]" ), colorize( _( "SPLINTED" ), c_yellow ) );
        if( no_feeling ) {
            hp_str = colorize( "==%==", c_blue );
        } else {
            const effect &eff = you.get_effect( effect_mending, part );
            const int mend_perc = eff.is_null() ? 0.0 : 100 * eff.get_duration() / eff.get_max_duration();

            const int num = mend_perc / 20;
            hp_str = colorize( std::string( num, '#' ) + std::string( 5 - num, '=' ), c_blue );
        }
    } else if( limb_is_broken ) {
        detail += string_format( _( "[ %s ]" ), colorize( _( "BROKEN" ), c_red ) );
        hp_str = "==%==";
    } else if( no_feeling ) {
        const float cur_hp_pcnt = current_hp / static_cast<float>( maximal_hp );
        hp_str = hp_feeling( cur_hp_pcnt );
    } else {
        std::pair<std::string, nc_color> h_bar = get_hp_bar( current_hp, maximal_hp, false );
        hp_str = colorize( h_bar.first, h_bar.second ) +
                 colorize( std::string( 5 - utf8_width( h_bar.first ), '.' ), c_white );
    }
    const std::string bp_name = uppercase_first_letter( body_part_name( part, 1 ) );
    header += colorize( bp_name,
                        display::limb_color( you,
                                part, true, true, true ) ) + " " + hp_str;

    if( bleeding ) {
        const nc_color bleeding_color = colorize_bleeding_intensity( bleed_intensity );
        detail += string_format( _( "[ %s ]" ), colorize( _( "BLEEDING" ), bleeding_color ) );
    } else if( bleeding_wound ) {
        detail += string_format( _( "[ %s ]" ), colorize( _( "BLEEDING" ),
                                 colorize_bleeding_wound( you.get_bleeding_wound_severity( part ).value() ) ) );
    } else if( wounded ) {
        detail += string_format( _( "[ %s ]" ), colorize( _( "WOUNDED" ),
                                 you.has_fixable_wounds( part ) ? c_light_blue : c_cyan ) );
    }

    if( bitten ) {
        detail += string_format( _( "[ %s ]" ), colorize( _( "BITTEN" ), c_yellow ) );
    }

    if( infected ) {
        detail += string_format( _( "[ %s ]" ), colorize( _( "SEPTIC" ), c_pink ) );
    }

    if( has_tourniquet ) {
        detail += string_format( _( "[ %s ]" ), colorize( _( "TOURNIQUET" ), c_yellow ) );
    }

    return string_format( "%s %s", header, detail );

}

static std::string draw_speed_summary( const Character &you )
{
    std::string desc;

    const int runcost = you.run_cost( 100 );
    const int newmoves = you.get_speed();

    const std::string runcost_colored = colorize( string_format( _( "%d" ), runcost ),
                                        ( runcost <= 100 ? c_green : c_red ) );
    desc += string_format( _( "Base Move Cost: %s" ), runcost_colored );
    desc += "\n";

    const std::string speed_colored = colorize( string_format( _( "%d" ), newmoves ),
                                      ( newmoves >= 100 ? c_green : c_red ) );
    desc += string_format( _( "Current Speed: %s" ), speed_colored );
    desc += "\n";

    const int speed_modifier = you.get_enchantment_speed_bonus();

    std::string pge_str;
    if( speed_modifier != 0 ) {
        pge_str = pgettext( "speed bonus", "Bio/Mut/Effects" );
        desc += colorize( string_format( _( "%s: -%2d%%\n" ), pge_str, speed_modifier ),
                          c_green );
    }

    int pen = 0;
    // guard against division by zero
    units::mass current_capacity = std::max( 1_gram, you.weight_capacity() );
    if( you.weight_carried() > current_capacity ) {
        pen = 25 * ( you.weight_carried() - current_capacity ) / current_capacity;
        pge_str = pgettext( "speed penalty", "Overburdened" );
        desc += colorize( string_format( _( "%s: -%2d%%" ), pge_str, pen ), c_red );
        desc += "\n";
    }

    pen = you.ppen_spd;
    if( pen >= 1 ) {
        pge_str = pgettext( "speed penalty", "Pain" );
        desc += colorize( string_format( _( "%s: -%2d%%" ), pge_str, pen ), c_red );
        desc += "\n";
    }
    if( you.get_thirst() > 40 ) {
        pen = std::abs( Character::thirst_speed_penalty( you.get_thirst() ) );
        pge_str = pgettext( "speed penalty", "Thirst" );
        desc += colorize( string_format( _( "%s: -%2d%%" ), pge_str, pen ), c_red );
        desc += "\n";
    }
    if( you.kcal_speed_penalty() < 0 ) {
        pen = std::abs( you.kcal_speed_penalty() );
        pge_str = pgettext( "speed penalty", you.get_bmi() < character_weight_category::underweight ?
                            "Starving" : "Underfed" );
        desc += colorize( string_format( _( "%s: -%2d%%" ), pge_str, pen ), c_red );
        desc += "\n";
    }
    if( you.has_trait( trait_SUNLIGHT_DEPENDENT ) && !g->is_in_sunlight( you.pos_bub() ) ) {
        pen = ( g->light_level( you.posz() ) >= 12 ? 5 : 10 );
        pge_str = pgettext( "speed penalty", "Out of Sunlight" );
        desc += colorize( string_format( _( "%s: -%2d%%" ), pge_str, pen ), c_red );
        desc += "\n";
    }

    int speed_effects = 0;
    for( const effect &elem : you.get_effects() ) {
        bool reduced = you.resists_effect( elem );
        int move_adjust = elem.get_mod( "SPEED", reduced );
        if( move_adjust != 0 ) {
            speed_effects += move_adjust;
        }
    }

    if( speed_effects > 0 ) {
        nc_color col = speed_effects > 0 ? c_green : c_red;
        desc += colorize( string_format( _( "Effects: %s%d%%" ), ( speed_effects > 0 ? "+" : "-" ),
                                         std::abs( speed_effects ) ), col );
    }

    return desc;
}

static std::string draw_stats_summary( const Character &you )
{

    std::string desc;

    std::string strength_str = coloured_stat_display( you.get_str(), you.get_str_base() );
    desc += string_format( _( "Strength: %s" ), strength_str );
    desc += "\n";

    std::string dexterity_str = coloured_stat_display( you.get_dex(), you.get_dex_base() );
    desc += string_format( _( "Dexterity: %s" ), dexterity_str );
    desc += "\n";

    std::string intelligence_str = coloured_stat_display( you.get_int(), you.get_int_base() );
    desc += string_format( _( "Intelligence: %s" ), intelligence_str );
    desc += "\n";

    std::string perception_str = coloured_stat_display( you.get_per(), you.get_per_base() );
    desc += string_format( _( "Perception: %s" ), perception_str );

    return desc;
}
/*
void medical_ui::draw_limbs_list( const std::vector<bodypart_id> &bodyparts )
{
    if( ImGui::BeginListBox( "##LISTBOX", ImGui::GetContentRegionAvail() ) ) {

        for( size_t i = 0; i < bodyparts.size(); i++ ) {
            const bodypart_id &part = bodyparts[i];
            const bool is_selected = bp == part;
            ImGui::PushID( i );

            if( ImGui::Selectable( "", is_selected ) ) {
                // if true, the option was selected, so set bp to what was selected
                bp = part;
            }

            if( is_selected ) {
                ImGui::SetScrollHereY();
                ImGui::SetItemDefaultFocus();
            }
            ImGui::SameLine();
            cataimgui::draw_colored_text( get_modified_limb_name( part ), ImGui::GetContentRegionAvail().x );

            ImGui::PopID();
        }
        ImGui::EndListBox();
    }
}
*/
void medical_ui::summary_tab( const Character &you )
{
    const float col_width = ImGui::GetContentRegionAvail().x;

    cataimgui::draw_colored_text( draw_speed_summary( you ), col_width );

    ImGui::Separator();

    cataimgui::draw_colored_text( draw_stats_summary( you ), col_width );

    const diag_value *last_weighting_time = you.maybe_get_value( "last_weighting_time" );
    if( last_weighting_time != nullptr ) {
        const std::string last_weighting_weight = string_format( "%.0f %s",
                convert_weight( units::from_kilogram( you.get_value( "last_weighting_weight_kg" ).dbl() ) ),
                weight_units() );
        const std::string last_weighted_time = string_format( _( "last weighed %s ago." ),
                                               to_string_approx( calendar::turn - time_point( last_weighting_time->dbl() ) ) );
        const std::string weight_desc = string_format(
                                            "%s: %s (%s)",
                                            _( "Weight" ),
                                            colorize( last_weighting_weight, c_yellow ),
                                            colorize( last_weighted_time, c_dark_gray ) );
        cataimgui::draw_colored_text( weight_desc, col_width );
    } else {
        cataimgui::draw_colored_text( _( "You do not remember the last time you weighed yourself." ),
                                      c_dark_gray, col_width );
    }

    if( debug_mode ) {
        ImGui::NewLine();
        ImGui::Separator();
        cataimgui::draw_colored_text( "Debug:", c_red );
        std::string txt;
        txt += string_format( "bodyweight: %.2f kg\n", units::to_kilogram( you.bodyweight() ) );
        const units::mass wornWeight = you.worn.weight();
        txt += string_format( "worn: %.2f kg\n", units::to_kilogram( wornWeight ) );

        const item_location &wield = you.get_wielded_item();
        if( wield ) {
            txt += string_format( "wielded: %.2f kg\n", units::to_kilogram( wield->weight() ) );
        }
        txt += string_format( "bionic: %.2f kg\n", units::to_kilogram( you.bionics_weight() ) );

        cataimgui::draw_colored_text( txt, col_width );
    }

}

void medical_ui::draw_limbs_details( const Character &you, const bodypart_id &bp )
{
    ImGui::BeginChild( "##Limb_Info" );

    cataimgui::scroll s = cataimgui::scroll::none;
    cataimgui::set_scroll( s );

    const int table_width = ImGui::GetContentRegionAvail().x;

    ImGui::SeparatorText( _( "Limb Effects:" ) );
    const std::string limb_effects = get_limb_effects( you, bp );
    if( !limb_effects.empty() ) {
        cataimgui::draw_colored_text( limb_effects, c_unset, table_width );
        ImGui::Separator();
    }

    ImGui::SeparatorText( _( "Limb Wounds:" ) );
    const std::string limb_wounds = get_limb_wounds( you, bp );
    if( !limb_wounds.empty() ) {
        cataimgui::draw_colored_text( limb_wounds, c_unset, table_width );
        ImGui::Separator();
    }

    if( debug_mode ) {
        print_debug_wound_info( you, bp );
    }

    ImGui::SeparatorText( _( "Limb Scores/Modifiers:" ) );
    const std::string limb_scores = get_limb_scores_and_modifiers( you, bp );
    if( !limb_scores.empty() ) {
        cataimgui::draw_colored_text( limb_scores, c_unset, table_width );
    }

    ImGui::EndChild();
}

namespace
{
struct healing_option {
    wound_type_id wd;
    wound_fix_id fix;
    bool doable;
    time_duration time_to_apply;
    unsigned int amount = 1;
};
} // namespace

static bool optional_debug_modify_wounds( const Character &you, bodypart &bp )
{
    if( debug_mode || you.has_trait( trait_DEBUG_HS ) ) {
        if( query_yn( "Open debug insertion and removing wounds?" ) ) {
            uilist menu;
            do {
                menu.reset();
                menu.text = "Toggle which wound?";
                std::vector<std::pair<wound_type_id, bool>> opts;
                for( const auto& [wound, weight] : bp.get_id()->potential_wounds ) {
                    opts.emplace_back( wound.id, bp.has_wound( wound.id ) );
                    menu.addentry( -1, true, -1, string_format( opts.back().second ? "Treat: %s" : "Set: %s",
                                   wound.id.str() ) );
                }
                if( opts.empty() ) {
                    popup( string_format( "The %s doesn't have any wounds to toggle.", bp.get_id()->name ) );
                    return false;
                }
                menu.query();
                if( menu.ret >= 0 ) {
                    if( opts[menu.ret].second ) {
                        bp.remove_wound( opts[menu.ret].first );
                    } else {
                        int hp_damage = 10;
                        query_int( hp_damage, true,  "set hp damage amount:" );
                        bp.add_wound( opts[menu.ret].first, you, hp_damage );
                    }
                }
            } while( menu.ret >= 0 );
            return false;
        }
    }
    return true;
}

bool wound_fix::timer_allows_fix( const wound &wd ) const
{
    for( const wound_type_progress_timer_id &wtpt_id_fix : timers_added ) {
        const wound_type_progress_timer *wtpt_fix = get_progress_timer( wtpt_id_fix );
        // timers without provides_flags have no conflicts, so go ahead
        if( wtpt_fix == nullptr || wtpt_fix->provides_flags.empty() ) {
            continue;
        }
        // block if an existing timer already provides all provides_flags the fix in question would provide
        // e.g. CLEANED blocks CLEANED, and CLEANED+BANDAGED blocks CLEANED, but CLEANED does not block CLEANED+BANDAGED
        // also allow during grace period
        for( const prog_timer_instance &wpt_pair : wd.progress_timer ) {
            const wound_progress_timer &wpt = wpt_pair.second;
            const wound_type_progress_timer *existing_type = wpt.get();
            if( existing_type == nullptr ) {
                continue;
            }
            const std::set<flag_id> &current = existing_type->provides_flags;
            if( std::includes( current.begin(), current.end(), wtpt_fix->provides_flags.begin(),
                               wtpt_fix->provides_flags.end() ) && ( wtpt_fix->grace_period == 0_seconds ||
                                       wpt.duration - time_duration::from_seconds( wpt.progress ) > wtpt_fix->grace_period ) ) {
                return false;
            }
        }
    }
    return true;
}

std::pair<bool, float> wound_fix::doable_by( const Character &c, const wound &wd ) const
{
    float time_save = 1.0f;

    if( !timer_allows_fix( wd ) ) {
        return {false, 1.0f};
    }

    for( const wound_skill &sk : skills ) {
        const int current_skill = static_cast<int>( c.get_greater_skill_or_knowledge_level( sk.skill ) );
        const bool skill_is_sufficient = current_skill >= sk.level;
        if( sk.is_mandatory && !skill_is_sufficient ) {
            return {false, 1.0f};
        }

        if( skill_is_sufficient ) {
            time_save *= sk.time_save;
        }
    }

    for( const wound_proficiency &w_prof : proficiencies ) {
        const bool has_prof = c.has_proficiency( w_prof.prof );

        if( w_prof.is_mandatory && !has_prof ) {
            return {false, 1.0f};
        }

        if( has_prof ) {
            time_save *= w_prof.time_save;
        }
    }

    // Calling crafting_inventory a lot (e.g. if iterating over wounds and calling this
    // Doesn't seem cheap...
    bool doable = get_requirements().can_make_with_inventory( &c, c.crafting_inventory(),
                  is_crafting_component );
    return {doable, time_save};
}

bool Character::pick_wound_fix( const bodypart_id &bp_id )
{
    bodypart *bp = get_part( bp_id );

    if( !optional_debug_modify_wounds( *this, *bp ) ) {
        return false;
    }

    std::vector<healing_option> healing_options;
    const temp_crafting_inventory &inv = crafting_inventory();

    for( const wound &wd : bp->get_wounds() ) {
        for( const wound_fix_id &fix_id : wd.type->fixes ) {
            healing_option opt{wd.type, fix_id, true, fix_id->time};
            std::pair<bool, float> doable = fix_id->doable_by( *this, wd );
            opt.doable = doable.first;
            opt.time_to_apply *= doable.second;

            // check if equal healing option already exists in vector
            std::vector<healing_option>::iterator it = std::find_if( healing_options.begin(),
            healing_options.end(), [opt]( const healing_option & stored_opt ) {
                return stored_opt.fix == opt.fix && stored_opt.doable == opt.doable;
            } );
            if( it != healing_options.end() ) {
                if( it->fix->get_requirements().can_make_with_inventory( this, inv,
                        is_crafting_component, it->amount + opt.amount ) ) {
                    // if still can craft after increasing the amount, we can safely increase the amount
                    it->amount += opt.amount;
                    it->time_to_apply += opt.time_to_apply;
                    continue;
                }

                // check if there are other instances that cannot be crafted
                opt.doable = false;
                std::vector<healing_option>::iterator it_bad = std::find_if( healing_options.begin(),
                healing_options.end(), [opt]( const healing_option & stored_opt ) {
                    return stored_opt.fix == opt.fix && stored_opt.doable == opt.doable;
                } );

                if( it_bad != healing_options.end() ) {
                    // if there are, increase said inaccessible options
                    it_bad->amount += opt.amount;
                    it_bad->time_to_apply += opt.time_to_apply;
                    continue;
                }
                // if not, emplace
                healing_options.emplace_back( opt );
                continue;
            }
            // emplace first of it's kind
            healing_options.emplace_back( opt );
        }
    }

    if( healing_options.empty() ) {
        if( bp->get_wounds().empty() ) {
            if( bp_id->has_flag( json_flag_BIONIC_LIMB ) ) {
                // should be popup, but popup() crashes this message, for some reason
                popup( string_format( _( "The %s doesn't have any damage to repair." ), body_part_name( bp_id ) ) );
                return false;
            } else {
                popup( string_format( _( "The %s doesn't have any wounds to treat." ), body_part_name( bp_id ) ) );
                return false;
            }
        } else {
            if( bp_id->has_flag( json_flag_BIONIC_LIMB ) ) {
                popup( string_format( _( "The %s damage cannot be repaired." ), body_part_name( bp_id ) ) );
                return false;
            } else {
                popup( string_format( _( "The %s wounds cannot be treated." ), body_part_name( bp_id ) ) );
                return false;
            }
        }
    }

    uilist menu;
    menu.title = _( "Treat which wound?" );
    menu.desc_enabled = true;
    menu.hilight_disabled = true;

    constexpr int fold_width = 80;

    for( healing_option &opt : healing_options ) {

        const wound_fix &fix = *opt.fix;
        const requirement_data &reqs = fix.get_requirements();
        const nc_color col = opt.doable ? c_white : c_light_gray;

        const std::vector<std::string> tools = reqs.get_folded_tools_list( this, fold_width, col, inv,
                                               opt.amount );
        const std::vector<std::string> comps = reqs.get_folded_components_list( this, fold_width, col, inv,
                                               is_crafting_component, opt.amount );

        const std::string name = string_format( "%s (x%d)", fix.get_name(), opt.amount );

        std::string descr = word_rewrap( fix.get_description(), 80 ) + "\n\n";

        descr += string_format( _( "Time required: <color_cyan>%s</color>\n" ),
                                to_string_approx( opt.time_to_apply ) );

        if( !fix.skills.empty() ) {

            descr += string_format( _( "Skills: %s\n" ), enumerate_as_string(
            fix.skills.begin(), fix.skills.end(), [this]( const wound_skill & sk ) {

                const int current_skill = static_cast<int>( get_greater_skill_or_knowledge_level( sk.skill ) );
                const bool skill_is_sufficient = current_skill >= sk.level;

                nc_color col;
                if( skill_is_sufficient ) {
                    col = c_green;
                } else if( !skill_is_sufficient && !sk.is_mandatory ) {
                    col = c_light_gray;
                } else {
                    col = c_red;
                }

                return string_format( pgettext( "skill requirement",
                                                //~ %1$s: skill name, %2$s: current skill level / required skill level
                                                "%1$s %2$s" ),
                                      colorize( sk.skill->name(), c_cyan ),
                                      colorize( string_format( "(%1$d/%2$d)", current_skill, sk.level ), col ) );
            } ) );
        }

        if( !fix.proficiencies.empty() ) {
            descr += string_format( _( "Proficiencies: %s\n" ), enumerate_as_string(
            fix.proficiencies.begin(), fix.proficiencies.end(), [&]( const wound_proficiency & w_prof ) {
                nc_color col;
                if( has_proficiency( w_prof.prof ) ) {
                    col = c_green;
                } else if( w_prof.is_mandatory ) {
                    col = c_red;
                } else {
                    col = c_light_gray;
                }
                return string_format( colorize( "%1$s", col ), w_prof.prof->name() );
            } ) );
        }

        for( const std::string &line : tools ) {
            descr += line + "\n";
        }
        for( const std::string &line : comps ) {
            descr += line + "\n";
        }

        menu.addentry_desc( -1, opt.doable, -1, name, colorize( descr, col ) );

    }

    menu.query();

    if( menu.ret < 0 ) {
        return false;
    }

    const healing_option &opt = healing_options[menu.ret];

    assign_activity( fix_wound_activity_actor( opt.time_to_apply, bp_id, opt.wd, opt.fix,
                     opt.amount ) );

    return true;
}
