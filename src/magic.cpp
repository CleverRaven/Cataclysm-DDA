#include "magic.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <ostream>
#include <set>
#include <utility>

#include "avatar.h"
#include "bodypart.h"
#include "calendar.h"
#include "cata_imgui.h"
#include "cata_utility.h"
#include "catacharset.h"
#include "character.h"
#include "character_id.h"
#include "color.h"
#include "condition.h"
#include "creature.h"
#include "creature_tracker.h"
#include "damage.h"
#include "debug.h"
#include "dialogue.h"
#include "enum_conversions.h"
#include "enums.h"
#include "event.h"
#include "event_bus.h"
#include "field.h"
#include "flexbuffer_json.h"
#include "game_constants.h"
#include "generic_factory.h"
#include "imgui/imgui.h"
#include "input_context.h"
#include "input_enums.h"
#include "inventory.h"
#include "item.h"
#include "json.h"
#include "localized_comparator.h"
#include "magic_enchantment.h"
#include "map.h"
#include "map_iterator.h"
#include "math_parser_jmath.h"
#include "messages.h"
#include "mongroup.h"
#include "monster.h"
#include "mtype.h"
#include "mutation.h"
#include "npc.h"
#include "npc_attack.h"
#include "output.h"
#include "pimpl.h"
#include "point.h"
#include "projectile.h"
#include "ranged.h"
#include "requirements.h"
#include "rng.h"
#include "sounds.h"
#include "string_formatter.h"
#include "talker.h"
#include "temp_crafting_inventory.h"
#include "text.h"
#include "text_snippets.h"
#include "translations.h"
#include "uilist.h"
#include "units.h"
#include "vehicle.h"
#include "vitamin.h"
#include "vpart_position.h"

struct species_type;

static const ammo_effect_str_id ammo_effect_MAGIC( "MAGIC" );

static const efftype_id effect_magic_channeling( "magic_channeling" );

static const json_character_flag json_flag_ALLOW_ADVANCED_SPELLS( "ALLOW_ADVANCED_SPELLS" );
static const json_character_flag json_flag_CANNOT_ATTACK( "CANNOT_ATTACK" );
static const json_character_flag json_flag_SILENT_SPELL( "SILENT_SPELL" );
static const json_character_flag json_flag_SUBTLE_SPELL( "SUBTLE_SPELL" );

static const proficiency_id proficiency_prof_concentration_basic( "prof_concentration_basic" );
static const proficiency_id
proficiency_prof_concentration_intermediate( "prof_concentration_intermediate" );
static const proficiency_id proficiency_prof_concentration_master( "prof_concentration_master" );

static const skill_id skill_spellcraft( "spellcraft" );

static const trait_id trait_NONE( "NONE" );

static std::map<spell_id, spell_migration> spell_migrations;

static std::string target_to_string( spell_target data )
{
    switch( data ) {
        case spell_target::ally:
            return pgettext( "Valid spell target", "ally" );
        case spell_target::hostile:
            return pgettext( "Valid spell target", "hostile" );
        case spell_target::self:
            return pgettext( "Valid spell target", "self" );
        case spell_target::ground:
            return pgettext( "Valid spell target", "ground" );
        case spell_target::none:
            return pgettext( "Valid spell target", "none" );
        case spell_target::item:
            return pgettext( "Valid spell target", "item" );
        case spell_target::field:
            return pgettext( "Valid spell target", "field" );
        case spell_target::vehicle:
            return pgettext( "Valid spell target", "vehicle" );
        case spell_target::num_spell_targets:
            break;
    }
    debugmsg( "Invalid valid_target" );
    return "THIS IS A BUG";
}

namespace io
{
// *INDENT-OFF*
template<>
std::string enum_to_string<spell_target>( spell_target data )
{
    switch( data ) {
        case spell_target::ally: return "ally";
        case spell_target::hostile: return "hostile";
        case spell_target::self: return "self";
        case spell_target::ground: return "ground";
        case spell_target::none: return "none";
        case spell_target::item: return "item";
        case spell_target::field: return "field";
        case spell_target::vehicle: return "vehicle";
        case spell_target::num_spell_targets: break;
    }
    cata_fatal( "Invalid valid_target" );
}
template<>
std::string enum_to_string<spell_shape>( spell_shape data )
{
    switch( data ) {
        case spell_shape::blast: return "blast";
        case spell_shape::cone: return "cone";
        case spell_shape::line: return "line";
        case spell_shape::num_shapes: break;
    }
    cata_fatal( "Invalid spell_shape" );
}
template<>
std::string enum_to_string<spell_flag>( spell_flag data )
{
    switch( data ) {
        case spell_flag::PERMANENT: return "PERMANENT";
        case spell_flag::PERMANENT_ALL_LEVELS: return "PERMANENT_ALL_LEVELS";
        case spell_flag::PERCENTAGE_DAMAGE: return "PERCENTAGE_DAMAGE";
        case spell_flag::SPLIT_DAMAGE: return "SPLIT_DAMAGE";
        case spell_flag::IGNORE_WALLS: return "IGNORE_WALLS";
        case spell_flag::NO_PROJECTILE: return "NO_PROJECTILE";
        case spell_flag::HOSTILE_SUMMON: return "HOSTILE_SUMMON";
        case spell_flag::HOSTILE_50: return "HOSTILE_50";
        case spell_flag::FRIENDLY_POLY: return "FRIENDLY_POLY";
        case spell_flag::POLYMORPH_GROUP: return "POLYMORPH_GROUP";
        case spell_flag::SILENT: return "SILENT";
        case spell_flag::NO_EXPLOSION_SFX: return "NO_EXPLOSION_SFX";
        case spell_flag::LOUD: return "LOUD";
        case spell_flag::VERBAL: return "VERBAL";
        case spell_flag::SOMATIC: return "SOMATIC";
        case spell_flag::NO_HANDS: return "NO_HANDS";
        case spell_flag::NO_LEGS: return "NO_LEGS";
        case spell_flag::UNSAFE_TELEPORT: return "UNSAFE_TELEPORT";
        case spell_flag::TARGET_TELEPORT: return "TARGET_TELEPORT";
        case spell_flag::SWAP_POS: return "SWAP_POS";
        case spell_flag::CONCENTRATE: return "CONCENTRATE";
        case spell_flag::TOUCH_REQUIRED: return "TOUCH_REQUIRED";
        case spell_flag::RANDOM_AOE: return "RANDOM_AOE";
        case spell_flag::RANDOM_DAMAGE: return "RANDOM_DAMAGE";
        case spell_flag::RANDOM_DURATION: return "RANDOM_DURATION";
        case spell_flag::RANDOM_TARGET: return "RANDOM_TARGET";
        case spell_flag::RANDOM_CRITTER: return "RANDOM_CRITTER";
        case spell_flag::MUTATE_TRAIT: return "MUTATE_TRAIT";
        case spell_flag::PAIN_NORESIST: return "PAIN_NORESIST";
        case spell_flag::SPAWN_GROUP: return "SPAWN_GROUP";
        case spell_flag::IGNITE_FLAMMABLE: return "IGNITE_FLAMMABLE";
        case spell_flag::NO_FAIL: return "NO_FAIL";
        case spell_flag::HIDDEN_SPELL: return "HIDDEN_SPELL";
        case spell_flag::WONDER: return "WONDER";
        case spell_flag::EXTRA_EFFECTS_FIRST: return "EXTRA_EFFECTS_FIRST";
        case spell_flag::MUST_HAVE_CLASS_TO_LEARN: return "MUST_HAVE_CLASS_TO_LEARN";
        case spell_flag::SPAWN_WITH_DEATH_DROPS: return "SPAWN_WITH_DEATH_DROPS";
        case spell_flag::NO_CORPSE_QUIET: return "NO_CORPSE_QUIET";
        case spell_flag::NON_MAGICAL: return "NON_MAGICAL";
        case spell_flag::PSIONIC: return "PSIONIC";
        case spell_flag::RECHARM: return "RECHARM";
        case spell_flag::CHARM_PET: return "CHARM_PET";
        case spell_flag::ANGERS_THE_TARGET: return "ANGERS_THE_TARGET";
        case spell_flag::EVOCATION_SPELL: return "EVOCATION_SPELL";
        case spell_flag::CHANNELING_SPELL: return "CHANNELING_SPELL";
        case spell_flag::CONJURATION_SPELL: return "CONJURATION_SPELL";
        case spell_flag::ENHANCEMENT_SPELL: return "ENHANCEMENT_SPELL";
        case spell_flag::ENERVATION_SPELL: return "ENERVATION_SPELL";
        case spell_flag::CONVEYANCE_SPELL: return "CONVEYANCE_SPELL";
        case spell_flag::RESTORATION_SPELL: return "RESTORATION_SPELL";
        case spell_flag::TRANSFORMATION_SPELL: return "TRANSFORMATION_SPELL";
        case spell_flag::LAST: break;
    }
    cata_fatal( "Invalid spell_flag" );
}
template<>
std::string enum_to_string<magic_energy_type>( magic_energy_type data )
{
    switch( data ) {
    case magic_energy_type::bionic: return "BIONIC";
    case magic_energy_type::hp: return "HP";
    case magic_energy_type::mana: return "MANA";
    case magic_energy_type::none: return "NONE";
    case magic_energy_type::stamina: return "STAMINA";
    case magic_energy_type::vitamin: return "VITAMIN";
    case magic_energy_type::last: break;
    }
    cata_fatal( "Invalid magic_energy_type" );
}
// *INDENT-ON*

} // namespace io

const std::optional<int> fake_spell::max_level_default = std::nullopt;
const int fake_spell::level_default = 0;
const bool fake_spell::self_default = false;
const int fake_spell::trigger_once_in_default = 1;

const skill_id spell_type::skill_default = skill_spellcraft;
// empty string
const requirement_id spell_type::spell_components_default;
const translation spell_type::message_default = to_translation( "You cast %s!" );
const translation spell_type::sound_description_default = to_translation( "an explosion." );
const sounds::sound_t spell_type::sound_type_default = sounds::sound_t::combat;
const bool spell_type::sound_ambient_default = false;
// empty string
const std::string spell_type::sound_id_default;
const std::string spell_type::sound_variant_default = "default";
// empty string
const std::string spell_type::effect_str_default;
const std::optional<field_type_id> spell_type::field_default = std::nullopt;
const int spell_type::field_chance_default = 1;
const int spell_type::min_field_intensity_default = 0;
const int spell_type::max_field_intensity_default = 0;
const float spell_type::field_intensity_increment_default = 0.0f;
const float spell_type::field_intensity_variance_default = 0.0f;
const int spell_type::min_accuracy_default = 20;
const float spell_type::accuracy_increment_default = 0.0f;
const int spell_type::max_accuracy_default = 20;
const int spell_type::min_damage_default = 0;
const float spell_type::damage_increment_default = 0.0f;
const int spell_type::max_damage_default = 0;
const int spell_type::min_range_default = 0;
const float spell_type::range_increment_default = 0.0f;
const int spell_type::max_range_default = 0;
const int spell_type::min_aoe_default = 0;
const float spell_type::aoe_increment_default = 0.0f;
const int spell_type::max_aoe_default = 0;
const int spell_type::min_dot_default = 0;
const float spell_type::dot_increment_default = 0.0f;
const int spell_type::max_dot_default = 0;
const int spell_type::min_duration_default = 0;
const int spell_type::duration_increment_default = 0;
const int spell_type::max_duration_default = 0;
const int spell_type::min_pierce_default = 0;
const float spell_type::pierce_increment_default = 0.0f;
const int spell_type::max_pierce_default = 0;
const float spell_type::min_bash_scaling_default = 0.0f;
const float spell_type::max_bash_scaling_default = 0.0f;
const float spell_type::bash_scaling_increment_default = 0.0f;
const int spell_type::base_energy_cost_default = 0;
const float spell_type::energy_increment_default = 0.0f;
const trait_id spell_type::spell_class_default = trait_NONE;
const magic_energy_type spell_type::energy_source_default = magic_energy_type::none;
const damage_type_id spell_type::dmg_type_default = damage_type_id::NULL_ID();
const int spell_type::multiple_projectiles_default = 0;
const int spell_type::difficulty_default = 0;
const int spell_type::max_level_default = 0;
const int spell_type::base_casting_time_default = 0;
const float spell_type::casting_time_increment_default = 0.0f;

// LOADING
// spell_type

namespace
{
generic_factory<spell_type> spell_factory( "spell" );
} // namespace

template<>
const spell_type &string_id<spell_type>::obj() const
{
    return spell_factory.obj( *this );
}

template<>
bool string_id<spell_type>::is_valid() const
{
    return spell_factory.is_valid( *this );
}

std::pair<int, int> spell_type::damage_at_max_level() const
{
    avatar guy;
    const_dialogue d( get_const_talker_for( guy ), nullptr );

    spell cur_spell( id );
    cur_spell.gain_levels( guy, 84 ); // 84 is just max possible spell level

    const int min = std::min( static_cast<float>( cur_spell.min_leveled_damage( guy ) ),
                              static_cast<float>( max_damage.evaluate( d ) ) ) * cur_spell.get_eoc_damage_multiplier();

    const int max = std::max( static_cast<float>( cur_spell.min_leveled_damage( guy ) ),
                              static_cast<float>( max_damage.evaluate( d ) ) ) * cur_spell.get_eoc_damage_multiplier();

    return std::make_pair( min, max );
}

std::pair<float, float> spell_type::calculate_damage_increment() const
{
    avatar min_guy;
    const_dialogue min_d( get_const_talker_for( min_guy ), nullptr );

    avatar max_guy;
    const_dialogue max_d( get_const_talker_for( max_guy ), nullptr );

    spell spell_0( id );
    spell spell_1( id );
    spell_1.gain_level( max_guy );

    const float spell_0_leveled = min_damage.evaluate( min_d ) + spell_0.get_effective_level() *
                                  damage_increment.evaluate( min_d );
    const float spell_1_leveled = min_damage.evaluate( max_d ) + spell_1.get_effective_level() *
                                  damage_increment.evaluate( max_d );

    const float min_0 = std::min( static_cast<float>( spell_0_leveled ),
                                  static_cast<float>( max_damage.evaluate( min_d ) ) ) * spell_0.get_eoc_damage_multiplier();
    const float min_1 = std::min( static_cast<float>( spell_1_leveled ),
                                  static_cast<float>( max_damage.evaluate( max_d ) ) ) * spell_1.get_eoc_damage_multiplier();

    const float max_0 = std::max( static_cast<float>( spell_0_leveled ),
                                  static_cast<float>( max_damage.evaluate( min_d ) ) ) * spell_0.get_eoc_damage_multiplier();
    const float max_1 = std::max( static_cast<float>( spell_1_leveled ),
                                  static_cast<float>( max_damage.evaluate( max_d ) ) ) * spell_1.get_eoc_damage_multiplier();

    return std::make_pair( min_1 - min_0, max_1 - max_0 );
}

void spell_type::load_spell( const JsonObject &jo, const std::string &src )
{
    spell_factory.load( jo, src );
}

void spell_type::finalize_all()
{
    spell_factory.finalize();
}

static std::string moves_to_string( const int moves )
{
    if( moves < to_moves<int>( 2_seconds ) ) {
        return string_format( n_gettext( "%d move", "%d moves", moves ), moves );
    } else {
        return to_string( time_duration::from_moves( moves ) );
    }
}

void spell_type::load( const JsonObject &jo, std::string_view src )
{
    src_mod = mod_id( src );
    mandatory( jo, was_loaded, "name", name );
    mandatory( jo, was_loaded, "description", description );
    optional( jo, was_loaded, "skill", skill, skill_default );
    optional( jo, was_loaded, "teachable", teachable, true );
    optional( jo, was_loaded, "components", spell_components, spell_components_default );
    optional( jo, was_loaded, "message", message, message_default );
    optional( jo, was_loaded, "sound_description", sound_description, sound_description_default );
    optional( jo, was_loaded, "sound_type", sound_type, sound_type_default );
    optional( jo, was_loaded, "sound_ambient", sound_ambient, sound_ambient_default );
    optional( jo, was_loaded, "sound_id", sound_id, sound_id_default );
    optional( jo, was_loaded, "sound_variant", sound_variant, sound_variant_default );
    mandatory( jo, was_loaded, "effect", effect_name );
    const auto found_effect = spell_effect::effect_map.find( effect_name );
    if( found_effect == spell_effect::effect_map.cend() ) {
        effect = spell_effect::none;
        debugmsg( "ERROR: spell %s has invalid effect %s", id.c_str(), effect_name );
    } else {
        effect = found_effect->second;
    }
    mandatory( jo, was_loaded, "shape", spell_area );
    spell_area_function = spell_effect::shape_map.at( spell_area );

    const auto targeted_monster_ids_reader = string_id_reader<::mtype> {};
    optional( jo, was_loaded, "targeted_monster_ids", targeted_monster_ids,
              targeted_monster_ids_reader );

    const auto targeted_monster_species_reader = string_id_reader<::species_type> {};
    optional( jo, was_loaded, "targeted_monster_species", targeted_species_ids,
              targeted_monster_species_reader );

    const auto ignored_monster_species_reader = string_id_reader<::species_type> {};
    optional( jo, was_loaded, "ignored_monster_species", ignored_species_ids,
              ignored_monster_species_reader );




    const auto trigger_reader = enum_flags_reader<spell_target> { "valid_targets" };
    mandatory( jo, was_loaded, "valid_targets", valid_targets, trigger_reader );

    if( jo.has_member( "caster_condition" ) ) {
        read_condition( jo, "caster_condition", caster_condition, false );
        has_caster_condition = true;
    }
    optional( jo, was_loaded, "caster_condition_fail_message", caster_condition_fail_message_ );

    if( jo.has_member( "target_condition" ) ) {
        read_condition( jo, "target_condition", target_condition, false );
        has_target_condition = true;
    }
    optional( jo, was_loaded, "target_condition_fail_message", target_condition_fail_message_ );

    optional( jo, was_loaded, "extra_effects", additional_spells );

    optional( jo, was_loaded, "affected_body_parts", affected_bps );

    if( jo.has_array( "flags" ) ) {
        for( auto &flag : jo.get_string_array( "flags" ) ) {
            // Save all provided flags as strings in spell_type.flags
            // If the flag is listed as a possible enum of type spell_flag, we also save it to spell_type.spell_tags
            flags.insert( flag );
            std::optional<spell_flag> f = io::string_to_enum_optional<spell_flag>( flag );
            if( f.has_value() ) {
                spell_tags.set( f.value() );
            }
        }
    } else if( jo.has_string( "flags" ) ) {
        const std::string flag = jo.get_string( "flags" );
        flags.insert( flag );
        std::optional<spell_flag> f = io::string_to_enum_optional<spell_flag>( flag );
        if( f.has_value() ) {
            spell_tags.set( f.value() );
        }
    }

    optional( jo, was_loaded, "effect_str", effect_str, effect_str_default );

    std::string field_input;
    // Because the field this is loading into is not part of this type,
    // the default value will not be supplied when using copy-from if we pass was_loaded
    // So just pass false instead
    optional( jo, false, "field_id", field_input, "none" );
    if( field_input != "none" ) {
        field = field_type_id( field_input );
    }
    optional( jo, was_loaded, "field_chance", field_chance, field_chance_default );
    optional( jo, was_loaded, "min_field_intensity", min_field_intensity, min_field_intensity_default );
    optional( jo, was_loaded, "max_field_intensity", max_field_intensity, max_field_intensity_default );
    optional( jo, was_loaded, "field_intensity_increment", field_intensity_increment,
              field_intensity_increment_default );
    optional( jo, was_loaded, "field_intensity_variance", field_intensity_variance,
              field_intensity_variance_default );
    optional( jo, was_loaded, "min_accuracy", min_accuracy, min_accuracy_default );
    optional( jo, was_loaded, "accuracy_increment", accuracy_increment, accuracy_increment_default );
    optional( jo, was_loaded, "max_accuracy", max_accuracy, max_accuracy_default );
    optional( jo, was_loaded, "min_damage", min_damage, min_damage_default );
    optional( jo, was_loaded, "damage_increment", damage_increment, damage_increment_default );
    optional( jo, was_loaded, "max_damage", max_damage, max_damage_default );
    optional( jo, was_loaded, "min_range", min_range, min_range_default );
    optional( jo, was_loaded, "range_increment", range_increment, range_increment_default );
    optional( jo, was_loaded, "max_range", max_range, max_range_default );
    optional( jo, was_loaded, "min_aoe", min_aoe, min_aoe_default );
    optional( jo, was_loaded, "aoe_increment", aoe_increment, aoe_increment_default );
    optional( jo, was_loaded, "max_aoe", max_aoe, max_aoe_default );
    optional( jo, was_loaded, "min_dot", min_dot, min_dot_default );
    optional( jo, was_loaded, "dot_increment", dot_increment, dot_increment_default );
    optional( jo, was_loaded, "max_dot", max_dot, max_dot_default );
    optional( jo, was_loaded, "min_duration", min_duration, min_duration_default );
    optional( jo, was_loaded, "duration_increment", duration_increment, duration_increment_default );
    optional( jo, was_loaded, "max_duration", max_duration, max_duration_default );
    optional( jo, was_loaded, "min_pierce", min_pierce, min_pierce_default );
    optional( jo, was_loaded, "pierce_increment", pierce_increment, pierce_increment_default );
    optional( jo, was_loaded, "max_pierce", max_pierce, max_pierce_default );
    optional( jo, was_loaded, "min_bash_scaling", min_bash_scaling, min_bash_scaling_default );
    optional( jo, was_loaded, "bash_scaling_increment", bash_scaling_increment,
              bash_scaling_increment_default );
    optional( jo, was_loaded, "max_bash_scaling", max_bash_scaling, max_bash_scaling_default );
    optional( jo, was_loaded, "base_energy_cost", base_energy_cost, base_energy_cost_default );
    optional( jo, was_loaded, "final_energy_cost", final_energy_cost, base_energy_cost );
    optional( jo, was_loaded, "energy_increment", energy_increment, energy_increment_default );

    optional( jo, was_loaded, "spell_class", spell_class, spell_class_default );
    if( jo.has_string( "energy_source" ) ) {
        mandatory( jo, was_loaded, "energy_source", energy_source );
    } else if( jo.has_object( "energy_source" ) ) {
        const JsonObject jo_energy = jo.get_object( "energy_source" );
        mandatory( jo_energy, was_loaded, "type", energy_source );
        optional( jo_energy, was_loaded, "vitamin", vitamin_energy_source_ );
        optional( jo_energy, was_loaded, "color", energy_color_, nc_color_reader{}, c_cyan );
    }

    if( jo.has_object( "channel_data" ) ) {
        const JsonObject jo_channel_data = jo.get_object( "channel_data" );
        mandatory( jo_channel_data, was_loaded, "max_channel_turns", channelling_turns );
        optional( jo_channel_data, was_loaded, "channel_uses_energy", channel_uses_energy, false );
        mandatory( jo_channel_data, was_loaded, "channel_spell", channel_spell );
        mandatory( jo_channel_data, was_loaded, "channel_end_spell", channel_end_spell );
        optional( jo_channel_data, was_loaded, "channel_interrupt_spell", channel_interrupt_spell, "" );
    }

    optional( jo, was_loaded, "damage_type", dmg_type, dmg_type_default );
    optional( jo, was_loaded, "get_level_formula_id", get_level_formula_id );
    optional( jo, was_loaded, "exp_for_level_formula_id", exp_for_level_formula_id );
    optional( jo, was_loaded, "magic_type", magic_type );
    optional( jo, was_loaded, "max_book_level", max_book_level );
    if( ( get_level_formula_id.has_value() && !exp_for_level_formula_id.has_value() ) ||
        ( !get_level_formula_id.has_value() && exp_for_level_formula_id.has_value() ) ) {
        debugmsg( "spell id:%s has a get_level_formula_id or exp_for_level_formula_id but not the other!  This breaks the calculations for xp/level!",
                  id.c_str() );
    }
    optional( jo, was_loaded, "difficulty", difficulty, difficulty_default );
    optional( jo, was_loaded, "multiple_projectiles", multiple_projectiles,
              multiple_projectiles_default );
    optional( jo, was_loaded, "max_level", max_level, max_level_default );
    optional( jo, was_loaded, "base_casting_time", base_casting_time, base_casting_time_default );
    optional( jo, was_loaded, "final_casting_time", final_casting_time, base_casting_time );
    optional( jo, was_loaded, "max_damage", max_damage, max_damage_default );
    optional( jo, was_loaded, "casting_time_increment", casting_time_increment,
              casting_time_increment_default );

    for( const JsonMember member : jo.get_object( "learn_spells" ) ) {
        learn_spells.insert( std::pair<std::string, int>( member.name(), member.get_int() ) );
    }
}

static bool spell_infinite_loop_check( std::set<spell_id> spell_effects, const spell_id &sp )
{
    if( spell_effects.count( sp ) ) {
        return true;
    }
    spell_effects.emplace( sp );

    std::set<spell_id> unique_spell_list;
    for( const fake_spell &fake_sp : sp->additional_spells ) {
        unique_spell_list.emplace( fake_sp.id );
    }

    for( const spell_id &other_sp : unique_spell_list ) {
        if( spell_infinite_loop_check( spell_effects, other_sp ) ) {
            return true;
        }
    }
    return false;
}

void spell_type::check_consistency()
{
    for( const spell_type &sp_t : get_all() ) {
        if( sp_t.effect_name == "summon_vehicle" ) {
            if( !sp_t.effect_str.empty() && !vproto_id( sp_t.effect_str ).is_valid() ) {
                debugmsg( "ERROR %s specifies a vehicle to summon, but vehicle %s is not valid", sp_t.id.c_str(),
                          sp_t.effect_str );
            }
        }
        std::set<spell_id> spell_effect_list;
        if( spell_infinite_loop_check( spell_effect_list, sp_t.id ) ) {
            debugmsg( "ERROR: %s has infinite loop in extra_effects", sp_t.id.c_str() );
        }
        if( sp_t.spell_tags[spell_flag::WONDER] && sp_t.additional_spells.empty() ) {
            debugmsg( "ERROR: %s has WONDER flag but no spells to choose from!", sp_t.id.c_str() );
        }
        if( sp_t.get_energy_source() == magic_energy_type::vitamin &&
            sp_t.vitamin_energy_source() == vitamin_id::NULL_ID() ) {
            debugmsg( R"(spell %s uses energy_source "VITAMIN", but doesn't specify the "vitamin" id)",
                      sp_t.id.c_str() );
        }
        if( sp_t.get_energy_source() != magic_energy_type::vitamin &&
            sp_t.vitamin_energy_source() != vitamin_id::NULL_ID() ) {
            debugmsg( R"(spell %s specifies "vitamin" field, but doesn't use the vitamin energy source)",
                      sp_t.id.c_str() );
        }

        if( !sp_t.spell_class.is_valid() && sp_t.spell_class.str() != "NONE" ) {
            debugmsg( R"(ERROR: %s has invalid spell class "%s"!)", sp_t.id.c_str(), sp_t.spell_class.c_str() );
        }

        if( !sp_t.targeted_monster_ids.empty() ) {
            for( const auto &targeted_monster : sp_t.targeted_monster_ids ) {
                if( !targeted_monster.is_valid() ) {
                    debugmsg( R"(ERROR: %s target monster with invalid id "%s"!)", sp_t.id.c_str(),
                              targeted_monster.str() );
                }
            }
        }

        if( sp_t.spell_tags[spell_flag::TOUCH_REQUIRED] && sp_t.spell_tags[spell_flag::NO_HANDS] ) {
            debugmsg( "ERROR: %s has both TOUCH_REQUIRED and NO_HANDS flags!", sp_t.id.c_str() );
        }

        if( !sp_t.targeted_species_ids.empty() ) {
            for( const auto &targeted_species : sp_t.targeted_species_ids ) {
                if( !targeted_species.is_valid() ) {
                    debugmsg( R"(ERROR: %s target species with invalid id "%s"!)", sp_t.id.c_str(),
                              targeted_species.str() );
                }
            }
        }

        if( ( sp_t.effect_name == "summon" || sp_t.effect_name == "spawn_item" ||
              sp_t.effect_name == "summon_monster" ) &&
            !sp_t.spell_tags[spell_flag::PERMANENT] &&
            !sp_t.spell_tags[spell_flag::PERMANENT_ALL_LEVELS] &&
            sp_t.max_duration.is_constant() && sp_t.max_duration.constant() == 0 &&
            sp_t.min_duration.is_constant() && sp_t.min_duration.constant() == 0 ) {
            debugmsg( "spell %s uses effect \"%s\" but has zero duration without PERMANENT flag",
                      sp_t.id.c_str(), sp_t.effect_name );
        }

        if( sp_t.exp_for_level_formula_id.has_value() &&
            sp_t.exp_for_level_formula_id.value()->num_params != 1 ) {
            debugmsg( "ERROR: %s exp_for_level_formula_id has params that != 1!", sp_t.id.c_str() );
        }
        if( sp_t.get_level_formula_id.has_value() && sp_t.get_level_formula_id.value()->num_params != 1 ) {
            debugmsg( "ERROR: %s get_level_formula_id has params that != 1!", sp_t.id.c_str() );
        }
    }
}

const std::vector<spell_type> &spell_type::get_all()
{
    return spell_factory.get_all();
}

void spell_type::reset_all()
{
    spell_factory.reset();
}

bool spell_type::is_valid() const
{
    return spell_factory.is_valid( this->id );
}

// spell

spell::spell( spell_id sp, int xp, int level_adjustment ) :
    type( sp ),
    experience( xp ),
    temp_level_adjustment( level_adjustment )
{}

void spell::set_message( const translation &msg )
{
    alt_message = msg;
}

spell_id spell::id() const
{
    return type;
}

trait_id spell::spell_class() const
{
    return type->spell_class;
}

skill_id spell::skill() const
{
    return type->skill;
}

int spell::field_intensity( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return std::min( static_cast<int>( type->max_field_intensity.evaluate( d ) ),
                     static_cast<int>( type->min_field_intensity.evaluate( d ) + std::round( get_effective_level() *
                                       type->field_intensity_increment.evaluate( d ) ) ) );
}

double spell::bash_scaling( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    const double leveled_scaling = type->min_bash_scaling.evaluate( d ) +  get_effective_level() *
                                   type->bash_scaling_increment.evaluate( d );
    if( has_flag( spell_flag::RANDOM_DAMAGE ) ) {
        return rng( std::min( leveled_scaling,
                              static_cast<double>( type->max_bash_scaling.evaluate( d ) ) ),
                    std::max( leveled_scaling,
                              static_cast<double>( type->max_bash_scaling.evaluate( d ) ) ) );
    } else {
        if( type->max_bash_scaling.evaluate( d ) >= type->min_bash_scaling.evaluate( d ) ) {
            return std::min( leveled_scaling, static_cast<double>( type->max_bash_scaling.evaluate( d ) ) );
        } else {
            return std::max( leveled_scaling, static_cast<double>( type->max_bash_scaling.evaluate( d ) ) );
        }
    }
}

float spell::get_eoc_damage_multiplier() const
{
    return temp_damage_multiplyer;
}

int spell::min_leveled_damage( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return type->min_damage.evaluate( d ) + std::round( get_effective_level() *
            type->damage_increment.evaluate(
                d ) );
}

float spell::dps( const Character &caster, const Creature & ) const
{
    if( type->effect_name != "attack" ) {
        return 0.0f;
    }
    const float time_modifier = 100.0f / casting_time( caster );
    const float failure_modifier = 1.0f - spell_fail( caster );
    const float raw_dps = damage( caster ) + damage_dot( caster ) * duration_turns( caster ) / 1_turns;
    // TODO: calculate true dps with armor and resistances and any caster bonuses
    return raw_dps * time_modifier * failure_modifier;
}

int spell::damage( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    const int leveled_damage = min_leveled_damage( caster );

    if( has_flag( spell_flag::RANDOM_DAMAGE ) ) {
        return rng( std::min( leveled_damage, static_cast<int>( type->max_damage.evaluate( d ) ) ),
                    std::max( leveled_damage,
                              static_cast<int>( type->max_damage.evaluate( d ) ) ) ) * temp_damage_multiplyer;
    } else {
        if( type->min_damage.evaluate( d ) >= 0 ||
            type->max_damage.evaluate( d ) >= type->min_damage.evaluate( d ) ) {
            return std::min( leveled_damage,
                             static_cast<int>( type->max_damage.evaluate( d ) ) ) * temp_damage_multiplyer;
        } else { // if it's negative, min and max work differently
            return std::max( leveled_damage,
                             static_cast<int>( type->max_damage.evaluate( d ) ) ) * temp_damage_multiplyer;
        }
    }
}

int spell::min_leveled_accuracy( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return type->min_accuracy.evaluate( d ) + std::round( get_effective_level() *
            type->accuracy_increment.evaluate( d ) );
}

int spell::accuracy( Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    const int leveled_accuracy = min_leveled_accuracy( caster );
    if( type->min_accuracy.evaluate( d ) >= 0 ||
        type->max_accuracy.evaluate( d ) >= type->min_accuracy.evaluate( d ) ) {
        return std::min( leveled_accuracy, static_cast<int>( type->max_accuracy.evaluate( d ) ) );
    } else { // if it's negative, min and max work differently
        return std::max( leveled_accuracy, static_cast<int>( type->max_accuracy.evaluate( d ) ) );
    }
}

double spell::min_leveled_dot( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return type->min_dot.evaluate( d ) + std::round( get_effective_level() *
            type->dot_increment.evaluate( d ) );
}

double spell::damage_dot( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    const double leveled_dot = min_leveled_dot( caster );
    if( type->min_dot.evaluate( d ) >= 0.0 ||
        type->max_dot.evaluate( d ) >= type->min_dot.evaluate( d ) ) {
        return std::min( leveled_dot, type->max_dot.evaluate( d ) );
    } else { // if it's negative, min and max work differently
        return std::max( leveled_dot, type->max_dot.evaluate( d ) );
    }
}

damage_over_time_data spell::damage_over_time( const std::vector<bodypart_id> &bps,
        const Creature &caster ) const
{
    damage_over_time_data temp;
    temp.bps = bps;
    temp.duration = duration_turns( caster );
    temp.amount = damage_dot( caster );
    temp.type = dmg_type();
    return temp;
}

std::string spell::damage_string( const Character &caster ) const
{
    std::string damage_string;
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    if( has_flag( spell_flag::RANDOM_DAMAGE ) ) {
        damage_string = string_format( "%d-%d", min_leveled_damage( caster ),
                                       static_cast<int>( type->max_damage.evaluate( d ) ) );
    } else {
        const int dmg = damage( caster );
        if( dmg >= 0 ) {
            damage_string = string_format( "%d", dmg );
        } else {
            damage_string = string_format( "+%d", std::abs( dmg ) );
        }
    }
    if( has_flag( spell_flag::PERCENTAGE_DAMAGE ) ) {
        damage_string = string_format( "%s%% %s", damage_string, _( "of current HP" ) );
    }
    return damage_string;
}

std::optional<tripoint_bub_ms> spell::select_target( Creature *source )
{
    const map &here = get_map();

    tripoint_bub_ms target = source->pos_bub();
    bool target_is_valid = false;
    if( range( *source ) > 0 && !is_valid_target( spell_target::none ) &&
        !has_flag( spell_flag::RANDOM_TARGET ) ) {
        if( source->is_avatar() ) {
            do {
                avatar &source_avatar = *source->as_avatar();
                std::vector<tripoint_bub_ms> trajectory = target_handler::mode_spell( source_avatar, *this, true,
                        true );
                if( !trajectory.empty() ) {
                    target = trajectory.back();
                    target_is_valid = is_valid_target( source_avatar, target );
                    if( !( is_valid_target( spell_target::ground ) || source_avatar.sees( here, target ) ) ) {
                        target_is_valid = false;
                    }
                } else {
                    target_is_valid = false;
                }
                if( !target_is_valid ) {
                    if( query_yn( _( "Stop targeting?  Time spent will be lost." ) ) ) {
                        return std::nullopt;
                    }
                }
            } while( !target_is_valid );
        } else if( source->is_npc() ) {
            npc &source_npc = *source->as_npc();
            npc_attack_spell npc_spell( id() );
            // recalculate effectiveness because it's been a few turns since the npc started casting.
            const npc_attack_rating effectiveness = npc_spell.evaluate( source_npc,
                                                    source_npc.last_target.lock().get() );
            if( effectiveness < 0 ) {
                add_msg_debug( debugmode::debug_filter::DF_NPC, "%s cancels casting %s, target lost",
                               source_npc.disp_name(), name() );
                return std::nullopt;
            } else {
                target = effectiveness.target();
            }
        } // TODO: move monster spell attack targeting here
    } else if( has_flag( spell_flag::RANDOM_TARGET ) ) {
        const std::optional<tripoint_bub_ms> target_ = random_valid_target( *source, source->pos_bub() );
        if( !target_ ) {
            if( !type->description.empty() ) {
                source->add_msg_if_player( game_message_params{ m_bad, gmf_bypass_cooldown },
                                           _( "You can't find a suitable target." ) );
            }
            return std::nullopt;
        }
        target = *target_;
    }
    return target;
}

int spell::min_leveled_aoe( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return type->min_aoe.evaluate( d ) + std::round( get_effective_level() *
            type->aoe_increment.evaluate( d ) );
}

int spell::aoe( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    const int leveled_aoe = min_leveled_aoe( caster );
    int return_value;

    if( has_flag( spell_flag::RANDOM_AOE ) ) {
        return_value = rng( std::min( leveled_aoe, static_cast<int>( type->max_aoe.evaluate( d ) ) ),
                            std::max( leveled_aoe, static_cast<int>( type->max_aoe.evaluate( d ) ) ) );
    } else {
        if( type->max_aoe.evaluate( d ) >= type->min_aoe.evaluate( d ) ) {
            return_value = std::min( leveled_aoe, static_cast<int>( type->max_aoe.evaluate( d ) ) );
        } else {
            return_value = std::max( leveled_aoe, static_cast<int>( type->max_aoe.evaluate( d ) ) );
        }
    }
    return return_value * temp_aoe_multiplyer;
}

std::set<tripoint_bub_ms> spell::effect_area( const spell_effect::override_parameters &params,
        const tripoint_bub_ms &source, const tripoint_bub_ms &target ) const
{
    return type->spell_area_function( params, source, target );
}

std::set<tripoint_bub_ms> spell::effect_area( const tripoint_bub_ms &source,
        const tripoint_bub_ms &target, const Creature &caster ) const
{
    return effect_area( spell_effect::override_parameters( *this, caster ), source, target );
}

bool spell::in_aoe( const tripoint_bub_ms &source, const tripoint_bub_ms &target,
                    const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    if( has_flag( spell_flag::RANDOM_AOE ) ) {
        return rl_dist( source, target ) <= type->max_aoe.evaluate( d );
    } else {
        return rl_dist( source, target ) <= aoe( caster );
    }
}

std::string spell::aoe_string( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    if( has_flag( spell_flag::RANDOM_AOE ) ) {
        return string_format( "%d-%d", min_leveled_aoe( caster ),
                              static_cast<int>( type->max_aoe.evaluate( d ) ) );
    } else {
        return string_format( "%d", aoe( caster ) );
    }
}

int spell::range( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    const int leveled_range = type->min_range.evaluate( d ) + std::round( get_effective_level() *
                              type->range_increment.evaluate( d ) );
    float range;
    if( type->max_range.evaluate( d ) >= type->min_range.evaluate( d ) ) {
        range = std::min( leveled_range, static_cast<int>( type->max_range.evaluate( d ) ) );
    } else {
        range = std::max( leveled_range, static_cast<int>( type->max_range.evaluate( d ) ) );
    }
    return std::max( range * temp_range_multiplyer, 0.0f );
}

std::vector<tripoint_bub_ms> spell::targetable_locations( const Character &source ) const
{

    const tripoint_bub_ms char_pos = source.pos_bub();
    const bool select_ground = is_valid_target( spell_target::ground );
    const bool ignore_walls = has_flag( spell_flag::NO_PROJECTILE );
    map &here = get_map();

    // TODO: put this in a namespace for reuse
    const auto has_obstruction = [&]( const tripoint_bub_ms & at ) {
        for( const tripoint_bub_ms &line_point : line_to( char_pos, at ) ) {
            if( here.impassable( line_point ) ) {
                return true;
            }
        }
        return false;
    };

    std::vector<tripoint_bub_ms> selectable_targets;
    for( const tripoint_bub_ms &query : here.points_in_radius( char_pos, range( source ) ) ) {
        if( !ignore_walls && has_obstruction( query ) ) {
            // it's blocked somewhere!
            continue;
        }

        if( !select_ground ) {
            if( !source.sees( here, query ) ) {
                // can't target a critter you can't see
                continue;
            }
        }

        if( is_valid_target( source, query ) ) {
            selectable_targets.push_back( query );
        }
    }
    return selectable_targets;
}

int spell::min_leveled_duration( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return type->min_duration.evaluate( d ) + std::round( get_effective_level() *
            type->duration_increment.evaluate( d ) );
}

int spell::duration( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    const int leveled_duration = min_leveled_duration( caster );
    int return_value;
    if( has_flag( spell_flag::RANDOM_DURATION ) ) {
        return_value = rng( std::min( leveled_duration,
                                      static_cast<int>( type->max_duration.evaluate( d ) ) ),
                            std::max( leveled_duration,
                                      static_cast<int>( type->max_duration.evaluate( d ) ) ) );
    } else {
        if( type->max_duration.evaluate( d ) >= type->min_duration.evaluate( d ) ) {
            return_value = std::min( leveled_duration, static_cast<int>( type->max_duration.evaluate( d ) ) );
        } else {
            return_value = std::max( leveled_duration, static_cast<int>( type->max_duration.evaluate( d ) ) );
        }
    }
    return std::max( return_value * temp_duration_multiplyer, 0.0f );
}

std::string spell::duration_string( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    if( has_flag( spell_flag::RANDOM_DURATION ) ) {
        return string_format( "%s - %s", moves_to_string( min_leveled_duration( caster ) ),
                              moves_to_string( type->max_duration.evaluate( d ) ) );
    } else if( ( has_flag( spell_flag::PERMANENT ) && ( is_max_level( caster ) ||
                 effect() == "summon" ) ) ||
               has_flag( spell_flag::PERMANENT_ALL_LEVELS ) ) {
        return _( "Permanent" );
    } else {
        return moves_to_string( duration( caster ) );
    }
}

time_duration spell::duration_turns( const Creature &caster ) const
{
    return time_duration::from_moves( duration( caster ) );
}

void spell::gain_level( const Character &guy )
{
    gain_exp( guy, exp_to_next_level() );
}

void spell::gain_levels( const Character &guy, int gains )
{
    if( gains < 1 ) {
        return;
    }
    for( int gained = 0; gained < gains && !is_max_level( guy ); gained++ ) {
        gain_level( guy );
    }
}

void spell::set_level( const Character &guy, int nlevel )
{
    experience = 0;
    gain_levels( guy, nlevel );
}

bool spell::is_max_level( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return get_level() >= type->max_level.evaluate( d );
}

bool spell::can_learn( const Character &guy ) const
{
    if( type->spell_class == trait_NONE ) {
        return true;
    }
    return guy.has_trait( type->spell_class );
}

int spell::get_amount_of_projectiles( const Creature &guy ) const
{
    const_dialogue d( get_const_talker_for( guy ), nullptr );
    return type->multiple_projectiles.evaluate( d );
}

int spell::energy_cost( const Character &guy ) const
{
    int cost;
    const_dialogue d( get_const_talker_for( guy ), nullptr );
    if( type->base_energy_cost.evaluate( d ) < type->final_energy_cost.evaluate( d ) ) {
        cost = std::min( static_cast<int>( type->final_energy_cost.evaluate( d ) ),
                         static_cast<int>( std::round( type->base_energy_cost.evaluate( d ) +
                                           type->energy_increment.evaluate( d ) * get_effective_level() ) ) );
    } else if( type->base_energy_cost.evaluate( d ) > type->final_energy_cost.evaluate( d ) ) {
        cost = std::max( static_cast<int>( type->final_energy_cost.evaluate( d ) ),
                         static_cast<int>( std::round( type->base_energy_cost.evaluate( d ) +
                                           type->energy_increment.evaluate( d ) * get_effective_level() ) ) );
    } else {
        cost = type->base_energy_cost.evaluate( d );
    }
    // Spells with no cost are not increased by encumbrance
    if( cost == 0 ) {
        return 0;
    }
    if( !no_hands() && !guy.has_flag( json_flag_SUBTLE_SPELL ) ) {
        // the first 10 points of combined encumbrance is ignored, but quickly adds up
        const int hands_encumb = std::max( 0,
                                           guy.avg_encumb_of_limb_type( bp_type::hand ) - 5 );
        switch( type->get_energy_source() ) {
            default:
                cost += 10 * hands_encumb * temp_somatic_difficulty_multiplyer;
                break;
            case magic_energy_type::hp:
                cost += hands_encumb * temp_somatic_difficulty_multiplyer;
                break;
            case magic_energy_type::stamina:
                cost += 100 * hands_encumb * temp_somatic_difficulty_multiplyer;
                break;
        }
    }
    return std::max( cost * temp_spell_cost_multiplyer, 0.0f );
}

bool spell::has_flag( const spell_flag &flag ) const
{
    return type->spell_tags[flag];
}

bool spell::has_flag( const std::string &flag ) const
{
    return type->flags.count( flag ) > 0;
}
bool spell::no_hands() const
{
    return ( has_flag( spell_flag::NO_HANDS ) || temp_somatic_difficulty_multiplyer <= 0 );
}

bool spell::is_channeling_spell() const
{
    return type->channelling_turns > 0;
}

bool spell::is_spell_class( const trait_id &mid ) const
{
    return mid == type->spell_class;
}

bool spell::can_cast( const Character &guy ) const
{
    if( guy.has_flag( json_flag_CANNOT_ATTACK ) ) {
        return false;
    }
    if( has_flag( spell_flag::NON_MAGICAL ) ) {
        return true;
    };

    if( type->magic_type.has_value() ) {
        for( std::string cannot_cast_flag_string : type->magic_type.value()->cannot_cast_flags ) {
            json_character_flag cannot_cast_flag( cannot_cast_flag_string );
            if( guy.has_flag( cannot_cast_flag ) ) {
                return false;
            }
        }
    }

    if( !valid_caster_condition( guy ) ) {
        return false;
    }

    if( guy.is_mute() && !guy.has_flag( json_flag_SILENT_SPELL ) && has_flag( spell_flag::VERBAL ) ) {
        return false;
    }

    if( !type->spell_components.is_empty() &&
        !type->spell_components->can_make_with_inventory( &guy,
                guy.crafting_inventory( guy.pos_bub(), 0, false ), return_true<item> ) ) {
        return false;
    }

    return guy.magic->has_enough_energy( guy, *this );
}

bool spell::can_cast( const Character &guy, std::map<magic_type_id, bool> &success_tracker )
{
    if( type->magic_type.has_value() &&
        type->magic_type.value()->cannot_cast_message.has_value() ) {
        // Insert first occurrence of magic_type_id as false since only successful casts will be tracked.
        if( success_tracker.count( type->magic_type.value() ) == 0 ) {
            success_tracker[type->magic_type.value()] = false;
        }
        if( can_cast( guy ) ) {
            success_tracker[type->magic_type.value()] = true;
            return true;
        } else {
            return false;
        }
    } else {
        return can_cast( guy );
    }
}

void spell::use_components( Character &guy ) const
{
    if( type->spell_components.is_empty() ) {
        return;
    }
    const requirement_data &spell_components = type->spell_components.obj();
    // if we're here, we're assuming the Character has the correct components (using can_cast())
    temp_crafting_inventory map_inv;
    map_inv.form_from_map( guy.pos_bub(), 0, &guy, false );
    for( const std::vector<item_comp> &comp_vec : spell_components.get_components() ) {
        guy.consume_items( guy.select_item_component( comp_vec, 1, map_inv ), 1 );
    }
    for( const std::vector<tool_comp> &tool_vec : spell_components.get_tools() ) {
        guy.consume_tools( guy.select_tool_component( tool_vec, 1, map_inv ), 1 );
    }
}

bool spell::check_if_component_in_hand( Character &guy ) const
{
    if( type->spell_components.is_empty() ) {
        return false;
    }

    const requirement_data &spell_components = type->spell_components.obj();

    if( guy.has_weapon() ) {
        temp_crafting_inventory crafting_inv;
        crafting_inv.add_item_loc( guy.get_wielded_item() );
        if( spell_components.can_make_with_inventory( &guy, crafting_inv, return_true<item> ) ) {
            return true;
        }
    }

    // if it isn't in hand, return false
    return false;
}

int spell_type::get_difficulty( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return difficulty.evaluate( d );
}

int spell::get_difficulty( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return type->difficulty.evaluate( d ) + temp_difficulty_adjustment;
}

mod_id spell::get_src() const
{
    return type->src_mod;
}

int spell::casting_time( const Character &guy, bool ignore_encumb ) const
{
    // casting time in moves
    int casting_time = 0;
    const_dialogue d( get_const_talker_for( guy ), nullptr );
    if( type->base_casting_time.evaluate( d ) < type->final_casting_time.evaluate( d ) ) {
        casting_time = std::min( static_cast<int>( type->final_casting_time.evaluate( d ) ),
                                 static_cast<int>( std::round( type->base_casting_time.evaluate( d ) +
                                         type->casting_time_increment.evaluate( d ) *
                                         get_effective_level() ) ) );
    } else if( type->base_casting_time.evaluate( d ) > type->final_casting_time.evaluate( d ) ) {
        casting_time = std::max( static_cast<int>( type->final_casting_time.evaluate( d ) ),
                                 static_cast<int>( std::round( type->base_casting_time.evaluate( d ) +
                                         type->casting_time_increment.evaluate( d ) *
                                         get_effective_level() ) ) );
    } else {
        casting_time = type->base_casting_time.evaluate( d );
    }

    casting_time = guy.enchantment_cache->modify_value( enchant_vals::mod::CASTING_TIME_MULTIPLIER,
                   casting_time );

    if( !ignore_encumb && temp_somatic_difficulty_multiplyer > 0 ) {
        if( !has_flag( spell_flag::NO_LEGS ) ) {
            // the first 20 points of encumbrance combined is ignored
            const int legs_encumb = std::max( 0,
                                              guy.avg_encumb_of_limb_type( bp_type::leg ) - 10 );
            casting_time += legs_encumb * 3 * temp_somatic_difficulty_multiplyer;
        }
        if( has_flag( spell_flag::SOMATIC ) && !guy.has_flag( json_flag_SUBTLE_SPELL ) ) {
            // the first 20 points of encumbrance combined is ignored
            const int arms_encumb = std::max( 0,
                                              guy.avg_encumb_of_limb_type( bp_type::arm ) - 10 );
            casting_time += arms_encumb * 2 * temp_somatic_difficulty_multiplyer;
        }
    }
    return std::max( casting_time * temp_cast_time_multiplyer, 0.0f );
}

const requirement_data &spell::components() const
{
    return type->spell_components.obj();
}

bool spell::has_components() const
{
    return !type->spell_components.is_empty();
}

std::string spell::name() const
{
    return type->name.translated();
}

std::string spell::message() const
{
    if( has_flag( "HIDDEN_SPELL" ) ) {
        return {};
    }
    if( !alt_message.empty() ) {
        return SNIPPET.expand( alt_message.translated() );
    }
    if( !type->message.empty() ) {
        return SNIPPET.expand( type->message.translated() );
    }
    return {};
}

float spell::spell_fail( const Character &guy ) const
{
    if( has_flag( spell_flag::NO_FAIL ) ) {
        return 0.0f;
    }

    const bool is_psi = has_flag( spell_flag::PSIONIC );

    // formula is based on the following:
    // exponential curve
    // effective skill of 0 or less is 100% failure
    // effective skill of 8 (8 int, 0 spellcraft, 0 spell level, spell difficulty 0) is ~50% failure
    // effective skill of 30 is 0% failure
    const float effective_skill = 2 * ( get_effective_level() - get_difficulty(
                                            guy ) ) + guy.get_int() +
                                  guy.get_skill_level( skill() );

    // skill for psi powers downplays power level and is much more based on level and intelligence
    // and goes up to 40 max--effective skill of 10 is 50% failure, effective skill of 40 is 0%
    // Int 8, Metaphysics 2, level 1, difficulty 1 is effective level 26.5
    // Int 10, Metaphysics 5, level 4, difficulty 5 is effective level 27
    // Int 12, Metaphysics 8, level 7, difficulty 10 is effective level 33.5
    const float two_thirds_power_level = static_cast<float>( get_effective_level() ) /
                                         static_cast<float>
                                         ( 1.5 );
    float psi_effective_skill = 0;
    if( is_psi ) {
        const float psi_effective_skill_initial = 2 * ( ( guy.get_skill_level(
                    skill() ) * 2 ) - get_difficulty(
                    guy ) ) + ( guy.get_int() * 1.5 ) + two_thirds_power_level;

        if( !guy.has_proficiency( proficiency_prof_concentration_basic ) ) {
            psi_effective_skill = clamp( psi_effective_skill_initial, static_cast<float>( 0 ),
                                         static_cast<float>( 24 ) );
        } else if( guy.has_proficiency( proficiency_prof_concentration_basic ) &&
                   !guy.has_proficiency( proficiency_prof_concentration_intermediate ) ) {
            psi_effective_skill = clamp( psi_effective_skill_initial, static_cast<float>( 0 ),
                                         static_cast<float>( 31 ) );
        } else if( guy.has_proficiency( proficiency_prof_concentration_intermediate ) &&
                   !guy.has_proficiency( proficiency_prof_concentration_master ) ) {
            psi_effective_skill = clamp( psi_effective_skill_initial, static_cast<float>( 0 ),
                                         static_cast<float>( 37 ) );
        } else {
            psi_effective_skill = clamp( psi_effective_skill_initial, static_cast<float>( 0 ),
                                         static_cast<float>( 45 ) );
        }
    }
    bool has_type_fail_chance = type->magic_type.has_value() &&
                                type->magic_type.value()->failure_chance_formula_id.has_value();
    // add an if statement in here because sufficiently large numbers will definitely overflow because of exponents
    if( !has_type_fail_chance ) {
        if( ( effective_skill > 30.0f && !is_psi ) || ( psi_effective_skill > 40.0f && is_psi ) ) {
            return 0.0f;
        } else if( ( effective_skill < 0.0f && !is_psi ) || ( psi_effective_skill < 0.0f && is_psi ) ) {
            return 1.0f;
        }
    }

    float fail_chance = 0;
    if( has_type_fail_chance ) {
        const_dialogue d( get_const_talker_for( guy ), nullptr );
        d.set_value( "spell_id", id().str() );
        fail_chance = type->magic_type.value()->failure_chance_formula_id.value()->eval( d );
    } else if( is_psi ) {
        fail_chance = std::pow( ( psi_effective_skill - 40.0f ) / 40.0f, 2 );
    } else {
        fail_chance = std::pow( ( effective_skill - 30.0f ) / 30.0f, 2 );
    }

    if( !is_psi ) {
        if( has_flag( spell_flag::SOMATIC ) &&
            !guy.has_flag( json_flag_SUBTLE_SPELL ) && temp_somatic_difficulty_multiplyer > 0 ) {
            // the first 20 points of encumbrance combined is ignored
            const int arms_encumb = std::max( 0,
                                              guy.avg_encumb_of_limb_type( bp_type::arm ) - 10 );
            // each encumbrance point beyond the "gray" color counts as half an additional fail %
            fail_chance += ( arms_encumb / 200.0f ) * temp_somatic_difficulty_multiplyer;
        }
        if( has_flag( spell_flag::VERBAL ) &&
            !guy.has_flag( json_flag_SILENT_SPELL ) && temp_sound_multiplyer > 0 ) {
            // a little bit of mouth encumbrance is allowed, but not much
            const int mouth_encumb = std::max( 0,
                                               guy.avg_encumb_of_limb_type( bp_type::mouth ) - 5 );
            fail_chance += ( mouth_encumb / 100.0f ) * temp_sound_multiplyer;
        }
    }

    // concentration spells work better than you'd expect with a higher focus pool
    if( has_flag( spell_flag::CONCENTRATE ) && temp_concentration_difficulty_multiplyer > 0 ) {
        if( guy.get_focus() <= 0 ) {
            return 0.0f;
        }
        float concentration_loss = ( 1.0f - ( guy.get_focus() / 100.0f ) ) *
                                   temp_concentration_difficulty_multiplyer;
        if( concentration_loss >= 1.0f ) {
            return 1.0f;
        }
        fail_chance /= 1.0f - concentration_loss;
    }

    return clamp( fail_chance, 0.0f, 1.0f );
}

std::string spell::colorized_fail_percent( const Character &guy ) const
{
    const float fail_fl = spell_fail( guy ) * 100.0f;
    std::string fail_str;
    fail_fl == 100.0f ? fail_str = _( "Too Difficult!" ) : fail_str = string_format( "%.1f %% %s",
                                   fail_fl, _( "Failure Chance" ) );
    nc_color color;
    if( fail_fl > 90.0f ) {
        color = c_magenta;
    } else if( fail_fl > 75.0f ) {
        color = c_red;
    } else if( fail_fl > 60.0f ) {
        color = c_light_red;
    } else if( fail_fl > 35.0f ) {
        color = c_yellow;
    } else if( fail_fl > 15.0f ) {
        color = c_green;
    } else {
        color = c_light_green;
    }
    return colorize( fail_str, color );
}

spell_shape spell::shape() const
{
    return type->spell_area;
}

int spell::xp() const
{
    return experience;
}

void spell::gain_exp( const Character &guy, int nxp )
{
    int oldLevel = get_level();
    experience += nxp;
    if( guy.is_avatar() && oldLevel != get_level() ) {
        get_event_bus().send<event_type::player_levels_spell>( guy.getID(), id(), get_level(),
                spell_class() );
    }
}

void spell::set_exp( int nxp )
{
    experience = nxp;
}

std::string spell::energy_string() const
{
    return type->energy_string();
}

std::string spell::energy_cost_string( const Character &guy ) const
{
    if( energy_source() == magic_energy_type::none ) {
        return _( "none" );
    }
    if( energy_source() == magic_energy_type::bionic || energy_source() == magic_energy_type::mana ) {
        return colorize( std::to_string( energy_cost( guy ) ), c_light_blue );
    }
    if( energy_source() == magic_energy_type::hp ) {
        auto pair = get_hp_bar( energy_cost( guy ), guy.get_hp_max() / 6 );
        return colorize( pair.first, pair.second );
    }
    if( energy_source() == magic_energy_type::stamina ) {
        auto pair = get_hp_bar( energy_cost( guy ), guy.get_stamina_max() );
        return colorize( pair.first, pair.second );
    }
    if( energy_source() == magic_energy_type::vitamin ) {
        return colorize( std::to_string( energy_cost( guy ) ), energy_color() );
    }
    debugmsg( "ERROR: Spell %s has invalid energy source.", id().c_str() );
    return _( "error: energy_type" );
}

std::string spell::energy_cur_string( const Character &guy ) const
{
    if( energy_source() == magic_energy_type::none ) {
        return _( "infinite" );
    }
    if( energy_source() == magic_energy_type::bionic ) {
        return colorize( std::to_string( units::to_kilojoule( guy.get_power_level() ) ), c_light_blue );
    }
    if( energy_source() == magic_energy_type::mana ) {
        return colorize( std::to_string( guy.magic->available_mana() ), c_light_blue );
    }
    if( energy_source() == magic_energy_type::stamina ) {
        auto pair = get_hp_bar( guy.get_stamina(), guy.get_stamina_max() );
        return colorize( pair.first, pair.second );
    }
    if( energy_source() == magic_energy_type::vitamin ) {
        return colorize( std::to_string( guy.vitamin_get( vitamin_energy_source().value() ) ),
                         energy_color() );
    }
    if( energy_source() == magic_energy_type::hp ) {
        return "";
    }
    debugmsg( "ERROR: Spell %s has invalid energy source.", id().c_str() );
    return _( "error: energy_type" );
}

bool spell::is_valid() const
{
    return type.is_valid();
}

int spell::bps_affected( ) const
{
    return type->affected_bps.count();
}

bool spell::bp_is_affected( const bodypart_id &bp ) const
{
    return type->affected_bps.test( bp.id() );
}

void spell::create_field( const tripoint_bub_ms &at, Creature &caster ) const
{
    if( !type->field ) {
        return;
    }
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    const int intensity = field_intensity( caster ) + rng( -type->field_intensity_variance.evaluate(
                              d ) * field_intensity( caster ),
                          type->field_intensity_variance.evaluate( d ) * field_intensity( caster ) );
    if( intensity <= 0 ) {
        return;
    }
    if( one_in( type->field_chance.evaluate( d ) ) ) {
        map &here = get_map();
        field_entry *field = here.get_field( at, *type->field );
        if( field ) {
            field->set_field_intensity( field->get_field_intensity() + intensity );
        } else {
            here.add_field( at, *type->field, intensity, -duration_turns( caster ) );
        }
    }
}

int spell::sound_volume( const Creature &caster ) const
{
    int loudness = 0;
    if( !has_flag( spell_flag::SILENT ) ) {
        loudness = std::abs( damage( caster ) ) / 3;
        if( has_flag( spell_flag::LOUD ) ) {
            loudness += 1 + damage( caster ) / 3;
        }
    }
    return std::max( loudness * temp_sound_multiplyer, 0.0f );
}

void spell::make_sound( const tripoint_bub_ms &target, Creature &caster ) const
{
    const int loudness = sound_volume( caster );
    if( loudness > 0 ) {
        make_sound( target, loudness );
    }
}

void spell::make_sound( const tripoint_bub_ms &target, int loudness ) const
{
    sounds::sound( target, loudness, type->sound_type, type->sound_description.translated(),
                   type->sound_ambient, type->sound_id, type->sound_variant );
}

std::string spell::effect() const
{
    return type->effect_name;
}

magic_energy_type spell::energy_source() const
{
    return type->get_energy_source();
}

std::optional<vitamin_id> spell::vitamin_energy_source() const
{
    return type->vitamin_energy_source();
}

nc_color spell::energy_color() const
{
    return type->energy_color();
}

bool spell::is_target_in_range( const Creature &caster, const tripoint_bub_ms &p ) const
{
    return rl_dist( caster.pos_bub(), p ) <= range( caster );
}

bool spell::is_valid_target( spell_target t ) const
{
    return type->valid_targets[t];
}

bool spell::valid_target_condition( const Creature &caster, const vehicle &veh ) const
{
    if( type->has_target_condition ) {
        const_dialogue d( get_const_talker_for( caster ), get_talker_for( veh ) );
        return type->target_condition( d );
    } else {
        return true;
    }
}

bool spell::valid_target_condition( const Creature &caster, const Creature &target ) const
{
    if( type->has_target_condition ) {
        const_dialogue d( get_const_talker_for( caster ), get_const_talker_for( target ) );
        return type->target_condition( d );
    } else {
        return true;
    }
}

bool spell::valid_caster_condition( const Creature &caster ) const
{
    if( type->has_caster_condition ) {
        const_dialogue d( get_const_talker_for( caster ), nullptr );
        return type->caster_condition( d );
    } else {
        return true;
    }
}

std::string spell::failed_caster_condition_message() const
{
    return type->caster_condition_fail_message_.translated();
}

std::string spell::failed_target_condition_message() const
{
    return type->target_condition_fail_message_.translated();
}

bool spell::is_valid_target( const Creature &caster, const tripoint_bub_ms &p ) const
{
    bool valid = false;
    if( Creature *const cr = get_creature_tracker().creature_at<Creature>( p ) ) {
        Creature::Attitude cr_att = cr->attitude_to( caster );
        valid = valid || ( cr_att != Creature::Attitude::FRIENDLY &&
                           is_valid_target( spell_target::hostile ) );
        valid = valid || ( cr_att == Creature::Attitude::FRIENDLY &&
                           is_valid_target( spell_target::ally ) &&
                           p != caster.pos_bub() );
        valid = valid || ( is_valid_target( spell_target::self ) && p == caster.pos_bub() );
        valid = valid && target_by_monster_id( p );
        valid = valid && target_by_species_id( p );
        valid = valid && ignore_by_species_id( p );
        valid = valid && valid_target_condition( caster, *cr );
    } else if( const optional_vpart_position vp = get_map().veh_at( p ) ;
               is_valid_target( spell_target::vehicle ) && vp.has_value() ) {
        valid = valid_target_condition( caster, vp.value().vehicle() );
    } else {
        valid = is_valid_target( spell_target::ground );
    }
    return valid;
}

bool spell::target_by_monster_id( const tripoint_bub_ms &p ) const
{
    if( type->targeted_monster_ids.empty() ) {
        return true;
    }
    bool valid = false;
    if( monster *const target = get_creature_tracker().creature_at<monster>( p ) ) {
        if( type->targeted_monster_ids.find( target->type->id ) != type->targeted_monster_ids.end() ) {
            valid = true;
        }
    }
    return valid;
}

bool spell::target_by_species_id( const tripoint_bub_ms &p ) const
{
    if( type->targeted_species_ids.empty() ) {
        return true;
    }
    bool valid = false;
    if( monster *const target = get_creature_tracker().creature_at<monster>( p ) ) {
        for( const species_id &spid : type->targeted_species_ids ) {
            if( target->type->in_species( spid ) ) {
                valid = true;
            }
        }
    }
    return valid;
}

bool spell::ignore_by_species_id( const tripoint_bub_ms &p ) const
{
    if( type->ignored_species_ids.empty() ) {
        return true;
    }
    bool valid = true;
    if( monster *const target = get_creature_tracker().creature_at<monster>( p ) ) {
        for( const species_id &spid : type->ignored_species_ids ) {
            if( target->type->in_species( spid ) ) {
                valid = false;
            }
        }
    }
    return valid;
}

std::string spell::description() const
{
    return type->description.translated();
}

nc_color spell::damage_type_color() const
{
    if( dmg_type().is_null() ) {
        return c_black;
    }
    return dmg_type()->magic_color;
}

std::string spell::damage_type_string() const
{
    if( dmg_type().is_null() ) {
        return std::string();
    }
    return dmg_type()->name.translated();
}

// constants defined below are just for the formula to be used,
// in order for the inverse formula to be equivalent
static constexpr double a = 6200.0;
static constexpr double b = 0.146661;
static constexpr double c = -62.5;

std::optional<int> spell_type::get_max_book_level() const
{
    std::optional<int> max_level;
    if( max_book_level.has_value() ) {
        max_level = max_book_level;
    } else if( magic_type.has_value() ) {
        max_level = magic_type.value()->max_book_level;
    }
    return max_level;
}

std::optional<int> spell::max_book_level() const
{
    return type->get_max_book_level();
}

magic_energy_type spell_type::get_energy_source() const
{
    if( energy_source.has_value() ) {
        return energy_source.value();
    } else if( magic_type.has_value() && magic_type.value()->energy_source.has_value() ) {
        return magic_type.value()->energy_source.value();
    } else {
        return magic_energy_type::none;
    }
}

vitamin_id spell_type::vitamin_energy_source() const
{
    if( vitamin_energy_source_.has_value() ) {
        return vitamin_energy_source_.value();
    } else if( magic_type.has_value() && magic_type.value()->vitamin_energy_source_.has_value() ) {
        return magic_type.value()->vitamin_energy_source_.value();
    } else {
        // should happen only at check_consistency()
        return vitamin_id::NULL_ID();
    }
}

nc_color spell_type::energy_color() const
{
    if( energy_color_.has_value() ) {
        return energy_color_.value();
    } else if( magic_type.has_value() && magic_type.value()->energy_color_.has_value() ) {
        return magic_type.value()->energy_color_.value();
    } else {
        return c_cyan;
    }
}

std::string spell_type::energy_string() const
{
    switch( get_energy_source() ) {
        case magic_energy_type::hp:
            return _( "health" );
        case magic_energy_type::mana:
            return _( "mana" );
        case magic_energy_type::stamina:
            return _( "stamina" );
        case magic_energy_type::bionic:
            return _( "kJ" );
        case magic_energy_type::vitamin:
            return to_lower_case( vitamin_energy_source()->name() );
        default:
            return "";
    }
}

std::optional<jmath_func_id> spell_type::overall_get_level_formula_id() const
{
    if( get_level_formula_id.has_value() ) {
        return get_level_formula_id;
    } else if( magic_type.has_value() && magic_type.value()->get_level_formula_id.has_value() ) {
        return magic_type.value()->get_level_formula_id;
    } else {
        std::optional<jmath_func_id> val;
        return val;
    }
}

std::optional<jmath_func_id> spell_type::overall_exp_for_level_formula_id() const
{
    if( exp_for_level_formula_id.has_value() ) {
        return exp_for_level_formula_id;
    } else if( magic_type.has_value() && magic_type.value()->exp_for_level_formula_id.has_value() ) {
        return magic_type.value()->exp_for_level_formula_id;
    } else {
        std::optional<jmath_func_id> val;
        return val;
    }
}

double spell::get_failure_cost_percent( Creature &caster ) const
{
    if( type->magic_type.has_value() ) {
        const_dialogue d( get_const_talker_for( caster ), nullptr );
        return type->magic_type.value()->failure_cost_percent.evaluate( d );
    } else {
        return 0.0f;
    }
}

double spell::get_failure_exp_percent( Creature &caster ) const
{
    if( type->magic_type.has_value() ) {
        const_dialogue d( get_const_talker_for( caster ), nullptr );
        return type->magic_type.value()->failure_exp_percent.evaluate( d );
    } else {
        return 0.2f;
    }
}

static void blood_magic( Character *you, int cost )
{
    std::vector<uilist_entry> uile;
    std::vector<bodypart_id> parts;
    int i = 0;
    for( const bodypart_id &bp : you->get_all_body_parts( get_body_part_flags::only_main ) ) {
        const int hp_cur = you->get_part_hp_cur( bp );
        uilist_entry entry( i, hp_cur > cost, i + 49, body_part_hp_bar_ui_text( bp ) );

        const std::pair<std::string, nc_color> &hp = get_hp_bar( hp_cur, you->get_part_hp_max( bp ) );
        entry.ctxt = colorize( hp.first, hp.second );
        uile.emplace_back( entry );
        parts.push_back( bp );
        i++;
    }
    int action = -1;
    while( action < 0 ) {
        action = uilist( _( "Choose part\nto draw blood from." ), uile );
    }
    you->mod_part_hp_cur( parts[action], - cost );
    you->mod_pain( std::max( 1, cost / 3 ) );
}

void spell::consume_spell_cost( Character &caster, bool cast_success ) const
{
    int cost = energy_cost( caster );
    if( !cast_success ) {
        cost *= get_failure_cost_percent( caster );
    }
    switch( energy_source() ) {
        case magic_energy_type::mana:
            caster.magic->mod_mana( caster, -cost );
            break;
        case magic_energy_type::stamina:
            caster.mod_stamina( -cost );
            break;
        case magic_energy_type::vitamin:
            caster.vitamin_mod( vitamin_energy_source().value(), -cost );
            break;
        case magic_energy_type::bionic:
            caster.mod_power_level( -units::from_kilojoule( static_cast<std::int64_t>( cost ) ) );
            break;
        case magic_energy_type::hp:
            blood_magic( &caster, cost );
            break;
        case magic_energy_type::none:
        default:
            break;
    }
}

std::vector<effect_on_condition_id> spell::get_failure_eoc_ids() const
{
    if( type->magic_type.has_value() ) {
        return type->magic_type.value()->failure_eocs;
    } else {
        return std::vector<effect_on_condition_id> {};
    }
}

int spell::get_level() const
{
    return type->get_level( experience );
}

int spell_type::get_level( int experience ) const
{
    std::optional<jmath_func_id> level_formula = overall_get_level_formula_id();

    // you aren't at the next level unless you have the requisite xp, so floor
    if( level_formula.has_value() ) {
        std::vector<double> params = { static_cast<double>( experience ) };
        return std::max( static_cast<int>( std::floor( level_formula.value()->eval( dialogue(
                                               std::make_unique<talker>(), nullptr ), params ) ) ), 0 );
    }
    return std::max( static_cast<int>( std::floor( std::log( experience + a ) / b + c ) ), 0 );
}

int spell::get_effective_level() const
{
    return get_level() + temp_level_adjustment;
}

int spell::get_max_level( const Creature &caster ) const
{
    const_dialogue d( get_const_talker_for( caster ), nullptr );
    return type->max_level.evaluate( d );
}

int spell::get_temp_level_adjustment() const
{
    return temp_level_adjustment;
}

void spell::set_temp_level_adjustment( int adjustment )
{
    temp_level_adjustment = adjustment;
}


void spell::set_temp_adjustment( const std::string &target_property, float adjustment )
{
    if( target_property == "caster_level" ) {
        temp_level_adjustment += adjustment;
    } else if( target_property == "casting_time" ) {
        temp_cast_time_multiplyer += adjustment;
    } else if( target_property == "damage" ) {
        temp_damage_multiplyer += adjustment;
    } else if( target_property == "cost" ) {
        temp_spell_cost_multiplyer += adjustment;
    } else if( target_property == "aoe" ) {
        temp_aoe_multiplyer += adjustment;
    } else if( target_property == "range" ) {
        temp_range_multiplyer += adjustment;
    } else if( target_property == "duration" ) {
        temp_duration_multiplyer += adjustment;
    } else if( target_property == "difficulty" ) {
        temp_difficulty_adjustment += adjustment;
    } else if( target_property == "somatic_difficulty" ) {
        temp_somatic_difficulty_multiplyer += adjustment;
    } else if( target_property == "sound" ) {
        temp_sound_multiplyer += adjustment;
    } else if( target_property == "concentration" ) {
        temp_concentration_difficulty_multiplyer += adjustment;
    } else {
        debugmsg( "ERROR: invalid spellcasting adjustment name: %s", target_property );
    }
}
void spell::clear_temp_adjustments()
{
    temp_level_adjustment = 0;
    temp_damage_multiplyer = 1;
    temp_cast_time_multiplyer = 1;
    temp_spell_cost_multiplyer = 1;
    temp_aoe_multiplyer = 1;
    temp_range_multiplyer = 1;
    temp_duration_multiplyer = 1;
    temp_difficulty_adjustment = 0;
    temp_somatic_difficulty_multiplyer = 1;
    temp_sound_multiplyer = 1;
    temp_concentration_difficulty_multiplyer = 1;
}

// helper function to calculate xp needed to be at a certain level
// pulled out as a helper function to make it easier to either be used in the future
// or easier to tweak the formula
int spell::exp_for_level( int level ) const
{
    return type->exp_for_level( level );
}

int spell_type::exp_for_level( int level ) const
{
    // level 0 never needs xp
    if( level == 0 ) {
        return 0;
    }
    std::optional<jmath_func_id> func_id = overall_exp_for_level_formula_id();
    if( func_id.has_value() ) {
        std::vector<double> params = { static_cast<double>( level ) };
        return std::ceil( func_id.value()->eval( dialogue( std::make_unique<talker>(),
                          nullptr ), params ) );
    }
    return std::ceil( std::exp( ( level - c ) * b ) ) - a;
}

int spell::exp_to_next_level() const
{
    return exp_for_level( get_level() + 1 ) - xp();
}

std::string spell::exp_progress() const
{
    const int level = get_level();
    const int this_level_xp = exp_for_level( level );
    const int next_level_xp = exp_for_level( level + 1 );
    const int denominator = next_level_xp - this_level_xp;
    const float progress = static_cast<float>( xp() - this_level_xp ) / std::max( 1.0f,
                           static_cast<float>( denominator ) );
    return string_format( "%i%%", clamp( static_cast<int>( std::round( progress * 100 ) ), 0, 99 ) );
}

float spell::exp_modifier( const Character &guy ) const
{
    const float int_modifier = ( guy.get_int() - 8.0f ) / 8.0f;
    const float difficulty_modifier = get_difficulty( guy ) / 20.0f;
    const float spellcraft_modifier = guy.get_skill_level( skill() ) / 10.0f;

    return ( int_modifier + difficulty_modifier + spellcraft_modifier ) / 5.0f + 1.0f;
}

int spell::casting_exp( const Character &guy ) const
{
    if( type->magic_type.has_value() && type->magic_type.value()->casting_xp_formula_id.has_value() ) {
        const_dialogue d( get_const_talker_for( guy ), nullptr );
        d.set_value( "spell_id", id().str() );
        return std::round( type->magic_type.value()->casting_xp_formula_id.value()->eval( d ) );
    } else {
        // the amount of xp you would get with no modifiers
        const int base_casting_xp = 75;
        return std::round( guy.adjust_for_focus( base_casting_xp * exp_modifier( guy ) ) );
    }
}

std::string spell::enumerate_targets() const
{
    std::vector<std::string> all_valid_targets;
    int last_target = static_cast<int>( spell_target::num_spell_targets );
    for( int i = 0; i < last_target; ++i ) {
        spell_target t = static_cast<spell_target>( i );
        if( is_valid_target( t ) && t != spell_target::none ) {
            all_valid_targets.emplace_back( target_to_string( t ) );
        }
    }
    if( all_valid_targets.size() == 1 ) {
        return all_valid_targets[0];
    }
    std::string ret;
    // TODO: if only we had a function to enumerate strings and concatenate them...
    for( auto iter = all_valid_targets.begin(); iter != all_valid_targets.end(); iter++ ) {
        if( iter + 1 == all_valid_targets.end() ) {
            ret = string_format( _( "%s and %s" ), ret, *iter );
        } else if( iter == all_valid_targets.begin() ) {
            ret = *iter;
        } else {
            ret = string_format( _( "%s, %s" ), ret, *iter );
        }
    }
    return ret;
}

std::string spell::list_targeted_monster_names() const
{
    if( type->targeted_monster_ids.empty() ) {
        return "";
    }
    std::vector<std::string> all_valid_monster_names;
    all_valid_monster_names.reserve( type->targeted_monster_ids.size() );
    for( const mtype_id &mon_id : type->targeted_monster_ids ) {
        all_valid_monster_names.emplace_back( mon_id->nname() );
    }
    //remove repeat names
    all_valid_monster_names.erase( std::unique( all_valid_monster_names.begin(),
                                   all_valid_monster_names.end() ), all_valid_monster_names.end() );
    std::string ret = enumerate_as_string( all_valid_monster_names );
    return ret;
}

std::string spell::list_targeted_species_names() const
{
    if( type->targeted_species_ids.empty() ) {
        return "";
    }
    std::vector<std::string> all_valid_species_names;
    all_valid_species_names.reserve( type->targeted_species_ids.size() );
    for( const species_id &specie_id : type->targeted_species_ids ) {
        all_valid_species_names.emplace_back( specie_id.str() );
    }
    //remove repeat names
    all_valid_species_names.erase( std::unique( all_valid_species_names.begin(),
                                   all_valid_species_names.end() ), all_valid_species_names.end() );
    std::string ret = enumerate_as_string( all_valid_species_names );
    return ret;
}

std::string spell::list_ignored_species_names() const
{
    if( type->ignored_species_ids.empty() ) {
        return "";
    }
    std::vector<std::string> all_valid_species_names;
    all_valid_species_names.reserve( type->ignored_species_ids.size() );
    for( const species_id &species_id : type->ignored_species_ids ) {
        all_valid_species_names.emplace_back( species_id.str() );
    }
    //remove repeat names
    all_valid_species_names.erase( std::unique( all_valid_species_names.begin(),
                                   all_valid_species_names.end() ), all_valid_species_names.end() );
    std::string ret = enumerate_as_string( all_valid_species_names );
    return ret;
}

const damage_type_id &spell::dmg_type() const
{
    return type->dmg_type;
}

damage_instance spell::get_damage_instance( Creature &caster ) const
{
    damage_instance dmg;
    dmg.add_damage( dmg_type(), damage( caster ) );
    return dmg;
}

dealt_damage_instance spell::get_dealt_damage_instance( Creature &caster ) const
{
    dealt_damage_instance dmg;
    dmg.set_damage( dmg_type(), damage( caster ) );
    return dmg;
}

dealt_projectile_attack spell::get_projectile_attack( const tripoint_bub_ms &target,
        Creature &hit_critter, Creature &caster ) const
{
    projectile bolt;
    bolt.speed = 10000;
    bolt.impact = get_damage_instance( caster );
    bolt.proj_effects.emplace( ammo_effect_MAGIC );

    dealt_projectile_attack atk;
    atk.end_point = target;
    atk.last_hit_critter = &hit_critter;
    atk.proj = bolt;
    atk.missed_by = 0.0;

    return atk;
}

std::string spell::effect_data() const
{
    return type->effect_str;
}

vproto_id spell::summon_vehicle_id() const
{
    return vproto_id( type->effect_str );
}

int spell::heal( const tripoint_bub_ms &target, Creature &caster ) const
{
    creature_tracker &creatures = get_creature_tracker();
    monster *const mon = creatures.creature_at<monster>( target );
    if( mon ) {
        return mon->heal( -damage( caster ) );
    }
    Character *const p = creatures.creature_at<Character>( target );
    if( p ) {
        p->healall( -damage( caster ) );
        return -damage( caster );
    }
    return -1;
}

void spell::cast_spell_effect( const tripoint_bub_ms &target ) const
{
    map &here = get_map();

    avatar fake_avatar;
    fake_avatar.setpos( here, target );

    get_event_bus().send<event_type::character_casts_spell>( character_id( -1 ),
            this->id(), this->spell_class(),
            0, 0, 0, this->damage( fake_avatar ) );

    type->effect( *this, fake_avatar, target );
}

void spell::cast_spell_effect( Creature &source, const tripoint_bub_ms &target ) const
{
    Character *caster = source.as_character();
    if( caster ) {
        character_id c_id = caster->getID();
        // send casting to the event bus
        get_event_bus().send<event_type::character_casts_spell>( c_id, this->id(), this->spell_class(),
                this->get_difficulty( source ), this->energy_cost( *caster ), this->casting_time( *caster ),
                this->damage( source ) );
    }

    type->effect( *this, source, target );
}


void spell::cast_all_effects( const tripoint_bub_ms &target ) const
{
    map &here = get_map();

    avatar fake_avatar;
    fake_avatar.setpos( here, target );

    if( has_flag( spell_flag::WONDER ) ) {
        const auto iter = type->additional_spells.begin();
        for( int num_spells = std::abs( damage( fake_avatar ) ); num_spells > 0; num_spells-- ) {
            if( type->additional_spells.empty() ) {
                debugmsg( "ERROR: %s has WONDER flag but no spells to choose from!", type->id.c_str() );
                return;
            }
            const int rand_spell = rng( 0, type->additional_spells.size() - 1 );
            spell sp = ( iter + rand_spell )->get_spell( fake_avatar, get_effective_level() );

            // This spell flag makes it so the message of the spell that's cast using this spell will be sent.
            // if a message is added to the casting spell, it will be sent as well.
            add_msg( sp.message() );

            sp.cast_all_effects( target );
        }
    } else {
        if( has_flag( spell_flag::EXTRA_EFFECTS_FIRST ) ) {
            cast_extra_spell_effects( target );
            cast_spell_effect( target );
        } else {
            cast_spell_effect( target );
            cast_extra_spell_effects( target );
        }
    }
}

void spell::cast_all_effects( Creature &source, const tripoint_bub_ms &target ) const
{
    if( has_flag( spell_flag::WONDER ) ) {
        const auto iter = type->additional_spells.begin();
        for( int num_spells = std::abs( damage( source ) ); num_spells > 0; num_spells-- ) {
            if( type->additional_spells.empty() ) {
                debugmsg( "ERROR: %s has WONDER flag but no spells to choose from!", type->id.c_str() );
                return;
            }
            const int rand_spell = rng( 0, type->additional_spells.size() - 1 );
            spell sp = ( iter + rand_spell )->get_spell( source, get_effective_level() );
            const bool _self = ( iter + rand_spell )->self;

            // This spell flag makes it so the message of the spell that's cast using this spell will be sent.
            // if a message is added to the casting spell, it will be sent as well.
            source.add_msg_if_player( sp.message() );

            if( sp.has_flag( spell_flag::RANDOM_TARGET ) ) {
                if( const std::optional<tripoint_bub_ms> new_target = sp.random_valid_target( source,
                        _self ? source.pos_bub() : target ) ) {
                    sp.cast_all_effects( source, *new_target );
                }
            } else {
                if( _self ) {
                    sp.cast_all_effects( source, source.pos_bub() );
                } else {
                    sp.cast_all_effects( source, target );
                }
            }
        }
    } else {
        if( has_flag( spell_flag::EXTRA_EFFECTS_FIRST ) ) {
            cast_extra_spell_effects( source, target );
            cast_spell_effect( source, target );
        } else {
            cast_spell_effect( source, target );
            cast_extra_spell_effects( source, target );
        }
    }
}

void spell::cast_extra_spell_effects( const tripoint_bub_ms &target ) const
{
    map &here = get_map();

    avatar fake_avatar;
    fake_avatar.setpos( here, target );
    for( const fake_spell &extra_spell : type->additional_spells ) {
        spell sp = extra_spell.get_spell( fake_avatar, get_effective_level() );
        sp.cast_all_effects( target );
    }
}

void spell::cast_extra_spell_effects( Creature &source, const tripoint_bub_ms &target ) const
{
    for( const fake_spell &extra_spell : type->additional_spells ) {
        spell sp = extra_spell.get_spell( source, get_effective_level() );
        if( sp.has_flag( spell_flag::RANDOM_TARGET ) ) {
            if( const std::optional<tripoint_bub_ms> new_target = sp.random_valid_target( source,
                    extra_spell.self ? source.pos_bub() : target ) ) {
                sp.cast_all_effects( source, *new_target );
            }
        } else {
            if( extra_spell.self ) {
                sp.cast_all_effects( source, source.pos_bub() );
            } else {
                sp.cast_all_effects( source, target );
            }
        }
    }
}

std::optional<tripoint_bub_ms> spell::random_valid_target( const Creature &caster,
        const tripoint_bub_ms &caster_pos ) const
{
    const bool ignore_ground = has_flag( spell_flag::RANDOM_CRITTER );
    std::set<tripoint_bub_ms> valid_area;
    spell_effect::override_parameters blast_params( *this, caster );
    // we want to pick a random target within range, not aoe
    blast_params.aoe_radius = range( caster );
    creature_tracker &creatures = get_creature_tracker();
    for( const tripoint_bub_ms &target : spell_effect::spell_effect_blast(
             blast_params, caster_pos, caster_pos ) ) {
        if( target != caster_pos && is_valid_target( caster, target ) &&
            ( !ignore_ground || creatures.creature_at<Creature>( target ) ) ) {
            valid_area.emplace( target );
        }
    }
    if( valid_area.empty() ) {
        return std::nullopt;
    }
    return random_entry( valid_area );
}

// player

known_magic::known_magic()
{
    mana_base = 1000;
    mana = mana_base;
}

void known_magic::serialize( JsonOut &json ) const
{
    json.start_object();

    json.member( "mana", mana );

    json.member( "spellbook" );
    json.start_array();
    for( const auto &pair : spellbook ) {
        json.start_object();
        json.member( "id", pair.second.id() );
        json.member( "xp", pair.second.xp() );
        json.end_object();
    }
    json.end_array();
    json.member( "invlets", spells_to_invlets );
    json.member( "favorites", favorites );

    json.end_object();
}

void known_magic::deserialize( const JsonObject &data )
{
    data.read( "mana", mana );

    for( JsonObject jo : data.get_array( "spellbook" ) ) {
        std::string id = jo.get_string( "id" );
        spell_id sp = spell_id( id );
        int xp = jo.get_int( "xp" );
        if( !sp.is_valid() ) {
            DebugLog( D_WARNING, D_MAIN ) << "Tried to load bad spell: " << sp.c_str();
            continue;
        }
        if( knows_spell( sp ) ) {
            spellbook[sp].set_exp( xp );
        } else {
            spellbook.emplace( sp, spell( sp, xp ) );
        }
    }
    data.read( "invlets", spells_to_invlets );
    build_invlets_to_spells();
    data.read( "favorites", favorites );
}

bool known_magic::knows_spell( const std::string &sp ) const
{
    return knows_spell( spell_id( sp ) );
}

bool known_magic::knows_spell( const spell_id &sp ) const
{
    return spellbook.count( sp ) == 1;
}

bool known_magic::knows_spell() const
{
    return !spellbook.empty();
}

void known_magic::learn_spell( const std::string &sp, Character &guy, bool force )
{
    learn_spell( spell_id( sp ), guy, force );
}

void known_magic::learn_spell( const spell_id &sp, Character &guy, bool force )
{
    learn_spell( &sp.obj(), guy, force );
}

void known_magic::learn_spell( const spell_type *sp, Character &guy, bool force )
{
    if( !sp->is_valid() ) {
        debugmsg( "Tried to learn invalid spell" );
        return;
    }
    if( guy.magic->knows_spell( sp->id ) ) {
        // you already know the spell
        return;
    }
    spell temp_spell( sp->id );
    if( !temp_spell.is_valid() ) {
        debugmsg( "Tried to learn invalid spell" );
        return;
    }
    if( !force && sp->spell_class != trait_NONE ) {
        if( can_learn_spell( guy, sp->id ) && !guy.has_trait( sp->spell_class ) ) {
            std::string trait_cancel;
            for( const trait_id &cancel : sp->spell_class->cancels ) {
                if( cancel == sp->spell_class->cancels.back() &&
                    sp->spell_class->cancels.back() != sp->spell_class->cancels.front() ) {
                    trait_cancel = string_format( _( "%s and %s" ), trait_cancel, cancel->name() );
                } else if( cancel == sp->spell_class->cancels.front() ) {
                    trait_cancel = cancel->name();
                    if( sp->spell_class->cancels.size() == 1 ) {
                        trait_cancel = string_format( "%s: %s", trait_cancel, guy.mutation_desc( cancel ) );
                    }
                } else {
                    trait_cancel = string_format( _( "%s, %s" ), trait_cancel, guy.mutation_desc( cancel ) );
                }
                if( cancel == sp->spell_class->cancels.back() ) {
                    trait_cancel += ".";
                }
            }
            if( !guy.is_avatar() || query_yn(
                    _( "Learning this spell will make you a\n\n%s: %s\n\nand lock you out of\n\n%s\n\nContinue?" ),
                    sp->spell_class->name(), guy.mutation_desc( sp->spell_class ), trait_cancel ) ) {
                guy.set_mutation( sp->spell_class );
                guy.on_mutation_gain( sp->spell_class );
                guy.add_msg_if_player( guy.mutation_desc( sp->spell_class ) );
            } else {
                return;
            }
        }
    }
    if( force || can_learn_spell( guy, sp->id ) ) {
        spellbook.emplace( sp->id, temp_spell );
        get_event_bus().send<event_type::character_learns_spell>( guy.getID(), sp->id );
        guy.add_msg_player_or_npc( m_good, _( "You learned %s!" ), _( "<npcname> learned %s!" ), sp->name );
    } else {
        guy.add_msg_player_or_npc( m_bad, _( "You can't learn this spell." ),
                                   _( "<npcname> can't learn this spell." ) );
    }
}

void known_magic::forget_spell( const std::string &sp )
{
    forget_spell( spell_id( sp ) );
}

void known_magic::forget_spell( const spell_id &sp )
{
    if( !knows_spell( sp ) ) {
        debugmsg( "Can't forget a spell you don't know!" );
        return;
    }
    add_msg( m_bad, _( "All knowledge of %s leaves you." ), sp->name );
    // TODO: add parameter for owner of known_magic for this function
    get_event_bus().send<event_type::character_forgets_spell>( get_player_character().getID(), sp->id );
    spellbook.erase( sp );
}

void known_magic::set_spell_level( const spell_id &sp, int new_level, const Character *guy )
{
    spell temp_spell( sp->id );
    if( !knows_spell( sp ) ) {
        if( new_level >= 0 ) {
            temp_spell.set_level( *guy, new_level );
            spellbook.emplace( sp->id, spell( temp_spell ) );
            get_event_bus().send<event_type::character_learns_spell>( guy->getID(), sp->id );
        }
    } else {
        if( new_level >= 0 ) {
            spell &temp_sp = get_spell( sp );
            temp_sp.set_level( *guy, new_level );
        } else {
            get_event_bus().send<event_type::character_forgets_spell>( guy->getID(), sp->id );
            spellbook.erase( sp );
        }
    }
}

void known_magic::set_spell_exp( const spell_id &sp, int new_exp, const Character *guy )
{
    spell temp_spell( sp->id );
    if( !knows_spell( sp ) ) {
        if( new_exp >= 0 ) {
            temp_spell.set_exp( new_exp );
            spellbook.emplace( sp->id, spell( temp_spell ) );
            get_event_bus().send<event_type::character_learns_spell>( guy->getID(), sp->id );
        }
    } else {
        if( new_exp >= 0 ) {
            spell &temp_sp = get_spell( sp );
            int old_level = temp_sp.get_level();
            temp_sp.set_exp( new_exp );
            if( guy->is_avatar() && old_level != temp_sp.get_level() ) {
                get_event_bus().send<event_type::player_levels_spell>( guy->getID(), sp->id, temp_sp.get_level(),
                        sp->spell_class );
            }
        } else {
            get_event_bus().send<event_type::character_forgets_spell>( guy->getID(), sp->id );
            spellbook.erase( sp );
        }
    }
}

bool known_magic::can_learn_spell( const Character &guy, const spell_id &sp,
                                   bool improved_spell ) const
{
    const spell_type &sp_t = sp.obj();
    if( sp_t.spell_class == trait_NONE ) {
        return true;
    }
    if( sp_t.spell_tags[spell_flag::MUST_HAVE_CLASS_TO_LEARN] ) {
        return guy.has_trait( sp_t.spell_class );
    }
    if( improved_spell ) {
        for( trait_id trait : guy.get_opposite_traits( sp_t.spell_class ) ) {
            if( trait->flags.count( json_flag_ALLOW_ADVANCED_SPELLS ) == 0 ) {
                return false;
            }
        }
        return true;
    }
    return !guy.has_opposite_trait( sp_t.spell_class );
}

spell &known_magic::get_spell( const spell_id &sp )
{
    if( !knows_spell( sp ) ) {
        debugmsg( "ERROR: Tried to get unknown spell" );
        static spell null_spell_reference( spell_id::NULL_ID() );
        return null_spell_reference; // Don't make up new spells in our spellbook
    }
    spell &temp_spell = spellbook[ sp ];
    return temp_spell;
}

std::vector<spell *> known_magic::get_spells()
{
    std::vector<spell *> spells;
    spells.reserve( spellbook.size() );
    for( auto &spell_pair : spellbook ) {
        spells.emplace_back( &spell_pair.second );
    }
    return spells;
}

int known_magic::available_mana() const
{
    return mana;
}

void known_magic::set_mana( int new_mana )
{
    mana = new_mana;
}

void known_magic::mod_mana( const Character &guy, int add_mana )
{
    set_mana( clamp( mana + add_mana, 0, max_mana( guy ) ) );
}

int known_magic::max_mana( const Character &guy ) const
{
    const float int_bonus = ( ( 0.2f + guy.get_int() * 0.1f ) - 1.0f ) * mana_base;
    int penalty_calc = std::round( std::max<int64_t>( 0,
                                   units::to_kilojoule( guy.get_power_level() ) ) );

    const int bionic_penalty = guy.enchantment_cache->modify_value(
                                   enchant_vals::mod::BIONIC_MANA_PENALTY, penalty_calc );

    const float unaugmented_mana = std::max( 0.0f,
                                   ( mana_base + int_bonus ) - bionic_penalty );
    return guy.calculate_by_enchantment( unaugmented_mana, enchant_vals::mod::MAX_MANA, true );
}

void known_magic::update_mana( const Character &guy, float turns )
{
    // mana should replenish in 8 hours.
    const double full_replenish = to_turns<double>( 8_hours );
    const double ratio = turns / full_replenish;
    mod_mana( guy, std::floor( ratio * std::max( 0.0,
                               guy.calculate_by_enchantment( static_cast<double>( max_mana(
                                           guy ) ), enchant_vals::mod::REGEN_MANA ) ) ) );
}

std::vector<spell_id> known_magic::spells() const
{
    std::vector<spell_id> spell_ids;
    spell_ids.reserve( spellbook.size() );
    for( const std::pair<const spell_id, spell> &pair : spellbook ) {
        spell_ids.emplace_back( pair.first );
    }
    return spell_ids;
}

bool known_magic::can_cast_any_spell( const Character &guy,
                                      std::map<magic_type_id, bool> &success_tracker )
{
    bool any_success = false;
    for( const spell_id &sp : spells() ) {
        spell &temp_spell = get_spell( sp );
        any_success = temp_spell.can_cast( guy, success_tracker ) || any_success;
    }
    return any_success;
}

void known_magic::channel_magic( Character &guy )
{
    spell_id sp_id = guy.magic->last_spell;
    if( !sp_id.is_valid() ) {
        return;
    }
    if( !guy.has_effect( effect_magic_channeling ) ||  !( sp_id->channelling_turns >= 1 ) ) {
        return;
    }

    tripoint_bub_ms target = get_map().get_bub( guy.last_magic_target_pos.value() );
    // choose the spell to channel, use channel_end_spell if the effect intensity is equal to max channelling_turns
    spell_id channel_spell_id = guy.get_effect_int( effect_magic_channeling ) < sp_id->channelling_turns
                                ? spell_id( sp_id->channel_spell ) : spell_id( sp_id ->channel_end_spell );

    if( channel_spell_id == sp_id ) {
        debugmsg( "ERROR: Spell %s channels into itself.", sp_id.c_str() );
        return;
    }
    spell channel_spell( channel_spell_id );
    channel_spell.set_level( guy, guy.magic->get_spell( sp_id ).get_effective_level() );

    if( sp_id->channel_uses_energy ) {
        if( channel_spell.can_cast( guy ) ) {
            channel_spell.consume_spell_cost( guy );
        } else {
            break_channeling( guy );
            return;
        }
    }
    guy.add_effect( effect_magic_channeling,  calendar::INDEFINITELY_LONG_DURATION );
    channel_spell.cast_all_effects( guy, target );

    if( sp_id->channelling_turns < guy.get_effect_int( effect_magic_channeling ) ) {
        //channeling completed without triggering the interrupt spell
        guy.add_msg_if_player( m_good, _( "You finish channeling %s." ), sp_id->name );
        guy.remove_effect( effect_magic_channeling );
        return;
    }
}

void known_magic::break_channeling( Character &guy )
{
    if( guy.has_effect( effect_magic_channeling ) ) {
        guy.remove_effect( effect_magic_channeling );
        guy.add_msg_if_player( m_bad, _( "Your concentration falters!" ) );
        // cast the interrupt spell if it exists
        spell_id sp_id = guy.magic->last_spell;
        if( sp_id.is_valid() && spell_id( sp_id->channel_interrupt_spell ).is_valid() ) {
            guy.add_msg_if_player( m_bad, _( "The disruption causes %s to go off!" ),
                                   spell_id( sp_id->channel_interrupt_spell )->name );
            spell interrupt_spell( spell_id( sp_id->channel_interrupt_spell ) );
            interrupt_spell.set_level( guy, guy.magic->get_spell( sp_id ).get_effective_level() );
            tripoint_bub_ms target = get_map().get_bub( guy.last_magic_target_pos.value() );
            interrupt_spell.cast_all_effects( guy, target );
        }
    }
}

// does the Character have enough energy (of the type of the spell) to cast the spell?
bool known_magic::has_enough_energy( const Character &guy, const spell &sp ) const
{
    int cost = sp.energy_cost( guy );
    switch( sp.energy_source() ) {
        case magic_energy_type::mana:
            return available_mana() >= cost;
        case magic_energy_type::bionic:
            return guy.get_power_level() >= units::from_kilojoule( static_cast<std::int64_t>( cost ) );
        case magic_energy_type::stamina:
            return guy.get_stamina() >= cost;
        case magic_energy_type::vitamin: {
            const int min_vitamin_level = sp.vitamin_energy_source().value().obj().min();
            const int current_vitamin_level = guy.vitamin_get( sp.vitamin_energy_source().value() );
            // in case the vitamin can go into negative, check min also
            return current_vitamin_level >= cost + min_vitamin_level;
        }
        case magic_energy_type::hp:
            for( const std::pair<const bodypart_str_id, bodypart> &elem : guy.get_body() ) {
                if( elem.second.get_hp_cur() > cost ) {
                    return true;
                }
            }
            return false;
        case magic_energy_type::none:
            return true;
        default:
            return false;
    }
}

void known_magic::clear_opens_spellbook_data()
{
    caster_level_adjustment = 0;
    caster_level_adjustment_by_spell.clear();
    caster_level_adjustment_by_school.clear();
    for( spell *sp : get_spells() ) {
        sp->clear_temp_adjustments();
    }
}

void known_magic::evaluate_opens_spellbook_data()
{
    for( spell *sp : get_spells() ) {
        double raw_level_adjust = caster_level_adjustment + sp->get_temp_level_adjustment();
        std::map<trait_id, double>::iterator school_it =
            caster_level_adjustment_by_school.find( sp->spell_class() );
        if( school_it != caster_level_adjustment_by_school.end() ) {
            raw_level_adjust += school_it->second;
        }
        std::map<spell_id, double>::iterator spell_it =
            caster_level_adjustment_by_spell.find( sp->id() );
        if( spell_it != caster_level_adjustment_by_spell.end() ) {
            raw_level_adjust += spell_it->second;
        }
        int final_level = clamp( sp->get_level() + static_cast<int>( raw_level_adjust ), 0,
                                 sp->get_max_level( get_player_character() ) );
        sp->set_temp_level_adjustment( final_level - sp->get_level() );
    }
}

time_duration known_magic::time_to_learn_spell( const Character &guy, const std::string &str ) const
{
    return time_to_learn_spell( guy, spell_id( str ) );
}

time_duration known_magic::time_to_learn_spell( const Character &guy, const spell_id &sp ) const
{
    const_dialogue d( get_const_talker_for( guy ), nullptr );
    const time_duration base_time = 30_minutes;
    const double int_modifier = ( guy.get_int() - 8.0 ) / 8.0;
    const double skill_modifier = guy.get_skill_level( sp->skill ) / 10.0;
    return base_time * ( 1.0 + sp->difficulty.evaluate( d ) / ( 1.0 + int_modifier + skill_modifier ) );
}

int known_magic::get_spellname_max_width()
{
    int width = 0;
    for( const spell *sp : get_spells() ) {
        width = std::max( width, utf8_width( sp->name() ) );
    }
    return width;
}

std::vector<spell> Character::spells_known_of_class( const trait_id &spell_class ) const
{
    std::vector<spell> ret;

    if( !has_trait( spell_class ) ) {
        return ret;
    }

    for( const spell_id &sp : magic->spells() ) {
        if( sp->spell_class == spell_class ) {
            ret.push_back( magic->get_spell( sp ) );
        }
    }

    return ret;
}

static void refresh_favorite( uilist *menu, std::vector<spell *> known_spells )
{
    for( uilist_entry &entry : menu->entries ) {
        if( get_player_character().magic->is_favorite( known_spells[entry.retval]->id() ) ) {
            entry.extratxt.left = 0;
            entry.extratxt.txt = _( "*" );
            entry.extratxt.color = c_white;
        } else {
            entry.extratxt.txt = "";
        }
    }
}

namespace
{
class spellcasting_callback : public uilist_callback
{
    private:
        std::vector<spell *> known_spells;
        cataimgui::scroll spell_info_scroll = cataimgui::scroll::none;
        void display_spell_info( size_t index );
    public:
        // invlets reserved for special functions
        static const std::set<int> reserved_invlets;
        bool casting_ignore;

        spellcasting_callback( std::vector<spell *> &spells,
                               bool casting_ignore ) : known_spells( spells ),
            casting_ignore( casting_ignore ) {}
        bool key( const input_context &ctxt, const input_event &event, int entnum,
                  uilist *menu ) override {
            const std::string &action = ctxt.input_to_action( event );
            if( action == "CAST_IGNORE" ) {
                casting_ignore = !casting_ignore;
                return true;
            } else if( action == "CHOOSE_INVLET" ) {
                int invlet = 0;
                invlet = popup_getkey( _( "Choose a new hotkey for this spell." ) );
                if( inv_chars.valid( invlet ) ) {
                    if( spellcasting_callback::reserved_invlets.count( invlet ) ) {
                        popup( _( "Can't use a reserved hotkey." ) );
                    } else {
                        const bool invlet_set = get_player_character().magic->set_invlet(
                                                    known_spells[entnum]->id(), invlet );
                        if( !invlet_set ) {
                            if( query_yn( _( "Hotkey already used.  Swap hotkeys?" ) ) ) {
                                get_player_character().magic->swap_invlet( known_spells[entnum]->id(), invlet );
                                popup( _( "%c set.  Close and reopen spell menu to refresh list with changes." ),
                                       invlet );
                            }
                        } else {
                            popup( _( "%c set.  Close and reopen spell menu to refresh list with changes." ),
                                   invlet );
                        }
                    }
                } else {
                    popup( _( "Hotkey removed." ) );
                    get_player_character().magic->rem_invlet( known_spells[entnum]->id() );
                }
                return true;
            } else if( action == "SCROLL_FAVORITE" ) {
                get_player_character().magic->toggle_favorite( known_spells[entnum]->id() );
                refresh_favorite( menu, known_spells );
            } else if( action == "SCROLL_UP_SPELL_MENU" ) {
                spell_info_scroll = cataimgui::scroll::line_up;
            } else if( action == "SCROLL_DOWN_SPELL_MENU" ) {
                spell_info_scroll = cataimgui::scroll::line_down;
            }
            return false;
        }

        float desired_extra_space_right( ) override {
            return std::clamp( float( EVEN_MINIMUM_TERM_WIDTH * ImGui::CalcTextSize( "X" ).x ),
                               ImGui::GetMainViewport()->Size.x * 3 / 8, ImGui::GetMainViewport()->Size.x );
        }

        void refresh( uilist *menu ) override {
            ImGui::TableSetColumnIndex( 2 );
            ImGui::SameLine( 0.0, -1.0 );
            ImVec2 info_size = ImGui::GetContentRegionAvail();
            info_size.y -= ImGui::GetTextLineHeightWithSpacing();
            if( ImGui::BeginChild( "spell info", info_size, ImGuiChildFlags_None,
                                   ImGuiWindowFlags_None ) ) {
                if( menu->previewing >= 0 && static_cast<size_t>( menu->previewing ) < known_spells.size() ) {
                    display_spell_info( menu->previewing );
                }
            }
            ImGui::EndChild();
            std::string ignore_string = casting_ignore ? _( "Ignore Distractions" ) :
                                        _( "Popup Distractions" );
            ImGui::TextColored( casting_ignore ? c_red : c_light_green, "%s %s", "[I]", ignore_string.c_str() );
            ImGui::SameLine();
            if( cataimgui::BeginRightAlign( "hotkeys" ) ) {
                ImGui::TextColored( c_yellow, "%s", _( "Assign Hotkey [=]" ) );
                cataimgui::EndRightAlign();
            }
        }
};
} // namespace

const std::set<int> spellcasting_callback::reserved_invlets { 'I', '=', '*' };

bool spell::casting_time_encumbered( const Character &guy ) const
{
    int encumb = 0;
    if( !has_flag( spell_flag::NO_LEGS ) && temp_somatic_difficulty_multiplyer > 0 ) {
        // the first 20 points of encumbrance combined is ignored
        encumb += std::max( 0, guy.avg_encumb_of_limb_type( bp_type::leg ) - 10 );
    }
    if( has_flag( spell_flag::SOMATIC ) && !guy.has_flag( json_flag_SUBTLE_SPELL ) &&
        temp_somatic_difficulty_multiplyer > 0 ) {
        // the first 20 points of encumbrance combined is ignored
        encumb += std::max( 0, guy.avg_encumb_of_limb_type( bp_type::arm ) - 10 );
    }
    return encumb > 0;
}

bool spell::energy_cost_encumbered( const Character &guy ) const
{

    if( !no_hands() && !guy.has_flag( json_flag_SUBTLE_SPELL ) ) {
        return std::max( 0, guy.avg_encumb_of_limb_type( bp_type:: hand ) - 5 ) >
               0;
    }
    return false;
}

// this prints various things about the spell out in a list
// including flags and things like "goes through walls"
std::string spell::enumerate_spell_data( const Character &guy ) const
{
    std::vector<std::string> spell_data;
    if( has_flag( spell_flag::PSIONIC ) ) {
        spell_data.emplace_back( _( "is a psionic power" ) );
    }
    if( has_flag( spell_flag::EVOCATION_SPELL ) ) {
        spell_data.emplace_back( _( "is an evocation spell" ) );
    }
    if( has_flag( spell_flag::CHANNELING_SPELL ) ) {
        spell_data.emplace_back( _( "is a channeling spell" ) );
    }
    if( has_flag( spell_flag::CONJURATION_SPELL ) ) {
        spell_data.emplace_back( _( "is a conjuration spell" ) );
    }
    if( has_flag( spell_flag::ENHANCEMENT_SPELL ) ) {
        spell_data.emplace_back( _( "is an enhancement spell" ) );
    }
    if( has_flag( spell_flag::ENERVATION_SPELL ) ) {
        spell_data.emplace_back( _( "is an enervation spell" ) );
    }
    if( has_flag( spell_flag::CONVEYANCE_SPELL ) ) {
        spell_data.emplace_back( _( "is a conveyance spell" ) );
    }
    if( has_flag( spell_flag::RESTORATION_SPELL ) ) {
        spell_data.emplace_back( _( "is a restoration spell" ) );
    }
    if( has_flag( spell_flag::TRANSFORMATION_SPELL ) ) {
        spell_data.emplace_back( _( "is a transformation spell" ) );
    }
    if( has_flag( spell_flag::CONCENTRATE ) && !has_flag( spell_flag::PSIONIC ) &&
        temp_concentration_difficulty_multiplyer > 0 ) {
        spell_data.emplace_back( _( "requires concentration" ) );
    }
    if( has_flag( spell_flag::VERBAL ) && temp_sound_multiplyer > 0 ) {
        spell_data.emplace_back( _( "verbal" ) );
    }
    if( has_flag( spell_flag::SOMATIC ) && temp_somatic_difficulty_multiplyer > 0 ) {
        spell_data.emplace_back( _( "somatic" ) );
    }
    if( !no_hands() ) {
        spell_data.emplace_back( _( "impeded by gloves" ) );
    } else if( no_hands() && !has_flag( spell_flag::PSIONIC ) ) {
        spell_data.emplace_back( _( "does not require hands" ) );
    }
    if( has_flag( spell_flag::TOUCH_REQUIRED ) ) {
        spell_data.emplace_back( _( "must touch target" ) );
    }
    if( !has_flag( spell_flag::NO_LEGS ) && temp_somatic_difficulty_multiplyer > 0 ) {
        spell_data.emplace_back( _( "requires mobility" ) );
    }
    if( effect() == "attack" && range( guy ) > 1 && has_flag( spell_flag::NO_PROJECTILE ) &&
        !has_flag( spell_flag::PSIONIC ) ) {
        spell_data.emplace_back( _( "can be cast through walls" ) );
    }
    if( effect() == "attack" && range( guy ) > 1 && has_flag( spell_flag::NO_PROJECTILE ) &&
        has_flag( spell_flag::PSIONIC ) ) {
        spell_data.emplace_back( _( "can be channeled through walls" ) );
    }
    return uppercase_first_letter( enumerate_as_string( spell_data ) );
}

void spellcasting_callback::display_spell_info( size_t index )
{
    const spell &sp = *known_spells[ index ];
    Character &pc = get_player_character();

    cataimgui::set_scroll( spell_info_scroll );
    ImGui::TextColored( c_yellow, "%s", sp.spell_class() == trait_NONE ? _( "Classless" ) :
                        sp.spell_class()->name().c_str() );
    std::string desc = sp.description();
    parse_tags( desc, *get_avatar().as_character(), *get_avatar().as_character() );
    std::vector<std::string> lines = string_split( desc, '\n' );
    for( std::string &l : lines ) {
        cataimgui::TextColoredParagraph( c_white, l );
        ImGui::NewLine();
    }
    ImGui::NewLine();

    std::vector<std::string> lines2 = string_split( sp.enumerate_spell_data( pc ), '\n' );
    for( std::string &l : lines2 ) {
        cataimgui::TextColoredParagraph( c_white, l );
        ImGui::NewLine();
    }
    ImGui::NewLine();

    if( sp.is_channeling_spell() ) {
        cataimgui::TextColoredParagraph( c_light_blue,
                                         _( "Passing turns after casting this spell will actively channel it, causing continued effects." ) );
        ImGui::NewLine();
    }

    // Calculates temp_level_adjust from EoC, saves it to the spell for later use, and prepares to display the result
    int temp_level_adjust = sp.get_temp_level_adjustment();
    std::string temp_level_adjust_string;
    if( temp_level_adjust < 0 ) {
        temp_level_adjust_string = " (-" + std::to_string( -temp_level_adjust ) + ")";
    } else if( temp_level_adjust > 0 ) {
        temp_level_adjust_string = " (+" + std::to_string( temp_level_adjust ) + ")";
    }
    const bool is_psi = sp.has_flag( spell_flag::PSIONIC );

    double column_width = ImGui::GetContentRegionAvail().x / 2.0;
    if( ImGui::BeginTable( "data", 2 ) ) {
        ImGui::TableSetupColumn( "current level", ImGuiTableColumnFlags_WidthFixed, column_width );
        ImGui::TableSetupColumn( "max level", ImGuiTableColumnFlags_WidthFixed, column_width );

        ImGui::TableNextColumn();
        ImGui::Text( "%s: %d%s%s", is_psi ? _( "Power Level" ) : _( "Spell Level" ),
                     sp.get_effective_level(),
                     sp.is_max_level( pc ) ? _( " (MAX)" ) : "", temp_level_adjust_string.c_str() );
        ImGui::TableNextColumn();
        ImGui::Text( "%s: %d", _( "Max Level" ), sp.get_max_level( pc ) );

        ImGui::TableNextColumn();

        if( !sp.valid_caster_condition( pc ) ) {
            cataimgui::draw_colored_text( sp.failed_caster_condition_message(), c_light_red, column_width );
        } else {
            cataimgui::draw_colored_text( sp.colorized_fail_percent( pc ), c_white );
        }
        ImGui::TableNextColumn();
        ImGui::Text( "%s: %d", _( "Difficulty" ), sp.get_difficulty( pc ) );

        ImGui::TableNextColumn();
        ImGui::Text( "%s: ", _( "Current Exp" ) );
        ImGui::SameLine( 0, 0 );
        ImGui::TextColored( c_light_green, "%d", sp.xp() );
        ImGui::TableNextColumn();
        ImGui::Text( "%s: ", _( "to Next Level" ) );
        ImGui::SameLine( 0, 0 );
        ImGui::TextColored( c_light_green, "%d", sp.exp_to_next_level() );

        ImGui::EndTable();
    }
    ImGui::NewLine();

    const bool cost_encumb = sp.energy_cost_encumbered( pc );
    if( pc.magic->has_enough_energy( pc, sp ) ) {
        std::string cost_string = cost_encumb ? _( "Casting Cost (impeded)" ) : _( "Casting Cost" );
        std::string psi_cost_string = cost_encumb ? _( "Channeling Cost (impeded)" ) :
                                      _( "Channeling Cost" );
        std::string energy_cur = sp.energy_source() == magic_energy_type::hp ? "" :
                                 string_format( _( " (%s current)" ), sp.energy_cur_string( pc ) );
        cataimgui::draw_colored_text( string_format( "%s: %s %s%s",
                                      is_psi ? psi_cost_string.c_str() : cost_string.c_str(),
                                      sp.energy_cost_string( pc ).c_str(),
                                      sp.energy_string().c_str(), energy_cur.c_str() ) );
    } else {
        ImGui::TextColored( c_red, "%s %s", _( "Not Enough" ), sp.energy_string().c_str() );
        ImGui::SameLine( 0, 0 );
        cataimgui::draw_colored_text( string_format( ": %s %s",
                                      sp.energy_cost_string( pc ).c_str(),
                                      sp.energy_string().c_str() ) );
    }
    const bool c_t_encumb = sp.casting_time_encumbered( pc );
    std::string psi_cast_time = c_t_encumb ? _( "Channeling Time (impeded)" ) : _( "Channeling Time" );
    std::string cast_time = c_t_encumb ? _( "Casting Time (impeded)" ) : _( "Casting Time" );
    ImGui::Text( "%s: ", is_psi ? psi_cast_time.c_str() : cast_time.c_str() );
    ImGui::SameLine( 0, 0 );
    ImGui::TextColored( c_t_encumb ? c_red : c_white, "%s",
                        moves_to_string( sp.casting_time( pc ) ).c_str() );

    std::string targets;
    if( sp.is_valid_target( spell_target::none ) ) {
        targets = _( "self" );
    } else {
        targets = sp.enumerate_targets();
    }
    ImGui::Text( "%s: %s", _( "Valid Targets" ), targets.c_str() );
    ImGui::NewLine();

    std::string target_ids;
    target_ids = sp.list_targeted_monster_names();
    if( !target_ids.empty() ) {
        ImGui::TextWrapped( _( "Only affects the monsters: %s" ), target_ids.c_str() );
        ImGui::NewLine();
    }

    // Range / AOE in two columns
    std::string range = sp.range( pc ) <= 0 ? _( "self" ) : std::to_string( sp.range( pc ) );
    ImGui::Text( "%s: %s", _( "Range" ), range.c_str() );

    std::string aoe_string_temp = is_psi ? _( "Power Radius" ) : _( "Spell Radius" );

    // if it's any type of attack spell, the stats are normal.
    if( sp.effect() == "attack" ) {
        if( sp.aoe( pc ) > 0 ) {
            std::string degree_string;
            if( sp.shape() == spell_shape::cone ) {
                aoe_string_temp = _( "Cone Arc" );
                degree_string = _( "degrees" );
            } else if( sp.shape() == spell_shape::line ) {
                aoe_string_temp = _( "Line Width" );
            }
            ImGui::Text( "%s: %d %s", aoe_string_temp.c_str(), sp.aoe( pc ), degree_string.c_str() );
        }
    } else if( sp.effect() == "short_range_teleport" ) {
        if( sp.aoe( pc ) > 0 ) {
            ImGui::Text( "%s: %d", _( "Variance" ), sp.aoe( pc ) );
        }
    } else if( sp.effect() == "summon" || sp.effect() == "fertilize_plant" ||
               sp.effect() == "effect_on_condition" ) {
        ImGui::Text( "%s: %d", aoe_string_temp.c_str(), sp.aoe( pc ) );
    } else if( sp.effect() == "ter_transform" ) {
        ImGui::Text( "%s: %s", aoe_string_temp.c_str(), sp.aoe_string( pc ).c_str() );
    } else if( sp.effect() == "banishment" ) {
        if( sp.aoe( pc ) > 0 ) {
            ImGui::Text( _( "%s: %d" ), aoe_string_temp.c_str(), sp.aoe( pc ) );
        }
    }

    // One line for damage / healing / spawn / summon effect
    const int damage = sp.damage( pc );
    // if it's any type of attack spell, the stats are normal.
    if( sp.effect() == "attack" ) {
        if( damage > 0 ) {
            std::string dot_string;
            if( sp.damage_dot( pc ) != 0 ) {
                //~ amount of damage per second, abbreviated
                dot_string = string_format( _( ", %d/sec" ), static_cast<int>( sp.damage_dot( pc ) ) );
            }
            ImGui::TextColored( sp.damage_type_color(),
                                "%s: %s %s%s", _( "Damage" ),
                                sp.damage_string( pc ).c_str(),
                                sp.damage_type_string().c_str(),
                                dot_string.c_str() );
        } else if( damage < 0 ) {
            ImGui::Text( "%s: ", _( "Healing" ) );
            ImGui::SameLine( 0, 0 );
            ImGui::TextColored( c_light_green,
                                "%s", sp.damage_string( pc ).c_str() );
        }
    } else if( sp.effect() == "short_range_teleport" ) {
        if( sp.aoe( pc ) > 0 ) {
            ImGui::Text( "%s: %d", _( "Variance" ), sp.aoe( pc ) );
        }
    } else if( sp.effect() == "fertilize_plant" ) {
        if( damage > 0 ) {
            ImGui::Text( "%s: ", _( "Fertility Increase" ) );
            ImGui::SameLine( 0, 0 );
            ImGui::TextColored( c_light_green,
                                "%s percent of a season", sp.damage_string( pc ).c_str() );
        }
    } else if( sp.effect() == "spawn_item" ) {
        if( sp.has_flag( spell_flag::SPAWN_GROUP ) ) {
            // todo: more user-friendly presentation
            const std::string s = string_format( _( "Spawn item group %1$s %2$d times" ),
                                                 sp.effect_data(),
                                                 sp.damage( pc ) );
            ImGui::Text( "%s", s.c_str() );
        } else {
            ImGui::Text( "%s %d %s", _( "Spawn" ), sp.damage( pc ),
                         item::nname( itype_id( sp.effect_data() ), sp.damage( pc ) ).c_str() );
        }
    } else if( sp.effect() == "summon" ) {
        std::string monster_name = "FIXME";
        if( sp.has_flag( spell_flag::SPAWN_GROUP ) ) {
            // TODO: Get a more user-friendly group name
            if( MonsterGroupManager::isValidMonsterGroup( mongroup_id( sp.effect_data() ) ) ) {
                monster_name = "from " + sp.effect_data();
            } else {
                debugmsg( "Unknown monster group: %s", sp.effect_data() );
            }
        } else {
            monster_name = monster( mtype_id( sp.effect_data() ) ).get_name( );
        }
        ImGui::Text( "%s %d %s", _( "Summon" ), sp.damage( pc ), monster_name.c_str() );
    } else if( sp.effect() == "targeted_polymorph" ) {
        std::string monster_name = sp.effect_data();
        if( sp.has_flag( spell_flag::POLYMORPH_GROUP ) ) {
            // TODO: Get a more user-friendly group name
            if( MonsterGroupManager::isValidMonsterGroup( mongroup_id( sp.effect_data() ) ) ) {
                monster_name = _( "random creature" );
            } else {
                debugmsg( "Unknown monster group: %s", sp.effect_data() );
            }
        } else if( monster_name.empty() ) {
            monster_name = _( "random creature" );
        } else {
            monster_name = mtype_id( sp.effect_data() )->nname();
        }
        ImGui::Text( _( "Targets under: %dhp become a %s" ), sp.damage( pc ),
                     monster_name.c_str() );
    } else if( sp.effect() == "banishment" ) {
        ImGui::Text( "%s: %s %s", _( "Damage" ), sp.damage_string( pc ).c_str(),
                     sp.damage_type_string().c_str() );
    }

    // todo: damage over time here, when it gets implemented

    // Show duration for spells that endure
    if( sp.duration( pc ) > 0 || sp.has_flag( spell_flag::PERMANENT ) ||
        sp.has_flag( spell_flag::PERMANENT_ALL_LEVELS ) ) {
        ImGui::Text( "%s: %s", _( "Duration" ), sp.duration_string( pc ).c_str() );
    }

    if( sp.has_components() ) {
        ImGui::NewLine();
        if( !sp.components().get_components().empty() ) {
            for( const std::string &line : sp.components().get_folded_components_list(
                     &pc, 0, c_light_gray, pc.crafting_inventory( pc.pos_bub(), 0, false ), return_true<item> ) ) {
                cataimgui::TextColoredParagraph( c_white, line );
                ImGui::NewLine();
            }
        }
        if( !( sp.components().get_tools().empty() && sp.components().get_qualities().empty() ) ) {
            for( const std::string &line : sp.components().get_folded_tools_list(
                     &pc, 0, c_light_gray, pc.crafting_inventory( pc.pos_bub(), 0, false ) ) ) {
                cataimgui::TextColoredParagraph( c_white, line );
                ImGui::NewLine();
            }
        }
    }
}

bool known_magic::set_invlet( const spell_id &sp, int invlet )
{
    if( invlets_to_spells.count( invlet ) ) {
        return false;
    }
    rem_invlet( sp );
    spells_to_invlets[sp] = invlet;
    invlets_to_spells[invlet] = sp;
    return true;
}

void known_magic::swap_invlet( const spell_id &new_sp, int invlet )
{
    if( !invlets_to_spells.count( invlet ) ) {
        // If invlet is not in use, simply set it.
        if( !set_invlet( new_sp, invlet ) ) {
            debugmsg( "Failed to set '%s' spell to '%c' invlet", new_sp.c_str(), static_cast<char>( invlet ) );
        }
        return;
    }
    spell_id old_sp = invlets_to_spells[invlet];
    int new_sp_old_invlet = get_invlet( new_sp );

    rem_invlet( old_sp );
    rem_invlet( new_sp );
    spells_to_invlets[new_sp] = invlet;
    invlets_to_spells[invlet] = new_sp;
    if( new_sp != old_sp && new_sp_old_invlet != 0 ) {
        spells_to_invlets[old_sp] = new_sp_old_invlet;
        invlets_to_spells[new_sp_old_invlet] = old_sp;
    }
}

void known_magic::rem_invlet( const spell_id &sp )
{
    auto it = spells_to_invlets.find( sp );
    if( it == spells_to_invlets.end() ) {
        return;
    }
    invlets_to_spells.erase( it->second );
    spells_to_invlets.erase( it );
}

void known_magic::build_invlets_to_spells()
{
    invlets_to_spells.clear();
    for( auto const &[spell_id, invlet] : spells_to_invlets ) {
        if( !invlets_to_spells.insert( {invlet, spell_id} ).second ) {
            // Two spells are mapped to the same invlet, this should not have happened.
            debugmsg( "Two spells are assigned invlet '%d': '%s', '%s'", invlet, spell_id.c_str(),
                      invlets_to_spells[invlet].c_str() );
        }
    }
}

void known_magic::toggle_favorite( const spell_id &sp )
{
    if( favorites.count( sp ) > 0 ) {
        favorites.erase( sp );
    } else {
        favorites.emplace( sp );
    }
}

bool known_magic::is_favorite( const spell_id &sp )
{
    return favorites.count( sp ) > 0;
}

static std::string action_bound_to_key( const input_context &ctxt, char key )
{
    return ctxt.input_to_action( input_event( key, input_event_t::keyboard_char ) );
}

int known_magic::get_invlet( const spell_id &sp )
{
    auto found = spells_to_invlets.find( sp );
    if( found != spells_to_invlets.end() ) {
        return found->second;
    }
    // For spells without an invlet, assign first available one.
    // Assignment is "sticky" (permanent), to avoid invlets getting scrambled
    // when spells are added or subtracted.
    // TODO: respect "Auto inventory letters" option?
    input_context ctxt( "SPELL_MENU", keyboard_mode::keychar );
    // Register standard uilist actions that might be bound to keys
    ctxt.register_action( "UILIST.UP" );
    ctxt.register_action( "UILIST.DOWN" );
    ctxt.register_action( "UILIST.LEFT" );
    ctxt.register_action( "UILIST.RIGHT" );
    for( char &ch : inv_chars.get_allowed_chars() ) {
        int invlet = static_cast<int>( static_cast<unsigned char>( ch ) );
        if( invlets_to_spells.count( invlet ) ) {
            continue;
        }
        if( spellcasting_callback::reserved_invlets.count( invlet ) ) {
            continue;
        }
        if( action_bound_to_key( ctxt, ch ) != "ERROR" ) {
            continue;
        }
        if( !set_invlet( sp, invlet ) ) {
            debugmsg( "Attempt to set invlet '%c' for '%s' failed", ch, sp.c_str() );
            continue;
        }
        return invlet;
    }
    return 0;
}

spell &known_magic::select_spell( Character &guy )
{
    std::vector<spell *> known_spells_sorted = get_spells();

    // Sort the spell lists by 3 dimensions.
    sort( known_spells_sorted.begin(), known_spells_sorted.end(),
    [&guy, this]( spell * left, spell * right ) -> int {
        const bool l_fav = guy.magic->is_favorite( left->id() );
        const bool r_fav = guy.magic->is_favorite( right->id() );
        // 1. Favorite spells before non-favorite
        if( l_fav != r_fav )
        {
            return l_fav > r_fav;
        }
        const int l_invlet = get_invlet( left->id() );
        const int r_invlet = get_invlet( right->id() );
        // 2. By invlet, if present (but in allowed_chars order; e.g.,
        //    lower-case first)
        if( l_invlet != r_invlet )
        {
            return inv_chars.ordinal( l_invlet ) < inv_chars.ordinal( r_invlet );
        }
        // 3. By spell name
        return strcmp( left->name().c_str(), right->name().c_str() ) < 0;
    } );
    // set the height of the spell ui
    const float min_y_pix = EVEN_MINIMUM_TERM_HEIGHT * ImGui::GetTextLineHeight();
    float spell_menu_height = std::max( std::min( ( ( known_spells_sorted.size() + 3 ) *
                                        ImGui::GetTextLineHeightWithSpacing() ), ImGui::GetMainViewport()->Size.y * 9 / 10 ),
                                        float( ( ImGui::GetMainViewport()->Size.y < min_y_pix * 1.50 ) ? min_y_pix : min_y_pix * 1.50 ) );

    uilist spell_menu;
    spell_menu.desired_bounds = {
        -1.0,
            -1.0,
            std::clamp( float( EVEN_MINIMUM_TERM_WIDTH * ImGui::CalcTextSize( "X" ).x ), ImGui::GetMainViewport()->Size.x * 3 / 8, ImGui::GetMainViewport()->Size.x ),
            spell_menu_height
        };

    spell_menu.title = _( "Choose a Supernatural Power" );
    spell_menu.input_category = "SPELL_MENU";
    spell_menu.additional_actions.emplace_back( "CHOOSE_INVLET", translation() );
    spell_menu.additional_actions.emplace_back( "CAST_IGNORE", translation() );
    spell_menu.additional_actions.emplace_back( "SCROLL_UP_SPELL_MENU", translation() );
    spell_menu.additional_actions.emplace_back( "SCROLL_DOWN_SPELL_MENU", translation() );
    spell_menu.additional_actions.emplace_back( "SCROLL_FAVORITE", translation() );
    spell_menu.hilight_disabled = true;
    spellcasting_callback cb( known_spells_sorted, casting_ignore );
    spell_menu.callback = &cb;
    spell_menu.add_category( "all", _( "All" ) );
    spell_menu.add_category( "favorites", _( "Favorites" ) );

    std::vector<std::pair<std::string, std::string>> categories;
    for( const spell *s : known_spells_sorted ) {
        if( ( s->spell_class().is_valid() || s->spell_class() == trait_NONE ) ) {
            const std::string spell_class_name = s->spell_class() == trait_NONE ? _( "Classless" ) :
                                                 s->spell_class().obj().name();
            categories.emplace_back( s->spell_class().str(), spell_class_name );
            std::sort( categories.begin(), categories.end(), []( const std::pair<std::string, std::string> &a,
            const std::pair<std::string, std::string> &b ) {
                return localized_compare( a.second, b.second );
            } );
            const auto itr = std::unique( categories.begin(), categories.end() );
            categories.erase( itr, categories.end() );
        }
    }
    for( std::pair<std::string, std::string> &cat : categories ) {
        spell_menu.add_category( cat.first, cat.second );
    }

    spell_menu.set_category_filter( [&guy, known_spells_sorted]( const uilist_entry & entry,
    const std::string & key )->bool {
        if( key == "all" )
        {
            return true;
        } else if( key == "favorites" )
        {
            return guy.magic->is_favorite( known_spells_sorted[entry.retval]->id() );
        }
        return ( known_spells_sorted[entry.retval]->spell_class().is_valid() || known_spells_sorted[entry.retval]->spell_class() == trait_NONE ) && known_spells_sorted[entry.retval]->spell_class().str() == key;
    } );
    if( !favorites.empty() ) {
        spell_menu.set_category( "favorites" );
    } else {
        spell_menu.set_category( "all" );
    }

    for( size_t i = 0; i < known_spells_sorted.size(); i++ ) {
        spell_menu.addentry( static_cast<int>( i ), known_spells_sorted[i]->can_cast( guy ),
                             get_invlet( known_spells_sorted[i]->id() ), known_spells_sorted[i]->name() );
    }
    refresh_favorite( &spell_menu, known_spells_sorted );

    spell_menu.query( true, 50, true );

    casting_ignore = static_cast<spellcasting_callback *>( spell_menu.callback )->casting_ignore;
    if( spell_menu.ret < 0 ) {
        static spell null_spell_reference( spell_id::NULL_ID() );
        return null_spell_reference;
    }
    spell *selected_spell = known_spells_sorted[spell_menu.ret];
    return *selected_spell;
}

void known_magic::on_mutation_gain( const trait_id &mid, Character &guy )
{
    for( const std::pair<const spell_id, int> &sp : mid->spells_learned ) {
        learn_spell( sp.first, guy, true );
        spell &temp_sp = get_spell( sp.first );
        for( int level = 0; level < sp.second; level++ ) {
            temp_sp.gain_level( guy );
        }
    }
}

void known_magic::on_mutation_loss( const trait_id &mid, Character &guy )
{
    for( const std::pair<const spell_id, int> &sp : mid->spells_learned ) {
        spell &temp_sp = get_spell( sp.first );
        int new_level = temp_sp.get_level() - sp.second;
        if( new_level > 0 ) {
            temp_sp.set_level( guy, new_level );
        } else {
            forget_spell( sp.first );
        }
    }
}

void spellbook_callback::add_spell( const spell_id &sp )
{
    spells.emplace_back( sp.obj() );
}

static std::string color_number( const int num )
{
    if( num > 0 ) {
        return colorize( std::to_string( num ), c_light_green );
    } else if( num < 0 ) {
        return colorize( std::to_string( num ), c_light_red );
    } else {
        return colorize( std::to_string( num ), c_white );
    }
}

static std::string color_string_from_number( const int num, const std::string &text,
        bool add_plus_sign = false )
{
    if( num > 0 ) {
        return colorize( add_plus_sign ? "+" : "" + text, c_light_green );
    } else if( num < 0 ) {
        return colorize( text, c_light_red );
    } else {
        return colorize( text, c_white );
    }
}

static std::string color_number( const float num )
{
    if( num > 10 ) {
        return colorize( string_format( "+%.0f", num ), c_light_green );
    } else if( num < -10 ) {
        return colorize( string_format( "%.0f", num ), c_light_red );
    } else if( num > 0 ) {
        return colorize( string_format( "+%.2f", num ), c_light_green );
    } else if( num < 0 ) {
        return colorize( string_format( "%.2f", num ), c_light_red );
    } else {
        return colorize( "0", c_white );
    }
}

namespace
{

enum class minmax_row_type {
    DURATION,
    ENERGY,
    DEFAULT
};

} // namespace

static void draw_minmax_row( const dialogue &d, const std::string &label, const dbl_or_var &min_d,
                             const dbl_or_var &inc_d, const dbl_or_var &max_d, minmax_row_type type = minmax_row_type::DEFAULT,
                             bool check_minmax = false, bool absolute = false, const spell_type *sp = nullptr )
{
    const int min = absolute ? std::abs( static_cast<int>( min_d.evaluate( d ) ) ) : static_cast<int>
                    ( min_d.evaluate( d ) );
    const float inc = absolute ? std::abs( static_cast<float>( inc_d.evaluate(
            d ) ) ) : static_cast<float>( inc_d.evaluate( d ) );
    const int max = absolute ? std::abs( static_cast<int>( max_d.evaluate( d ) ) ) : static_cast<int>
                    ( max_d.evaluate( d ) );
    if( check_minmax && ( min == 0 || max == 0 ) ) {
        return;
    }

    std::string min_str;
    std::string inc_str;
    std::string max_str;

    switch( type ) {
        case minmax_row_type::DURATION:

            // if less than a second, handle separately
            if( min < 100 ) {
                // ideally time_duration itself will handle time smaller than 100 moves, but not a thing yet
                min_str = color_string_from_number( min, string_format( _( "%.2f seconds" ), min / 100.f ) );
            } else {
                min_str = color_string_from_number( min, to_string( time_duration::from_moves( min ), true ) ) ;
            }

            if( inc < 100 ) {
                inc_str = color_string_from_number( inc, string_format( _( "%.2f seconds" ), inc / 100.f ), true );
            } else {
                inc_str = color_string_from_number( inc, to_string( time_duration::from_moves( inc ), true ) );
            }

            if( max < 100 ) {
                max_str = color_string_from_number( max, string_format( _( "%.2f seconds" ), max / 100.f ) );
            } else {
                max_str = color_string_from_number( max, to_string( time_duration::from_moves( max ), true ) );
            }

            break;

        case minmax_row_type::ENERGY:

            min_str = color_string_from_number( min, string_format( "%d %s", min, sp->energy_string() ) );
            inc_str = color_number( inc );
            max_str = color_number( max );

            break;
        default:
            min_str = color_number( min );
            inc_str = color_number( inc );
            max_str = color_number( max );
            break;
    }

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextColored( c_light_gray, "%s", label.c_str() );
    ImGui::TableNextColumn();
    cataimgui::draw_colored_text( min_str );
    ImGui::TableNextColumn();
    if( inc != 0 ) {
        cataimgui::draw_colored_text( inc_str );
    }
    ImGui::TableNextColumn();
    cataimgui::draw_colored_text( max_str );
}

static void draw_spellbook_info( const spell_type &sp )
{
    const spell fake_spell( sp.id );
    Character &pc = get_player_character();
    dialogue d( get_talker_for( pc ), nullptr );

    cataimgui::draw_colored_text( sp.name.translated(), c_light_green );
    ImGui::SameLine();

    const std::string spell_class = sp.spell_class == trait_NONE ? _( "Classless" ) :
                                    sp.spell_class->name();
    float posX = ImGui::GetCursorPosX() + ImGui::GetColumnWidth() - ImGui::CalcTextSize(
                     spell_class.c_str() ).x
                 - ImGui::GetScrollX() - 2 * ImGui::GetStyle().ItemSpacing.x;
    if( posX > ImGui::GetCursorPosX() ) {
        ImGui::SetCursorPosX( posX );
    }
    ImGui::TextColored( c_yellow, "%s", spell_class.c_str() );

    ImGui::NewLine();
    std::vector<std::string> lines = string_split( sp.description.translated(), '\n' );
    for( std::string &l : lines ) {
        cataimgui::TextColoredParagraph( c_white, l );
        ImGui::NewLine();
    }
    ImGui::NewLine();

    cataimgui::draw_colored_text( string_format( "%s: %d", _( "Difficulty" ),
                                  static_cast<int>( sp.difficulty.evaluate( d ) ) ) );
    cataimgui::draw_colored_text( string_format( "%s: %d", _( "Max Level" ),
                                  static_cast<int>( sp.max_level.evaluate( d ) ) ) );

    const std::string fx = sp.effect_name;
    std::string damage_string;
    std::string aoe_string;
    bool has_damage_type = false;
    if( fx == "attack" ) {
        damage_string = _( "Damage" );
        aoe_string = _( "AoE" );
        has_damage_type = sp.min_damage.evaluate( d ) > 0 && sp.max_damage.evaluate( d ) > 0;
    } else if( fx == "spawn_item" || fx == "summon_monster" ) {
        damage_string = _( "Spawned" );
    } else if( fx == "fertilize_plant" ) {
        damage_string = _( "Fertility Increase" );
        aoe_string = _( "AoE" );
    } else if( fx == "targeted_polymorph" ) {
        damage_string = _( "Threshold" );
    } else if( fx == "recover_energy" ) {
        damage_string = _( "Recover" );
    } else if( fx == "short_range_teleport" ) {
        aoe_string = _( "Variance" );
    } else if( fx == "area_pull" || fx == "area_push" ||  fx == "ter_transform" ) {
        aoe_string = _( "AoE" );
    }

    if( has_damage_type ) {
        cataimgui::draw_colored_text( string_format( "%s: %s",
                                      _( "Damage Type" ),
                                      colorize( fake_spell.damage_type_string(), fake_spell.damage_type_color() ) ) );
    }

    if( ImGui::BeginTable( "stats", 4,
                           ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersOuter |
                           ImGuiTableFlags_BordersInnerV ) ) {
        ImGui::TableSetupColumn( _( "Stat Gain" ), 0 );
        ImGui::TableSetupColumn( _( "lvl 0" ), 0 );
        ImGui::TableSetupColumn( _( "per lvl" ), 0 );
        ImGui::TableSetupColumn( _( "max lvl" ), 0 );
        ImGui::TableHeadersRow();

        if( !damage_string.empty() ) {
            if( damage_string == _( "Damage" ) && ( sp.min_damage.evaluate( d ) < 0 ||
                                                    sp.max_damage.evaluate( d ) < 0 ) ) {
                damage_string = _( "Healing" );
            }
            if( fake_spell.has_flag( spell_flag::RANDOM_DAMAGE ) ) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextColored( c_light_gray, "%s", damage_string.c_str() );
                ImGui::TableNextColumn();
                ImGui::TextColored( c_light_green, "%d-%d",
                                    static_cast<int>( std::abs( sp.min_damage.evaluate( d ) ) ),
                                    std::abs( static_cast<int>( sp.max_damage.evaluate( d ) ) ) );
                ImGui::TableNextColumn();
                const std::pair<float, float> increment = sp.calculate_damage_increment();
                ImGui::TextColored( c_light_green, "%.2f - %.2f", std::min( std::abs( increment.first ),
                                    std::abs( increment.second ) ), std::max( std::abs( increment.first ),
                                            std::abs( increment.second ) ) );
                ImGui::TableNextColumn();
                const std::pair<int, int> max_damage = sp.damage_at_max_level();
                ImGui::TextColored( c_light_green, "%d-%d", std::min( std::abs( max_damage.first ),
                                    std::abs( max_damage.second ) ), std::max( std::abs( max_damage.first ),
                                            std::abs( max_damage.second ) ) );
            } else {
                draw_minmax_row( d, damage_string, sp.min_damage, sp.damage_increment, sp.max_damage,
                                 minmax_row_type::DEFAULT, true );
            }
        }

        draw_minmax_row( d, _( "Range" ), sp.min_range, sp.range_increment, sp.max_range,
                         minmax_row_type::DEFAULT, true );

        if( !aoe_string.empty() ) {
            draw_minmax_row( d, aoe_string, sp.min_aoe, sp.aoe_increment, sp.max_aoe, minmax_row_type::DEFAULT,
                             true );
        }

        draw_minmax_row( d, _( "Duration" ), sp.min_duration, sp.duration_increment, sp.max_duration,
                         minmax_row_type::DURATION, true, false );
        draw_minmax_row( d, _( "Cast Cost" ), sp.base_energy_cost, sp.energy_increment,
                         sp.final_energy_cost, minmax_row_type::ENERGY, false, false, &sp );
        draw_minmax_row( d, _( "Cast Time" ), sp.base_casting_time, sp.casting_time_increment,
                         sp.final_casting_time, minmax_row_type::DURATION, false );

        ImGui::EndTable();
    }
}

float spellbook_callback::desired_extra_space_right( )
{
    return 38 * ImGui::CalcTextSize( "X" ).x;
}

void spellbook_callback::refresh( uilist *menu )
{
    ImGui::TableSetColumnIndex( 2 );
    ImVec2 info_size = ImGui::GetContentRegionAvail();
    if( ImGui::BeginChild( "spellbook info", info_size,
                           ImGuiChildFlags_AlwaysAutoResize | ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY,
                           ImGuiWindowFlags_None ) ) {
        if( menu->selected >= 0 && static_cast<size_t>( menu->selected ) < spells.size() ) {
            draw_spellbook_info( spells[menu->selected] );
        }
    }
    ImGui::EndChild();
}

bool fake_spell::is_valid() const
{
    return id.is_valid() && !id.is_empty();
}

void fake_spell::load( const JsonObject &jo )
{
    mandatory( jo, false, "id", id );
    optional( jo, false, "hit_self", self, self_default );

    optional( jo, false, "once_in", trigger_once_in, trigger_once_in_default );
    optional( jo, false, "message", trigger_message );
    optional( jo, false, "npc_message", npc_trigger_message );
    int max_level_int;
    optional( jo, false, "max_level", max_level_int, -1 );
    if( max_level_int == -1 ) {
        max_level = std::nullopt;
    } else {
        max_level = max_level_int;
    }
    optional( jo, false, "min_level", level, level_default );
    if( jo.has_string( "level" ) ) {
        debugmsg( "level member for fake_spell was renamed to min_level.  id: %s", id.c_str() );
    }
}

void fake_spell::serialize( JsonOut &json ) const
{
    json.start_object();
    json.member( "id", id );
    json.member( "hit_self", self, self_default );
    json.member( "once_in", trigger_once_in, trigger_once_in_default );
    json.member( "max_level", max_level, max_level_default );
    json.member( "min_level", level, level_default );
    json.end_object();
}

void fake_spell::deserialize( const JsonObject &data )
{
    load( data );
}

spell fake_spell::get_spell( const Creature &caster, int min_level_override ) const
{
    spell sp( id );
    // the max level this spell will be. can be optionally limited
    int spell_max_level = sp.get_max_level( caster );
    int spell_limiter = max_level ? *max_level : spell_max_level;
    // level is the minimum level the fake_spell will output
    min_level_override = std::max( min_level_override, level );
    if( min_level_override > spell_limiter ) {
        // this override is for min level, and does not override max level
        if( spell_limiter <= 0 ) {
            spell_limiter = min_level_override;
        } else {
            min_level_override = spell_limiter;
        }
    }
    // make sure max level is not lower then min level
    spell_limiter = std::max( min_level_override, spell_limiter );
    // the "level" of the fake spell is the goal, but needs to be clamped to min and max
    int level_of_spell = clamp( level, min_level_override, spell_limiter );
    if( level > spell_limiter ) {
        debugmsg( "ERROR: fake spell %s has higher min_level than max_level", id.c_str() );
        return sp;
    }
    sp.set_exp( sp.exp_for_level( level_of_spell ) );

    return sp;
}

// intended for spells without casters
spell fake_spell::get_spell() const
{
    spell sp( id );
    return sp;
}

void spell_events::notify( const cata::event &e )
{
    switch( e.type() ) {
        case event_type::player_levels_spell: {
            spell_id sid = e.get<spell_id>( "spell" );
            int slvl = e.get<int>( "new_level" );
            spell_type spell_cast = spell_factory.obj( sid );
            for( std::map<std::string, int>::iterator it = spell_cast.learn_spells.begin();
                 it != spell_cast.learn_spells.end(); ++it ) {
                int learn_at_level = it->second;
                const std::string learn_spell_id = it->first;
                if( learn_at_level <= slvl && !get_player_character().magic->knows_spell( learn_spell_id ) &&
                    get_player_character().magic->can_learn_spell( get_player_character(), spell_id( learn_spell_id ),
                            true ) ) {
                    get_player_character().magic->learn_spell( learn_spell_id, get_player_character(), true );
                    spell_type spell_learned = spell_factory.obj( spell_id( learn_spell_id ) );
                    add_msg(
                        _( "Your experience and knowledge in creating and manipulating magical energies to cast %s have opened your eyes to new possibilities, you can now cast %s." ),
                        spell_cast.name,
                        spell_learned.name );
                }
            }
            break;
        }
        default:
            break;

    }
}

void spell_migration::load( const JsonObject &jo )
{
    spell_migration migration;
    mandatory( jo, false, "from", migration.id_old );
    optional( jo, false, "to", migration.id_new );
    spell_migrations.emplace( migration.id_old, migration );
}

void spell_migration::reset()
{
    spell_migrations.clear();
}

void spell_migration::check()
{
    for( const auto &[from_id, pm] : spell_migrations ) {
        if( pm.id_new.has_value() && !pm.id_new.value().is_valid() ) {
            debugmsg( "spell migration specifies invalid id '%s'", pm.id_new.value().str() );
            continue;
        }
    }
}

const spell_migration *spell_migration::find_migration( const spell_id &original )
{
    const auto migration_it = spell_migrations.find( original );
    if( migration_it == spell_migrations.cend() ) {
        return nullptr;
    }
    return &migration_it->second;
}

void known_magic::migrate_spells()
{
    std::vector<spell_id> removed_spells;
    std::map<spell_id, spell> new_spellbook_spells;

    for( auto &[sp_id, sp] : spellbook ) {
        const spell_migration *m = spell_migration::find_migration( sp_id );
        if( m != nullptr ) {
            if( m->id_new.has_value() ) {
                const spell new_spell( m->id_new.value(), sp.xp(), sp.get_temp_level_adjustment() );
                removed_spells.emplace_back( sp_id );
                new_spellbook_spells.emplace( m->id_new.value(), new_spell );
            } else {
                removed_spells.emplace_back( sp_id );
            }
        }
    }

    for( const spell_id s : removed_spells ) {
        spellbook.erase( s );
    }
    spellbook.merge( new_spellbook_spells );

}
