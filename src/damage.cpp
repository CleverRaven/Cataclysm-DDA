#include "damage.h"

#include <algorithm>
#include <map>
#include <memory>
#include <numeric>
#include <string>
#include <utility>

#include "bodypart.h"
#include "cata_utility.h"
#include "creature.h"
#include "debug.h"
#include "dialogue.h"
#include "effect_on_condition.h"
#include "flexbuffer_json.h"
#include "generic_factory.h"
#include "item.h"
#include "json.h"
#include "monster.h"
#include "mtype.h"
#include "talker.h"
#include "units.h"

static const damage_type_id damage_all( "all" );
static const damage_type_id damage_non_physical( "non_physical" );
static const damage_type_id damage_physical( "physical" );

static std::map<damage_info_order::info_type, std::vector<damage_info_order>> sorted_order_lists;

namespace
{

generic_factory<damage_type> damage_type_factory( "damage type" );
generic_factory<damage_info_order> damage_info_order_factory( "damage info order" );

} // namespace

/** @relates string_id */
template<>
const damage_type &string_id<damage_type>::obj() const
{
    return damage_type_factory.obj( *this );
}

/** @relates string_id */
template<>
bool string_id<damage_type>::is_valid() const
{
    return damage_type_factory.is_valid( *this );
}

/** @relates string_id */
template<>
const damage_info_order &string_id<damage_info_order>::obj() const
{
    return damage_info_order_factory.obj( *this );
}

/** @relates string_id */
template<>
bool string_id<damage_info_order>::is_valid() const
{
    return damage_info_order_factory.is_valid( *this );
}

void damage_type::load_damage_types( const JsonObject &jo, const std::string &src )
{
    damage_type_factory.load( jo, src );
}

void damage_type::finalize_all()
{
    damage_type_factory.finalize();
}

void damage_type::reset()
{
    damage_type_factory.reset();
}

const std::vector<damage_type> &damage_type::get_all()
{
    return damage_type_factory.get_all();
}

void damage_info_order::load_damage_info_orders( const JsonObject &jo, const std::string &src )
{
    damage_info_order_factory.load( jo, src );
}

void damage_info_order::reset()
{
    damage_info_order_factory.reset();
    sorted_order_lists.clear();
}

const std::vector<damage_info_order> &damage_info_order::get_all()
{
    return damage_info_order_factory.get_all();
}

const std::vector<damage_info_order> &damage_info_order::get_all( info_type sort_by )
{
    return sorted_order_lists.at( sort_by );
}

static damage_info_order::info_disp read_info_disp( const std::string &s )
{
    if( s == "detailed" ) {
        return damage_info_order::info_disp::DETAILED;
    } else if( s == "basic" ) {
        return damage_info_order::info_disp::BASIC;
    } else {
        return damage_info_order::info_disp::NONE;
    }
}

void damage_type::load( const JsonObject &jo, std::string_view src )
{
    mandatory( jo, was_loaded, "name", name );
    optional( jo, was_loaded, "skill", skill, skill_id::NULL_ID() );
    optional( jo, was_loaded, "physical", physical );
    optional( jo, was_loaded, "melee_only", melee_only );
    optional( jo, was_loaded, "edged", edged );
    optional( jo, was_loaded, "environmental", env );
    optional( jo, was_loaded, "material_required", material_required );
    optional( jo, was_loaded, "mon_difficulty", mon_difficulty );
    optional( jo, was_loaded, "no_resist", no_resist );
    optional( jo, was_loaded, "bash_conversion_factor", bash_conversion_factor, 0.0 );
    optional( jo, was_loaded, "derive_wounds", derive_wounds, true );
    if( jo.has_object( "immune_flags" ) ) {
        JsonObject jsobj = jo.get_object( "immune_flags" );
        if( jsobj.has_array( "monster" ) ) {
            mon_immune_flags.clear();
            for( const std::string flg : jsobj.get_array( "monster" ) ) {
                mon_immune_flags.insert( flg );
            }
        }
        if( jsobj.has_array( "character" ) ) {
            immune_flags.clear();
            for( const std::string flg : jsobj.get_array( "character" ) ) {
                immune_flags.insert( flg );
            }
        }
    }

    if( !was_loaded || jo.has_string( "magic_color" ) ) {
        std::string color_str;
        optional( jo, was_loaded, "magic_color", color_str, "black" );
        magic_color = color_from_string( color_str );
    }

    if( jo.has_array( "derived_from" ) ) {
        JsonArray ja = jo.get_array( "derived_from" );
        derived_from = { damage_type_id( ja.get_string( 0 ) ), static_cast<float>( ja.get_float( 1 ) ) };
    }

    for( JsonValue jv : jo.get_array( "onhit_eocs" ) ) {
        onhit_eocs.push_back( effect_on_conditions::load_inline_eoc( jv, std::string( src ) ) );
    }

    for( JsonValue jv : jo.get_array( "ondamage_eocs" ) ) {
        ondamage_eocs.push_back( effect_on_conditions::load_inline_eoc( jv, std::string( src ) ) );
    }
}

void damage_type::check()
{
    for( const damage_type &dt : damage_type::get_all() ) {
        const std::vector<damage_info_order> &dio_list = damage_info_order::get_all();
        auto iter = std::find_if( dio_list.begin(), dio_list.end(),
        [&dt]( const damage_info_order & dio ) {
            return dt.id == dio.dmg_type;
        } );
        if( iter == dio_list.end() ) {
            debugmsg( "damage type %s has no associated damage_info_order type.", dt.id.c_str() );
        }
        if( dt.bash_conversion_factor < 0.0 ) {
            debugmsg( "damage type %s has bash conversion factor < 0.", dt.id.str() );
        }
    }
}

void damage_info_order::damage_info_order_entry::load( const JsonObject &jo,
        std::string_view member )
{
    if( jo.has_object( member ) || jo.has_int( member ) ) {
        if( jo.has_int( member ) ) {
            show_type = true;
            order = jo.get_int( member );
        } else {
            JsonObject jsobj = jo.get_object( member );
            mandatory( jsobj, false, "order", order );
            optional( jsobj, false, "show_type", show_type, true );
        }
    }
}

void damage_info_order::load( const JsonObject &jo, std::string_view )
{
    dmg_type = damage_type_id( id.c_str() );
    bionic_info.load( jo, "bionic_info" );
    protection_info.load( jo, "protection_info" );
    pet_prot_info.load( jo, "pet_prot_info" );
    melee_combat_info.load( jo, "melee_combat_info" );
    ablative_info.load( jo, "ablative_info" );
    optional( jo, was_loaded, "verb", verb );

    if( !was_loaded || jo.has_string( "info_display" ) ) {
        std::string info_str = info_display == info_disp::DETAILED ? "detailed" :
                               info_display == info_disp::BASIC ? "basic" : "none";
        optional( jo, was_loaded, "info_display", info_str, "none" );
        info_display = read_info_disp( info_str );
    }
}

static void prepare_sorted_lists( std::vector<damage_info_order> &list,
                                  damage_info_order::info_type sb )
{
    for( auto iter = list.begin(); iter != list.end(); ) {
        bool erase = false;
        switch( sb ) {
            case damage_info_order::info_type::BIO:
                if( !iter->bionic_info.show_type ) {
                    erase = true;
                }
                break;
            case damage_info_order::info_type::PROT:
                if( !iter->protection_info.show_type ) {
                    erase = true;
                }
                break;
            case damage_info_order::info_type::PET:
                if( !iter->pet_prot_info.show_type ) {
                    erase = true;
                }
                break;
            case damage_info_order::info_type::MELEE:
                if( !iter->melee_combat_info.show_type ) {
                    erase = true;
                }
                break;
            case damage_info_order::info_type::ABLATE:
                if( !iter->ablative_info.show_type ) {
                    erase = true;
                }
                break;
            case damage_info_order::info_type::NONE:
            default:
                break;
        }
        if( erase ) {
            iter = list.erase( iter );
        } else {
            iter++;
        }
    }
    if( sb == damage_info_order::info_type::NONE ) {
        return;
    }
    std::sort( list.begin(), list.end(),
    [sb]( const damage_info_order & a, const damage_info_order & b ) {
        switch( sb ) {
            case damage_info_order::info_type::BIO:
                return a.bionic_info.order < b.bionic_info.order;
            case damage_info_order::info_type::PROT:
                return a.protection_info.order < b.protection_info.order;
            case damage_info_order::info_type::PET:
                return a.pet_prot_info.order < b.pet_prot_info.order;
            case damage_info_order::info_type::MELEE:
                return a.melee_combat_info.order < b.melee_combat_info.order;
            case damage_info_order::info_type::ABLATE:
                return a.ablative_info.order < b.ablative_info.order;
            case damage_info_order::info_type::NONE:
            default:
                return false;
        }
    } );
}

void damage_info_order::finalize_all()
{
    damage_info_order_factory.finalize();
    sorted_order_lists.emplace( info_type::NONE, damage_info_order_factory.get_all() );
    sorted_order_lists.emplace( info_type::BIO, damage_info_order_factory.get_all() );
    sorted_order_lists.emplace( info_type::PROT, damage_info_order_factory.get_all() );
    sorted_order_lists.emplace( info_type::PET, damage_info_order_factory.get_all() );
    sorted_order_lists.emplace( info_type::MELEE, damage_info_order_factory.get_all() );
    sorted_order_lists.emplace( info_type::ABLATE, damage_info_order_factory.get_all() );
    prepare_sorted_lists( sorted_order_lists[info_type::NONE], info_type::NONE );
    prepare_sorted_lists( sorted_order_lists[info_type::BIO], info_type::BIO );
    prepare_sorted_lists( sorted_order_lists[info_type::PROT], info_type::PROT );
    prepare_sorted_lists( sorted_order_lists[info_type::PET], info_type::PET );
    prepare_sorted_lists( sorted_order_lists[info_type::MELEE], info_type::MELEE );
    prepare_sorted_lists( sorted_order_lists[info_type::ABLATE], info_type::ABLATE );
}

void damage_info_order::finalize()
{
    if( verb.empty() ) {
        verb = dmg_type->name;
    }
}

bool damage_unit::operator==( const damage_unit &other ) const
{
    return type == other.type &&
           amount == other.amount &&
           res_pen == other.res_pen &&
           res_mult == other.res_mult &&
           damage_multiplier == other.damage_multiplier &&
           unconditional_res_mult == other.unconditional_res_mult &&
           unconditional_damage_mult == other.unconditional_res_mult;
}

damage_instance::damage_instance( const damage_type_id &dt, float amt, float arpen,
                                  float arpen_mult, float dmg_mult, float unc_arpen_mult, float unc_dmg_mult )
{
    add_damage( dt, amt, arpen, arpen_mult, dmg_mult, unc_arpen_mult, unc_dmg_mult );
}

void damage_instance::add_damage( const damage_type_id &dt, float amt, float arpen,
                                  float arpen_mult, float dmg_mult, float unc_arpen_mult, float unc_dmg_mult )
{
    damage_unit du( dt, amt, arpen, arpen_mult, dmg_mult, unc_arpen_mult, unc_dmg_mult );
    add( du );
}

void damage_instance::mult_damage( double multiplier, bool pre_armor )
{
    if( multiplier <= 0.0 ) {
        clear();
    }

    if( pre_armor ) {
        for( damage_unit &elem : damage_units ) {
            elem.amount *= multiplier;
        }
    } else {
        for( damage_unit &elem : damage_units ) {
            elem.damage_multiplier *= multiplier;
        }
    }
}

void damage_instance::mult_type_damage( double multiplier, const damage_type_id &dt )
{
    for( damage_unit &elem : damage_units ) {
        if( elem.type == dt ) {
            elem.damage_multiplier *= multiplier;
        }
    }
}

float damage_instance::type_damage( const damage_type_id &dt ) const
{
    float ret = 0.0f;
    for( const damage_unit &elem : damage_units ) {
        if( elem.type == dt ) {
            ret += elem.amount * elem.damage_multiplier * elem.unconditional_damage_mult;
        }
    }
    return ret;
}

float damage_instance::type_arpen( const damage_type_id &dt ) const
{
    float ret = 0.0f;
    for( const damage_unit &elem : damage_units ) {
        if( elem.type == dt ) {
            ret += elem.res_pen;
        }
    }
    return ret;
}

//This returns the damage from this damage_instance. The damage done to the target will be reduced by their armor.
float damage_instance::total_damage() const
{
    float ret = 0.0f;
    for( const damage_unit &elem : damage_units ) {
        ret += elem.amount * elem.damage_multiplier * elem.unconditional_damage_mult;
    }
    return ret;
}

void damage_instance::onhit_effects( Creature *source, Creature *target ) const
{
    std::set<damage_type_id> used_types;
    for( const damage_unit &du : damage_units ) {
        if( used_types.count( du.type ) > 0 ) {
            continue;
        }
        used_types.emplace( du.type );
        du.type->onhit_effects( source, target );
    }
}

void damage_type::onhit_effects( Creature *source, Creature *target ) const
{
    for( const effect_on_condition_id &eoc : onhit_eocs ) {
        dialogue d( source == nullptr ? nullptr : get_talker_for( source ),
                    target == nullptr ? nullptr : get_talker_for( target ) );

        eoc->activate_activation_only( d, "a damage type effect", "damage type effect being activated",
                                       "damage type" );
    }
}

void damage_instance::ondamage_effects( Creature *source, Creature *target,
                                        const damage_instance &premitigated, bodypart_id bp ) const
{
    std::set<damage_type_id> used_types;
    for( const damage_unit &du : damage_units ) {
        if( used_types.count( du.type ) > 0 ) {
            continue;
        }
        used_types.emplace( du.type );

        // get the original damage
        auto predamageunit = std::find_if( premitigated.begin(),
        premitigated.end(), [du]( const damage_unit & dut ) {
            return dut.type == du.type;
        } );

        double premit = 0.0;
        if( predamageunit != premitigated.end() ) {
            premit = predamageunit->amount;
        }
        if( !target->is_immune_damage( du.type ) ) {
            du.type->ondamage_effects( source, target, bp, premit, du.amount );
        }
    }
}

void damage_type::ondamage_effects( Creature *source, Creature *target, bodypart_id bp,
                                    double total_damage, double damage_taken ) const
{
    for( const effect_on_condition_id &eoc : ondamage_eocs ) {
        dialogue d( source == nullptr ? nullptr : get_talker_for( source ),
                    target == nullptr ? nullptr : get_talker_for( target ) );

        d.set_value( "damage_taken", damage_taken );
        d.set_value( "total_damage", total_damage );
        d.set_value( "bp", bp.str() );

        eoc->activate_activation_only( d, "a damage type effect", "damage type effect being activated",
                                       "damage type" );
    }
}

//This returns the damage from this damage_instance. The damage done to the target will be reduced by their armor.
damage_instance damage_instance::di_considering_length( units::length barrel_length ) const
{

    if( barrel_length == 0_mm ) {
        return *this;
    }

    damage_instance di = damage_instance();
    di.damage_units = this->damage_units;
    for( damage_unit &du : di.damage_units ) {
        if( !du.barrels.empty() ) {
            std::vector<std::pair<float, float>> lerp_points;
            lerp_points.reserve( du.barrels.size() );
            for( const barrel_desc &b : du.barrels ) {
                lerp_points.emplace_back( static_cast<float>( b.barrel_length.value() ), b.amount );
            }
            du.amount = multi_lerp( lerp_points, barrel_length.value() );
        }
    }
    return di;
}

bool damage_instance::has_damage_by_barrel() const
{
    for( const damage_unit &du : damage_units ) {
        if( !du.barrels.empty() ) {
            return true;
        }
    }
    return false;
}

void damage_instance::clear()
{
    damage_units.clear();
}

bool damage_instance::empty() const
{
    return damage_units.empty();
}

void damage_instance::add( const damage_instance &added_di )
{
    for( const damage_unit &added_du : added_di.damage_units ) {
        add( added_du );
    }
}

void damage_instance::add( const damage_unit &added_du )
{
    auto iter = std::find_if( damage_units.begin(), damage_units.end(),
    [&added_du]( const damage_unit & du ) {
        return du.type == added_du.type;
    } );
    if( iter == damage_units.end() ) {
        damage_units.emplace_back( added_du );
    } else {
        damage_unit &du = *iter;
        float mult = added_du.damage_multiplier / du.damage_multiplier;
        du.amount += added_du.amount * mult;
        du.res_pen += added_du.res_pen * mult;
        // Linearly interpolate armor multiplier based on damage proportion contributed
        float t = added_du.damage_multiplier / ( added_du.damage_multiplier + du.damage_multiplier );
        du.res_mult = lerp( du.res_mult, added_du.damage_multiplier, t );

        du.unconditional_res_mult *= added_du.unconditional_res_mult;
        du.unconditional_damage_mult *= added_du.unconditional_damage_mult;

        if( added_du.barrels.empty() ) {
            if( du.barrels.empty() ) {
                du.barrels = added_du.barrels;
            } else {
                debugmsg( "Tried to add two sets of barrel definitions for damage together, this is not currently supported." );
            }
        }
    }
}

std::vector<damage_unit>::iterator damage_instance::begin()
{
    return damage_units.begin();
}

std::vector<damage_unit>::const_iterator damage_instance::begin() const
{
    return damage_units.begin();
}

std::vector<damage_unit>::iterator damage_instance::end()
{
    return damage_units.end();
}

std::vector<damage_unit>::const_iterator damage_instance::end() const
{
    return damage_units.end();
}

bool damage_instance::operator==( const damage_instance &other ) const
{
    return damage_units == other.damage_units;
}

damage_unit &damage_unit::operator*=( const double rhs )
{
    amount *= rhs;
    return *this;
}

bool damage_instance::handle_proportional( const JsonValue &jval )
{
    if( !jval.test_object() ) {
        return false;
    }
    JsonObject jo = jval.get_object();

    damage_type_id proportional_type;
    if( jo.has_string( "damage_type" ) ) {
        proportional_type = damage_type_id( jo.get_string( "damage_type" ) );
    } else {
        jo.throw_error( "no damage_type provided to proportional damage_instance" );
        return false;
    }

    auto iter = std::find_if( damage_units.begin(), damage_units.end(),
    [&proportional_type]( const damage_unit & du ) {
        return du.type == proportional_type;
    } );
    if( iter != damage_units.end() ) {
        damage_unit &prop_damage = *iter;
        prop_damage.amount *= read_proportional_entry( jo, "amount" );
        prop_damage.damage_multiplier *= read_proportional_entry( jo, "damage_multiplier" );
        prop_damage.res_pen *= read_proportional_entry( jo, "armor_penetration" );
        prop_damage.res_mult *= read_proportional_entry( jo, "armor_multiplier" );
        prop_damage.unconditional_res_mult *= read_proportional_entry( jo, "constant_armor_multiplier" );
        prop_damage.unconditional_damage_mult *= read_proportional_entry( jo,
                "constant_damage_multiplier" );
        float barrel_mult = read_proportional_entry( jo, "amount" );
        for( barrel_desc &bd : prop_damage.barrels ) {
            bd.amount *= barrel_mult;
        }
    } else {
        jo.throw_error( "proportional damage instance modifying nonexistent damage_type" );
        return false;
    }
    return true;
}

damage_unit &damage_unit::operator+=( const damage_unit &rhs )
{
    amount += rhs.amount;
    res_pen += rhs.res_pen;
    res_mult += rhs.res_mult;
    damage_multiplier += rhs.damage_multiplier;
    unconditional_damage_mult += rhs.unconditional_damage_mult;

    for( barrel_desc &bd : barrels ) {
        bd.amount += rhs.amount;
    }
    return *this;
}

damage_instance &damage_instance::operator+=( const damage_instance &rhs )
{
    for( damage_unit &val_dmg : damage_units ) {
        for( const damage_unit &tmp : rhs.damage_units ) {
            if( tmp.type != val_dmg.type ) {
                continue;
            }

            damage_unit relative_copy = tmp;
            // res_mult is set to 1 if it's not specified. Set it to zero so we don't accidentally add to it
            if( relative_copy.res_mult == 1.0f ) {
                relative_copy.res_mult = 0;
            }
            // Same for damage_multiplier
            if( relative_copy.damage_multiplier == 1.0f ) {
                relative_copy.damage_multiplier = 0;
            }
            // As well as the unconditional versions
            if( relative_copy.unconditional_res_mult == 1.0f ) {
                relative_copy.unconditional_res_mult = 0;
            }
            if( relative_copy.unconditional_damage_mult == 1.0f ) {
                relative_copy.unconditional_damage_mult = 0;
            }

            val_dmg += relative_copy;
        }
    }
    return *this;
}

void damage_instance::deserialize( const JsonValue &val )
{
    auto read_damage_unit = []( const JsonObject & jo ) {
        damage_unit du;
        du.load( jo );
        return du;
    };

    // reset before loading, in case this has already been used
    clear();
    if( val.test_object() ) {
        add( read_damage_unit( val.get_object() ) );
    } else if( val.test_array() ) {
        for( const JsonValue &du_val : val.get_array() ) {
            if( du_val.test_object() ) {
                add( read_damage_unit( du_val.get_object() ) );
            } else {
                val.throw_error( "incorrect format for damage_instance; must be object or array of objects" );
            }
        }
    } else {
        val.throw_error( "incorrect format for damage_instance; must be object or array" );
    }
}

dealt_damage_instance::dealt_damage_instance()
{
    dealt_dams.clear();
    for( const damage_type &dt : damage_type::get_all() ) {
        dealt_dams.emplace( dt.id, 0 );
    }
    bp_hit  = body_part_torso;
}

void dealt_damage_instance::set_damage( const damage_type_id &dt, int amount )
{
    if( !dt.is_valid() ) {
        debugmsg( "Tried to set invalid damage type %s.", dt.c_str() );
        return;
    }

    dealt_dams[dt] = amount;
}
int dealt_damage_instance::type_damage( const damage_type_id &dt ) const
{
    auto iter = dealt_dams.find( dt );
    if( iter != dealt_dams.end() ) {
        return iter->second;
    }

    return 0;
}
int dealt_damage_instance::total_damage() const
{
    return std::accumulate( dealt_dams.begin(), dealt_dams.end(), 0,
    []( int acc, const std::pair<const damage_type_id, int> &dmg ) {
        return acc + dmg.second;
    } );
}

dealt_damage_instance &dealt_damage_instance::operator+=( const dealt_damage_instance &rhs )
{
    for( auto&[dt_lhs, amt_lhs] : dealt_dams ) {
        for( const auto&[dt_rhs, amt_rhs] : rhs.dealt_dams ) {
            if( dt_lhs != dt_rhs ) {
                continue;
            }
            amt_lhs += amt_rhs;
        }

        if( !rhs.bp_hit ) {
            bp_hit = rhs.bp_hit;
        }

        if( !rhs.wp_hit.empty() ) {
            wp_hit = rhs.wp_hit;
        }
    }

    return *this;
}

int accumulate_to_bash_damage( int so_far, const std::pair<damage_type_id, int> &dam )
{
    return so_far + ( dam.second * dam.first->bash_conversion_factor );
}

resistances::resistances( const item &armor, bool to_self, int roll, const bodypart_id &bp )
{
    // Armors protect, but all items can resist
    if( to_self || armor.is_armor() || armor.is_pet_armor() ) {
        for( const damage_type &dam : damage_type::get_all() ) {
            set_resist( dam.id, armor.resist( dam.id, to_self, bp, roll ) );
        }
    }
}

resistances::resistances( const item &armor, bool to_self, int roll, const sub_bodypart_id &bp )
{
    // Armors protect, but all items can resist
    if( to_self || armor.is_armor() ) {
        for( const damage_type &dam : damage_type::get_all() ) {
            set_resist( dam.id, armor.resist( dam.id, to_self, bp, roll ) );
        }
    }
}

resistances::resistances( monster &monster ) : resistances( monster.type->armor )
{

}
void resistances::set_resist( const damage_type_id &dt, float amount )
{
    resist_vals[dt] = amount;
}
float resistances::type_resist( const damage_type_id &dt ) const
{
    auto iter = resist_vals.find( dt );
    return ( iter == resist_vals.end() || iter->first->no_resist ) ? 0.0f : iter->second;
}
float resistances::get_effective_resist( const damage_unit &du ) const
{
    return std::max( type_resist( du.type ) - du.res_pen,
                     0.0f ) * du.res_mult * du.unconditional_res_mult;
}

bool resistances::operator==( const resistances &other )
{
    for( const auto &dam : other.resist_vals ) {
        if( resist_vals.count( dam.first ) <= 0 || resist_vals[dam.first] != dam.second ) {
            return false;
        }
    }

    return true;
}

resistances resistances::operator*( float mod ) const
{
    resistances ret;
    for( const auto &dam : resist_vals ) {
        ret.resist_vals[dam.first] = dam.second * mod;
    }
    return ret;
}

resistances resistances::operator/( float mod ) const
{
    resistances ret;
    for( const auto &dam : resist_vals ) {
        ret.resist_vals[dam.first] = dam.second / mod;
    }
    return ret;
}

void damage_unit::load( const JsonObject &jo )
{
    mandatory( jo, was_loaded, "damage_type", type );
    optional( jo, was_loaded, "amount", amount, 0 );
    optional( jo, was_loaded, "damage_multiplier", damage_multiplier, 1.0f );
    optional( jo, was_loaded, "armor_penetration", res_pen, 0 );
    optional( jo, was_loaded, "armor_multiplier", res_mult, 1.0f );
    optional( jo, was_loaded, "constant_armor_multiplier", unconditional_res_mult, 1.0f );
    optional( jo, was_loaded, "constant_damage_multiplier", unconditional_damage_mult, 1.0f );
    optional( jo, was_loaded, "barrels", barrels );
}

void damage_unit::deserialize( const JsonObject &jo )
{
    load( jo );
}

std::unordered_map<damage_type_id, float> load_damage_map( const JsonObject &jo,
        const std::set<std::string> &ignored_keys )
{
    std::unordered_map<damage_type_id, float> ret;
    for( const JsonMember &jmemb : jo ) {
        if( !ignored_keys.empty() && ignored_keys.count( jmemb.name() ) > 0 ) {
            continue;
        }
        ret[damage_type_id( jmemb.name() )] = jmemb.get_float();
    }
    return ret;
}

void finalize_damage_map( std::unordered_map<damage_type_id, float> &damage_map, bool force_derive,
                          float default_value )
{
    const std::vector<damage_type> &dams = damage_type::get_all();
    if( dams.empty() ) {
        debugmsg( "called before damage_types have been loaded." );
        return;
    }

    auto get_and_erase = [&damage_map]( const damage_type_id & did, float def_val ) {
        auto iter = damage_map.find( did );
        if( iter == damage_map.end() ) {
            return def_val;
        }
        float val = iter->second;
        damage_map.erase( iter );
        return val;
    };

    const float all = get_and_erase( damage_all, default_value );
    const float physical = get_and_erase( damage_physical, all );
    const float non_phys = get_and_erase( damage_non_physical, all );

    std::vector<damage_type_id> to_derive;
    for( const damage_type &dam : dams ) {
        float val = dam.physical ? physical : non_phys;
        if( damage_map.count( dam.id ) > 0 ) {
            val = damage_map.at( dam.id );
        } else if( force_derive && !dam.derived_from.first.is_null() ) {
            to_derive.emplace_back( dam.id );
            continue;
        }
        damage_map[dam.id] = val;
    }

    for( auto &td : to_derive ) {
        auto iter = damage_map.find( td->derived_from.first );
        damage_map[td] = iter == damage_map.end() ? ( td->physical ? physical : non_phys ) :
                         iter->second * td->derived_from.second;
    }
}

resistances extend_resistances_instance( resistances ret, const JsonObject &jo )
{
    resistances ext;
    ext.resist_vals = load_damage_map( jo );
    for( const std::pair<const damage_type_id, float> &damage_pair : ext.resist_vals ) {
        ret.resist_vals[damage_pair.first] += damage_pair.second;
    }
    return ret;
}

resistances load_resistances_instance( const JsonObject &jo,
                                       const std::set<std::string> &ignored_keys )
{
    resistances ret;
    ret.resist_vals = load_damage_map( jo, ignored_keys );
    return ret;
}

void damage_over_time_data::load( const JsonObject &obj )
{
    mandatory( obj, was_loaded, "damage_type", type );
    mandatory( obj, was_loaded, "amount", amount );
    mandatory( obj, was_loaded, "bodyparts", bps );

    if( obj.has_string( "duration" ) ) {
        duration = read_from_json_string<time_duration>( obj.get_member( "duration" ),
                   time_duration::units );
    } else {
        duration = time_duration::from_turns( obj.get_int( "duration", 0 ) );
    }
}

void damage_over_time_data::serialize( JsonOut &jsout ) const
{
    jsout.start_object();
    jsout.member( "damage_type", type );
    jsout.member( "duration", duration );
    jsout.member( "amount", amount );
    jsout.member( "bodyparts", bps );
    jsout.end_object();
}

void damage_over_time_data::deserialize( const JsonObject &jo )
{
    jo.read( "damage_type", type );
    jo.read( "amount", amount );
    jo.read( "duration", duration );
    jo.read( "bodyparts", bps );
}

barrel_desc::barrel_desc() = default;

void barrel_desc::deserialize( const JsonObject &jo )
{
    mandatory( jo, false, "barrel_length", barrel_length );
    mandatory( jo, false, "amount", amount );
}
