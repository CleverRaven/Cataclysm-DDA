#include "wound.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <unordered_set>

#include "bodypart.h"
#include "cata_utility.h"
#include "character.h"
#include "damage.h"
#include "debug.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "generic_factory.h"
#include "json.h"
#include "magic_enchantment.h"
#include "messages.h"
#include "options.h"
#include "output.h"
#include "pimpl.h"
#include "rng.h"
#include "string_formatter.h"

enum class bp_type;

static const efftype_id effect_narcosis( "narcosis" );

static const flag_id json_flag_INFECTIOUS( "INFECTIOUS" );
static const flag_id json_flag_MAIN_TIMER( "MAIN_TIMER" );
static const flag_id json_flag_NATURAL_HEALING( "NATURAL_HEALING" );
static const flag_id json_flag_NO_PASSIVE_PROGRESS( "NO_PASSIVE_PROGRESS" );

static const json_character_flag json_flag_PAIN_IMMUNE( "PAIN_IMMUNE" );

static const vitamin_id vitamin_blood( "blood" );
static const vitamin_id vitamin_redcells( "redcells" );

static const wound_flag_id json_flag_DELETE_WOUND( "DELETE_WOUND" );

static const wound_timer_flag_id json_flag_BANDAGED( "BANDAGED" );
static const wound_timer_flag_id json_flag_CLEANED( "CLEANED" );

static std::map<wound_type_progress_timer_id, wound_type_progress_timer> wound_timers_all;

void wound_type::load( const JsonObject &jo, const std::string_view & )
{
    name_.make_plural();
    mandatory( jo, was_loaded, "name", name_ );
    mandatory( jo, was_loaded, "description", description_ );
    optional( jo, was_loaded, "pain", pain_, std::make_pair( 0, 0 ) );

    optional( jo, was_loaded, "damage_types", damage_types );
    optional( jo, was_loaded, "damage_required", damage_required );
    optional( jo, was_loaded, "weight", weight, 1 );
    optional( jo, was_loaded, "limb_scores", limb_scores );
    optional( jo, was_loaded, "limit", limit, 0 );
    optional( jo, was_loaded, "severity", severity, wound_severity::MINOR );

    optional( jo, was_loaded, "armor_penalty", armor_penalty );
    optional( jo, was_loaded, "mod_values", mod_values, json_read_reader<wound_mod_values> {} );
    optional( jo, was_loaded, "periodic_message", periodic_message );
    optional( jo, was_loaded, "wound_progression", wound_progression );
    optional( jo, was_loaded, "whitelist_flags", whitelist_flags );
    optional( jo, was_loaded, "blacklist_flag", blacklist_flags );
    optional( jo, was_loaded, "whitelist_bp_with_flag", whitelist_bp_with_flag );
    optional( jo, was_loaded, "whitelist_body_part_types", whitelist_body_part_types );
    optional( jo, was_loaded, "blacklist_bp_with_flag", blacklist_bp_with_flag );
    optional( jo, was_loaded, "blacklist_body_part_types", blacklist_body_part_types );
    optional( jo, was_loaded, "flags", flags );

    if( jo.has_array( "progress_timer" ) ) {
        progress_timer.clear();
        for( JsonObject job : jo.get_array( "progress_timer" ) ) {
            wound_type_progress_timer new_timer;
            new_timer.deserialize( job, id.str() );
            progress_timer.emplace_back( new_timer.id );
        }
    }

}

wound::wound( wound_type_id wd, const Character *who, bodypart_id bp,
              dealt_damage_instance &ddi ):
    type( wd ),
    pain( static_cast<float>( wd->evaluate_pain( who, bp ) ) ),
    hp_damage( static_cast<float>( ddi.total_damage() ) ),
    progress_timer( wd->assign_progress_timers() )
{}

wound::wound( wound_type_id wd, const Character *who, bodypart_id bp, float hp_damage ):
    type( wd ),
    pain( static_cast<float>( wd->evaluate_pain( who, bp ) ) ),
    hp_damage( hp_damage ),
    progress_timer( wd->assign_progress_timers() )
{}

namespace
{
class wound_type_factory_t : public generic_factory<wound_type>
{
    public:
        using generic_factory::generic_factory;

        void finalize() override {
            generic_factory::finalize();
            for( wound_type &wt : list ) {
                wt.finalize_hp_retention();
                wt.finalize_pain_retention();
                wt.finalize_limb_score_penalty();
            }
        }
};

wound_type_factory_t wound_type_factory( "wound" );

} // namespace

void wound_type::load_wounds( const JsonObject &jo, const std::string &src )
{
    wound_type_factory.load( jo, src );
}

/** @relates string_id */
template<>
const wound_type &string_id<wound_type>::obj() const
{
    return wound_type_factory.obj( *this );
}

/** @relates string_id */
template<>
bool string_id<wound_type>::is_valid() const
{
    return wound_type_factory.is_valid( *this );
}

void wound_type::reset()
{
    wound_type_factory.reset();
    wound_timers_all.clear();
}

void wound_type::check_consistency()
{
    wound_type_factory.check();
}

void wound_type::check() const
{
    if( !progress_timer.empty() ) {
        std::unordered_set<wound_type_progress_timer_id> ids;
        int main_amounts = 0;
        bool has_heal_or_repair_timer = false;

        for( const wound_type_progress_timer_id &wtpt_id : progress_timer ) {
            wound_type_progress_timer wtpt = *get_progress_timer( wtpt_id );
            if( !ids.insert( wtpt.id ).second ) {
                debugmsg( R"(in wound %s, "progress_timer" with id "%s" appears more than once.  Use "id" field to manually assign a unique id to one of the timers)",
                          id.str(), wtpt.id );
            }
            if( wtpt.has_flag( json_flag_MAIN_TIMER ) ) {
                ++main_amounts;
            }
            if( wtpt.has_flag( json_flag_NATURAL_HEALING ) ||
                wtpt.has_flag( json_flag_NO_PASSIVE_PROGRESS ) ) {
                has_heal_or_repair_timer = true;
            }
        }

        if( main_amounts > 1 ) {
            debugmsg( R"(in wound %s, more than one progress_timer has "MAIN_TIMER".  There should be at most one)",
                      id.str() );
        } else if( main_amounts == 0 && has_heal_or_repair_timer ) {
            debugmsg( "Wound %s has a NATURAL_HEALING or NO_PASSIVE_PROGRESS timer without MAIN_TIMER.  "
                      "Add MAIN_TIMER so healing percentage and HP scaling work.",
                      id.str() );
        }
    }

}

const std::vector<wound_type> &wound_type::get_all()
{
    return wound_type_factory.get_all();
}


static const wound_type_progress_timer *find_main_timer_type( const wound_type &wt )
{
    for( const wound_type_progress_timer_id &wtpg_id : wt.progress_timer ) {
        const wound_type_progress_timer *wtpt = get_progress_timer( wtpg_id );
        if( wtpt->has_flag( json_flag_MAIN_TIMER ) ) {
            return wtpt;
        }
    }
    return nullptr;
}

static float avg_timer_seconds( const wound_type_progress_timer &wtpt )
{
    if( wtpt.time.first == calendar::INDEFINITELY_LONG_DURATION ||
        wtpt.time.second == calendar::INDEFINITELY_LONG_DURATION ) {
        return 0.f;
    }
    return 0.5f * to_seconds<float>( wtpt.time.first ) +
           0.5f * to_seconds<float>( wtpt.time.second );
}

void wound_type::finalize_all()
{
    wound_type_factory.finalize();
}

void wound_type::finalize_hp_retention()
{
    hp_retention = 0.f;
    const wound_type_progress_timer *main = find_main_timer_type( *this );
    if( main == nullptr || !main->to_wound.has_value() || !main->to_wound->is_valid() ) {
        return;
    }

    const float self_sec = avg_timer_seconds( *main );
    if( self_sec <= 0.f ) {
        return;
    }

    float rest_sec = 0.f;
    std::unordered_set<wound_type_id> visited{ id };
    std::optional<wound_type_id> next = main->to_wound;
    while( next.has_value() && next->is_valid() && visited.insert( *next ).second ) {
        const wound_type_progress_timer *next_main = find_main_timer_type( **next );
        if( next_main == nullptr ) {
            break;
        }
        const float next_sec = avg_timer_seconds( *next_main );
        if( next_sec <= 0.f ) {
            break;
        }
        rest_sec += next_sec;
        next = next_main->to_wound;
    }

    if( rest_sec > 0.f ) {
        hp_retention = rest_sec / ( self_sec + rest_sec );
    }
}

void wound_type::finalize_pain_retention()
{
    pain_retention = 0.f;
    const wound_type_progress_timer *main = find_main_timer_type( *this );
    if( main == nullptr || !main->to_wound.has_value() || !main->to_wound->is_valid() ) {
        return;
    }
    const float self_pain = 0.5f * ( pain_.first + pain_.second );
    const wound_type &next = **main->to_wound;
    const float next_pain = 0.5f * ( next.pain_.first + next.pain_.second );
    if( self_pain > 0.f && next_pain > 0.f ) {
        pain_retention = std::min( 1.f, next_pain / self_pain );
    }
}

void wound_type::finalize_limb_score_penalty()
{
    for( wound_limb_score &s : limb_scores ) {
        s.next_val = 0.f;
        s.next_mod = 0.f;
    }

    const wound_type_progress_timer *main = find_main_timer_type( *this );
    if( main == nullptr || !main->to_wound.has_value() || !main->to_wound->is_valid() ) {
        return;
    }

    const wound_type &next = **main->to_wound;
    for( wound_limb_score &s : limb_scores ) {
        const auto it = std::find_if( next.limb_scores.begin(), next.limb_scores.end(),
        [&s]( const wound_limb_score & ns ) {
            return ns.score == s.score;
        } );
        if( it != next.limb_scores.end() ) {
            s.next_val = it->value;
            s.next_mod = it->mod;
        }
    }
}

void wound_type::finalize()
{
    _is_bleeding_wound = assign_bleeding_wound();

    if( progress_timer.empty() ) {
        return;
    }

    // tag single natural-healing timer as MAIN_TIMER
    if( progress_timer.size() == 1 ) {
        wound_type_progress_timer_id &only_id = progress_timer.front();
        const wound_type_progress_timer &only = *get_progress_timer( only_id );
        wound_type_progress_timer *only_mod = const_cast<wound_type_progress_timer *>( &only );
        const bool is_healing = only.has_flag( json_flag_NATURAL_HEALING );
        if( is_healing ) {
            if( !only.has_flag( json_flag_MAIN_TIMER ) ) {
                only_mod->flags.emplace( json_flag_MAIN_TIMER );
            }
            if( !only.has_flag( json_flag_DELETE_WOUND ) ) {
                only_mod->flags.emplace( json_flag_DELETE_WOUND );
            }
        }
    }
}

namespace
{
generic_factory<wound_fix> wound_fix_factory( "wound_fix" );
} // namespace

void wound_fix::load_wound_fixes( const JsonObject &jo, const std::string &src )
{
    wound_fix_factory.load( jo, src );
}

std::string wound_fix::get_name() const
{
    return name.translated();
}

std::string wound_fix::get_description() const
{
    return description.translated();
}

/** @relates string_id */
template<>
const wound_fix &string_id<wound_fix>::obj() const
{
    return wound_fix_factory.obj( *this );
}

/** @relates string_id */
template<>
bool string_id<wound_fix>::is_valid() const
{
    return wound_fix_factory.is_valid( *this );
}

void wound_fix::reset()
{
    wound_fix_factory.reset();
}

void wound_fix::check_consistency()
{
    wound_fix_factory.check();
}

void wound_fix::check() const
{
    for( const wound_skill &sk : skills ) {
        if( !sk.skill.is_valid() ) {
            debugmsg( "wound_fix %s requires unknown skill '%s'", id.str(), sk.skill.str() );
        }
    }
    for( const wound_type_id &wd_id : wounds_removed ) {
        if( !wd_id.is_valid() ) {
            debugmsg( "wound_fix '%s' has invalid wound id '%s' in 'wounds_removed' field",
                      id.str(), wd_id.str() );
        }
    }
    for( const wound_type_id &wd_id : wounds_added ) {
        if( !wd_id.is_valid() ) {
            debugmsg( "wound_fix '%s' has invalid wound id '%s' in 'wounds_added' field",
                      id.str(), wd_id.str() );
        }
    }

    for( const wound_proficiency &wound_prof : proficiencies ) {
        if( !wound_prof.prof.is_valid() ) {
            debugmsg( "wound_fix '%s' has invalid proficiency '%s' in 'proficiencies' field",
                      id.str(), wound_prof.prof.str() );
        }
    }
}

void wound_fix::finalize_all()
{
    wound_fix_factory.finalize();
}

namespace io
{
template<>
std::string enum_to_string<wound_mod_value_type>( wound_mod_value_type data )
{
    switch( data ) {
            // *INDENT-OFF*
        case wound_mod_value_type::PAIN: return "PAIN";
        case wound_mod_value_type::BLEED: return "BLEED";
        case wound_mod_value_type::VITAMIN: return "VITAMIN";

            // *INDENT-ON*
        case wound_mod_value_type::LAST:
            break;
    }
    cata_fatal( "Invalid wound_mod_value_type" );
}

template<>
std::string enum_to_string<wound_severity>( wound_severity data )
{
    switch( data ) {
        // *INDENT-OFF*
    case wound_severity::MINOR: return "MINOR";
    case wound_severity::MAJOR: return "MAJOR";
    case wound_severity::CRITICAL: return "CRITICAL";

        // *INDENT-ON*
        case wound_severity::LAST:
            break;
    }
    cata_fatal( "Invalid wound_severity" );
}

} // namespace io

void wound_fix::finalize()
{
    for( const std::pair<requirement_id, int> &p : pending_requirements ) {
        const requirement_id req_id = p.first;
        const int amount = p.second;
        if( !req_id.is_valid() ) {
            debugmsg( "wound_fix '%s' has invalid requirement_id '%s'", id.str(), req_id.str() );
            continue;
        }
        *requirements = *requirements + ( *req_id ) * amount;
    }
    pending_requirements.clear();
    requirements->consolidate();
    requirement_data::finalize();

    for( const wound_type_id &fid : wounds_removed ) {
        const_cast<wound_type &>( *fid ).fixes.emplace( id );
    }

    for( const wound_type_id &fid : wounds_applicable ) {
        const_cast<wound_type &>( *fid ).fixes.emplace( id );
    }
}

void wound_limb_score::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "score", score );
    optional( jo, false, "value", value, 0.f );
    optional( jo, false, "mod", mod, 0.f );
}

void wound_progress::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "id", id );
    optional( jo, false, "chance", chance, numeric_bound_reader<int> {0, 100} );
}

void wound_skill::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "skill", skill );
    mandatory( jo, false, "level", level );
    optional( jo, false, "time_save", time_save, 1.f );
    optional( jo, false, "is_mandatory", is_mandatory, true );
}

void wound_proficiency::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "proficiency", prof );
    optional( jo, false, "time_save", time_save, 1.f );
    optional( jo, false, "is_mandatory", is_mandatory, false );
}

time_duration wound_type_progress_timer::evaluate_time() const
{
    return rng( time.first, time.second );
}

std::string wound_type_progress_timer::get_message() const
{
    return message.translated();
}

void wound_type_progress_timer::deserialize( const JsonObject &jo, const std::string &id_suffix,
        const bool is_dynamic )
{
    optional( jo, false, "id", id, "null" );
    optional( jo, false, "to_wound", to_wound );
    mandatory( jo, false, "time", time, pair_reader<time_duration> {} );
    optional( jo, false, "grace_period", grace_period,
              time_bound_reader{ 0_seconds, time.second }, 0_seconds );
    optional( jo, false, "chance", chance, numeric_bound_reader<int> { 0, 100 }, 100 );
    optional( jo, false, "message", message );
    optional( jo, false, "eocs", eocs );

    optional( jo, false, "flags", flags );
    optional( jo, false, "provides_flags", provides_flags );
    dynamic = is_dynamic;

    // collision-free IDs for unnamed timers
    if( id.empty() || id == "none" || id == "null" ) {
        std::string own_id = to_wound.has_value()
                             ? "to_" + to_wound->str()
                             : "to_none";

        own_id += "_" + enumerate_as_string( provides_flags,
        []( const flag_id & f ) {
            return f.str();
        },
        enumeration_conjunction::underscore );

        id = wound_type_progress_timer_id(
                 string_format( "%s_%s", id_suffix, own_id ) );
    }

    if( !wound_timers_all.emplace( id, *this ).second ) {
        jo.throw_error( string_format( "duplicate id %s found in %s", id.c_str(), jo.str() ) );
    }
}

void wound_mod_values::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "type", type );
    mandatory( jo, false, "rate", rate );
    optional( jo, false, "vitamin_id", vitamin );
    optional( jo, false, "amount", amount );
    optional( jo, false, "cap_min", cap_min, INT_MIN );
    optional( jo, false, "cap_max", cap_max, INT_MAX );
}

void wound_periodic_message::deserialize( const JsonObject &jo )
{
    optional( jo, false, "message", message );
    optional( jo, false, "rate", rate, calendar::INDEFINITELY_LONG_DURATION );
}

void wound_fix::load( const JsonObject &jo, const std::string_view & )
{
    mandatory( jo, was_loaded, "name", name );
    mandatory( jo, was_loaded, "description", description );
    optional( jo, was_loaded, "success_msg", success_msg );
    optional( jo, was_loaded, "mod_hp", mod_hp, 0 );
    optional( jo, was_loaded, "time", time );
    optional( jo, was_loaded, "skills", skills );
    optional( jo, was_loaded, "wounds_removed", wounds_removed );
    optional( jo, was_loaded, "wounds_added", wounds_added );
    optional( jo, was_loaded, "wounds_applicable", wounds_applicable );

    if( jo.has_array( "proficiencies" ) ) {
        proficiencies.clear();
        for( JsonObject job : jo.get_array( "proficiencies" ) ) {
            wound_proficiency wound_prof;
            wound_prof.deserialize( job );
            proficiencies.emplace_back( wound_prof );
        }
    }

    if( jo.has_array( "requirements" ) ) {
        pending_requirements.clear();
        for( const JsonValue &jv : jo.get_array( "requirements" ) ) {
            if( jv.test_array() ) {
                // array of 2 elements filled with [requirement_id, count]
                const JsonArray &req = static_cast<JsonArray>( jv );
                const requirement_id req_id( req.get_string( 0 ) );
                const int req_amount = req.get_int( 1 );
                pending_requirements.emplace_back( req_id, req_amount );
            } else if( jv.test_object() ) {
                // defining single requirement inline
                const JsonObject &req = static_cast<JsonObject>( jv );
                const requirement_id req_id( "wound_fix_" + id.str() + "_inline_req" );
                requirement_data::load_requirement( req, req_id );
                pending_requirements.emplace_back( req_id, 1 );
            } else {
                debugmsg( "wound_fix '%s' has has invalid requirement element", id.str() );
            }
        }
    }

    if( jo.has_array( "timers_added" ) ) {
        timers_added.clear();
        for( JsonObject job : jo.get_array( "timers_added" ) ) {
            wound_type_progress_timer new_timer;
            new_timer.deserialize( job, id.str(), true );
            timers_added.emplace_back( new_timer.id );
        }
    }
}

const requirement_data &wound_fix::get_requirements() const
{
    return *requirements;
}

bool wound_type::allowed_on_bodypart( bodypart_id bp_id ) const
{

    // doesn't have bp type we want
    bool is_whitelisted = false;
    for( const bp_type &bp_type : whitelist_body_part_types ) {
        is_whitelisted = is_whitelisted || bp_id->has_type( bp_type );
    }
    if( !is_whitelisted && !whitelist_body_part_types.empty() ) {
        return false;
    }

    // has no flag we want
    is_whitelisted = false;
    for( const json_character_flag &bp_flag : whitelist_bp_with_flag ) {
        is_whitelisted = is_whitelisted || bp_id->has_flag( bp_flag );
    }
    if( !is_whitelisted && !whitelist_bp_with_flag.empty() ) {
        return false;
    }

    // has type we do not want
    for( const bp_type &bp_type : blacklist_body_part_types ) {
        if( bp_id->has_type( bp_type ) ) {
            return false;
        }
    }

    // has flag we do not want
    for( const json_character_flag &bp_flag : blacklist_bp_with_flag ) {
        if( bp_id->has_flag( bp_flag ) ) {
            return false;
        }
    }

    return true;
}

bool wound_type::assign_bleeding_wound() const
{
    bool uses_blood_vitamins = false;
    bool drips_blood = false;
    for( const wound_mod_values &mv : mod_values ) {
        if( mv.vitamin.has_value() ) {
            const vitamin_id vit = *mv.vitamin;
            if( vit == vitamin_blood || vit == vitamin_redcells ) {
                uses_blood_vitamins = true;
            }
        }

        if( mv.type == wound_mod_value_type::BLEED ) {
            drips_blood = true;
        }
    }

    return uses_blood_vitamins && drips_blood;
}

bool wound_type::is_bleeding_wound() const
{
    return _is_bleeding_wound;
}

int wound_type::evaluate_pain( const Character *who, bodypart_id bp ) const
{
    float ret = static_cast<float>( rng( pain_.first, pain_.second ) );

    if( ret > 0.f && who != nullptr ) {
        ret = static_cast<float>( who->enchantment_cache->modify_value( enchant_vals::mod::PAIN, ret ) );
    }

    if( bp != bodypart_id::NULL_ID() ) {
        ret *= bp->pain_mod;
    }

    return std::max( 0, static_cast<int>( std::lround( ret ) ) );
}

prog_timer_list wound_type::assign_progress_timers() const
{
    prog_timer_list ret;

    for( const wound_type_progress_timer_id &wtpg_id : progress_timer ) {
        wound_progress_timer wpt( wtpg_id );
        ret.emplace( wtpg_id, wpt );
    }

    return ret;
}

int wound_type::get_limit() const
{
    return limit;
}

std::vector<wound_limb_score> wound_type::get_limb_scores() const
{
    return limb_scores;
}

std::vector<wound_mod_values> wound_type::get_modify_values() const
{
    return mod_values;
}

std::optional<wound_periodic_message> wound_type::get_periodic_message() const
{
    return periodic_message;
}

std::string wound_type::get_name() const
{
    return name_.translated();
}

std::string wound_type::get_description() const
{
    return description_.translated();
}

bool wound_type::can_be_applied( const Character *who, const bp_wounds &pt_wd,
                                 const bodypart_id &bp, const dealt_damage_instance &d ) const
{

    if( get_option<bool>( "DISABLE_WOUNDS" ) ) {
        return false;
    }

    bool damage_instance_match = false;

    for( const std::pair<const damage_type_id, int> &d : d.dealt_dams ) {
        const bool damage_within_limits = d.second >= pt_wd.damage_required.first &&
                                          d.second <= pt_wd.damage_required.second;

        bool damage_type_matches = std::find( pt_wd.damage_type.begin(),
                                              pt_wd.damage_type.end(), d.first ) != pt_wd.damage_type.end();

        if( damage_within_limits && damage_type_matches ) {
            damage_instance_match = true;
            break;
        }
    }

    if( !damage_instance_match ) {
        add_msg_debug( debugmode::DF_WOUNDS,
                       "%s: trying to apply wound %s, but mismatches damage amount or damage type, wound is not applied",
                       who->name, id.str() );
        return false;
    }

    const bool iwwlfb = who->get_part( bp )->is_within_wound_limit_for_bp( pt_wd.id );

    if( !iwwlfb ) {
        add_msg_debug( debugmode::DF_WOUNDS,
                       "%s: trying to apply wound %s to bodypart %s, but hits the wound limit, wound is not applied",
                       who->name, id.str(), bp.str() );
        return false;
    }

    for( const json_character_flag &fl_wl : whitelist_flags ) {
        if( !who->has_flag( fl_wl ) ) {
            add_msg_debug( debugmode::DF_WOUNDS,
                           "%s: wound %s require flag %s character do not have, wound is not applied",
                           who->name, id.str(), fl_wl.str() );
            return false;
        }
    }

    for( const json_character_flag &fl_bl : blacklist_flags ) {
        if( who->has_flag( fl_bl ) ) {
            add_msg_debug( debugmode::DF_WOUNDS,
                           "%s: wound %s blacklists characters with flag %s, wound is not applied",
                           who->name, id.str(), fl_bl.str() );
            return false;
        }
    }

    return true;
}

const wound_type_progress_timer *get_progress_timer( const
        wound_type_progress_timer_id &timer_id )
{
    const auto found = wound_timers_all.find( timer_id );

    if( found == wound_timers_all.end() ) {
        return nullptr;
    }

    return &found->second;
}

wound_progress_timer::wound_progress_timer( wound_type_progress_timer_id t_id )
{
    id = std::move( t_id );
    progress = 0.f;
    const wound_type_progress_timer t = *get_progress_timer( id );
    duration = t.evaluate_time();
}

const wound_type_progress_timer *wound_progress_timer::get() const
{
    return get_progress_timer( id );
}

void wound_progress_timer::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "id", id );
    jsout.member( "duration", duration );
    jsout.member( "progress", progress );
    jsout.end_object();
}

void wound_progress_timer::deserialize( const JsonObject &jsin )
{
    jsin.read( "id", id );
    jsin.read( "duration", duration );
    jsin.read( "progress", progress );
}

void wound::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "type", type );
    jsout.member( "progress_timer", progress_timer );
    jsout.member( "pain", pain );
    jsout.member( "hp_damage", hp_damage );
    jsout.end_object();
}

void wound::deserialize( const JsonObject &jsin )
{
    jsin.allow_omitted_members();
    jsin.read( "type", type );

    // migration, remove these two lines in 0.L
    const bool had_legacy_timers = jsin.has_array( "wound_progress_timer" );

    // remove in 0.L
    if( savegame_loading_version <= 40 ) {
        prog_timer_list *p_t = const_cast<prog_timer_list *>( &progress_timer );
        p_t->clear();
        std::vector<wound_progress_timer> wpt_legacy;
        jsin.read( "progress_timer", wpt_legacy );
        for( const wound_progress_timer &wpt : wpt_legacy ) {
            p_t->emplace( wpt.id, wpt );
        }
    } else {
        jsin.read( "progress_timer", progress_timer );
    }
    jsin.read( "hp_damage", hp_damage );
    jsin.read( "pain", pain );

    if( !type.is_valid() ) {
        progress_timer.clear();
        return;
    }

    const wound_type &wt = *type;

    // migration, remove in 0.L
    if( had_legacy_timers ) {
        progress_timer = wt.assign_progress_timers();
        return;
    }

    erase_if( progress_timer, []( const prog_timer_instance & wpt ) {
        return wpt.second.get() == nullptr;
    } );
}

float wound::healing_percentage() const
{
    const time_duration heal_time = get_healing_time();
    if( heal_time == calendar::INDEFINITELY_LONG_DURATION || heal_time <= 0_seconds ) {
        return 0.f;
    }

    return get_healing_progress() / to_seconds<float>( heal_time );
}

void wound::mod_pain( const int mod )
{
    pain += static_cast<float>( mod );
}

float wound::interpolate( const float start, const float end ) const
{
    return lerp_clamped( start, end, healing_percentage() );
}

float wound::get_pain_scaled() const
{
    return interpolate( pain, pain * type->get_pain_retention() );
}

int wound::get_pain( const Character *who ) const
{
    if( who->has_flag( json_flag_PAIN_IMMUNE ) || who->has_effect( effect_narcosis ) ) {
        return 0;
    }

    return static_cast<int>( std::lround( get_pain_scaled() ) );
}

float wound::get_pain_raw() const
{
    return pain;
}

std::pair<float, float> wound::get_limb_score_penalty( const limb_score_id &score ) const
{
    float flat = 0.f;
    float mult = 0.f;
    for( const wound_limb_score &s : type->limb_scores ) {
        if( s.score == score ) {
            flat += interpolate( s.value, s.next_val );
            mult += interpolate( s.mod, s.next_mod );
        }
    }
    return { flat, mult };
}

time_duration wound::get_healing_time() const
{
    if( const wound_progress_timer *main = get_main_timer() ) {
        return main->duration;
    }
    return calendar::INDEFINITELY_LONG_DURATION;
}

float wound::get_healing_progress() const
{
    if( const wound_progress_timer *main = get_main_timer() ) {
        return main->progress;
    }
    return 0.f;
}

//Done so things can have other timers. Once a wound is allowed to have timers without a MAIN_TIMER (clotting, infection idk) "no main timer" is a normal state.
const wound_progress_timer *wound::get_main_timer() const
{
    if( progress_timer.empty() ) {
        return nullptr;
    }

    const auto it = std::find_if( progress_timer.begin(), progress_timer.end(),
    []( const prog_timer_instance & wpt ) {
        const wound_type_progress_timer *t = get_progress_timer( wpt.first );
        return t != nullptr && t->has_flag( json_flag_MAIN_TIMER );
    } );
    return it != progress_timer.end() ? &it->second : nullptr;
}

float wound::get_hp_damage() const
{
    return interpolate( hp_damage, hp_damage * type->get_hp_retention() );
}

float wound::get_armor_penalty( const damage_type_id &dt ) const
{
    const auto it = type->armor_penalty.find( dt );
    if( it == type->armor_penalty.end() ) {
        return 0.f;
    }
    float next_penalty = 0.f;
    if( const wound_progress_timer *main = get_main_timer() ) {
        const wound_type_progress_timer *main_type = main->get();
        if( main_type != nullptr && main_type->to_wound.has_value() && main_type->to_wound->is_valid() ) {
            const std::unordered_map<damage_type_id, float> &next_map = ( *main_type->to_wound )->armor_penalty;
            const auto next_it = next_map.find( dt );
            if( next_it != next_map.end() ) {
                next_penalty = next_it->second;
            }
        }
    }
    return interpolate( it->second, next_penalty );
}

wound_update_return wound::update_wound( const Character *who, const time_duration time_passed )
{
    return advance_timers( who, to_seconds<float>( time_passed ),
                           wound_timer_filter{}, /*is_passive=*/true ).update;
}

static bool roll_completed_timer( wound_progress_timer &timer, const wound &wd )
{
    const wound_type_progress_timer &timer_type = *timer.get();

    int timer_proc_chance = timer_type.chance;
    const bool is_non_healing_timer = !timer_type.dynamic &&
                                      !timer_type.has_flag( json_flag_MAIN_TIMER ) &&
                                      !timer_type.has_flag( json_flag_NATURAL_HEALING );
    if( is_non_healing_timer && wd.has_flag( json_flag_INFECTIOUS ) &&
        wd.has_timer_flag( json_flag_CLEANED ) ) {
        timer_proc_chance = static_cast<int>( timer_proc_chance * 0.25f );
    }

    if( x_in_y( timer_proc_chance, 100 ) ) {
        return true;
    }

    // reset timer, since it failed
    timer.progress = 0.f;
    timer.duration = timer_type.evaluate_time();
    return false;
}

wound_advance_result wound::advance_timers( const Character *who, float dt_seconds,
        const wound_timer_filter &filter, const bool is_passive )
{
    wound_advance_result result;
    if( progress_timer.empty() || dt_seconds == 0.f ) {
        return result;
    }
    const wound_type &wt = *type;
    if( !filter.matches_wound( wt ) ) {
        return result;
    }

    struct completed_timer_entry {
        wound_type_progress_timer_id id;
        float completion_frac = 1.f;
        bool deletes_wound = false;
        bool is_main_timer = false;
    };
    std::vector<completed_timer_entry> completed;

    for( prog_timer_instance &timer_pair : progress_timer ) {
        wound_progress_timer &timer = timer_pair.second;
        if( timer.duration == calendar::INDEFINITELY_LONG_DURATION ) {
            continue;
        }
        const wound_type_progress_timer *timer_type = get_progress_timer( timer.id );
        if( timer_type == nullptr ) {
            continue;
        }
        if( is_passive && timer_type->has_flag( json_flag_NO_PASSIVE_PROGRESS ) ) {
            continue;
        }
        if( !filter.matches_timer( *timer_type ) ) {
            continue;
        }

        float step_dt = dt_seconds;
        if( is_passive && timer_type->has_flag( json_flag_NATURAL_HEALING ) ) {
            step_dt *= get_wound_healing_modifier( who );
        }
        if( step_dt == 0.f ) {
            continue;
        }
        const float dur = to_seconds<float>( timer.duration );
        if( step_dt > 0.f ) {
            const float remaining = std::max( 0.f, dur - timer.progress );
            const float applied = std::min( step_dt, remaining );
            timer.progress += applied;
            const bool complete = step_dt >= remaining; // for weird float rounding
            result.seconds_used = std::max( result.seconds_used, applied );

            if( complete ) {
                add_msg_debug( debugmode::DF_WOUNDS,
                               "%s: wound %s reached its duration for timer %s (%.0f / %.0f)",
                               who != nullptr ? who->name : "unknown", type.str(),
                               timer.id, timer.progress, dur );

                if( roll_completed_timer( timer, *this ) ) {
                    completed.push_back( {
                        timer.id,
                        applied / step_dt,
                        timer_type->has_flag( json_flag_DELETE_WOUND ),
                        timer_type->has_flag( json_flag_MAIN_TIMER )
                    } );
                }
            }
        } else {
            const float applied = std::min( -dt_seconds, timer.progress );
            timer.progress -= applied;
            result.seconds_used = std::max( result.seconds_used, applied );
        }
    }

    erase_if( progress_timer, []( const prog_timer_instance & t ) {
        return to_seconds<float>( t.second.duration ) <= t.second.progress;
    } );

    if( !completed.empty() ) {
        std::sort( completed.begin(), completed.end(),
        []( const completed_timer_entry & a, const completed_timer_entry & b ) {
            if( a.completion_frac != b.completion_frac ) {
                return a.completion_frac < b.completion_frac;
            }
            // On an exact tie, run non-deleting timers before deleting timers so neither is dropped.
            if( a.deletes_wound != b.deletes_wound ) {
                return !a.deletes_wound;
            }
            if( a.is_main_timer != b.is_main_timer ) {
                return a.is_main_timer;
            }
            return a.id < b.id;
        } );

        result.update.completed_timers.reserve( completed.size() );
        for( const completed_timer_entry &entry : completed ) {
            result.update.completed_timers.emplace_back( entry.id );
        }
    }

    return result;
}

void wound::add_progress_timer( const wound_type_progress_timer_id &t )
{
    const wound_progress_timer wpt( t );
    const wound_type_progress_timer *new_type = wpt.get();
    if( new_type != nullptr && new_type->dynamic && !new_type->provides_flags.empty() ) {
        const std::set<flag_id> &new_flags = new_type->provides_flags;
        erase_if( progress_timer, [&new_flags]( const prog_timer_instance & entry ) {
            const wound_type_progress_timer *existing_type = entry.second.get();
            if( existing_type == nullptr || !existing_type->dynamic ||
                existing_type->provides_flags.empty() ) {
                return false;
            }
            const std::set<flag_id> &existing_flags = existing_type->provides_flags;
            return std::includes( new_flags.begin(), new_flags.end(),
                                  existing_flags.begin(), existing_flags.end() );
        } );
    }
    progress_timer.insert_or_assign( t, wpt );
}

void wound::add_progress_timer( const wound_progress_timer &t )
{
    progress_timer.emplace( t.id, t );
}

bool wound::treatable_by( const Character &c ) const
{
    return std::any_of( type->fixes.begin(), type->fixes.end(), [&c,
    this]( const wound_fix_id & fix_id ) {
        return fix_id->doable_by( c, *this ).first;
    } );
}

bool wound::is_fixable() const
{
    return std::any_of( type->fixes.begin(), type->fixes.end(), [this]( const wound_fix_id & wfid ) {
        return wfid->timer_allows_fix( *this );
    } );
}

float wound::get_wound_healing_modifier( const Character *who ) const
{
    float mod = 1.f;

    // -200 health is 0.5x to healing, +200 is 1.5x
    mod += std::clamp( who->get_lifestyle() / 400.f, -0.5f, 0.5f );

    mod = who->enchantment_cache->modify_value( enchant_vals::mod::REGEN_WOUND, mod );

    if( has_timer_flag( json_flag_BANDAGED ) ) {
        // i hope someone will sanify this sooner than in 10 years
        mod *= 2.f;
    }

    return std::max( 0.0f, mod );
}

bool wound_timer_filter::matches_wound( const wound_type &wt ) const
{
    for( const flag_id &fl : excluded_wound_flags ) {
        if( wt.has_flag( fl ) ) {
            return false;
        }
    }
    return true;
}

bool wound_timer_filter::matches_timer( const wound_type_progress_timer &timer_type ) const
{
    if( whitelist_timer_flags.empty() ) {
        return true;
    }
    for( const flag_id &fl : whitelist_timer_flags ) {
        if( timer_type.has_flag( fl ) ) {
            return true;
        }
    }
    return false;
}
bool wound_timer_filter::matches_bodypart( const bodypart_id &bp ) const
{

    for( const bp_type &bpt : blacklist_bp_types ) {
        if( bp->has_type( bpt ) ) {
            return false;
        }
    }
    if( !whitelist_bp_types.empty() ) {
        const bool matched = std::any_of( whitelist_bp_types.begin(), whitelist_bp_types.end(),
        [&bp]( const bp_type & bpt ) {
            return bp->has_type( bpt );
        } );
        if( !matched ) {
            return false;
        }
    }

    for( const json_character_flag &fl : blacklist_bp_flags ) {
        if( bp->has_flag( fl ) ) {
            return false;
        }
    }
    if( !whitelist_bp_flags.empty() ) {
        const bool matched = std::any_of( whitelist_bp_flags.begin(), whitelist_bp_flags.end(),
        [&bp]( const json_character_flag & fl ) {
            return bp->has_flag( fl );
        } );
        if( !matched ) {
            return false;
        }
    }

    return true;
}

bool wound::matches_filter( const wound_timer_filter &filter ) const
{
    if( progress_timer.empty() ) {
        return false;
    }
    const wound_type &wt = *type;
    if( !filter.matches_wound( wt ) ) {
        return false;
    }
    for( const prog_timer_instance &timer :
         progress_timer ) {
        if( timer.second.duration == calendar::INDEFINITELY_LONG_DURATION ) {
            continue;
        }
        const wound_type_progress_timer *timer_type = get_progress_timer( timer.first );
        if( timer_type != nullptr && filter.matches_timer( *timer_type ) ) {
            return true;
        }
    }
    return false;
}

wound wound::handle_wound_transform( const wound_type_progress_timer &timer, const Character &who,
                                     bodypart_id bp ) const
{
    // Always use float for damage to stop truncation!
    // On main timer: fract is 1.f so hp_damage * (1 - (1 - r) * 1) = hp_damage * r.
    // Computed directly because advance_timers()'s erase_if already removed the finished MAIN_TIMER.
    // On non-main timer: MAIN_TIMER wasn't erased, so get_hp_damage() returns the current interpolated damage.
    const float new_damage = timer.has_flag( json_flag_MAIN_TIMER )
                             ? hp_damage * type->get_hp_retention()
                             : get_hp_damage();
    wound new_wd( *timer.to_wound, &who, bp, new_damage );

    // Hand off scaled pain without PAIN_IMMUNE / narcosis masking.
    if( timer.has_flag( json_flag_MAIN_TIMER ) ) {
        new_wd.pain = pain * type->get_pain_retention();
    } else {
        const float current_pain = get_pain_scaled();
        if( current_pain > 0.f ) {
            new_wd.pain = current_pain;
        }
    }

    // inherit non-wound timers
    for( const prog_timer_instance &t : progress_timer ) {
        if( t.second.get()->dynamic ) {
            new_wd.add_progress_timer( t.second );
        }
    }

    return new_wd;
}

bool wound::has_timer_flag( const wound_timer_flag_id &fl ) const
{
    for( const prog_timer_instance &t : progress_timer ) {
        const wound_type_progress_timer *t_type = t.second.get();
        if( t_type != nullptr && t_type->provides_flag( fl ) ) {
            return true;
        }
    }

    return false;
}
