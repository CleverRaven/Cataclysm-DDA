#include "bodypart.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "body_part_set.h"
#include "calendar.h"
#include "character.h"
#include "condition.h"
#include "creature.h"
#include "debug.h"
#include "dialogue.h"
#include "dialogue_helpers.h"
#include "effect_on_condition.h"
#include "enum_conversions.h"
#include "event.h"
#include "event_bus.h"
#include "flexbuffer_json.h"
#include "generic_factory.h"
#include "json.h"
#include "localized_comparator.h"
#include "magic_enchantment.h"
#include "map.h"
#include "messages.h"
#include "pimpl.h"
#include "rng.h"
#include "string_formatter.h"
#include "subbodypart.h"
#include "talker.h"
#include "translations.h"
#include "type_id.h"
#include "wound.h"

const bodypart_id body_part_arm_l( "arm_l" );
const bodypart_id body_part_arm_r( "arm_r" );
const bodypart_id body_part_eyes( "eyes" );
const bodypart_id body_part_foot_l( "foot_l" );
const bodypart_id body_part_foot_r( "foot_r" );
const bodypart_id body_part_hand_l( "hand_l" );
const bodypart_id body_part_hand_r( "hand_r" );
const bodypart_id body_part_head( "head" );
const bodypart_id body_part_leg_l( "leg_l" );
const bodypart_id body_part_leg_r( "leg_r" );
const bodypart_id body_part_mouth( "mouth" );
const bodypart_id body_part_torso( "torso" );

static const wound_flag_id json_flag_DELETE_WOUND( "DELETE_WOUND" );
static const wound_flag_id json_flag_KILL_CHARACTER( "KILL_CHARACTER" );

side opposite_side( side s )
{
    switch( s ) {
        case side::BOTH:
            return side::BOTH;
        case side::LEFT:
            return side::RIGHT;
        case side::RIGHT:
            return side::LEFT;
        case side::num_sides:
            debugmsg( "invalid side %d", static_cast<int>( s ) );
            break;
    }

    return s;
}

namespace io
{

template<>
std::string enum_to_string<side>( side data )
{
    switch( data ) {
        // *INDENT-OFF*
        case side::LEFT: return "left";
        case side::RIGHT: return "right";
        case side::BOTH: return "both";
        // *INDENT-ON*
        case side::num_sides:
            break;
    }
    cata_fatal( "Invalid side" );
}

template<>
std::string enum_to_string<bp_type>( bp_type data )
{
    switch( data ) {
        // *INDENT-OFF*
        case bp_type::arm: return "arm";
        case bp_type::other: return "other";
        case bp_type::foot: return "foot";
        case bp_type::hand: return "hand";
        case bp_type::head: return "head";
        case bp_type::leg: return "leg";
        case bp_type::mouth: return "mouth";
        case bp_type::sensor: return "sensor";
        case bp_type::tail: return "tail";
        case bp_type::torso: return "torso";
        case bp_type::wing: return "wing";
            // *INDENT-ON*
        case bp_type::num_types:
            break;
    }
    cata_fatal( "Invalid body part type." );
}

} // namespace io

namespace
{

generic_factory<body_part_type> body_part_factory( "body part" );
generic_factory<limb_score> limb_score_factory( "limb score" );

// groups all the bodypart into a shared bucket
std::unordered_map<bodypart_id, std::vector<bodypart_id>> combined_similar_bodyparts;

} // namespace

/** @relates string_id */
template<>
const limb_score &string_id<limb_score>::obj() const
{
    return limb_score_factory.obj( *this );
}

/** @relates string_id */
template<>
bool string_id<limb_score>::is_valid() const
{
    return limb_score_factory.is_valid( *this );
}

void limb_score::load_limb_scores( const JsonObject &jo, const std::string &src )
{
    limb_score_factory.load( jo, src );
}

void limb_score::finalize_all()
{
    limb_score_factory.finalize();
}

void limb_score::reset()
{
    limb_score_factory.reset();
}

const std::vector<limb_score> &limb_score::get_all()
{
    return limb_score_factory.get_all();
}

void limb_score::load( const JsonObject &jo, std::string_view )
{
    mandatory( jo, was_loaded, "id", id );
    mandatory( jo, was_loaded, "name", _name );
    optional( jo, was_loaded, "affected_by_wounds", wound_affect, true );
    optional( jo, was_loaded, "affected_by_encumb", encumb_affect, true );
}

/**@relates string_id*/
template<>
bool string_id<body_part_type>::is_valid() const
{
    return body_part_factory.is_valid( *this );
}

/**@relates string_id*/
template<>
const body_part_type &string_id<body_part_type>::obj() const
{
    return body_part_factory.obj( *this );
}

const bodypart_id &convert_bp( body_part bp )
{
    static const std::vector<bodypart_id> body_parts = {
        body_part_torso,
        body_part_head,
        body_part_eyes,
        body_part_mouth,
        body_part_arm_l,
        body_part_arm_r,
        body_part_hand_l,
        body_part_hand_r,
        body_part_leg_l,
        body_part_leg_r,
        body_part_foot_l,
        body_part_foot_r,
        bodypart_id::NULL_ID(),
    };
    if( bp > num_bp || bp < bp_torso ) {
        debugmsg( "Invalid body part token %d", bp );
        return body_parts[ num_bp ];
    }

    return body_parts[static_cast<size_t>( bp )];
}

void body_part_type::load_bp( const JsonObject &jo, const std::string &src )
{
    body_part_factory.load( jo, src );
}

bp_type body_part_type::primary_limb_type() const
{
    return _primary_limb_type;
}

bool body_part_type::has_type( const bp_type &type ) const
{
    return limbtypes.count( type ) > 0;
}

bool body_part_type::has_flag( const json_character_flag &flag ) const
{
    return flags.count( flag ) > 0;
}

sub_bodypart_id body_part_type::random_sub_part( bool secondary ) const
{
    int total_weight = 0;
    for( const sub_bodypart_id &bp : sub_parts ) {
        // filter for secondary sub locations
        if( secondary == bp->secondary ) {
            total_weight += bp->max_coverage;
        }
    }
    int roll = rng( 1, total_weight );
    for( const sub_bodypart_id &bp : sub_parts ) {
        // filter for secondary sub locations
        if( secondary == bp->secondary ) {
            if( roll <= bp->max_coverage ) {
                return bp;
            }
            roll = roll - bp->max_coverage;
        }
    }
    // should never get here
    return sub_bodypart_id();
}

const std::vector<body_part_type> &body_part_type::get_all()
{
    return body_part_factory.get_all();
}

namespace
{
class encumbrance_per_weight_reader : public generic_typed_reader<encumbrance_per_weight_reader>
{
    public:
        std::pair<units::mass, int> get_next( const JsonValue &jv ) const {
            std::pair<units::mass, int> ret;
            if( !jv.test_object() ) {
                jv.throw_error( "Invalid format" );
            }
            JsonObject entry = jv.get_object();
            entry.read( "weight", ret.first, true );
            entry.read( "encumbrance", ret.second, true );
            return ret;
        }
};

// similar to weighted_string_id_reader, but different enough to not really work
struct limb_type_reader : generic_typed_reader<limb_type_reader> {
    bp_type &primary; // there's a separate variable tracking the "primary" limb type
    mutable std::pair<bp_type, float> max = { bp_type::num_types, 0.f }; // track max to set primary
    float default_weight;

    limb_type_reader( bp_type &primary_, const float def ) : primary( primary_ ),
        default_weight( def ) {}

    std::pair<bp_type, float> get_next( const JsonValue &jv ) const {
        std::pair<bp_type, float> ret{ bp_type::num_types, default_weight };
        if( jv.test_array() ) { // [ [ "head", 0.5 ], [ "arm", 0.3 ] ]
            JsonArray ja = jv.get_array();
            ja.read( 0, ret.first );
            ja.read( 1, ret.second );
        } else if( jv.test_string() ) { // "head" or [ "head", "arm" ]
            jv.read( ret.first );
        } else {
            jv.throw_error( "Invalid format for limb type" );
        }
        // update primary to the highest weight
        if( max.first == bp_type::num_types || max.second < ret.second ) {
            max = ret;
            primary = ret.first;
        }
        return ret;
    }
};
} // namespace

void body_part_type::load( const JsonObject &jo, std::string_view )
{
    mandatory( jo, was_loaded, "id", id );

    optional( jo, was_loaded, "name", name );
    // This is NOT the plural of `name`; it's a name referring to the pair of
    // bodyparts which this bodypart belongs to, and thus should not be implemented
    // using "n_gettext" or "translation::make_plural". Otherwise, in languages
    // without plural forms, translation of this string would indicate it
    // to be a left or right part, while it is not.
    optional( jo, was_loaded, "name_multiple", name_multiple );

    mandatory( jo, was_loaded, "accusative", accusative );
    // same as the above comment
    optional( jo, was_loaded, "accusative_multiple", accusative_multiple );

    mandatory( jo, was_loaded, "heading", name_as_heading );
    // Same as the above comment
    mandatory( jo, was_loaded, "heading_multiple", name_as_heading_multiple );
    optional( jo, was_loaded, "hp_bar_ui_text", hp_bar_ui_text );
    mandatory( jo, was_loaded, "encumbrance_text", encumb_text );
    mandatory( jo, was_loaded, "hit_size", hit_size );
    mandatory( jo, was_loaded, "hit_difficulty", hit_difficulty );

    mandatory( jo, was_loaded, "base_hp", base_hp );
    optional( jo, was_loaded, "stat_hp_mods", hp_mods );
    optional( jo, was_loaded, "heal_bonus", heal_bonus, 0 );
    optional( jo, was_loaded, "mend_rate", mend_rate, 1.0f );

    mandatory( jo, was_loaded, "drench_capacity", drench_max );
    optional( jo, was_loaded, "drench_increment", drench_increment, 2 );
    optional( jo, was_loaded, "drying_rate", drying_rate, 1.0f );

    optional( jo, was_loaded, "wet_morale", wet_morale, 0 );

    optional( jo, was_loaded, "ugliness", ugliness, 0 );
    optional( jo, was_loaded, "ugliness_mandatory", ugliness_mandatory, 0 );

    optional( jo, was_loaded, "is_limb", is_limb, false );
    optional( jo, was_loaded, "is_vital", is_vital, false );
    optional( jo, was_loaded, "multiples_of", multiples_of, 1 );

    mandatory( jo, was_loaded, "limb_types", limbtypes, limb_type_reader{ _primary_limb_type, 1.0f } );

    optional( jo, was_loaded, "env_protection", env_protection, 0 );

    int legacy_fire_warmth_bonus = units::to_legacy_bodypart_temp_delta( fire_warmth_bonus );
    optional( jo, was_loaded, "fire_warmth_bonus", legacy_fire_warmth_bonus, 0 );
    fire_warmth_bonus = units::from_legacy_bodypart_temp_delta( legacy_fire_warmth_bonus );

    mandatory( jo, was_loaded, "main_part", main_part );
    if( main_part == id ) {
        mandatory( jo, was_loaded, "connected_to", connected_to );
    } else {
        connected_to = main_part;
    }

    // turn off blindly copying-from to prevent accidental inconsistent opposites
    if( jo.has_string( "opposite_part" ) ) {
        mandatory( jo, was_loaded, "opposite_part", opposite_part );
    } else {
        opposite_part = id;
    }

    optional( jo, was_loaded, "windage_effect", windage_effect, efftype_id::NULL_ID() );
    optional( jo, was_loaded, "no_power_effect", no_power_effect, efftype_id::NULL_ID() );
    optional( jo, was_loaded, "smash_message", smash_message );
    optional( jo, was_loaded, "smash_efficiency", smash_efficiency, 0.5f );
    optional( jo, was_loaded, "pain_mod", pain_mod, 1.f );

    optional( jo, was_loaded, "hot_morale_mod", hot_morale_mod, 0.0 );
    optional( jo, was_loaded, "cold_morale_mod", cold_morale_mod, 0.0 );

    optional( jo, was_loaded, "feels_discomfort", feels_discomfort, true );

    optional( jo, was_loaded, "squeamish_penalty", squeamish_penalty, 0 );

    optional( jo, was_loaded, "bionic_slots", bionic_slots_, 0 );

    optional( jo, was_loaded, "flags", flags );
    optional( jo, was_loaded, "conditional_flags", conditional_flags );

    optional( jo, was_loaded, "encumbrance_threshold", encumbrance_threshold, 0 );
    optional( jo, was_loaded, "encumbrance_limit", encumbrance_limit, 100 );
    optional( jo, was_loaded, "health_limit", health_limit, 1 );
    optional( jo, was_loaded, "techniques", techniques );
    optional( jo, was_loaded, "technique_encumbrance_limit", technique_enc_limit, 50 );
    optional( jo, was_loaded, "bmi_encumbrance_threshold", bmi_encumbrance_threshold, 999 );
    optional( jo, was_loaded, "bmi_encumbrance_scalar", bmi_encumbrance_scalar, 0 );

    optional( jo, was_loaded, "power_efficiency", power_efficiency, 0 );

    optional( jo, was_loaded, "similar_bodypart", similar_bodypart );

    if( jo.has_member( "limb_scores" ) ) {
        limb_scores.clear();
        const JsonArray &jarr = jo.get_array( "limb_scores" );
        for( const JsonValue jval : jarr ) {
            bp_limb_score bpls;
            const limb_score_id id = limb_score_id( jval.get_array().get_string( 0 ) );
            bpls.score = jval.get_array().get_float( 1 );
            bpls.max = jval.get_array().size() > 2 ? jval.get_array().get_float( 2 ) : bpls.score;
            limb_scores[id] = bpls;
        }
    }

    if( jo.has_array( "effects_on_hit" ) ) {
        effects_on_hit.clear();
        for( const JsonObject effect_jo : jo.get_array( "effects_on_hit" ) ) {
            bp_onhit_effect eff;
            eff.load( effect_jo );
            effects_on_hit.push_back( eff );
        }
    }

    if( jo.has_array( "qualities" ) ) {
        qualities.clear();
        for( const JsonObject qual_jo : jo.get_array( "qualities" ) ) {
            bp_qualities_provided qual;
            qual.load( qual_jo );
            qualities.push_back( qual );
        }
    }

    if( jo.has_array( "temp_mod" ) ) {
        JsonArray temp_array = jo.get_array( "temp_mod" );
        temp_min = units::from_legacy_bodypart_temp_delta( temp_array.get_int( 0 ) );
        temp_max = units::from_legacy_bodypart_temp_delta( temp_array.get_int( 1 ) );
    }

    optional( jo, was_loaded, "unarmed_damage", damage );

    if( jo.has_object( "armor" ) ) {
        armor = resistances();
        armor = load_resistances_instance( jo.get_object( "armor" ) );
    }

    mandatory( jo, was_loaded, "side", part_side );

    mandatory( jo, was_loaded, "sub_parts", sub_parts );

    optional( jo, was_loaded, "encumbrance_per_weight", encumbrance_per_weight,
              encumbrance_per_weight_reader{} );
}

void bp_onhit_effect::load( const JsonObject &jo )
{
    mandatory( jo, false, "id", id );
    optional( jo, false, "global", global );
    optional( jo, false, "dmg_type", dtype, damage_type_id::NULL_ID() );
    optional( jo, false, "dmg_threshold", dmg_threshold, 1 );
    optional( jo, false, "dmg_scale_increment", scale_increment, 1.0f );
    optional( jo, false, "chance", chance, 100 );
    optional( jo, false, "chance_dmg_scaling", chance_dmg_scaling, 0.0f );
    optional( jo, false, "intensity", intensity, 1 );
    optional( jo, false, "intensity_dmg_scaling", intensity_dmg_scaling, 0.0f );
    optional( jo, false, "max_intensity", max_intensity, INT_MAX );
    optional( jo, false, "duration", duration, 1 );
    optional( jo, false, "duration_dmg_scaling", duration_dmg_scaling, 0.0f );
    optional( jo, false, "max_duration", max_duration, INT_MAX );
}

void bp_qualities_provided::load( const JsonObject &jo )
{
    mandatory( jo, false, "quality", quality );
    mandatory( jo, false, "level", level );
    optional( jo, false, "disable_percent", disable_percent, numeric_bound_reader<float> {0.f, 1.f},
              0.f );
}

void body_part_type::reset()
{
    body_part_factory.reset();
}

void body_part_type::finalize_all()
{
    body_part_factory.finalize();
}

void body_part_type::finalize()
{
    if( !damage.empty() ) {
        unarmed_bonus = true;
    }

    for( const wound_type &wd : wound_type::get_all() ) {
        if( wd.allowed_on_bodypart( id ) ) {

            std::vector final_damage_types = wd.damage_types;

            // if any of loaded damage types are derived from one used in wound definition, include it into
            // but only if derive_wounds is TRUE
            for( const damage_type &dt : damage_type::get_all() ) {
                for( const damage_type_id &wd_dt : wd.damage_types ) {
                    if( dt.derive_wounds && dt.derived_from.first == wd_dt ) {
                        final_damage_types.emplace_back( dt.id );
                    }
                }
            }

            const bp_wounds bpw = { wd.id, final_damage_types, wd.damage_required };
            potential_wounds.add( bpw, wd.weight );
        }
    }

    finalize_damage_map( armor.resist_vals );

    // populate combined_similar_bodyparts
    if( similar_bodypart.has_value() ) {
        // `head` is similar to `head_dragonfly`
        combined_similar_bodyparts[similar_bodypart.value()].emplace_back( id );
        // `head_dragonfly` is similar to `head`
        combined_similar_bodyparts[id].emplace_back( similar_bodypart.value() );
    }

}

void body_part_type::check_consistency()
{
    for( const body_part bp : all_body_parts ) {
        const bodypart_id &legacy_bp = convert_bp( bp );
        if( !legacy_bp.is_valid() ) {
            debugmsg( "Mandatory body part %s was not loaded", legacy_bp.c_str() );
        }
    }

    body_part_factory.check();
}

void body_part_type::check() const
{
    if( multiples_of > 1 && name_multiple.empty() ) {
        debugmsg( "Body part %s misses mandatory field 'name_multiple'", id.c_str() );
    }

    if( multiples_of == 1 && name.empty() ) {
        debugmsg( "Body part %s misses mandatory field 'name'", id.c_str() );
    }

    const body_part_type &under_token = convert_bp( token ).obj();
    if( this != &under_token && token != body_part::num_bp ) {
        debugmsg( "Body part %s has duplicate token %d, mapped to %s", id.c_str(), token,
                  under_token.id.c_str() );
    }

    if( !id.is_null() && main_part.is_null() ) {
        debugmsg( "Body part %s has unset main part", id.c_str() );
    }

    if( !id.is_null() && opposite_part.is_null() ) {
        debugmsg( "Body part %s has unset opposite part", id.c_str() );
    }

    if( !main_part.is_valid() ) {
        debugmsg( "Body part %s has invalid main part %s.", id.c_str(), main_part.c_str() );
    }

    if( !opposite_part.is_valid() ) {
        debugmsg( "Body part %s has invalid opposite part %s.", id.c_str(), opposite_part.c_str() );
    } else if( opposite_part->opposite_part != id ) {
        debugmsg( "Bodypart %s has opposite part %s, but it's opposite part is not %s but %s!",
                  id.str(), opposite_part.str(), id.str(), opposite_part->opposite_part.str() );
    }

    for( const std::pair<const limb_score_id, bp_limb_score> &bpls : limb_scores ) {
        if( !bpls.first.is_valid() ) {
            debugmsg( "Body part %s has invalid limb score %s.", id.str(), bpls.first.str() );
        }
        if( bpls.second.score > bpls.second.max ) {
            debugmsg( "Body part %s has higher %s score than max.", id.str(), bpls.first.str() );
        }
    }

    for( const std::pair<const damage_type_id, float> &dt : armor.resist_vals ) {
        if( !dt.first.is_valid() ) {
            debugmsg( "Invalid armor type \"%s\" for body part %s", dt.first.c_str(), id.c_str() );
        }
    }

    for( const damage_unit &dt : damage.damage_units ) {
        if( !dt.type.is_valid() ) {
            debugmsg( "Invalid unarmed_damage type \"%s\" for body part %s", dt.type.c_str(), id.c_str() );
        }
    }

    // Check that connected_to leads eventually to the root bodypart (currently always head),
    // without any loops
    std::unordered_set<bodypart_id> visited = { id };
    bodypart_id next = connected_to;
    while( !visited.count( next ) ) {
        visited.insert( next );
        next = next->connected_to;
    }

    if( next != next->connected_to ) {
        debugmsg( "Loop in body part connectedness starting from %s", id.str() );
    }

    if( !windage_effect.is_valid() ) {
        debugmsg( "Body part %s has invalid windage_effect %s", id.c_str(), windage_effect.c_str() );
    }
    if( !no_power_effect.is_valid() ) {
        debugmsg( "Body part %s has invalid no_power_effect %s", id.c_str(), no_power_effect.c_str() );
    }
}

float body_part_type::get_limb_score( const limb_score_id &id ) const
{
    const auto it = limb_scores.find( id );
    return it == limb_scores.end() ? 0.0f : it->second.score;
}

float body_part_type::get_limb_score_max( const limb_score_id &id ) const
{
    const auto it = limb_scores.find( id );
    return it == limb_scores.end() ? 0.0f : it->second.max;
}

bool body_part_type::has_limb_score( const limb_score_id &id ) const
{
    return limb_scores.count( id );
}

damage_instance body_part_type::unarmed_damage_instance() const
{
    return damage;
}

float body_part_type::unarmed_damage( const damage_type_id &dt ) const
{
    return damage.type_damage( dt );
}

float body_part_type::total_unarmed_damage() const
{
    return damage.total_damage();
}

float body_part_type::unarmed_arpen( const damage_type_id &dt ) const
{
    return damage.type_arpen( dt );
}

float body_part_type::damage_resistance( const damage_type_id &dt ) const
{
    return armor.type_resist( dt );
}

float body_part_type::damage_resistance( const damage_unit &du ) const
{
    return armor.get_effective_resist( du );
}

std::set<translation, localized_comparator> body_part_type::consolidate(
    std::vector<sub_bodypart_id> &covered )
{
    std::set<translation, localized_comparator> to_return;
    std::vector<bodypart_id> full_bps;

    //first try to compress sets of sub body parts together into a full limb
    for( size_t i = 0; i < covered.size(); i++ ) {
        const sub_bodypart_id &sbp = covered[i];
        if( sbp == sub_bodypart_id::NULL_ID() ) {
            // if we have already covered this continue
            continue;
        }

        // try to find all matching sublimbs from the parent
        bool found_all = true;
        for( const sub_bodypart_id &searching : sbp->parent->sub_parts ) {
            //skip secondary locations for this
            if( !searching->secondary &&
                std::find( covered.begin(), covered.end(), searching ) == covered.end() ) {
                found_all = false;
                break;
            }
        }

        // if found all consolidate all the limb bits together
        // TODO: shouldn't need so many loops to do this
        if( found_all ) {
            full_bps.emplace_back( sbp->parent );
            // set the initial to a skipped value
            for( const sub_bodypart_id &searching : sbp->parent->sub_parts ) {
                if( !searching->secondary ) {
                    auto sbp_it = std::find( covered.begin(), covered.end(), searching );
                    *sbp_it = sub_bodypart_id::NULL_ID();
                }
            }
        }
    }

    // now try and compress together matching limbs
    for( size_t i = 0; i < full_bps.size(); i++ ) {
        const bodypart_id &bp = full_bps[i];

        if( bp == bodypart_id::NULL_ID() ) {
            //its already been covered
            continue;
        }
        // bodyparts with no opposite are their own opposite
        if( bp->opposite_part == bp ) {
            // if no opposite don't look for one
            to_return.insert( bp->name_as_heading );
            continue;
        }
        auto bp_itt = std::find( full_bps.begin(), full_bps.end(), bp->opposite_part );
        if( bp_itt == full_bps.end() ) {
            // if we didn't find the match just add the limb we were just looking at
            to_return.insert( bp->name_as_heading );
            continue;
        }

        *bp_itt = bodypart_id::NULL_ID();
        to_return.insert( bp->name_as_heading_multiple );

    }

    for( size_t i = 0; i < covered.size(); i++ ) {
        const sub_bodypart_id &sbp = covered[i];
        if( sbp == sub_bodypart_id::NULL_ID() ) {
            // if we have already covered this value as a pair continue
            continue;
        }
        sub_bodypart_id temp;
        // if our sub part has an opposite
        if( sbp->opposite != sub_bodypart_id::NULL_ID() && sbp->opposite != sbp ) {
            temp = sbp->opposite;
        } else {
            // if it doesn't have an opposite add it to the return vector alone and continue
            to_return.insert( sbp->name );
            continue;
        }

        bool found = false;
        for( sub_bodypart_id &sbp_it : covered ) {
            // go through each body part and test if its partner is there as well
            if( temp == sbp_it ) {
                // add the multiple name not the single
                to_return.insert( sbp->name_multiple );
                found = true;
                // set the found part to a null value
                sbp_it = sub_bodypart_id::NULL_ID();
                break;
            }
        }
        // if we didn't find its pair print it normally
        if( !found ) {
            to_return.insert( sbp->name );
        }
    }

    return to_return;
}

std::set<translation, localized_comparator> body_part_type::consolidate(
    std::vector<bodypart_id> &covered )
{
    std::set<translation, localized_comparator> to_return;

    // now try and compress together matching limbs
    for( size_t i = 0; i < covered.size(); i++ ) {
        const bodypart_id &bp = covered[i];

        if( bp == bodypart_id::NULL_ID() ) {
            //its already been covered
            continue;
        }
        // bodyparts with no opposite are their own opposite
        if( bp->opposite_part == bp ) {
            // if no opposite don't look for one
            to_return.insert( bp->name_as_heading );
            continue;
        }
        auto bp_itt = std::find( covered.begin(), covered.end(), bp->opposite_part );
        if( bp_itt == covered.end() ) {
            // if we didn't find the match just add the limb we were just looking at
            to_return.insert( bp->name_as_heading );
            continue;
        }

        *bp_itt = bodypart_id::NULL_ID();
        to_return.insert( bp->name_as_heading_multiple );
    }

    return to_return;
}

std::vector<bodypart_id> body_part_type::get_all_combined_similar_bodyparts() const
{
    const auto found = combined_similar_bodyparts.find( id );

    if( found != combined_similar_bodyparts.end() ) {
        return found->second;
    }

    return std::vector<bodypart_id>();
}

bool body_part_type::can_bleed() const
{
    for( const auto &[wound, weight] : potential_wounds ) {
        if( wound.id->is_bleeding_wound() ) {
            return true;
        }
    }

    return false;
}

bool body_part_type::support_using_tourniquet() const
{
    if( !can_bleed() ) {
        return false;
    }

    if( !( has_type( bp_type::arm ) ||
           has_type( bp_type::hand ) ||
           has_type( bp_type::leg ) ||
           has_type( bp_type::foot ) ||
           has_type( bp_type::wing ) ||
           has_type( bp_type::tail ) ||
           has_type( bp_type::other ) ) ) {
        return false;
    }

    return true;
}

bool encumbrance_data::add_sub_location(
    const layer_level level, const sub_bodypart_id sbp )
{
    for( const sub_bodypart_id &layer_sbp : layer_penalty_details[static_cast<size_t>
            ( level )].covered_sub_parts ) {
        // if we find a location return true since we should add penalty
        if( sbp == layer_sbp ) {
            return true;
        }
    }
    // otherwise we should add it to the list
    layer_penalty_details[static_cast<size_t>( level )].covered_sub_parts.push_back( sbp );

    return false;
}

std::string body_part_name( const bodypart_id &bp, int number )
{
    const int final_amount = bp->multiples_of * number;

    // See comments in `body_part_type::load` about why these two strings are
    // not a single translation object with plural enabled.
    return final_amount > 1 ? bp->name_multiple.translated() : bp->name.translated();
}

std::string body_part_name_accusative( const bodypart_id &bp, int number )
{
    const int final_amount = bp->multiples_of * number;

    // See comments in `body_part_type::load` about why these two strings are
    // not a single translation object with plural enabled.
    return final_amount > 1 ? bp->accusative_multiple.translated() : bp->accusative.translated();
}

std::string body_part_name_as_heading( const bodypart_id &bp, int number )
{
    const int final_amount = bp->multiples_of * number;

    // See comments in `body_part_type::load` about why these two strings are
    // not a single translation object with plural enabled.
    return final_amount > 1 ? bp->name_as_heading_multiple.translated() :
           bp->name_as_heading.translated();
}

std::string n_gettext_bp( const bodypart_id &bp, const char *msg, const char *msg_plural,
                          std::size_t amt )
{
    const int final_amount = bp->multiples_of * amt;

    return n_gettext( msg, msg_plural, final_amount );
}

std::string body_part_hp_bar_ui_text( const bodypart_id &bp )
{
    return bp->hp_bar_ui_text.translated();
}

std::string encumb_text( const bodypart_id &bp )
{
    return bp->encumb_text.translated();
}

body_part_set body_part_set::unify_set( const body_part_set &rhs )
{
    for( const bodypart_id &i : rhs ) {
        if( !test( i ) ) {
            set( i );
        }
    }
    return *this;
}

body_part_set body_part_set::intersect_set( const body_part_set &rhs )
{
    body_part_set temp;
    for( const bodypart_id &j : rhs ) {
        if( test( j ) ) {
            temp.set( j );
        }
    }
    clear();
    unify_set( temp );
    return *this;
}

body_part_set body_part_set::substract_set( const body_part_set &rhs )
{
    for( const bodypart_id &j : rhs ) {
        if( test( j ) ) {
            reset( j );
        }
    }
    return *this;
}

body_part_set body_part_set::make_intersection( const body_part_set &rhs ) const
{
    body_part_set new_intersection;
    new_intersection.unify_set( *this );
    return new_intersection.intersect_set( rhs );
}

void body_part_set::fill( const std::vector<bodypart_id> &bps )
{
    for( const bodypart_id &bp : bps ) {
        parts.insert( bp );
    }
}

void body_part_set::serialize( JsonOut &s ) const
{
    s.write( parts );
}

void body_part_set::deserialize( const JsonValue &s )
{
    s.read( parts );
}

bodypart_id bodypart::get_id() const
{
    return id;
}

void bodypart::set_hp_to_max()
{
    hp_cur = hp_max;
}

bool bodypart::is_at_max_hp() const
{
    return hp_cur == hp_max;
}

float bodypart::get_wetness_percentage() const
{
    if( id->drench_max == 0 ) {
        return 0.0f;
    } else {
        return static_cast<float>( wetness ) / id->drench_max;
    }
}

bool bodypart::compare_encumbrance_data( const bodypart &bp ) const
{
    return encumb_data == bp.encumb_data;
}

int bodypart::get_layer_penalty() const
{
    return encumb_data.layer_penalty;
}

int bodypart::get_final_encumbrance( const Creature &mon ) const
{
    return std::max( 0.0, mon.enchantment_cache->modify_encumbrance( id, encumb_data.encumbrance ) );
}

int bodypart::get_encumbrance_threshold() const
{
    return id->encumbrance_threshold;
}

bool bodypart::is_limb_overencumbered( const Creature &mon ) const
{
    return get_final_encumbrance( mon ) >= id->encumbrance_limit;
}

bool bodypart::has_conditional_flag( const Creature &mon, const json_character_flag &flag ) const
{
    return id->conditional_flags.count( flag ) > 0 && hp_cur > id->health_limit &&
           !is_limb_overencumbered( mon );
}

std::set<matec_id> bodypart::get_limb_techs( const Creature &mon ) const
{
    std::set<matec_id> result;
    if( !x_in_y( get_final_encumbrance( mon ), id->technique_enc_limit ) &&
        hp_cur > id->health_limit ) {
        result.insert( id->techniques.begin(), id->techniques.end() );
    }
    return result;
}

std::vector<bp_onhit_effect> bodypart::get_onhit_effects( damage_type_id dtype ) const
{
    std::vector<bp_onhit_effect> result;
    for( const bp_onhit_effect &effect : id->effects_on_hit ) {
        if( effect.dtype == dtype || effect.dtype == damage_type_id::NULL_ID() ) {
            result.push_back( effect );
        }
    }
    return result;
}

float bodypart::wound_adjusted_limb_value( const float val, const limb_score_id &score ) const
{
    float percent = static_cast<float>( get_hp_cur() ) /
                    static_cast<float>( get_hp_max() );

    float wound_score_penalty_flat = 0.f;
    float wound_score_penalty_mult = 0.f;

    if( id->has_limb_score( score ) ) {
        for( const wound &wd : wounds ) {
            const auto [flat, mult] = wd.get_limb_score_penalty( score );
            wound_score_penalty_flat += flat;
            wound_score_penalty_mult += mult;
        }
    }

    // No HP penalty above 75%, clamp before applying wound penalties
    percent = std::min( 1.f, percent / 0.75f );

    float ret = val * percent;
    ret -= wound_score_penalty_flat;
    ret *= std::max( ( 1.f - wound_score_penalty_mult ), 0.f );

    // cannot return value higher than was passed
    return std::clamp( ret, 0.f, val );
}

float bodypart::encumb_adjusted_limb_value( const Creature &mon, const float val ) const
{
    int enc = get_final_encumbrance( mon );
    // Check if we're over our encumbrance limit, return 0 if so
    if( is_limb_overencumbered( mon ) ) {
        return 0;
    }
    // Reduce encumbrance by the limb's encumbrance threshold, limiting to 0
    enc = std::max( 0, ( enc - get_encumbrance_threshold() ) );
    // This is designed to get a 5% adjustment for an increase of 3 encumbrance, with further
    // adjustments decreasing to avoid a multiplier of 0 (or infinity if reciprocal).
    return val * 19.0f / ( 19.0f + enc / 3.0f );
}

float bodypart::skill_adjusted_limb_value( float val, int skill ) const
{
    const float mitigated_score = val * ( 1.0f + ( skill / 10.0f ) );
    return std::min( val, mitigated_score );
}

float bodypart::get_limb_score( const Creature &mon, const limb_score_id &score, int skill,
                                int override_encumb,
                                int override_wounds ) const
{
    bool process_wounds = override_wounds == 1 || ( override_wounds == -1 &&
                          score->affected_by_wounds() );
    bool process_encumb = override_encumb == 1 || ( override_encumb == -1 &&
                          score->affected_by_encumb() );

    float sc = id->get_limb_score( score );
    if( process_wounds ) {
        sc = wound_adjusted_limb_value( sc, score );
    }
    if( process_encumb ) {
        sc = encumb_adjusted_limb_value( mon, sc );
    }
    if( skill >= 0 ) {
        sc = skill_adjusted_limb_value( sc, skill );
    }
    return sc;
}

float bodypart::get_limb_score_max( const limb_score_id &score ) const
{
    return id->get_limb_score_max( score );
}

const std::vector<wound> &bodypart::get_wounds() const
{
    return wounds;
}

std::vector<wound> &bodypart::get_wounds()
{
    return wounds;
}

void bodypart::add_or_worsen_wound( const wound_type_id wd, const Character *who,
                                    dealt_damage_instance &ddi )
{
    wound wo = wound( wd, who, id, ddi );
    add_or_worsen_wound( wo, who, ddi );
}
float bodypart::get_wound_hp_damage_raw() const
{
    float total = 0.f;
    for( const wound &wd : wounds ) {
        total += wd.get_hp_damage();
    }
    return total;
}

int bodypart::get_wound_hp_damage() const
{
    return static_cast<int>( std::lround( get_wound_hp_damage_raw() ) );
}

void bodypart::add_or_worsen_wound( const wound &wd, const Character *who,
                                    dealt_damage_instance &ddi )
{
    const std::vector<wound_progress> &wound_progression = wd.type->wound_progression;

    // todo: move one_in( 2 ) to something more reasonable
    // maybe checking hit_size of a limb against some new wound size property?
    if( has_wound( wd.type ) && !wound_progression.empty() && one_in( 2 ) ) {
        for( const wound_progress &wdp : wound_progression ) {
            if( x_in_y( wdp.chance, 100 ) ) {
                const wound *old_wound = get_wound( wd.type );
                if( old_wound != nullptr ) {
                    wound new_wound = wound( wdp.id, who, id, ddi );
                    new_wound += *old_wound;

                    add_msg_debug( debugmode::DF_WOUNDS, "at bodypart %s, wound %s progresses to wound %s.",
                                   id.str(), wd.type.str(), new_wound.type.str() );

                    remove_wound( *old_wound );
                    add_wound( new_wound );
                    return;
                }
            }
        }
    }

    add_msg_debug( debugmode::DF_WOUNDS, "at bodypart %s, adding wound %s.", id.str(), wd.type.str() );
    add_wound( wd );
}

void bodypart::add_wound( const wound &wd )
{
    wounds.emplace_back( wd );
}

void bodypart::add_wound( const wound_type_id wd, const Character &who, float damage )
{
    wounds.emplace_back( wd, &who, id, damage );
}

void bodypart::add_wound( const wound_type_id wd, const Character &who, dealt_damage_instance &ddi )
{
    wounds.emplace_back( wd, &who, id, ddi );
}

bool bodypart::has_wounds() const
{
    return !wounds.empty();
}

bool bodypart::has_wound( const wound_type_id wd ) const
{
    for( const wound &wound : wounds ) {
        if( wound.type == wd ) {
            return true;
        }
    }
    return false;
}

bool bodypart::has_bleeding_wound() const
{
    return std::any_of( wounds.begin(), wounds.end(), []( const wound & wd ) {
        return wd.type->is_bleeding_wound();
    } );
}

std::optional<wound_severity> bodypart::get_bleeding_wound_severity() const
{
    if( !has_bleeding_wound() ) {
        return std::nullopt;
    } else {
        wound_severity severity = wound_severity::MINOR;

        for( const wound &wd : wounds ) {
            if( wd.type->is_bleeding_wound() && wd.type->severity > severity ) {
                severity = wd.type->severity;
            }
        }

        return severity;
    }
}

bool bodypart::has_fixable_wound() const
{
    return std::any_of( wounds.begin(), wounds.end(), []( const wound & wd ) {
        return wd.is_fixable();
    } );
}

wound *bodypart::get_wound( const wound_type_id wd_id )
{
    // picks the first one; maybe not desired?
    auto it = std::find_if( wounds.begin(), wounds.end(), [wd_id]( const wound & wd ) {
        return wd.type == wd_id;
    } );

    if( it == wounds.end() ) {
        debugmsg( "Tried to get wound %s from bodypart %s, but none were found", wd_id.str(), id.str() );
        return nullptr;
    }
    return &*it;
}

void bodypart::remove_wound( const wound &wd )
{
    const auto it = std::find( wounds.begin(), wounds.end(), wd );
    if( it != wounds.end() ) {
        wounds.erase( it );
    }
}

void bodypart::remove_wound( const wound_type_id wd )
{
    const auto it = std::find_if( wounds.begin(), wounds.end(), [wd]( const wound & existing_wound ) {
        return existing_wound.type == wd;
    } );
    if( it != wounds.end() ) {
        wounds.erase( it );
    }
}

void bodypart::remove_all_wounds()
{
    wounds.clear();
}

void bodypart::remove_all_wounds_of_type( const wound_type_id wd )
{
    wounds.erase( std::remove_if( wounds.begin(), wounds.end(), [wd]( const wound & existing_wound ) {
        return existing_wound.type == wd;
    } ), wounds.end() );
}

void bodypart::update_wounds( Character &who, time_duration time_passed )
{
    advance_wounds( who, to_seconds<float>( time_passed ),
                    wound_timer_filter{}, std::nullopt, /*is_passive=*/true );
}

float bodypart::advance_wounds( Character &who, const float dt_seconds,
                                const wound_timer_filter &filter,
                                const std::optional<size_t> wound_idx,
                                const bool is_passive )
{
    if( wounds.empty() || ( wound_idx.has_value() && *wound_idx >= wounds.size() ) ) {
        return 0.f;
    }

    const bodypart_id hp_bp_id = id->main_part;
    const bool restore_hp = dt_seconds > 0.f && ( hp_bp_id == id || who.has_part( hp_bp_id ) );
    const int dmg_before = restore_hp ? who.get_wound_hp_damage( hp_bp_id ) : 0;

    const size_t first = wound_idx.value_or( 0 );
    const size_t last = wound_idx.has_value() ? *wound_idx + 1 : wounds.size();

    float total_used = 0.f;
    std::vector<wound> to_add;

    for( size_t i = last; i > first; ) {
        --i;
        wound &current_wd = wounds[i];
        const wound_advance_result res = current_wd.advance_timers( &who, dt_seconds, filter, is_passive );
        total_used += res.seconds_used;

        if( !res.update.completed_timers.empty() ) {
            // Needed cause current_wd can get invalidated otherwise
            const wound_type_id old_type = current_wd.type;
            std::vector<effect_on_condition_id> pending_eocs;
            bool kill_character = false;

            for( const wound_type_progress_timer_id &timer_id : res.update.completed_timers ) {
                const wound_type_progress_timer *timer_ptr = get_progress_timer( timer_id );
                if( timer_ptr == nullptr ) {
                    continue;
                }
                const wound_type_progress_timer &timer = *timer_ptr;

                if( timer.to_wound.has_value() ) {
                    to_add.emplace_back( current_wd.handle_wound_transform( timer, who, id ) );
                }

                who.add_msg_if_player( string_format( timer.get_message(), body_part_name( id ) ) );

                pending_eocs.insert( pending_eocs.end(), timer.eocs.begin(), timer.eocs.end() );

                const bool deletes_wound = timer.has_flag( json_flag_DELETE_WOUND );
                if( deletes_wound ) {
                    wounds.erase( wounds.begin() + i );
                }

                if( timer.has_flag( json_flag_KILL_CHARACTER ) ) {
                    kill_character = true;
                }

                // Once this wound is deleted or kills character later timers on it do not fire
                if( deletes_wound || kill_character ) {
                    break;
                }
            }

            for( const effect_on_condition_id &eoc : pending_eocs ) {
                dialogue d( get_talker_for( who ), nullptr );
                write_var_value( var_type::context, "wound_id", &d, old_type.str() );
                write_var_value( var_type::context, "bp_id", &d, id.str() );
                d.amend_callstack( string_format( "Wound: %s, bodypart: %s, Character: %s", old_type.str(),
                                                  id.str(), who.disp_name() ) );
                eoc->activate_activation_only( d, "a wound timer" );
            }

            if( kill_character ) {
                who.die( &get_map(), nullptr );
            }
        }
    }

    for( const wound &new_wound : to_add ) {
        add_wound( new_wound );
    }

    if( restore_hp && total_used > 0.f && !who.is_dead_state() &&
        ( hp_bp_id == id || who.has_part( hp_bp_id ) ) ) {
        bodypart *hp_part = ( hp_bp_id == id ) ? this : who.get_part( hp_bp_id );
        if( hp_part->get_hp_cur() > 0 ) {
            const int dmg_after = who.get_wound_hp_damage( hp_bp_id );
            const int unlocked = dmg_before - dmg_after;
            const int cap = hp_part->get_hp_max() - dmg_after;
            if( unlocked > 0 && hp_part->get_hp_cur() < cap ) {
                const int new_hp = std::min( cap, hp_part->get_hp_cur() + unlocked );
                const int healed = new_hp - hp_part->get_hp_cur();
                if( healed > 0 ) {
                    hp_part->set_hp_cur( new_hp );
                    hp_part->mod_healed_total( healed );
                    get_event_bus().send<event_type::character_heals_damage>( who.getID(), healed );
                }
            }
        }
    }
    return total_used;
}

bool bodypart::is_within_wound_limit_for_bp( wound_type_id wound_id ) const
{
    if( wound_id->get_limit() == 0 ) {
        return true;
    }

    const std::vector present_wounds = get_wounds();
    const int amount = std::count_if( present_wounds.begin(),
    present_wounds.end(), [wound_id]( const wound & wd ) {
        return wd.type == wound_id;
    } );

    return amount < wound_id->get_limit();
}

int bodypart::get_hp_cur() const
{
    return hp_cur;
}

int bodypart::get_hp_max() const
{
    return hp_max;
}

int bodypart::get_healed_total() const
{
    return healed_total;
}

int bodypart::get_damage_bandaged() const
{
    return damage_bandaged;
}

int bodypart::get_damage_disinfected() const
{
    return damage_disinfected;
}

int bodypart::get_drench_capacity() const
{
    return id->drench_max;
}

int bodypart::get_wetness() const
{
    return wetness;
}

int bodypart::get_frostbite_timer() const
{
    return frostbite_timer;
}

units::temperature bodypart::get_temp_cur() const
{
    return temp_cur;
}

units::temperature bodypart::get_temp_conv() const
{
    return temp_conv;
}

int bodypart::get_bmi_encumbrance_threshold() const
{
    return id->bmi_encumbrance_threshold;
}

float bodypart::get_bmi_encumbrance_scalar() const
{
    return id->bmi_encumbrance_scalar;
}

std::array<int, NUM_WATER_TOLERANCE> bodypart::get_mut_drench() const
{
    return mut_drench;
}

float bodypart::get_hit_size() const
{
    return id->hit_size;
}

int bodypart::get_power_efficiency() const
{
    return id->power_efficiency;
}

void bodypart::set_hp_cur( int set )
{
    hp_cur = set;
}

void bodypart::set_hp_max( int set )
{
    hp_max = set;
}

void bodypart::set_healed_total( int set )
{
    healed_total = set;
}

void bodypart::set_damage_bandaged( int set )
{
    damage_bandaged = set;
}

void bodypart::set_damage_disinfected( int set )
{
    damage_disinfected = set;
}

void bodypart::set_encumbrance_data( const encumbrance_data &set )
{
    encumb_data = set;
}

float bodypart::get_damage_resistance( const damage_unit &du ) const
{
    float ret = id->damage_resistance( du );

    if( ret == 0.f ) {
        return ret;
    }

    for( const wound &wd : wounds ) {
        ret -= wd.get_armor_penalty( du.type );
    }

    return std::max( 0.f, ret );

}

float bodypart::get_damage_resistance( const damage_type_id &dt ) const
{
    float ret = id->damage_resistance( dt );

    if( ret == 0.f ) {
        return ret;
    }

    for( const wound &wd : wounds ) {
        ret -= wd.get_armor_penalty( dt );
    }

    return std::max( 0.f, ret );
}

void bodypart::set_mut_drench( const std::pair<water_tolerance, int> &set )
{
    if( set.first < WT_IGNORED || set.first > NUM_WATER_TOLERANCE ) {
        debugmsg( "Tried to use invalid water tolerance enum in set_mut_drench()." );
    }
    mut_drench[set.first] = set.second;
}

void bodypart::set_wetness( int set )
{
    wetness = set;
}

void bodypart::set_temp_cur( units::temperature set )
{
    temp_cur = set;
}

void bodypart::set_temp_conv( units::temperature set )
{
    temp_conv = set;
}

void bodypart::set_frostbite_timer( int set )
{
    frostbite_timer = set;
}

void bodypart::mod_hp_cur( int mod )
{
    hp_cur += mod;
}

void bodypart::mod_hp_max( int mod )
{
    hp_max += mod;
}

void bodypart::mod_healed_total( int mod )
{
    healed_total += mod;
}

void bodypart::mod_damage_bandaged( int mod )
{
    damage_bandaged += mod;
}

void bodypart::mod_damage_disinfected( int mod )
{
    damage_disinfected += mod;
}

void bodypart::mod_wetness( int mod )
{
    wetness += mod;
}

void bodypart::mod_temp_cur( units::temperature_delta mod )
{
    temp_cur += mod;
}

void bodypart::mod_temp_conv( units::temperature_delta mod )
{
    temp_conv += mod;
}

void bodypart::mod_frostbite_timer( int mod )
{
    frostbite_timer += mod;
}

void bodypart::serialize( JsonOut &json ) const
{
    json.start_object();
    json.member( "id", id );
    json.member( "hp_cur", hp_cur );
    json.member( "hp_max", hp_max );
    json.member( "healed_total", healed_total );
    json.member( "damage_bandaged", damage_bandaged );
    json.member( "damage_disinfected", damage_disinfected );

    json.member( "wetness", wetness );
    json.member( "temp_cur", units::to_legacy_bodypart_temp( temp_cur ) );
    json.member( "temp_conv", units::to_legacy_bodypart_temp( temp_conv ) );
    json.member( "frostbite_timer", frostbite_timer );

    json.member( "wounds", wounds );

    json.end_object();
}

void bodypart::deserialize( const JsonObject &jo )
{
    jo.read( "id", id, true );
    jo.read( "hp_cur", hp_cur, true );
    jo.read( "hp_max", hp_max, true );
    jo.read( "healed_total", healed_total );
    jo.read( "damage_bandaged", damage_bandaged, true );
    jo.read( "damage_disinfected", damage_disinfected, true );

    jo.read( "wetness", wetness, true );
    if( int legacy_temp_cur; jo.read( "temp_cur", legacy_temp_cur, true ) ) {
        temp_cur = units::from_legacy_bodypart_temp( legacy_temp_cur );
    }
    if( int legacy_temp_conv; jo.read( "temp_conv", legacy_temp_conv, true ) ) {
        temp_conv = units::from_legacy_bodypart_temp( legacy_temp_conv );
    }
    jo.read( "frostbite_timer", frostbite_timer, true );

    jo.read( "wounds", wounds );

}

void stat_hp_mods::load( const JsonObject &jsobj )
{
    optional( jsobj, was_loaded, "str_mod", str_mod, 3.0f );
    optional( jsobj, was_loaded, "dex_mod", dex_mod, 0.0f );
    optional( jsobj, was_loaded, "int_mod", int_mod, 0.0f );
    optional( jsobj, was_loaded, "per_mod", per_mod, 0.0f );

    optional( jsobj, was_loaded, "health_mod", health_mod, 0.0f );
}

void stat_hp_mods::deserialize( const JsonObject &jo )
{
    load( jo );
}
