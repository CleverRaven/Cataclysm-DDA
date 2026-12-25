#include "creature.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <stack>
#include <string>
#include <tuple>
#include <unordered_map>

#include "ammo_effect.h"
#include "anatomy.h"
#include "body_part_set.h"
#include "calendar.h"
#include "cata_assert.h"
#include "cata_utility.h"
#include "cata_variant.h"
#include "character.h"
#include "character_attire.h"
#include "character_id.h"
#include "color.h"
#include "creature_tracker.h"
#include "cursesdef.h"
#include "damage.h"
#include "debug.h"
#include "effect.h"
#include "enum_conversions.h"
#include "enum_traits.h"
#include "enums.h"
#include "event.h"
#include "event_bus.h"
#include "explosion.h"
#include "field.h"
#include "field_type.h"
#include "flat_set.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "game_constants.h"
#include "item.h"
#include "item_location.h"
#include "level_cache.h"
#include "lightmap.h"
#include "line.h"
#include "localized_comparator.h"
#include "magic_enchantment.h"
#include "map.h"
#include "map_iterator.h"
#include "map_scale_constants.h"
#include "mapdata.h"
#include "mattack_common.h"
#include "mdarray.h"
#include "messages.h"
#include "monster.h"
#include "mtype.h"
#include "npc.h"
#include "options.h"
#include "output.h"
#include "point.h"
#include "projectile.h"
#include "ret_val.h"
#include "rng.h"
#include "sounds.h"
#include "talker.h"
#include "talker_avatar.h"
#include "talker_monster.h"
#include "talker_npc.h"
#include "translation.h"
#include "translations.h"
#include "units.h"
#include "value_ptr.h"
#include "vehicle.h"
#include "vpart_position.h"

struct mutation_branch;

static const ammo_effect_str_id ammo_effect_APPLY_SAP( "APPLY_SAP" );
static const ammo_effect_str_id ammo_effect_BEANBAG( "BEANBAG" );
static const ammo_effect_str_id ammo_effect_BLINDS_EYES( "BLINDS_EYES" );
static const ammo_effect_str_id ammo_effect_FOAMCRETE( "FOAMCRETE" );
static const ammo_effect_str_id ammo_effect_IGNITE( "IGNITE" );
static const ammo_effect_str_id ammo_effect_INCENDIARY( "INCENDIARY" );
static const ammo_effect_str_id ammo_effect_LARGE_BEANBAG( "LARGE_BEANBAG" );
static const ammo_effect_str_id ammo_effect_LIQUID( "LIQUID" );
static const ammo_effect_str_id ammo_effect_MAGIC( "MAGIC" );
static const ammo_effect_str_id ammo_effect_NOGIB( "NOGIB" );
static const ammo_effect_str_id ammo_effect_NO_DAMAGE_SCALING( "NO_DAMAGE_SCALING" );
static const ammo_effect_str_id ammo_effect_PARALYZEPOISON( "PARALYZEPOISON" );
static const ammo_effect_str_id ammo_effect_ROBOT_DAZZLE( "ROBOT_DAZZLE" );
static const ammo_effect_str_id ammo_effect_TANGLE( "TANGLE" );

static const anatomy_id anatomy_human_anatomy( "human_anatomy" );

static const damage_type_id damage_acid( "acid" );
static const damage_type_id damage_bash( "bash" );
static const damage_type_id damage_electric( "electric" );
static const damage_type_id damage_heat( "heat" );

static const efftype_id effect_all_fours( "all_fours" );
static const efftype_id effect_blind( "blind" );
static const efftype_id effect_bloody_feet( "bloody_feet" );
static const efftype_id effect_downed( "downed" );
static const efftype_id effect_eff_mind_seeing_bonus_10( "eff_mind_seeing_bonus_10" );
static const efftype_id effect_eff_mind_seeing_bonus_20( "eff_mind_seeing_bonus_20" );
static const efftype_id effect_eff_mind_seeing_bonus_30( "eff_mind_seeing_bonus_30" );
static const efftype_id effect_eff_mind_seeing_bonus_5( "eff_mind_seeing_bonus_5" );
static const efftype_id effect_eff_monster_immune_to_telepathy( "eff_monster_immune_to_telepathy" );
static const efftype_id effect_foamcrete_slow( "foamcrete_slow" );
static const efftype_id effect_gliding( "gliding" );
static const efftype_id effect_knockdown( "knockdown" );
static const efftype_id effect_lying_down( "lying_down" );
static const efftype_id effect_monster_locked_on( "monster_locked_on" );
static const efftype_id effect_no_sight( "no_sight" );
static const efftype_id effect_npc_suspend( "npc_suspend" );
static const efftype_id effect_onfire( "onfire" );
static const efftype_id effect_paralyzepoison( "paralyzepoison" );
static const efftype_id effect_quadruped_full( "quadruped_full" );
static const efftype_id effect_quadruped_half( "quadruped_half" );
static const efftype_id effect_ridden( "ridden" );
static const efftype_id effect_riding( "riding" );
static const efftype_id effect_sap( "sap" );
static const efftype_id effect_sensor_stun( "sensor_stun" );
static const efftype_id effect_sleep( "sleep" );
static const efftype_id effect_stumbled_into_invisible( "stumbled_into_invisible" );
static const efftype_id effect_stunned( "stunned" );
static const efftype_id effect_telepathic_ignorance( "telepathic_ignorance" );
static const efftype_id effect_telepathic_ignorance_self( "telepathic_ignorance_self" );
static const efftype_id effect_tied( "tied" );
static const efftype_id effect_zapped( "zapped" );

static const field_type_str_id field_fd_last_known( "fd_last_known" );

static const json_character_flag json_flag_BIONIC_LIMB( "BIONIC_LIMB" );
static const json_character_flag json_flag_CANNOT_GAIN_EFFECTS( "CANNOT_GAIN_EFFECTS" );
static const json_character_flag json_flag_CANNOT_MOVE( "CANNOT_MOVE" );
static const json_character_flag json_flag_CANNOT_TAKE_DAMAGE( "CANNOT_TAKE_DAMAGE" );
static const json_character_flag json_flag_DISTRIBUTED_DAMAGE( "DISTRIBUTED_DAMAGE" );
static const json_character_flag json_flag_FREEZE_EFFECTS( "FREEZE_EFFECTS" );
static const json_character_flag json_flag_IGNORE_TEMP( "IGNORE_TEMP" );
static const json_character_flag json_flag_INVISIBLE( "INVISIBLE" );
static const json_character_flag json_flag_LIMB_LOWER( "LIMB_LOWER" );
static const json_character_flag json_flag_LIMB_UPPER( "LIMB_UPPER" );
static const json_character_flag json_flag_SUPPRESS_INVISIBILITY( "SUPPRESS_INVISIBILITY" );
static const json_character_flag json_flag_TEEPSHIELD( "TEEPSHIELD" );
static const json_character_flag json_flag_TRUE_SEEING( "TRUE_SEEING" );

static const limb_score_id limb_score_block( "block" );
static const limb_score_id limb_score_reaction( "reaction" );

static const material_id material_cotton( "cotton" );
static const material_id material_flesh( "flesh" );
static const material_id material_iflesh( "iflesh" );
static const material_id material_kevlar( "kevlar" );
static const material_id material_paper( "paper" );
static const material_id material_powder( "powder" );
static const material_id material_steel( "steel" );
static const material_id material_stone( "stone" );
static const material_id material_veggy( "veggy" );
static const material_id material_wood( "wood" );
static const material_id material_wool( "wool" );

static const skill_id skill_melee( "melee" );

static const species_id species_ROBOT( "ROBOT" );

static const trait_id trait_DEBUG_CLOAK( "DEBUG_CLOAK" );

const std::map<std::string, creature_size> Creature::size_map = {
    {"TINY",   creature_size::tiny},
    {"SMALL",  creature_size::small},
    {"MEDIUM", creature_size::medium},
    {"LARGE",  creature_size::large},
    {"HUGE",   creature_size::huge}
};

const std::set<material_id> Creature::cmat_flesh{
    material_flesh, material_iflesh
};
const std::set<material_id> Creature::cmat_fleshnveg{
    material_flesh,  material_iflesh, material_veggy
};
const std::set<material_id> Creature::cmat_flammable{
    material_paper, material_powder, material_wood,
    material_cotton, material_wool
};
const std::set<material_id> Creature::cmat_flameres{
    material_stone, material_kevlar, material_steel
};

Creature::Creature()
{
    moves = 0;
    pain = 0;
    killer = nullptr;
    speed_base = 100;
    underwater = false;
    location = tripoint_abs_ms( 20, 10, -500 ); // Some arbitrary position that will cause debugmsgs

    Creature::reset_bonuses();

    fake = false;
}

Creature::Creature( const Creature & ) = default;
Creature::Creature( Creature && ) noexcept( map_is_noexcept &&list_is_noexcept ) = default;
Creature &Creature::operator=( const Creature & ) = default;
Creature &Creature::operator=( Creature && ) noexcept = default;

Creature::~Creature() = default;

safe_reference<Creature> Creature::get_safe_reference()
{
    return anchor->reference_to( this );
}

tripoint_bub_ms Creature::pos_bub() const
{
    return get_map().get_bub( location );
}

tripoint_bub_ms Creature::pos_bub( const map &here ) const
{
    return here.get_bub( location );
}

void Creature::setpos( map &here, const tripoint_bub_ms &p, bool check_gravity/* = true*/ )
{
    const tripoint_abs_ms old_loc = pos_abs();
    set_pos_abs_only( here.get_abs( p ) );
    on_move( old_loc );
    if( check_gravity ) {
        gravity_check( &here );
    }
}

void Creature::setpos( const tripoint_abs_ms &p, bool check_gravity/* = true*/ )
{
    const tripoint_abs_ms old_loc = pos_abs();
    set_pos_abs_only( p );
    on_move( old_loc );
    if( check_gravity ) {
        gravity_check();
    }
}

bool Creature::will_be_cramped_in_vehicle_tile( map &here, const tripoint_abs_ms &loc ) const
{
    const optional_vpart_position vp_there = here.veh_at( loc );
    if( !vp_there ) {
        return false;
    }

    const monster *mon = as_monster();

    vehicle &veh = vp_there->vehicle();

    std::vector<vehicle_part *> cargo_parts;
    cargo_parts = veh.get_parts_at( loc, "CARGO", part_status_flag::any );

    units::volume capacity = 0_ml;
    units::volume free_cargo = 0_ml;
    for( vehicle_part *part : cargo_parts ) {
        vehicle_stack contents = veh.get_items( *part );
        if( !vp_there.part_with_feature( "CARGO_PASSABLE", false ) &&
            !vp_there.part_with_feature( "APPLIANCE", false ) &&
            !vp_there.part_with_feature( "OBSTACLE", false ) ) {
            capacity += contents.max_volume();
            free_cargo += contents.free_volume();
        }
    }
    if( capacity > 0_ml ) {
        // First, we'll try to squeeze in. Open-topped vehicle parts have more room to step over cargo.
        if( !veh.enclosed_at( loc ) ) {
            free_cargo *= 1.2;
        }
        const creature_size size = get_size();
        units::volume critter_volume;
        if( mon ) {
            critter_volume = mon->get_volume();
        } else if( const Character *you = as_character() )  {
            critter_volume = you->get_total_volume();
        }

        if( critter_volume > free_cargo ) {
            return true;
        }

        if( size == creature_size::huge &&
            !vp_there.part_with_feature( "HUGE_OK", false ) ) {
            return true;
        }

        // free_cargo * 0.75 < critter_volume && critter_volume <= free_cargo
        if( free_cargo * 0.75 < critter_volume ) {
            if( !mon || !( mon->type->bodytype == "snake" || mon->type->bodytype == "blob" ||
                           mon->type->bodytype == "fish" ||
                           has_flag( mon_flag_PLASTIC ) || has_flag( mon_flag_SMALL_HIDER ) ) ) {
                return true;
            }
        }

        if( size == creature_size::huge && !vp_there.part_with_feature( "AISLE", false ) &&
            !vp_there.part_with_feature( "HUGE_OK", false ) ) {
            return true;
        }
    }

    return false;
}

void Creature::move_to( const tripoint_abs_ms &loc )
{
    const tripoint_abs_ms old_loc = pos_abs();
    set_pos_abs_only( loc );
    on_move( old_loc );
}

void Creature::set_pos_bub_only( const map &here, const tripoint_bub_ms &p )
{
    location = here.get_abs( p );
}

void Creature::set_pos_abs_only( const tripoint_abs_ms &loc )
{
    location = loc;
}

void Creature::on_move( const tripoint_abs_ms &old_pos )
{
    if( old_pos == pos_abs() ) {
        return;
    }

    if( has_effect( effect_gliding ) || has_flag( mon_flag_FLIES ) ) {
        return;
    }

    map &here = get_map();
    const optional_vpart_position vp_there = here.veh_at( old_pos );
    if( vp_there ) {
        return;
    }

    leave_bloody_footprint( old_pos );
    check_bloody_feet( old_pos );
}

std::vector<std::string> Creature::get_grammatical_genders() const
{
    // Returning empty list means we use the language-specified default
    return {};
}

void Creature::gravity_check()
{
}

void Creature::gravity_check( map * )
{
}

void Creature::normalize()
{
}

void Creature::reset()
{
    reset_bonuses();
    reset_stats();
}

void Creature::bleed( map &here ) const
{
    here.add_splatter( bloodType(), pos_bub( here ) );
}

void Creature::leave_bloody_footprint( const tripoint_abs_ms &old_pos ) const
{
    if( has_effect( effect_bloody_feet ) == false ) {
        return;
    }

    map &here = get_map();

    // Check if there is already blood or a footprint on the tile
    const field &fields = here.field_at( here.get_bub( old_pos ) );
    const field_entry *blood = fields.find_field( fd_blood );
    if( blood != nullptr ||
        fields.find_field( fd_blood_footprint_n ) != nullptr ||
        fields.find_field( fd_blood_footprint_w ) != nullptr ||
        fields.find_field( fd_blood_footprint_s ) != nullptr ||
        fields.find_field( fd_blood_footprint_e ) != nullptr ) {
        return;
    }

    // Choose footprint direction
    direction dir = direction_from( old_pos, pos_abs() );

    field_type_str_id footprint = fd_blood_footprint_s;
    switch( dir ) {
        case direction::NORTH:
            footprint = fd_blood_footprint_n;
            break;
        case direction::NORTHWEST:
        case direction::SOUTHWEST:
        case direction::WEST:
            footprint = fd_blood_footprint_w;
            break;
        case direction::SOUTH:
            footprint = fd_blood_footprint_s;
            break;
        case direction::NORTHEAST:
        case direction::SOUTHEAST:
        case direction::EAST:
            footprint = fd_blood_footprint_e;
            break;
        default:
            break;
    }

    // Place footprint
    here.add_field( here.get_bub( old_pos ), footprint, 1 );
    //get_effect( effect_bloody_feet ).set_duration(get_effect( effect_bloody_feet ).get_duration() - 1_turns);
}

void Creature::check_bloody_feet( const tripoint_abs_ms &old_pos )
{
    if( has_effect( effect_bloody_feet ) ) {
        return;
    }
    map &here = get_map();

    const field &fields = here.field_at( here.get_bub( old_pos ) );
    const field_entry *blood = fields.find_field( fd_blood );

    if( blood != nullptr ) {
        time_duration dur = 3_turns;
        if( blood->get_field_intensity() <= 1 ) {
            return;
        } else if( blood->get_field_intensity() == 2 ) {
            dur = 3_turns;
        } else if( blood->get_field_intensity() >= 3 ) {
            dur = 5_turns;
        }
        add_effect( effect_bloody_feet, dur );
    }
}

void Creature::reset_bonuses()
{
    num_blocks = 1;
    num_dodges = 1;
    num_free_dodges = 0;
    num_blocks_bonus = 0;
    num_dodges_bonus = 0;

    armor_bonus.clear();

    speed_bonus = 0;
    dodge_bonus = 0;
    block_bonus = 0;
    hit_bonus = 0;
    bash_bonus = 0;
    cut_bonus = 0;
    size_bonus = 0;

    bash_mult = 1.0f;
    cut_mult = 1.0f;

    melee_quiet = false;
    throw_resist = 0;
}

void Creature::process_turn_no_moves()
{
    decrement_summon_timer();
    if( is_dead_state() ) {
        return;
    }
    reset_bonuses();

    process_effects();

    process_damage_over_time();

    // Call this in case any effects have changed our stats
    reset_stats();

}

void Creature::process_turn()
{
    process_turn_no_moves();

    // add an appropriate number of moves
    if( !has_effect( effect_ridden ) ) {
        moves += get_speed();
    }
}

bool Creature::cant_do_underwater( bool msg ) const
{
    if( is_underwater() ) {
        if( msg ) {
            add_msg_player_or_npc( m_info, _( "You can't do that while underwater." ),
                                   _( "<npcname> can't do that while underwater." ) );
        }
        return true;
    }
    return false;
}

bool Creature::is_underwater() const
{
    return underwater;
}

bool Creature::is_likely_underwater( const map &here ) const
{
    return is_underwater() ||
           ( has_flag( mon_flag_AQUATIC ) &&
             ( here.has_flag( ter_furn_flag::TFLAG_SWIMMABLE, pos_bub( here ) ) ||
               here.has_flag( ter_furn_flag::TFLAG_SWIM_UNDER, pos_bub( here ) ) ) );
}

bool Creature::hallucination_die( map *here, Creature *killer )
{
    const bool h = is_hallucination();
    if( h ) {
        die( here, killer );
    }
    return h;
}

// Detects whether a target is sapient or not (or barely sapient, since ferals count)
bool Creature::has_mind() const
{
    return false;
}

bool Creature::is_ranged_attacker() const
{
    if( has_flag( mon_flag_RANGED_ATTACKER ) ) {
        return true;
    }

    const monster *mon = as_monster();
    if( mon ) {
        for( const std::pair<const std::string, mtype_special_attack> &attack :
             mon->type->special_attacks ) {
            if( attack.second->id == "gun" ) {
                return true;
            }
        }
    }
    //TODO Potentially add check for this as npc wielding ranged weapon

    return false;
}

bool Creature::digging() const
{
    return false;
}

bool Creature::is_dangerous_fields( const field &fld ) const
{
    // Else check each field to see if it's dangerous to us
    for( const auto &dfield : fld ) {
        if( is_dangerous_field( dfield.second ) && !is_immune_field( dfield.first ) ) {
            return true;
        }
    }
    // No fields were found to be dangerous, so the field set isn't dangerous
    return false;
}

bool Creature::is_dangerous_field( const field_entry &entry ) const
{
    // If it's dangerous and we're not immune return true, else return false
    return entry.is_dangerous() && !is_immune_field( entry.get_field_type() );
}

bool Creature::is_immune_fields( const std::vector<field_type_id> &fields ) const
{
    for( const field_type_id fi : fields ) {
        if( !is_immune_field( fi ) ) {
            return false;
        }
    }
    return true;
}

static bool majority_rule( const bool a_vote, const bool b_vote, const bool c_vote )
{
    // Helper function suggested on discord by jbtw
    return ( a_vote + b_vote + c_vote ) > 1;
}

bool Creature::sees( const map &here, const Creature &critter ) const
{
    const Character *ch = critter.as_character();

    const tripoint_bub_ms pos = pos_bub( here );
    const tripoint_bub_ms critter_pos = critter.pos_bub( here );

    // Creatures always see themselves (simplifies drawing).
    if( &critter == this ) {
        return true;
    }

    if( std::abs( posz() - critter.posz() ) > fov_3d_z_range ) {
        return false;
    }

    const int target_range = rl_dist( pos_abs( ), critter.pos_abs( ) );
    if( target_range > MAX_VIEW_DISTANCE ) {
        return false;
    }

    if( critter.has_flag( mon_flag_ALWAYS_VISIBLE ) || ( ( has_flag( mon_flag_ALWAYS_SEES_YOU ) ||
            has_effect( effect_monster_locked_on ) ) && critter.is_avatar() ) ) {
        return true;
    }

    if( this->has_flag( mon_flag_ALL_SEEING ) ) {
        const monster *m = this->as_monster();
        return target_range <= std::max( m->type->vision_day, m->type->vision_night );
    }

    if( this->has_flag( mon_flag_MIND_SEEING ) ) {
        bool char_has_mindshield = ch && ch->has_flag( json_flag_TEEPSHIELD );
        bool has_eff_flag_seer_protection = critter.has_effect( effect_eff_monster_immune_to_telepathy ) ||
                                            critter.has_flag( mon_flag_TEEP_IMMUNE );
        bool seen_by_mindseers = critter.has_mind() && !char_has_mindshield &&
                                 !has_eff_flag_seer_protection;

        if( seen_by_mindseers ) {
            int mindsight_bonus_range = ( has_effect( effect_eff_mind_seeing_bonus_5 ) * 5 ) + ( has_effect(
                                            effect_eff_mind_seeing_bonus_10 ) * 10 ) + ( has_effect( effect_eff_mind_seeing_bonus_20 ) * 20 )
                                        + ( has_effect( effect_eff_mind_seeing_bonus_30 ) * 30 );
            int mindsight_vision = 5 + mindsight_bonus_range;
            return target_range <= mindsight_vision;
        }
    }

    if( critter.is_hallucination() && !is_avatar() ) {
        // hallucinations are imaginations of the player character, npcs or monsters don't hallucinate.
        return false;
    }

    // Check means to detect invisibility here
    if( ( has_flag( json_flag_TRUE_SEEING ) || has_flag( mon_flag_TRUESIGHT ) ) &&
        ( critter.has_flag( mon_flag_CAMOUFLAGE ) || critter.has_effect_with_flag( json_flag_INVISIBLE ) ||
          critter.has_flag( mon_flag_NIGHT_INVISIBILITY ) ||
          critter.has_flag( mon_flag_PERMANENT_INVISIBILITY ) ) ) {
        return true;
    }

    // Creature has stumbled into an invisible player and is now aware of them
    if( has_effect( effect_stumbled_into_invisible ) &&
        here.has_field_at( critter_pos, field_fd_last_known ) && critter.is_avatar() ) {
        return true;
    }

    // Invisibility checked after stumbling and after invisibility detection methods
    if( ( critter.has_effect_with_flag( json_flag_INVISIBLE ) ||
          critter.has_flag( mon_flag_PERMANENT_INVISIBILITY ) ) &&
        !critter.has_effect_with_flag( json_flag_SUPPRESS_INVISIBILITY ) ) {
        return false;
    }

    // Creatures with infrared vision check here after invisibility
    if( this->has_flag( mon_flag_INFRARED_VISION ) && critter.is_warm() ) {
        const monster *m = this->as_monster();
        return target_range <= std::max( m->type->vision_day, m->type->vision_night );
    }

    // This check is ridiculously expensive so defer it to after everything else.
    auto visible = []( const Character * ch ) {
        return ch == nullptr || !ch->is_invisible();
    };

    // Creatures underwater beneath a solid surface (walkway, ice) are hidden
    // from non-underwater observers. Underwater observers can still see each other.
    if( !is_likely_underwater( here ) && critter.is_underwater() &&
        here.has_flag( ter_furn_flag::TFLAG_SWIM_UNDER, critter_pos ) ) {
        return false;
    }

    // Can always see adjacent monsters on the same level.
    // We also bypass lighting for vertically adjacent monsters, but still check for floors.
    if( target_range <= 1 ) {
        return ( posz() == critter.posz() || here.sees( pos, critter_pos, 1 ) ) &&
               visible( ch );
    }

    // If we cannot see without any of the penalties below, bail now.
    if( !sees( here, critter_pos, critter.is_avatar() ) ) {
        return false;
    }

    // Used with the Mind over Matter power Obscurity, to telepathically erase yourself from a target's perceptions
    if( has_effect( effect_telepathic_ignorance ) &&
        critter.has_effect( effect_telepathic_ignorance_self ) ) {
        return false;
    }

    if( ( target_range > 2 && critter.digging() &&
          here.has_flag( ter_furn_flag::TFLAG_DIGGABLE, critter_pos ) ) ||
        ( critter.has_flag( mon_flag_CAMOUFLAGE ) && target_range > this->get_eff_per() ) ||
        ( critter.has_flag( mon_flag_WATER_CAMOUFLAGE ) &&
          target_range > this->get_eff_per() &&
          ( critter.is_likely_underwater( here ) ||
            here.has_flag( ter_furn_flag::TFLAG_DEEP_WATER, critter_pos ) ||
            ( here.has_flag( ter_furn_flag::TFLAG_SHALLOW_WATER, critter_pos ) &&
              critter.get_size() < creature_size::medium ) ) ) ||
        ( critter.has_flag( mon_flag_NIGHT_INVISIBILITY ) &&
          here.light_at( critter_pos ) <= lit_level::LOW ) ||
        ( !is_likely_underwater( here ) && critter.is_likely_underwater( here ) &&
          majority_rule( critter.has_flag( mon_flag_WATER_CAMOUFLAGE ),
                         here.has_flag( ter_furn_flag::TFLAG_DEEP_WATER, critter_pos ),
                         posz() != critter.posz() ) ) ||
        ( here.has_flag_ter_or_furn( ter_furn_flag::TFLAG_HIDE_PLACE, critter_pos ) &&
          !( std::abs( pos.x() - critter_pos.x() ) <= 1 && std::abs( pos.y() - critter_pos.y() ) <= 1 &&
             std::abs( posz() - critter.posz() ) <= 1 ) ) ||
        ( here.has_flag_ter_or_furn( ter_furn_flag::TFLAG_SMALL_HIDE, critter_pos ) &&
          critter.has_flag( mon_flag_SMALL_HIDER ) &&
          !( std::abs( pos.x() - critter_pos.x() ) <= 1 && std::abs( pos.y() - critter_pos.y() ) <= 1 &&
             std::abs( posz() - critter.posz() ) <= 1 ) ) ) {
        return false;
    }
    if( ch != nullptr ) {
        if( ch->is_crouching() || ch->has_effect( effect_all_fours ) || ch->is_prone() ||
            posz() != critter.posz() ) {
            const int coverage = std::max( here.obstacle_coverage( pos, critter_pos ),
                                           here.ledge_coverage( *this, critter_pos ) );
            if( coverage < 30 ) {
                return visible( ch );
            }
            float size_modifier = 1.0f;
            switch( ch->get_size() ) {
                case creature_size::tiny:
                    size_modifier = 2.0f;
                    break;
                case creature_size::small:
                    size_modifier = 1.4f;
                    break;
                case creature_size::medium:
                    break;
                case creature_size::large:
                    size_modifier = 0.6f;
                    break;
                case creature_size::huge:
                    size_modifier = 0.15f;
                    break;
                case creature_size::num_sizes:
                    debugmsg( "ERROR: Creature has invalid size class." );
                    break;
            }

            int profile = 120 / size_modifier;
            if( ch->is_crouching() || ch->has_effect( effect_all_fours ) ) {
                profile *= 0.5;
            } else if( ch->is_prone() ) {
                profile *= 0.275;
            }

            if( coverage < profile ) {
                const int vision_modifier = std::max( 30 * ( 1 - coverage / profile ), 1 );
                return target_range <= vision_modifier && visible( ch );
            }
            return false;
        }
    }
    return visible( ch );
}

bool Creature::sees( const map &here, const tripoint_bub_ms &t, bool is_avatar,
                     int range_mod ) const
{
    if( std::abs( posz() - t.z() ) > fov_3d_z_range ) {
        return false;
    }

    const tripoint_bub_ms pos = pos_bub( here );
    const int range_cur = sight_range( here.ambient_light_at( t ) );
    const int range_day = sight_range( default_daylight_level() );
    const int range_night = sight_range( 0 );
    const int range_max = std::max( range_day, range_night );
    const int range_min = std::min( range_cur, range_max );
    const int wanted_range = rl_dist( pos, t );
    if( wanted_range <= range_min ||
        ( wanted_range <= range_max &&
          here.ambient_light_at( t ) > here.get_cache_ref( t.z() ).natural_light_level_cache ) ) {
        int range = 0;
        if( here.ambient_light_at( t ) > here.get_cache_ref( t.z() ).natural_light_level_cache ) {
            range = MAX_VIEW_DISTANCE;
        } else {
            range = range_min;
        }
        if( has_effect( effect_no_sight ) ) {
            range = 1;
        }
        if( range_mod > 0 ) {
            range = std::min( range, range_mod );
        }
        if( is_avatar ) {
            // Special case monster -> player visibility, forcing it to be symmetric with player vision.
            const float player_visibility_factor = get_player_character().visibility() / 100.0f;
            int adj_range = std::floor( range * player_visibility_factor );
            return adj_range >= wanted_range &&
                   here.get_cache_ref( posz() ).seen_cache[pos.x()][pos.y()] > LIGHT_TRANSPARENCY_SOLID;
        } else {
            return here.sees( pos, t, range );
        }
    } else {
        return false;
    }
}

// Helper function to check if potential area of effect of a weapon overlaps vehicle
// Maybe TODO: If this is too slow, precalculate a bounding box and clip the tested area to it
static bool overlaps_vehicle( const std::set<tripoint_abs_ms> &veh_area, const tripoint_abs_ms &pos,
                              const int area )
{
    for( const tripoint_abs_ms &tmp : tripoint_range<tripoint_abs_ms>( pos - tripoint( area, area, 0 ),
            pos + tripoint( area - 1, area - 1, 0 ) ) ) {
        if( veh_area.count( tmp ) > 0 ) {
            return true;
        }
    }

    return false;
}

Creature *Creature::auto_find_hostile_target( int range, int &boo_hoo, int area )
{
    map &here = get_map();

    Creature *target = nullptr;
    Character &player_character = get_player_character();
    tripoint_bub_ms player_pos = player_character.pos_bub();
    constexpr int hostile_adj = 2; // Priority bonus for hostile targets
    const int iff_dist = ( range + area ) * 3 / 2 + 6; // iff check triggers at this distance
    // iff safety margin (degrees). less accuracy, more paranoia
    units::angle iff_hangle = units::from_degrees( 15 + area );
    float best_target_rating = -1.0f; // bigger is better
    units::angle u_angle = {};         // player angle relative to turret
    boo_hoo = 0;         // how many targets were passed due to IFF. Tragically.
    bool self_area_iff = false; // Need to check if the target is near the vehicle we're a part of
    bool area_iff = false;      // Need to check distance from target to player
    bool angle_iff = sees( here, player_character ); // Need to check if player is in cone to target
    int pldist = rl_dist( pos_bub( here ), player_pos );
    vehicle *in_veh = is_fake() ? here.veh_at( pos_bub( here ) ).vehicle().get_ptr() : nullptr;
    if( pldist < iff_dist && angle_iff ) {
        area_iff = area > 0;
        // Player inside vehicle won't be hit by shots from the roof,
        // so we can fire "through" them just fine.
        const optional_vpart_position vp = here.veh_at( player_pos );
        if( in_veh && vp.vehicle().get_ptr() == in_veh && vp->is_inside() ) {
            angle_iff = false; // No angle IFF, but possibly area IFF
        } else if( pldist < 3 ) {
            // granularity increases with proximity
            iff_hangle = ( pldist == 2 ? 30_degrees : 60_degrees );
        }
        u_angle = coord_to_angle( pos_bub( here ), player_pos );
    }

    if( area > 0 && in_veh != nullptr ) {
        self_area_iff = true;
    }

    std::vector<Creature *> targets = g->get_creatures_if( [&]( const Creature & critter ) {
        if( critter.is_monster() ) {
            // friendly to the player, not a target for us
            return static_cast<const monster *>( &critter )->attitude( &player_character ) == MATT_ATTACK;
        }
        if( critter.is_npc() ) {
            // friendly to the player, not a target for us
            return static_cast<const npc *>( &critter )->get_attitude() == NPCATT_KILL;
        }
        // TODO: what about g->u?
        return false;
    } );
    for( Creature *&m : targets ) {
        if( !sees( here, *m ) ) {
            // can't see nor sense it
            if( is_fake() && in_veh ) {
                // If turret in the vehicle then
                // Hack: trying yo avoid turret LOS blocking by frames bug by trying to see target from vehicle boundary
                // Or turret wallhack for turret's car
                // TODO: to visibility checking another way, probably using 3D FOV
                std::vector<tripoint_bub_ms> path_to_target = line_to( pos_bub( here ), m->pos_bub( here ) );
                path_to_target.insert( path_to_target.begin(), pos_bub( here ) );

                // Getting point on vehicle boundaries and on line between target and turret
                bool continueFlag = true;
                do {
                    const optional_vpart_position vp = here.veh_at( path_to_target.back() );
                    vehicle *const veh = vp ? &vp->vehicle() : nullptr;
                    if( in_veh == veh ) {
                        continueFlag = false;
                    } else {
                        path_to_target.pop_back();
                    }
                } while( continueFlag );

                tripoint_bub_ms oldPos = pos_bub( here );
                setpos( here, path_to_target.back() ); //Temporary moving targeting npc on vehicle boundary position
                bool seesFromVehBound = sees( here, *m ); // And look from there
                setpos( here, oldPos );
                if( !seesFromVehBound ) {
                    continue;
                }
            } else {
                continue;
            }
        }
        int dist = rl_dist( pos_abs(), m->pos_abs() ) + 1; // rl_dist can be 0
        if( dist > range + 1 || dist < area ) {
            // Too near or too far
            continue;
        }
        // Prioritize big, armed and hostile stuff
        float mon_rating = m->power_rating();
        float target_rating = mon_rating / dist;
        if( mon_rating + hostile_adj <= 0 ) {
            // We wouldn't attack it even if it was hostile
            continue;
        }

        if( in_veh != nullptr &&
            here.veh_at( m->pos_bub( here ) ).vehicle().get_ptr() ==
            in_veh ) { // No shooting stuff on vehicle we're a part of
            continue;
        }
        if( area_iff && rl_dist( player_pos, m->pos_bub( here ) ) <= area ) {
            // Player in AoE
            boo_hoo++;
            continue;
        }
        // Hostility check can be expensive, but we need to inform the player of boo_hoo
        // only when the target is actually "hostile enough"
        bool maybe_boo = false;
        if( angle_iff ) {
            units::angle tangle = coord_to_angle( pos_abs(), m->pos_abs() );
            units::angle diff = units::abs( u_angle - tangle );
            // Player is in the angle and not too far behind the target
            if( ( diff + iff_hangle > 360_degrees || diff < iff_hangle ) &&
                ( dist * 3 / 2 + 6 > pldist ) ) {
                maybe_boo = true;
            }
        }
        if( !maybe_boo && ( ( mon_rating + hostile_adj ) / dist <= best_target_rating ) ) {
            // "Would we skip the target even if it was hostile?"
            // Helps avoid (possibly expensive) attitude calculation
            continue;
        }
        if( m->attitude_to( player_character ) == Attitude::HOSTILE ) {
            target_rating = ( mon_rating + hostile_adj ) / dist;
            if( maybe_boo ) {
                boo_hoo++;
                continue;
            }
        }
        if( target_rating <= best_target_rating || target_rating <= 0 ) {
            continue; // Handle this late so that boo_hoo++ can happen
        }
        // Expensive check for proximity to vehicle
        if( self_area_iff && overlaps_vehicle( in_veh->get_points(), m->pos_abs(), area ) ) {
            continue;
        }

        target = m;
        best_target_rating = target_rating;
    }
    return target;
}

/*
 * Damage-related functions
 */

int Creature::size_melee_penalty() const
{
    switch( get_size() ) {
        case creature_size::tiny:
            return 30;
        case creature_size::small:
            return 15;
        case creature_size::medium:
            return 0;
        case creature_size::large:
            return -10;
        case creature_size::huge:
            return -20;
        case creature_size::num_sizes:
            debugmsg( "ERROR: Creature has invalid size class." );
            return 0;
    }

    debugmsg( "Invalid target size %d", get_size() );
    return 0;
}

bool Creature::is_adjacent( const Creature *target, const bool allow_z_levels ) const
{
    if( target == nullptr ) {
        return false;
    }

    if( rl_dist( pos_bub(), target->pos_bub() ) != 1 ) {
        return false;
    }

    map &here = get_map();
    if( posz() == target->posz() ) {
        return
            /* either target or attacker are underwater and separated by vehicle tiles */
            !( underwater != target->underwater &&
               here.veh_at( pos_bub() ) && here.veh_at( target->pos_bub() ) );
    }

    if( !allow_z_levels ) {
        return false;
    }

    // The square above must have no floor.
    // The square below must have no ceiling (i.e. no floor on the tile above it).
    const bool target_above = target->posz() > posz();
    const tripoint_bub_ms up = target_above ? target->pos_bub() : pos_bub();
    const tripoint_bub_ms down = target_above ? pos_bub() : target->pos_bub();
    const tripoint_bub_ms above{ down.xy(), up.z()};
    return ( !here.has_floor( up ) || here.ter( up )->has_flag( ter_furn_flag::TFLAG_GOES_DOWN ) ) &&
           ( !here.has_floor( above ) || here.ter( above )->has_flag( ter_furn_flag::TFLAG_GOES_DOWN ) );
}

float Creature::get_crit_factor( const bodypart_id &bp ) const
{
    float crit_mod = 1.f;
    const Character *c = as_character();
    if( c != nullptr ) {
        const int total_cover = clamp<int>( c->worn.get_coverage( bp, item::cover_type::COVER_VITALS ), 0,
                                            100 );
        crit_mod = 1.f - total_cover / 100.f;
    }
    // TODO: as_monster()
    return crit_mod;
}

// Margins that can be tuned to affect how partial dodge works.
// Below melee_miss_threshold is a total miss,
// above melee_full_force_threshold is a square hit
static constexpr int melee_miss_threshold = 25;
static constexpr int melee_full_force_threshold = 25;

float Creature::melee_damage_mult( int hit_spread )
{
    return std::clamp( static_cast<float>( hit_spread + melee_miss_threshold ) /
                       static_cast<float>( melee_miss_threshold + melee_full_force_threshold ), 0.0f, 1.0f );
}

static constexpr float melee_glancing_below = 0.4f;
static constexpr float melee_solid_above = 0.9f;

melee_hit_quality Creature::melee_hit_quality_of( int hit_spread )
{
    const float mult = melee_damage_mult( hit_spread );
    if( mult < melee_glancing_below ) {
        return melee_hit_quality::glancing;
    } else if( mult <= melee_solid_above ) {
        return melee_hit_quality::good;
    } else {
        return melee_hit_quality::solid;
    }
}

// check and set message def for how hard the hit is
std::string Creature::hit_quality_label( int hit_spread )
{
    switch( Creature::melee_hit_quality_of( hit_spread ) ) {
        case melee_hit_quality::glancing:
            return _( "A glancing hit." );
        case melee_hit_quality::good:
            return _( "A good hit." );
        case melee_hit_quality::solid:
            return _( "A solid hit!" );
        default:
            return _( "A good hit." );
    }
}

bool Creature::melee_attack_hit( int hit_spread )
{
    return melee_damage_mult( hit_spread ) > 0.0f;
}

int Creature::deal_melee_attack( Creature *source, int hitroll, bool allow_block )
{

    const float dodge = dodge_roll();
    on_try_dodge();

    int post_dodge_hit_spread = hitroll - dodge - size_melee_penalty();
    float block = 0.0f;

    if( has_flag( mon_flag_IMMOBILE ) || has_flag( json_flag_CANNOT_MOVE ) ) {
        // Under normal circumstances, even a clumsy person would
        // not miss a turret.  It should, however, be possible to
        // miss a smaller target, especially when wielding a
        // clumsy weapon or when severely encumbered.
        post_dodge_hit_spread += 40;
    }

    if( allow_block && source != nullptr && melee_attack_hit( post_dodge_hit_spread ) ) {
        block = block_roll( source );
    }

    last_dodge = dodge;
    last_block = block;
    last_hit_spread = post_dodge_hit_spread;

    // If attacker missed call targets on_dodge event
    if( dodge > 0.0 && post_dodge_hit_spread <= 0 && source != nullptr &&
        !source->is_hallucination() ) {
        on_dodge( source, source->get_melee() );
    }
    add_msg_debug( debugmode::DF_CREATURE, "Final hitspread %d",
                   post_dodge_hit_spread );
    return post_dodge_hit_spread;
}

// max chance to deflect a head/torso hit
static constexpr float melee_deflection_cap = 0.9f;
// fraction of cap that the worst defender in the world can get
static constexpr float melee_deflection_base = 0.3f;
// "max" value of a very good dodger i.e. 10 dex/10 dodge (dexterity/2+dodge) from get_dodge_base
static constexpr float melee_deflection_full_dodge = 15.0f;

// When a hit isn't dodged, and isn't blocked.  Head hits deflect to torso or arm, torso to arm or leg, account for attacker height
bodypart_id Creature::deflect_hit_part( const bodypart_id &bp, bool can_attack_high ) const
{
    const Character *ch = as_character();
    if( ch == nullptr ) {
        return bp;
    }

    // likely needs additional work to accomodate irregular mutant anatomy that can cover vital areas, but should cover most situations
    std::vector<bp_type> destinations;
    if( bp->has_type( bp_type::torso ) ) {
        destinations = { bp_type::arm, bp_type::leg };
    } else if( bp->has_type( bp_type::head ) || bp->has_type( bp_type::sensor ) ||
               bp->has_type( bp_type::mouth ) ) {
        destinations = { bp_type::torso, bp_type::arm };
    } else {
        return bp;
    }

    // Parts that can be used to coverup/deflect to
    std::vector<std::pair<bodypart_id, float>> candidates;
    float usable = 0.0f;
    int eligible = 0;
    for( const bp_type type : destinations ) {
        for( const bodypart_id &part : get_all_body_parts_of_type( type,
                get_body_part_flags::only_main ) ) {
            if( !can_attack_high && part->has_flag( json_flag_LIMB_UPPER ) ) {
                continue;
            }
            ++eligible;
            if( get_part_hp_cur( part ) <= 0 ) {
                continue;
            }
            // Torso always eligible as a deflection desitnation
            float score;
            if( part->has_type( bp_type::torso ) ) {
                score = 1.0f;
            } else {
                score = std::clamp( get_part( part )->get_limb_score( *this, limb_score_block ), 0.0f, 1.0f );
            }
            if( score <= 0.0f ) {
                continue;
            }
            candidates.emplace_back( part, score );
            usable += score;
        }
    }
    if( candidates.empty() || eligible == 0 ) {
        return bp;
    }
    // Fraction of limbs that can be deflected to/cover with that remains, where 1 is all
    const float deflection_capability = usable / eligible;

    // Dodge and block readiness.  Dodge is 0 when defender can't dodge.  Block is same as block_hit
    const float dodge_ready = std::clamp( get_dodge() / melee_deflection_full_dodge, 0.0f, 1.0f );
    const float block_ready = std::clamp( 0.2f * ch->get_skill_level( skill_melee ) *
                                          ch->get_limb_score( limb_score_reaction ), 0.0f, 1.0f );
    const float readiness = 0.5f * ( dodge_ready + block_ready );
    const float chance = melee_deflection_cap * ( melee_deflection_base +
                         ( 1.0f - melee_deflection_base ) * readiness ) * deflection_capability;

    if( rng_float( 0.0f, 1.0f ) >= chance ) {
        return bp;
    }

    // pick deflection destination, if deflected
    float roll = rng_float( 0.0f, usable );
    for( const std::pair<bodypart_id, float> &c : candidates ) {
        roll -= c.second;
        if( roll <= 0.0f ) {
            return c.first;
        }
    }
    return candidates.back().first;
}

void Creature::deal_melee_hit( Creature *source, int hit_spread, bool critical_hit,
                               damage_instance dam, dealt_damage_instance &dealt_dam,
                               const weakpoint_attack &attack, const bodypart_id *bp )
{
    map &here = get_map();

    if( source == nullptr || source->is_hallucination() ) {
        dealt_dam.bp_hit = anatomy_human_anatomy->random_body_part();
        return;
    }

    dam = source->modify_damage_dealt_with_enchantments( dam );

    // If carrying a rider, there is a chance the hits may hit rider instead.
    // melee attack will start off as targeted at mount
    if( has_effect( effect_ridden ) ) {
        monster *mons = dynamic_cast<monster *>( this );
        if( mons && mons->mounted_player ) {
            if( !mons->has_flag( mon_flag_MECH_DEFENSIVE ) &&
                one_in( std::max( 2, mons->get_size() - mons->mounted_player->get_size() ) ) ) {
                mons->mounted_player->deal_melee_hit( source, hit_spread, critical_hit, dam, dealt_dam, attack );
                return;
            }
        }
    }
    damage_instance d = dam; // copy, since we will mutate in block_hit
    d.mult_damage( melee_damage_mult( hit_spread ), true ); // partial dodge
    bodypart_id bp_hit = bp == nullptr ? select_body_part( -1, -1, source->can_attack_high(),
                         hit_spread ) : *bp;
    const float pre_block_dmg = d.total_damage();
    const bool blocked = block_hit( source, bp_hit, d );
    if( pre_block_dmg > std::numeric_limits<float>::epsilon() &&
        d.total_damage() <= std::numeric_limits<float>::epsilon() ) {
        dealt_dam.bp_hit = bp_hit;
        dealt_dam.fully_blocked = true;
        return;
    }
    if( !blocked ) {
        const bodypart_id initial_bp = bp_hit;
        bp_hit = deflect_hit_part( bp_hit, source->can_attack_high() );
        if( bp_hit != initial_bp ) {
            add_msg_player_or_npc( m_good, _( "You use your %1$s to shield your %2$s!" ),
                                   _( "<npcname> uses their %1$s to shield their %2$s!" ), body_part_name( bp_hit ),
                                   body_part_name( initial_bp ) );
        }
    }

    weakpoint_attack attack_copy = attack;
    attack_copy.is_crit = critical_hit;
    attack_copy.type = weakpoint_attack::type_of_melee_attack( d );

    on_hit( &here, source, bp_hit ); // trigger on-gethit events
    dam.onhit_effects( source, this ); // on-hit effects for inflicted damage types
    dealt_dam = deal_damage( source, bp_hit, d, attack_copy );
    dealt_dam.bp_hit = bp_hit;
}

double Creature::accuracy_projectile_attack( const int &speed, const double &missed_by ) const
{

    const int avoid_roll = dodge_roll();
    // Do dice(10, speed) instead of dice(speed, 10) because speed could potentially be > 10000
    const int diff_roll = dice( 10, speed );
    // Partial dodge, capped at [0.0, 1.0], added to missed_by
    const double dodge_rescaled = avoid_roll / static_cast<double>( diff_roll );

    return missed_by + std::max( 0.0, std::min( 1.0, dodge_rescaled ) );
}

void projectile::apply_effects_nodamage( Creature &target, const bodypart_id &bp_hit,
        bool soaked_through ) const
{
    bool is_liquid = proj_effects.count( ammo_effect_LIQUID );
    for( const ammo_effect_str_id &proj_effect : proj_effects ) {
        for( const on_hit_effect &on_hit_eff : proj_effect->on_hit_effects ) {
            if( on_hit_eff.need_touch_skin && is_liquid && !soaked_through ) {
                continue;
            }
            target.add_effect( on_hit_eff.effect, on_hit_eff.duration, bp_hit, false,
                               on_hit_eff.intensity );
        }
    }
}

void projectile::apply_effects_damage( Creature &target, Creature *source,
                                       const dealt_damage_instance &dealt_dam, bool critical ) const
{
    const map &here = get_map();

    int dam = dealt_dam.total_damage();
    // Apply ammo effects to target.
    if( proj_effects.count( ammo_effect_TANGLE ) ) {
        // if its a tameable animal, its a good way to catch them if they are running away, like them ranchers do!
        // we assume immediate success, then certain monster types immediately break free in monster.cpp move_effects()
        if( target.is_monster() ) {
            const item &drop_item = get_drop();
            if( !drop_item.is_null() ) {
                target.add_effect( effect_source( source ), effect_tied, 1_turns, true );
                target.as_monster()->tied_item = cata::make_value<item>( drop_item );
            } else {
                add_msg_debug( debugmode::DF_CREATURE,
                               "projectile with TANGLE effect, but no drop item specified" );
            }
        } else if( ( target.is_npc() || target.is_avatar() ) &&
                   !target.is_immune_effect( effect_downed ) ) {
            // no tied up effect for people yet, just down them and stun them, its close enough to the desired effect.
            // we can assume a person knows how to untangle their legs eventually and not panic like an animal.
            target.add_effect( effect_source( source ), effect_downed, 1_turns );
            // stunned to simulate staggering around and stumbling trying to get the entangled thing off of them.
            target.add_effect( effect_source( source ), effect_stunned, rng( 3_turns, 8_turns ) );
        }
    }

    Character &player_character = get_player_character();
    int amount = dam > 2 ? dam / 2 : one_in( 2 );
    if( proj_effects.count( ammo_effect_INCENDIARY ) ) {
        if( x_in_y( amount, 50 ) ) { // 1% chance for 1 damamge
            if( target.made_of( material_veggy ) || target.made_of_any( Creature::cmat_flammable ) ) {
                target.add_effect( effect_source( source ), effect_onfire, rng( 2_turns, 6_turns ) * amount,
                                   dealt_dam.bp_hit );
            } else if( target.made_of_any( Creature::cmat_flesh ) && one_in( 4 ) ) {
                target.add_effect( effect_source( source ), effect_onfire, rng( 1_turns, 2_turns ) * amount,
                                   dealt_dam.bp_hit );
            }
            if( player_character.has_unfulfilled_pyromania() ) {
                player_character.fulfill_pyromania_sees( here, target );
            }
        }
    } else if( proj_effects.count( ammo_effect_IGNITE ) ) {
        if( x_in_y( 1, 2 ) ) { // 50% chance
            if( target.made_of( material_veggy ) || target.made_of_any( Creature::cmat_flammable ) ) {
                target.add_effect( effect_source( source ), effect_onfire, 10_turns * amount, dealt_dam.bp_hit );
            } else if( target.made_of_any( Creature::cmat_flesh ) ) {
                target.add_effect( effect_source( source ), effect_onfire, 6_turns * amount, dealt_dam.bp_hit );
            }
            if( player_character.has_unfulfilled_pyromania() ) {
                player_character.fulfill_pyromania_sees( here, target );
            }
        }
    }

    if( proj_effects.count( ammo_effect_ROBOT_DAZZLE ) ) {
        if( critical && target.in_species( species_ROBOT ) ) {
            time_duration duration = rng( 6_turns, 8_turns );
            target.add_effect( effect_source( source ), effect_stunned, duration );
            target.add_effect( effect_source( source ), effect_sensor_stun, duration );
            if( source->is_avatar() ) {
                add_msg( _( "You land a clean shot on %1$s's sensors, stunning it." ), target.disp_name() );
            } else {
                add_msg( _( "%1$s is stunned!" ), target.disp_name( true ) );
            }
        }
    }

    if( dealt_dam.bp_hit->has_type( bp_type::head ) &&
        proj_effects.count( ammo_effect_BLINDS_EYES ) ) {
        // TODO: Change this to require bp_eyes
        target.add_env_effect( effect_blind,
                               target.get_random_body_part_of_type( bp_type::sensor ), 5, rng( 3_turns, 10_turns ) );
    }

    if( proj_effects.count( ammo_effect_APPLY_SAP ) ) {
        target.add_effect( effect_source( source ), effect_sap, 1_turns * dam );
    }
    if( proj_effects.count( ammo_effect_PARALYZEPOISON ) && dam > 0 &&
        !dealt_dam.bp_hit->has_flag( json_flag_BIONIC_LIMB ) ) {
        target.add_msg_if_player( m_bad, _( "You feel poison coursing through your body!" ) );
        target.add_effect( effect_source( source ), effect_paralyzepoison, 5_minutes );
    }

    if( proj_effects.count( ammo_effect_FOAMCRETE ) && effect_foamcrete_slow.is_valid() ) {
        target.add_msg_if_player( m_bad, _( "The foamcrete stiffens around you!" ) );
        target.add_effect( effect_source( source ), effect_foamcrete_slow, 5_minutes );
    }

    int stun_strength = 0;
    if( proj_effects.count( ammo_effect_BEANBAG ) ) {
        stun_strength = 4;
    }
    if( proj_effects.count( ammo_effect_LARGE_BEANBAG ) ) {
        stun_strength = 16;
    }
    if( stun_strength > 0 ) {
        switch( target.get_size() ) {
            case creature_size::tiny:
                stun_strength *= 4;
                break;
            case creature_size::small:
                stun_strength *= 2;
                break;
            case creature_size::medium:
            default:
                break;
            case creature_size::large:
                stun_strength /= 2;
                break;
            case creature_size::huge:
                stun_strength /= 4;
                break;
        }
        target.add_effect( effect_source( source ), effect_stunned,
                           1_turns * rng( stun_strength / 2, stun_strength ) );
    }
}

struct projectile_attack_results {
    int max_damage;
    std::string message;
    game_message_type gmtSCTcolor = m_neutral;
    double damage_mult = 1.0;
    bodypart_id bp_hit;
    std::string wp_hit;
    bool is_crit = false;
    bool is_headshot = false;
    // TODO: select_body_part_projectile_attack only sets wp for monster targets; the
    // non-monster path leaves it null, so deal_projectile_attack must guard the deref.
    // Long-term: change deal_damage to take const weakpoint* (or std::optional) so the
    // missing weakpoint is explicit at the API boundary.
    const weakpoint *wp = nullptr;

    explicit projectile_attack_results( const projectile &proj ) {
        max_damage = proj.impact.total_damage();
    }
};

projectile_attack_results Creature::select_body_part_projectile_attack(
    const projectile &proj, const double goodhit, const bool magic,
    const double missed_by, const weakpoint_attack &attack ) const
{
    projectile_attack_results ret( proj );
    const float crit_multiplier = proj.critical_multiplier;
    const float std_hit_mult = std::sqrt( 2.0 * crit_multiplier );
    float crit_mod = 1.0f;
    bool fatal_hit = false;
    double hit_roll = rng_float( goodhit, 1.0 );
    // 40% true when goodhit = 0, 20% true when goodhit = 0.2
    bool crit_roll = hit_roll * 0.5 < accuracy_critical;
    const monster *mon = as_monster();
    if( mon ) {
        fatal_hit = ret.max_damage * crit_multiplier > get_hp_max();
        ret.wp = mon->type->weakpoints.select_weakpoint( attack );
        crit_roll &= ret.wp->is_good && !ret.wp->id.empty();
        ret.is_headshot = !has_flag( mon_flag_NOHEAD ) && ret.wp->is_head;
    } else {
        double hit_value = missed_by + rng_float( -0.5, 0.5 );
        if( magic ) {
            // We want spells to hit all bodyparts randomly, not only torso
            // It still gonna be torso mainly
            hit_value = rng_float( -0.5, 1.5 );
        }
        // Range is -0.5 to 1.5 -> missed_by will be [1, 0], so the rng addition to it
        // will push it to at most 1.5 and at least -0.5
        ret.bp_hit = get_anatomy()->select_body_part_projectile_attack( -0.5, 1.5, hit_value );
        crit_mod = get_crit_factor( ret.bp_hit );
        fatal_hit = ret.max_damage * crit_multiplier > get_hp_max( ret.bp_hit );
        ret.is_headshot = ret.bp_hit.id()->has_type( bp_type::head );
    }

    if( magic ) {
        // do nothing special, no damage mults, nothing
    } else if( goodhit < accuracy_headshot && ( ret.is_headshot || fatal_hit ) ) {
        ret.message = _( "Critical!!" );
        ret.gmtSCTcolor = m_headshot;
        // ( 0.95, 1.05 ) when goodhit = 0, ( 0.95, 1.04 ) when nears 0.1
        ret.damage_mult *= 0.6 + 0.45 * crit_mod - 0.1 * hit_roll;
        ret.damage_mult *= std_hit_mult + ( crit_multiplier - std_hit_mult ) * crit_mod;
        ret.is_crit = true;
    } else if( goodhit < accuracy_critical && ( crit_roll || fatal_hit ) ) {
        ret.message = _( "Critical!" );
        ret.gmtSCTcolor = m_critical;
        // ( 0.75, 1.0 ) when goodhit = 0, ( 0.75, 0.95 ) when nears 0.2
        ret.damage_mult *= 0.75 + 0.25 * crit_mod - 0.25 * hit_roll;
        ret.damage_mult *= std_hit_mult + ( crit_multiplier - std_hit_mult ) * crit_mod;
        ret.is_crit = true;
    } else if( goodhit < accuracy_goodhit ) {
        ret.message = _( "Good hit!" );
        ret.gmtSCTcolor = m_good;
        // ( 0.5, 1.0 ) when goodhit = 0, ( 0.5, 0.75 ) when nears 0.5
        ret.damage_mult *= 1.0 - 0.5 * hit_roll;
        ret.damage_mult *= std_hit_mult;
    } else if( goodhit < accuracy_standard ) {
        // ( 0.5, 1.0 ) when goodhit = 0.5, ( 0.5, 0.7 ) when nears 0.8
        ret.damage_mult *= 1.5 - hit_roll;
    } else if( goodhit < accuracy_grazing ) {
        ret.message = _( "Grazing hit." );
        ret.gmtSCTcolor = m_grazing;
        // ( 0.05, 0.25 ) when goodhit = 0.8, 0.05 when nears 1.0
        ret.damage_mult *= 1.05 - hit_roll;
    }
    add_msg_debug( debugmode::DF_CREATURE, "crit_damage_mult: %f", ret.damage_mult );
    return ret;
}

void Creature::messaging_projectile_attack( const Creature *source,
        const projectile_attack_results &hit_selection, const int total_damage ) const
{
    const map &here = get_map();

    const tripoint_bub_ms pos = pos_bub( here );
    const tripoint_bub_ms source_pos = source->pos_bub( here );
    const viewer &player_view = get_player_view();
    const bool u_see_this = player_view.sees( here, *this );

    if( u_see_this ) {
        if( hit_selection.damage_mult == 0 ) {
            if( source != nullptr ) {
                add_msg( m_bad, source->is_avatar() ? _( "You miss!" ) : _( "The shot misses!" ) );
            }
        } else if( total_damage == 0 ) {
            if( hit_selection.wp_hit.empty() ) {
                //~ 1$ - creature name, 2$ - character's bodypart or monster's skin/armor
                add_msg( m_bad, _( "The shot reflects off the %2$s of %1$s!" ), disp_name(),
                         is_monster() ?
                         skin_name() :
                         body_part_name_accusative( hit_selection.bp_hit ) );
            } else {
                //~ %1$s: creature name, %2$s: weakpoint hit
                add_msg( m_bad, _( "The shot hits %1$s in %2$s but deals no damage." ),
                         disp_name(), hit_selection.wp_hit );
            }
        } else if( is_avatar() ) {
            //monster hits player ranged
            if( has_flag( json_flag_DISTRIBUTED_DAMAGE ) ) {
                //~ Hit message. 2$d is damage value.
                add_msg_if_player( m_bad, _( "You were hit for %2$d total damage." ) );
            } else {
                //~ Hit message. 1$s is bodypart name in accusative. 2$d is damage value.
                add_msg_if_player( m_bad, _( "You were hit in the %1$s for %2$d damage." ),
                                   body_part_name_accusative( hit_selection.bp_hit ),
                                   total_damage );
            }
        } else if( source != nullptr ) {
            if( source->is_avatar() ) {
                //player hits monster ranged
                SCT.add( pos.xy().raw(),
                         direction_from( point::zero, point( pos.x() - source_pos.x(), pos.y() - source_pos.y() ) ),
                         get_hp_bar( total_damage, get_hp_max(), true ).first,
                         m_good, hit_selection.message, hit_selection.gmtSCTcolor );

                if( get_hp() > 0 ) {
                    SCT.add( pos.xy().raw(),
                             direction_from( point::zero, point( pos.x() - source_pos.x(), pos.y() - source_pos.y() ) ),
                             get_hp_bar( get_hp(), get_hp_max(), true ).first, m_good,
                             //~ "hit points", used in scrolling combat text
                             _( "HP" ), m_neutral, "hp" );
                } else {
                    SCT.removeCreatureHP();
                }
                // Move it here to show crit msg only when you actually hurt the target
                add_msg( m_good, hit_selection.message );
                if( hit_selection.wp_hit.empty() ) {
                    //~ %1$s: creature name, %2$d: damage value
                    add_msg( m_good, _( "You hit %1$s for %2$d damage." ),
                             disp_name(), total_damage );
                } else {
                    //~ %1$s: creature name, %2$s: weakpoint hit, %3$d: damage value
                    add_msg( m_good, _( "You hit %1$s in %2$s for %3$d damage." ),
                             disp_name(), hit_selection.wp_hit, total_damage );
                }
            } else if( source != this ) {
                if( hit_selection.wp_hit.empty() ) {
                    //~ 1$ - shooter, 2$ - target
                    add_msg( _( "%1$s shoots %2$s." ),
                             source->disp_name(), disp_name() );
                } else {
                    //~ 1$ - shooter, 2$ - target, 3$ - weakpoint
                    add_msg( _( "%1$s shoots %2$s in %3$s." ),
                             source->disp_name(), disp_name(), hit_selection.wp_hit );
                }
            }
        }
    }
}

void Creature::print_proj_avoid_msg( Creature *source, viewer &player_view ) const
{
    const map &here = get_map();

    // "Avoid" rather than "dodge", because it includes removing self from the line of fire
    //  rather than just Matrix-style bullet dodging
    if( source != nullptr && player_view.sees( here, *source ) ) {
        add_msg_player_or_npc(
            m_warning,
            _( "You avoid the projectile from %s!" ),
            get_option<bool>( "LOG_MONSTER_ATTACK_MONSTER" ) ? _( "<npcname> avoids the projectile from %s." ) :
            "",
            source->disp_name() );
    } else {
        add_msg_player_or_npc(
            m_warning,
            _( "You avoid an incoming projectile!" ),
            get_option<bool>( "LOG_MONSTER_ATTACK_MONSTER" ) ? _( "<npcname> avoids an incoming projectile." ) :
            "" );
    }
}

/**
 * Attempts to harm a creature with a projectile.
 *
 * @param source Pointer to the creature who shot the projectile.
 * @param attack A structure describing the attack and its results.
 * @param print_messages enables message printing by default.
 */
void Creature::deal_projectile_attack( map *here, Creature *source, dealt_projectile_attack &attack,
                                       const double &missed_by, bool print_messages,
                                       const weakpoint_attack &wp_attack )
{
    const bool magic = attack.proj.proj_effects.count( ammo_effect_MAGIC ) > 0;
    if( missed_by >= 1.0 && !magic ) {
        // Total miss
        return;
    }
    // If carrying a rider, there is a chance the hits may hit rider instead.
    if( has_effect( effect_ridden ) ) {
        monster *mons = as_monster();
        if( mons && mons->mounted_player ) {
            if( !mons->has_flag( mon_flag_MECH_DEFENSIVE ) &&
                one_in( std::max( 2, mons->get_size() - mons->mounted_player->get_size() ) ) ) {
                mons->mounted_player->deal_projectile_attack( here, source, attack, missed_by, print_messages,
                        wp_attack );
                return;
            }
        }
    }
    const projectile &proj = attack.proj;
    dealt_damage_instance &dealt_dam = attack.dealt_dam;
    const auto &proj_effects = proj.proj_effects;

    viewer &player_view = get_player_view();
    Character *guy = as_character();
    if( !magic ) {
        double range_dodge_chance = enchantment_cache->modify_value( enchant_vals::mod::RANGE_DODGE,
                                    1.0f ) - 1.0f;
        if( x_in_y( range_dodge_chance, 1.0f ) ) {
            on_try_dodge();
            print_proj_avoid_msg( source, player_view );
            return;
        }
    }

    const bool can_dodge = !magic && attack.proj.speed < 20 &&
                           ( !guy || guy->can_try_dodge().success() );
    double goodhit = can_dodge ?
                     accuracy_projectile_attack( attack.proj.speed, missed_by ) :
                     missed_by;
    // We only trigger a dodge attempt if it's a relatively slow projectile.
    if( can_dodge ) {
        on_try_dodge(); // There's a dodge roll in accuracy_projectile_attack()
    }

    if( goodhit >= 1.0 ) {
        if( !print_messages ) {
            return;
        }
        print_proj_avoid_msg( source, player_view );
        return;
    }

    // Create a copy that records whether the attack is a crit.
    weakpoint_attack wp_attack_copy = wp_attack;
    wp_attack_copy.type = weakpoint_attack::attack_type::PROJECTILE;
    wp_attack_copy.source = attack.shrapnel ? nullptr : source;
    wp_attack_copy.target = this;
    wp_attack_copy.accuracy = goodhit;
    wp_attack_copy.compute_wp_skill();

    projectile_attack_results hit_selection = select_body_part_projectile_attack( proj, goodhit,
            magic, missed_by, wp_attack_copy );
    wp_attack_copy.is_crit = hit_selection.is_crit;

    // copy it, since we're mutating.
    // use shot_impact after point-blank
    damage_instance impact = proj.multishot ? proj.shot_impact : proj.impact;
    if( hit_selection.damage_mult > 0.0f && proj_effects.count( ammo_effect_NO_DAMAGE_SCALING ) ) {
        hit_selection.damage_mult = 1.0f;
    }

    impact.mult_damage( hit_selection.damage_mult );

    if( proj_effects.count( ammo_effect_NOGIB ) > 0 ) {
        float dmg_ratio = static_cast<float>( impact.total_damage() ) / get_hp_max( hit_selection.bp_hit );
        if( dmg_ratio > 1.25f ) {
            impact.mult_damage( 1.0f / dmg_ratio );
        }
    }

    bool soaked_through = false;
    if( attack.proj.proj_effects.count( ammo_effect_LIQUID ) > 0 ) {
        if( Character *char_target = as_character() ) {
            // clothing_wetness_mult returns the effective permeability of the armor on bp_hit
            // as a float between 0 and 1
            // 0 permeability means no liquid touches the skin and the damage is negated
            // 1 permeability means all liquid touches the skin and no damage is negated
            float permeability = char_target->worn.clothing_wetness_mult( hit_selection.bp_hit, true );
            permeability = std::clamp( permeability, 0.0f, 1.0f );
            soaked_through = permeability > 0;
            impact.mult_damage( permeability );
        }
    }

    // TODO: see note on projectile_attack_results::wp; this fallback hides the API gap.
    static const weakpoint default_weakpoint;
    dealt_dam = deal_damage( source, hit_selection.bp_hit, impact, wp_attack_copy,
                             hit_selection.wp ? *hit_selection.wp : default_weakpoint );
    // Force damage instance to match the selected body point
    dealt_dam.bp_hit = hit_selection.bp_hit;
    // Retrieve the selected weakpoint from the damage instance.
    hit_selection.wp_hit = dealt_dam.wp_hit;

    proj.apply_effects_damage( *this, source, dealt_dam, goodhit < accuracy_critical );

    proj.apply_effects_nodamage( *this, dealt_dam.bp_hit, soaked_through );

    int total_dam = dealt_dam.total_damage();

    if( print_messages ) {
        messaging_projectile_attack( source, hit_selection, total_dam );
    }

    check_dead_state( here );
    attack.last_hit_critter = this;
    attack.missed_by = goodhit;
    attack.headshot = hit_selection.is_headshot;
    attack.targets_hit[this].first++;
    if( total_dam > 0 ) {
        attack.targets_hit[this].second += total_dam;
    }
}

dealt_damage_instance Creature::deal_damage( Creature *source, bodypart_id bp,
        const damage_instance &dam, const weakpoint_attack &attack, const weakpoint &wp )
{
    if( is_dead_state() || has_flag( json_flag_CANNOT_TAKE_DAMAGE ) ) {
        return dealt_damage_instance();
    }
    int total_damage = 0;
    int total_base_damage = 0;
    int total_pain = 0;
    damage_instance d = dam; // copy, since we will mutate in absorb_hit

    dealt_damage_instance dealt_dams;
    weakpoint_attack attack_copy = attack;
    if( attack.accuracy == -1.0 ) {
        attack_copy.source = source;
        attack_copy.target = this;
        attack_copy.compute_wp_skill();
    }
    const weakpoint *wkpt = absorb_hit( attack_copy, bp, d, wp );
    dealt_dams.wp_hit = wkpt == nullptr ? "" : wkpt->get_name();

    // Add up all the damage units dealt
    for( const damage_unit &it : d.damage_units ) {
        int cur_damage = 0;
        deal_damage_handle_type( effect_source( source ), it, bp, cur_damage, total_pain );
        total_base_damage += std::max( 0.0f, it.amount * it.unconditional_damage_mult );
        if( cur_damage > 0 ) {
            dealt_dams.dealt_dams[it.type] += cur_damage;
            total_damage += cur_damage;
        }
    }
    // get eocs for all damage effects
    d.ondamage_effects( source, this, dam, bp.id() );

    if( total_base_damage < total_damage ) {
        // Only deal more HP than remains if damage not including crit multipliers is higher.
        total_damage = clamp( get_hp( bp ), total_base_damage, total_damage );
    }
    if( !bp->has_flag( json_flag_BIONIC_LIMB ) ) {
        mod_pain( total_pain, bp );
    }

    apply_damage( source, bp, total_damage );

    if( wkpt != nullptr ) {
        wkpt->apply_effects( *this, total_damage, attack );
        add_msg_debug( debugmode::DF_WEAKPOINTS, "applying weakpoint: %s", wkpt->id );
    }

    return dealt_dams;
}
void Creature::deal_damage_handle_type( const effect_source &source, const damage_unit &du,
                                        bodypart_id bp, int &damage, int &pain )
{
    const map &here = get_map();

    // Handles ACIDPROOF, electric immunity etc.
    if( is_immune_damage( du.type ) ) {
        return;
    }

    // Apply damage multiplier from skill, critical hits or grazes after all other modifications.
    const int adjusted_damage = du.amount * du.damage_multiplier * du.unconditional_damage_mult;
    if( adjusted_damage <= 0 ) {
        return;
    }

    float div = 4.0f;

    // FIXME: Hardcoded damage types
    if( du.type == damage_bash ) {
        // Bashing damage is less painful
        div = 5.0f;
    } else if( du.type == damage_heat ) {
        // heat damage sets us on fire sometimes
        if( rng( 0, 100 ) < adjusted_damage ) {
            add_effect( source, effect_onfire, rng( 1_turns, 3_turns ), bp );

            Character &player_character = get_player_character();
            if( player_character.has_unfulfilled_pyromania() ) {
                player_character.fulfill_pyromania_sees( here, *this );
            }
        }
    } else if( du.type == damage_electric ) {
        // Electrical damage adds a major speed/dex debuff
        double multiplier = 1.0;
        if( monster *mon = as_monster() ) {
            multiplier = mon->type->status_chance_multiplier;
        }
        const int chance = std::log10( ( adjusted_damage + 2 ) * 0.5 ) * 100 * multiplier;
        if( x_in_y( chance, 100 ) ) {
            const int duration = std::max( adjusted_damage / 10.0 * multiplier, 2.0 );
            add_effect( source, effect_zapped, 1_turns * duration );
        }

        if( Character *ch = as_character() ) {
            const double pain_mult = ch->calculate_by_enchantment( 1.0, enchant_vals::mod::EXTRA_ELEC_PAIN );
            div /= pain_mult;
            if( pain_mult > 1.0 ) {
                ch->add_msg_player_or_npc( m_bad, _( "You're painfully electrocuted!" ),
                                           _( "<npcname> is shocked!" ) );
            }
        }
    } else if( du.type == damage_acid ) {
        // Acid damage and acid burns are more painful
        div = 3.0f;
    }

    on_damage_of_type( source, adjusted_damage, du.type, bp );

    damage += adjusted_damage;
    pain += roll_remainder( adjusted_damage / div );
}

void Creature::heal_bp( bodypart_id /* bp */, int /* dam */ )
{
}

void Creature::longpull( const std::string &name, const tripoint_bub_ms &p )
{
    const map &here = get_map();

    if( pos_bub( here ) == p ) {
        add_msg_if_player( _( "You try to pull yourself together." ) );
        return;
    }

    std::vector<tripoint_bub_ms> path = line_to( pos_bub( here ), p, 0, 0 );
    Creature *c = nullptr;
    for( const tripoint_bub_ms &path_p : path ) {
        c = get_creature_tracker().creature_at( path_p );
        if( c == nullptr && here.impassable( path_p ) ) {
            add_msg_if_player( m_warning, _( "There's an obstacle in the way!" ) );
            return;
        }
        if( c != nullptr ) {
            break;
        }
    }
    if( c == nullptr || !sees( here, *c ) ) {
        // TODO: Latch onto objects?
        add_msg_if_player( m_warning, _( "There's nothing here to latch onto with your %s!" ),
                           name );
        return;
    }

    // Pull creature
    const Character *ch = as_character();
    const monster *mon = as_monster();
    const int str = ch != nullptr ? ch->get_str() : mon != nullptr ? mon->get_grab_strength() : 10;
    const int odds = units::to_kilogram( c->get_weight() ) / ( str * 3 );
    if( one_in( clamp<int>( odds * odds, 1, 1000 ) ) ) {
        add_msg_if_player( m_good, _( "You pull %1$s towards you with your %2$s!" ), c->disp_name(),
                           name );
        if( c->is_avatar() ) {
            add_msg( m_warning, _( "%1$s pulls you in with their %2$s!" ), disp_name( true ), name );
        }
        c->move_to( tripoint_abs_ms( line_to( pos_abs().raw(), c->pos_abs().raw(), 0,
                                              0 ).front() ) );
        c->add_effect( effect_stunned, 1_seconds );
        sounds::sound( c->pos_bub( here ), 5, sounds::sound_t::combat, _( "Shhhk!" ) );
    } else {
        add_msg_if_player( m_bad, _( "%s is too heavy to pull towards you." ),
                           c->disp_name( true ) );
        if( c->is_avatar() ) {
            add_msg( m_info, _( "%1s tries to pull you in, but you resist!" ), disp_name( true ) );
        }
    }
}

bool Creature::stumble_invis( const Creature &player, const bool stumblemsg )
{
    map &here = get_map();

    // DEBUG insivibility can't be seen through
    if( player.has_trait( trait_DEBUG_CLOAK ) ) {
        return false;
    }
    if( this == &player || !is_adjacent( &player, true ) ) {
        return false;
    }
    if( stumblemsg ) {
        const bool player_sees = player.sees( here, *this );
        add_msg( m_bad, _( "%s stumbles into you!" ),
                 player_sees ? this->disp_name( true ) : _( "Something" ) );
    }
    add_effect( effect_stumbled_into_invisible, 6_seconds );
    // Mark last known location, or extend duration if exists
    if( here.has_field_at( player.pos_bub( here ), field_fd_last_known ) ) {
        here.set_field_age( player.pos_bub( here ), field_fd_last_known, 0_seconds );
    } else {
        here.add_field( player.pos_bub( here ), field_fd_last_known );
    }
    moves = 0;
    return true;
}

bool Creature::attack_air( const tripoint_bub_ms &p )
{
    // Calculate move cost differently for monsters and npcs
    int move_cost = 100;
    if( is_monster() ) {
        move_cost = as_monster()->type->attack_cost;
    } else if( is_npc() ) {
        // Simplified moves calculation from Character::melee_attack_abstract
        item_location cur_weapon = as_character()->used_weapon();
        item cur_weap = cur_weapon ? *cur_weapon : null_item_reference();
        move_cost = as_character()->attack_speed( cur_weap ) * ( 1 /
                    as_character()->exertion_adjusted_move_multiplier( EXTRA_EXERCISE ) );
    }
    mod_moves( -move_cost );

    // Attack animation
    if( get_option<bool>( "ANIMATIONS" ) ) {
        std::map<tripoint_bub_ms, nc_color> area_color;
        area_color[ p ] = c_black;
        explosion_handler::draw_custom_explosion( area_color, "animation_hit" );
    }

    // Chance to remove last known location
    if( one_in( 2 ) ) {
        get_map().set_field_intensity( p, field_fd_last_known, 0 );
    }

    add_msg_if_player_sees( *this, _( "%s attacks, but there is nothing there!" ),
                            disp_name( true ) );
    return true;
}

bool Creature::dodge_check( float hit_roll, bool force_try, float )
{
    // If successfully uncanny dodged, no need to calculate dodge chance
    if( uncanny_dodge() ) {
        return true;
    }

    const float dodge_ability = dodge_roll();
    // center is 5 - 0 / 2
    // stddev is 5 - 0 / 4
    const float dodge_chance = 1 - normal_roll_chance( 2.5f, 1.25f, dodge_ability - hit_roll );
    if( dodge_chance >= 0.8f || force_try ) {
        on_try_dodge();
        float attack_roll = hit_roll + rng_normal( 0, 5 );
        return dodge_ability > attack_roll;
    }
    add_msg_if_player( m_warning,
                       _( "You don't think you could dodge this attack, and decide to conserve stamina." ) );

    return false;
}

bool Creature::dodge_check( monster *z, float training_level )
{
    return dodge_check( z->get_hit(), training_level );
}

bool Creature::dodge_check( monster *z, bodypart_id bp, const damage_instance &dam_inst,
                            float training_level )
{

    if( is_monster() ) {
        return dodge_check( z );
    }

    Character *guy_target = as_character();

    float potential_damage = 0.0f;
    for( const damage_unit &dmg : dam_inst.damage_units ) {
        potential_damage += dmg.amount - guy_target->worn.damage_resist( dmg.type, bp );
    }
    int part_hp = guy_target->get_part_hp_cur( bp );
    float dmg_ratio = 0.0f; // if the part is already destroyed it can't take more damage
    if( part_hp > 0 ) {
        dmg_ratio = potential_damage / part_hp;
    }

    //If attack might remove more than half of the part's hp, dodge no matter the odds
    if( dmg_ratio >= 0.5f ) {
        return dodge_check( z->get_hit(), true, training_level );
    } else if( dmg_ratio > 0.0f ) { // else apply usual rules
        return dodge_check( z->get_hit(), training_level );
    }

    return false;
}

/*
 * State check functions
 */

bool Creature::is_warm() const
{
    return true;
}

bool Creature::in_species( const species_id & ) const
{
    return false;
}

bool Creature::is_fake() const
{
    return fake;
}

void Creature::set_fake( const bool fake_value )
{
    fake = fake_value;
}

void Creature::add_effect( const effect_source &source, const effect &eff, bool force,
                           bool deferred )
{
    add_effect( source, eff.get_id(), eff.get_duration(), eff.get_bp(), eff.is_permanent(),
                eff.get_intensity(), force, deferred );
}

void Creature::add_effect( const effect_source &source, const efftype_id &eff_id,
                           const time_duration &dur, bodypart_id bp, bool permanent, int intensity, bool force, bool deferred )
{
    // Check our innate immunity
    if( ( !force && is_immune_effect( eff_id ) ) || has_flag( json_flag_CANNOT_GAIN_EFFECTS ) ) {
        return;
    }
    if( eff_id == effect_knockdown && ( has_effect( effect_ridden ) ||
                                        has_effect( effect_riding ) ) ) {
        monster *mons = dynamic_cast<monster *>( this );
        if( mons && mons->mounted_player ) {
            mons->mounted_player->forced_dismount();
        }
    }

    if( !eff_id.is_valid() ) {
        debugmsg( "Invalid effect, ID: %s", eff_id.c_str() );
        return;
    }
    const effect_type &type = eff_id.obj();

    // Mutate to a main (HP'd) body_part if necessary.
    if( type.get_main_parts() ) {
        bp = bp->main_part;
    }

    // Filter out bodypart immunity
    for( json_character_flag flag : eff_id->immune_bp_flags ) {
        if( bp->has_flag( flag ) ) {
            return;
        }
    }

    // Then check if the effect is blocked by another
    for( auto &elem : *effects ) {
        for( auto &_effect_it : elem.second ) {
            for( const auto &blocked_effect : _effect_it.second.get_blocks_effects() ) {
                if( blocked_effect == eff_id ) {
                    // The effect is blocked by another, return
                    return;
                }
            }
        }
    }

    bool found = false;
    // Check if we already have it
    auto matching_map = effects->find( eff_id );
    if( matching_map != effects->end() ) {
        auto &bodyparts = matching_map->second;
        auto found_effect = bodyparts.find( bp );
        if( found_effect != bodyparts.end() ) {
            found = true;
            effect &e = found_effect->second;
            const int prev_int = e.get_intensity();
            // If we do, mod the duration, factoring in the mod value
            e.mod_duration( dur * e.get_dur_add_perc() / 100 );
            // int_dur_factor overrides all other intensity settings
            // ...but it's handled in set_duration, so explicitly do nothing here
            if( e.get_int_dur_factor() > 0_turns ) {
                // Set intensity if value is given
            } else if( intensity > 0 ) {
                e.set_intensity( intensity, is_avatar() );
                // Else intensity uses the type'd step size if it already exists
            } else if( e.get_int_add_val() != 0 ) {
                e.mod_intensity( e.get_int_add_val(), is_avatar() );
            }
            // Bound new effect intensity by [1, max intensity]
            e.clamp_intensity();
            if( e.get_intensity() != prev_int ) {
                on_effect_int_change( eff_id, e.get_intensity(), bp );

                if( Character *ch = as_character() ) {
                    get_event_bus().send<event_type::character_effect_intensity_changed>(
                        ch->getID(), bp.id(), eff_id, e.get_intensity()
                    );
                }
            }
        }
    }

    if( !found ) {
        // If we don't already have it then add a new one
        // Now we can make the new effect for application

        time_duration duration = permanent ? std::max( dur, 1_seconds ) : dur;
        effect e( effect_source( source ), &type, duration, bp.id(), permanent, intensity, calendar::turn );

        ( *effects )[eff_id][bp] = e;
        if( Character *ch = as_character() ) {
            get_event_bus().send<event_type::character_gains_effect>( ch->getID(), bp.id(), eff_id, intensity );
            if( is_avatar() ) {
                eff_id->add_apply_msg( e.get_intensity() );
            }
        }
        on_effect_int_change( eff_id, e.get_intensity(), bp );
        // Perform any effect addition effects.
        // only when not deferred
        if( !deferred ) {
            process_one_effect( e, true );
        }
    }
}
void Creature::add_effect( const effect_source &source, const efftype_id &eff_id,
                           const time_duration &dur, bool permanent, int intensity, bool force, bool deferred )
{
    add_effect( source, eff_id, dur, bodypart_str_id::NULL_ID(), permanent, intensity, force,
                deferred );
}

void Creature::schedule_effect( const effect &eff, bool force, bool deferred )
{
    scheduled_effects.push( scheduled_effect{eff.get_id(), eff.get_duration(), eff.get_bp(),
                            eff.is_permanent(), eff.get_intensity(), force,
                            deferred} );
}
void Creature::schedule_effect( const efftype_id &eff_id, const time_duration &dur, bodypart_id bp,
                                bool permanent, int intensity, bool force, bool deferred )
{
    scheduled_effects.push( scheduled_effect{eff_id, dur, bp,
                            permanent, intensity, force,
                            deferred} );
}
void Creature::schedule_effect( const efftype_id &eff_id,
                                const time_duration &dur, bool permanent, int intensity, bool force,
                                bool deferred )
{
    scheduled_effects.push( scheduled_effect{eff_id, dur, bodypart_str_id::NULL_ID(),
                            permanent, intensity, force, deferred} );
}

bool Creature::add_env_effect( const efftype_id &eff_id, const bodypart_id &vector, int strength,
                               const time_duration &dur, const bodypart_id &bp, bool permanent, int intensity, bool force )
{
    if( !force && is_immune_effect( eff_id ) ) {
        return false;
    }

    if( dice( strength, 3 ) > dice( get_env_resist( vector ), 3 ) ) {
        // Only add the effect if we fail the resist roll
        // Don't check immunity (force == true), because we did check above
        add_effect( effect_source::empty(), eff_id, dur, bp, permanent, intensity, true );
        return true;
    } else {
        return false;
    }
}
bool Creature::add_env_effect( const efftype_id &eff_id, const bodypart_id &vector, int strength,
                               const time_duration &dur, bool permanent, int intensity, bool force )
{
    return add_env_effect( eff_id, vector, strength, dur, bodypart_str_id::NULL_ID(), permanent,
                           intensity, force );
}

void Creature::clear_effects()
{
    for( auto &elem : *effects ) {
        for( auto &_effect_it : elem.second ) {
            const effect &e = _effect_it.second;
            on_effect_int_change( e.get_id(), 0, e.get_bp() );
        }
    }
    effects->clear();
}
bool Creature::remove_effect( const efftype_id &eff_id, const bodypart_id &bp )
{
    if( !has_effect( eff_id, bp.id() ) ) {
        //Effect doesn't exist, so do nothing
        return false;
    }
    const effect_type &type = eff_id.obj();

    if( Character *ch = as_character() ) {
        if( is_avatar() ) {
            if( !type.get_remove_message().empty() ) {
                add_msg( type.lose_game_message_type( get_effect( eff_id, bp.id() ).get_intensity() ),
                         type.get_remove_message() );
            }
        }
        get_event_bus().send<event_type::character_loses_effect>( ch->getID(), bp.id(), eff_id );
    }

    // bp_null means remove all of a given effect id
    if( bp == bodypart_str_id::NULL_ID() ) {
        for( auto &it : ( *effects )[eff_id] ) {
            on_effect_int_change( eff_id, 0, it.first );
        }
        effects->erase( eff_id );
    } else {
        ( *effects )[eff_id].erase( bp.id() );
        on_effect_int_change( eff_id, 0, bp );
        // If there are no more effects of a given type remove the type map
        if( ( *effects )[eff_id].empty() ) {
            effects->erase( eff_id );
        }
    }

    return true;
}
bool Creature::remove_effect( const efftype_id &eff_id )
{
    return remove_effect( eff_id, bodypart_str_id::NULL_ID() );
}

void Creature::schedule_effect_removal( const efftype_id &eff_id, const bodypart_id &bp )
{
    terminating_effects.push( terminating_effect{eff_id, bp} );
}
void Creature::schedule_effect_removal( const efftype_id &eff_id )
{
    schedule_effect_removal( eff_id, bodypart_str_id::NULL_ID() );
}

bool Creature::has_effect( const efftype_id &eff_id, const bodypart_id &bp ) const
{
    // bp_null means anything targeted or not
    if( bp.id() == bodypart_str_id::NULL_ID() ) {
        return effects->count( eff_id );
    } else {
        auto got_outer = effects->find( eff_id );
        if( got_outer != effects->end() ) {
            auto got_inner = got_outer->second.find( bp.id() );
            if( got_inner != got_outer->second.end() ) {
                return true;
            }
        }
        return false;
    }
}

bool Creature::has_effect( const efftype_id &eff_id ) const
{
    return has_effect( eff_id, bodypart_str_id::NULL_ID() );
}

bool Creature::has_effect_with_flag( const flag_id &flag, const bodypart_id &bp ) const
{
    return std::any_of( effects->begin(), effects->end(), [&]( const auto & elem ) {
        // effect::has_flag currently delegates to effect_type::has_flag
        return elem.first->has_flag( flag ) && elem.second.count( bp );
    } );
}

bool Creature::has_effect_with_flag( const flag_id &flag ) const
{
    return std::any_of( effects->begin(), effects->end(), [&]( const auto & elem ) {
        // effect::has_flag currently delegates to effect_type::has_flag
        return elem.first->has_flag( flag );
    } );
}

std::vector<std::reference_wrapper<const effect>> Creature::get_effects_with_flag(
            const flag_id &flag ) const
{
    std::vector<std::reference_wrapper<const effect>> effs;
    for( auto &elem : *effects ) {
        if( !elem.first->has_flag( flag ) ) {
            continue;
        }
        for( const std::pair<const bodypart_id, effect> &_it : elem.second ) {
            effs.emplace_back( _it.second );
        }
    }
    return effs;
}

std::vector<std::reference_wrapper<const effect>> Creature::get_effects() const
{
    std::vector<std::reference_wrapper<const effect>> effs;
    for( auto &elem : *effects ) {
        for( const std::pair<const bodypart_id, effect> &_it : elem.second ) {
            effs.emplace_back( _it.second );
        }
    }
    return effs;
}

std::vector<std::reference_wrapper<const effect>> Creature::get_effects_from_bp(
            const bodypart_id &bp ) const
{
    std::vector<std::reference_wrapper<const effect>> effs;
    for( auto &elem : *effects ) {
        const auto iter = elem.second.find( bp );
        if( iter != elem.second.end() ) {
            effs.emplace_back( iter->second );
        }
    }
    return effs;
}

effect &Creature::get_effect( const efftype_id &eff_id, const bodypart_id &bp )
{
    return const_cast<effect &>( const_cast<const Creature *>( this )->get_effect( eff_id, bp ) );
}

const effect &Creature::get_effect( const efftype_id &eff_id, const bodypart_id &bp ) const
{
    auto got_outer = effects->find( eff_id );
    if( got_outer != effects->end() ) {
        auto got_inner = got_outer->second.find( bp );
        if( got_inner != got_outer->second.end() ) {
            return got_inner->second;
        }
    }
    return effect::null_effect;
}
time_duration Creature::get_effect_dur( const efftype_id &eff_id, const bodypart_id &bp ) const
{
    const effect &eff = get_effect( eff_id, bp );
    if( !eff.is_null() ) {
        return eff.get_duration();
    }

    return 0_turns;
}
int Creature::get_effect_int( const efftype_id &eff_id, const bodypart_id &bp ) const
{
    const effect &eff = get_effect( eff_id, bp );
    if( !eff.is_null() ) {
        return eff.get_intensity();
    }

    return 0;
}
void Creature::process_effects()
{
    map &here = get_map();

    // id's and body_part's of all effects to be removed. If we ever get player or
    // monster specific removals these will need to be moved down to that level and then
    // passed in to this function.
    std::vector<efftype_id> rem_ids;
    std::vector<bodypart_id> rem_bps;

    // Decay/removal of effects
    for( auto &elem : *effects ) {
        for( auto &_it : elem.second ) {
            // Do not freeze the effect with the FREEZE_EFFECTS flag.
            if( has_flag( json_flag_FREEZE_EFFECTS ) &&
                !_it.second.has_flag( json_flag_FREEZE_EFFECTS ) ) {
                continue;
            }
            // Add any effects that others remove to the removal list
            for( const auto &removed_effect : _it.second.get_removes_effects() ) {
                rem_ids.push_back( removed_effect );
                rem_bps.emplace_back( bodypart_str_id::NULL_ID() );
            }
            effect &e = _it.second;
            const int prev_int = e.get_intensity();
            // Run decay effects, marking effects for removal as necessary.
            e.decay( rem_ids, rem_bps, calendar::turn, is_avatar(), *effects );

            if( e.get_intensity() != prev_int && e.get_duration() > 0_turns ) {
                on_effect_int_change( e.get_id(), e.get_intensity(), e.get_bp() );
            }

            const bool reduced = resists_effect( e );
            if( e.kill_roll( reduced ) ) {
                add_msg_if_player( m_bad, e.get_death_message() );
                if( is_avatar() ) {
                    std::map<std::string, cata_variant> event_data;
                    std::pair<std::string, cata_variant> data_obj( "character",
                            cata_variant::make<cata_variant_type::character_id>( as_character()->getID() ) );
                    event_data.insert( data_obj );
                    cata::event sent( e.death_event(), calendar::turn, std::move( event_data ) );
                    get_event_bus().send( sent );
                }
                die( &here, e.get_source().resolve_creature() );
            }
        }
    }

    // Actually remove effects. This should be the last thing done in process_effects().
    for( size_t i = 0; i < rem_ids.size(); ++i ) {
        remove_effect( rem_ids[i], rem_bps[i] );
    }
}

bool Creature::resists_effect( const effect &e ) const
{
    for( const efftype_id &i : e.get_resist_effects() ) {
        if( has_effect( i ) ) {
            return true;
        }
    }
    for( const string_id<mutation_branch> &i : e.get_resist_traits() ) {
        if( has_trait( i ) ) {
            return true;
        }
    }
    return false;
}

bool Creature::has_trait( const trait_id &/*flag*/ ) const
{
    return false;
}

// Methods for setting/getting misc key/value pairs.
void Creature::set_value( const std::string &key, diag_value value )
{
    values[ key ] = std::move( value );
}

void Creature::remove_value( const std::string &key )
{
    values.erase( key );
}

diag_value const &Creature::get_value( const std::string &key ) const
{
    return global_variables::_common_get_value( key, values );
}

diag_value const *Creature::maybe_get_value( const std::string &key ) const
{
    return global_variables::_common_maybe_get_value( key, values );
}

void Creature::clear_values()
{
    values.clear();
}

int Creature::mod_pain( int npain, const bodypart_id /* bp */ )
{
    mod_pain_noresist( npain );
    return npain;
}

void Creature::mod_pain_noresist( int npain )
{
    set_pain( pain + npain );
}

void Creature::set_pain( int npain )
{
    npain = std::max( npain, 0 );
    if( pain != npain ) {
        pain = npain;
        on_stat_change( "pain", pain );
    }
}

int Creature::get_pain() const
{
    return pain;
}

int Creature::get_perceived_pain() const
{
    return get_pain();
}

int Creature::get_moves() const
{
    return moves;
}
void Creature::mod_moves( int nmoves )
{
    moves += nmoves;
}
void Creature::set_moves( int nmoves )
{
    moves = nmoves;
}

bool Creature::in_sleep_state() const
{
    return has_effect( effect_sleep ) || has_effect( effect_lying_down ) ||
           has_effect( effect_npc_suspend );
}

/*
 * Killer-related things
 */
Creature *Creature::get_killer() const
{
    return killer;
}

void Creature::set_killer( Creature *const killer )
{
    // Only the first killer will be stored, calling set_killer again with a different
    // killer would mean it's called on a dead creature and therefore ignored.
    if( killer != nullptr && !killer->is_fake() && this->killer == nullptr ) {
        this->killer = killer;
    }
}

void Creature::clear_killer()
{
    killer = nullptr;
}

void Creature::set_summon_time( const time_duration &length )
{
    lifespan_end = calendar::turn + length;
}

time_point Creature::get_summon_time()
{
    if( !lifespan_end.has_value() ) {
        return calendar::turn_zero;
    }

    return lifespan_end.value();
}

void Creature::decrement_summon_timer()
{
    if( !lifespan_end ) {
        return;
    }
    if( lifespan_end.value() <= calendar::turn ) {
        die( &get_map(), nullptr );
    }
}

Creature *Creature::get_summoner() const
{
    if( !summoner ) {
        return nullptr;
    } else if( summoner.value() == get_player_character().getID() ) {
        return &get_player_character();
    } else {
        return g->find_npc( summoner.value() );
    }
}

void Creature::set_summoner( Creature *const summoner )
{
    if( summoner->as_character() != nullptr ) {
        this->summoner = summoner->as_character()->getID();
    }
}

void Creature::set_summoner( character_id summoner )
{
    this->summoner = summoner;
}

int Creature::get_num_blocks() const
{
    return num_blocks + num_blocks_bonus;
}

int Creature::get_num_dodges() const
{
    return num_dodges + num_dodges_bonus;
}

int Creature::get_num_free_dodges() const
{
    return num_free_dodges;
}

int Creature::get_num_blocks_bonus() const
{
    return num_blocks_bonus;
}

int Creature::get_num_dodges_bonus() const
{
    return num_dodges_bonus;
}

int Creature::get_num_blocks_base() const
{
    return num_blocks;
}

int Creature::get_num_dodges_base() const
{
    return num_dodges;
}

// currently this is expected to be overridden to actually have use
int Creature::get_env_resist( bodypart_id ) const
{
    return 0;
}
int Creature::get_armor_res( const damage_type_id &dt, bodypart_id ) const
{
    return get_armor_res_bonus( dt );
}
int Creature::get_armor_res_base( const damage_type_id &dt, bodypart_id ) const
{
    return get_armor_res_bonus( dt );
}
int Creature::get_armor_res_bonus( const damage_type_id &dt ) const
{
    auto iter = armor_bonus.find( dt );
    return iter == armor_bonus.end() ? 0 : std::round( iter->second );
}

int Creature::get_spell_resist() const
{
    // TODO: add spell resistance to monsters, then make this pure virtual
    return 0;
}

int Creature::get_speed() const
{
    return get_speed_base() + get_speed_bonus();
}

int Creature::get_eff_per() const
{
    return 0;
}

float Creature::get_dodge() const
{
    return get_dodge_base() + get_dodge_bonus();
}
float Creature::get_hit() const
{
    return get_hit_base() + get_hit_bonus();
}

anatomy_id Creature::get_anatomy() const
{
    return creature_anatomy;
}

void Creature::set_anatomy( const anatomy_id &anat )
{
    creature_anatomy = anat;
}

const std::map<bodypart_str_id, bodypart> &Creature::get_body() const
{
    return body;
}

void Creature::set_body()
{
    body.clear();
    for( const bodypart_id &bp : get_anatomy()->get_bodyparts() ) {
        body.emplace( bp.id(), bodypart( bp.id() ) );
    }
}

bool Creature::has_part( const bodypart_id &id, body_part_filter filter ) const
{
    return get_part_id( id, filter, true ) != bodypart_str_id::NULL_ID();
}

bodypart *Creature::get_part( const bodypart_id &id )
{
    auto found = body.find( get_part_id( id ).id() );
    if( found == body.end() ) {
        debugmsg( "Could not find bodypart %s in %s's body", id.id().c_str(), get_name() );
        return nullptr;
    }
    return &found->second;
}

const bodypart *Creature::get_part( const bodypart_id &id ) const
{
    auto found = body.find( get_part_id( id ).id() );
    if( found == body.end() ) {
        debugmsg( "Could not find bodypart %s in %s's body", id.id().c_str(), get_name() );
        return nullptr;
    }
    return &found->second;
}

template<typename T>
static T get_part_helper( const Creature &c, const bodypart_id &id,
                          T( bodypart::* get )() const )
{
    const bodypart *const part = c.get_part( id );
    if( part ) {
        return ( part->*get )();
    } else {
        // If the bodypart doesn't exist, return the appropriate accessor on the null bodypart.
        // Static null bodypart variable, otherwise the compiler notes the possible return of local variable address (#42798).
        static const bodypart bp_null;
        return ( bp_null.*get )();
    }
}

namespace
{
template<typename T>
class type_identity
{
    public:
        using type = T;
};
} // namespace

template<typename T>
static void set_part_helper( Creature &c, const bodypart_id &id,
                             void( bodypart::* set )( T ), typename type_identity<T>::type val )
{
    bodypart *const part = c.get_part( id );
    if( part ) {
        ( part->*set )( val );
    }
}

bodypart_id Creature::get_part_id( const bodypart_id &id,
                                   body_part_filter filter, bool suppress_debugmsg ) const
{
    auto found = body.find( id.id() );
    if( found != body.end() ) {
        return found->first;
    }
    // try to find an equivalent part in the body map
    if( filter >= body_part_filter::equivalent ) {
        for( const std::pair<const bodypart_str_id, bodypart> &bp : body ) {
            if( id->part_side == bp.first->part_side &&
                id->primary_limb_type() == bp.first->primary_limb_type() ) {
                return bp.first;
            }
        }
    }
    // try to find the next best thing
    std::pair<bodypart_id, float> best = { bodypart_str_id::NULL_ID().id(), 0.0f };
    if( filter >= body_part_filter::next_best ) {
        for( const std::pair<const bodypart_str_id, bodypart> &bp : body ) {
            for( const std::pair<const bp_type, float> &mp : bp.first->limbtypes ) {
                // if the secondary limb type matches and is better than the current
                if( mp.first == id->primary_limb_type() && mp.second > best.second ) {
                    // give an inflated bonus if the part sides match
                    float bonus = id->part_side == bp.first->part_side ? 1.0f : 0.0f;
                    best = { bp.first, mp.second + bonus };
                }
            }
        }
    }
    if( best.first == bodypart_str_id::NULL_ID() && !suppress_debugmsg ) {
        debugmsg( "Could not find equivalent bodypart id %s in %s's body", id.id().c_str(), get_name() );
    }

    return best.first;
}

int Creature::get_part_hp_cur( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_hp_cur );
}

int Creature::get_part_hp_max( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_hp_max );
}

int Creature::get_part_healed_total( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_healed_total );
}

int Creature::get_part_damage_disinfected( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_damage_disinfected );
}

int Creature::get_part_damage_bandaged( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_damage_bandaged );
}

bool Creature::compare_encumbrance_data( const bodypart_id &id_a, const bodypart_id &id_b ) const
{
    const bodypart *part_a = get_part( id_a );
    const bodypart *part_b = get_part( id_b );
    if( part_a && part_b ) {
        return part_a->compare_encumbrance_data( *part_b );
    } else if( !part_a && !part_b ) {
        return true;
    } else {
        return false;
    }
}

int Creature::get_part_layer_penalty( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_layer_penalty );
}

int Creature::get_part_encumbrance( const bodypart_id &id ) const
{
    // semi duplicate get_part_helper code to allow passing get_final_encumbrance the character.
    const bodypart *const part = get_part( id );
    if( part ) {
        return part->get_final_encumbrance( *this );
    } else {
        // If the bodypart doesn't exist, return the appropriate accessor on the null bodypart.
        // Static null bodypart variable, otherwise the compiler notes the possible return of local variable address (#42798).
        static const bodypart bp_null;
        return bp_null.get_final_encumbrance( *this );
    }
}

int Creature::get_part_drench_capacity( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_drench_capacity );
}

int Creature::get_part_wetness( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_wetness );
}

units::temperature Creature::get_part_temp_cur( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_temp_cur );
}

units::temperature Creature::get_part_temp_conv( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_temp_conv );
}

int Creature::get_part_frostbite_timer( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_frostbite_timer );
}

std::array<int, NUM_WATER_TOLERANCE> Creature::get_part_mut_drench( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_mut_drench );
}

float Creature::get_part_wetness_percentage( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::get_wetness_percentage );
}

void Creature::set_part_hp_cur( const bodypart_id &id, int set )
{
    bool was_broken = is_avatar() && as_character()->is_limb_broken( id );
    set_part_helper( *this, id, &bodypart::set_hp_cur, set );
    if( !was_broken && is_avatar() && as_character()->is_limb_broken( id ) ) {
        get_event_bus().send<event_type::broken_bone>( as_character()->getID(), id );
    }
}

void Creature::set_part_hp_max( const bodypart_id &id, int set )
{
    set_part_helper( *this, id, &bodypart::set_hp_max, set );
}

void Creature::set_part_healed_total( const bodypart_id &id, int set )
{
    set_part_helper( *this, id, &bodypart::set_healed_total, set );
}

void Creature::set_part_damage_disinfected( const bodypart_id &id, int set )
{
    set_part_helper( *this, id, &bodypart::set_damage_disinfected, set );
}

void Creature::set_part_damage_bandaged( const bodypart_id &id, int set )
{
    set_part_helper( *this, id, &bodypart::set_damage_bandaged, set );
}

void Creature::set_part_encumbrance_data( const bodypart_id &id, const encumbrance_data &set )
{
    set_part_helper( *this, id, &bodypart::set_encumbrance_data, set );
}

void Creature::set_part_wetness( const bodypart_id &id, int set )
{
    set_part_helper( *this, id, &bodypart::set_wetness, set );
}

void Creature::set_part_temp_cur( const bodypart_id &id, units::temperature set )
{
    set_part_helper( *this, id, &bodypart::set_temp_cur, set );
}

void Creature::set_part_temp_conv( const bodypart_id &id, units::temperature set )
{
    set_part_helper( *this, id, &bodypart::set_temp_conv, set );
}

void Creature::set_part_frostbite_timer( const bodypart_id &id, int set )
{
    set_part_helper( *this, id, &bodypart::set_frostbite_timer, set );
}

void Creature::set_part_mut_drench( const bodypart_id &id, std::pair<water_tolerance, int> set )
{
    set_part_helper( *this, id, &bodypart::set_mut_drench, set );
}

void Creature::mod_part_hp_cur( const bodypart_id &id, int mod )
{
    bool was_broken = is_avatar() && as_character()->is_limb_broken( id );
    set_part_helper( *this, id, &bodypart::mod_hp_cur, mod );
    if( !was_broken && is_avatar() && as_character()->is_limb_broken( id ) ) {
        get_event_bus().send<event_type::broken_bone>( as_character()->getID(), id );
    }
}

void Creature::mod_part_hp_max( const bodypart_id &id, int mod )
{
    set_part_helper( *this, id, &bodypart::mod_hp_max, mod );
}

void Creature::mod_part_healed_total( const bodypart_id &id, int mod )
{
    set_part_helper( *this, id, &bodypart::mod_healed_total, mod );
}

void Creature::mod_part_damage_disinfected( const bodypart_id &id, int mod )
{
    set_part_helper( *this, id, &bodypart::mod_damage_disinfected, mod );
}

void Creature::mod_part_damage_bandaged( const bodypart_id &id, int mod )
{
    set_part_helper( *this, id, &bodypart::mod_damage_bandaged, mod );
}

void Creature::mod_part_wetness( const bodypart_id &id, int mod )
{
    set_part_helper( *this, id, &bodypart::mod_wetness, mod );
}

void Creature::mod_part_temp_cur( const bodypart_id &id, units::temperature_delta mod )
{
    set_part_helper( *this, id, &bodypart::mod_temp_cur, mod );
}

void Creature::mod_part_temp_conv( const bodypart_id &id, units::temperature_delta mod )
{
    set_part_helper( *this, id, &bodypart::mod_temp_conv, mod );
}

void Creature::mod_part_frostbite_timer( const bodypart_id &id, int mod )
{
    set_part_helper( *this, id, &bodypart::mod_frostbite_timer, mod );
}

void Creature::set_all_parts_temp_cur( units::temperature set )
{
    for( std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        if( elem.first->has_flag( json_flag_IGNORE_TEMP ) ) {
            continue;
        }
        elem.second.set_temp_cur( set );
    }
}

void Creature::set_all_parts_temp_conv( units::temperature set )
{
    for( std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        if( elem.first->has_flag( json_flag_IGNORE_TEMP ) ) {
            continue;
        }
        elem.second.set_temp_conv( set );
    }
}

void Creature::set_all_parts_wetness( int set )
{
    for( std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        elem.second.set_wetness( set );
    }
}

void Creature::set_all_parts_hp_cur( const int set )
{
    for( std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        elem.second.set_hp_cur( set );
    }
}

void Creature::set_all_parts_hp_to_max()
{
    for( std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        elem.second.set_hp_to_max();
    }
}

bool Creature::has_atleast_one_wet_part() const
{
    for( const std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        if( elem.second.get_wetness() > 0 ) {
            return true;
        }
    }
    return false;
}

bool Creature::is_part_at_max_hp( const bodypart_id &id ) const
{
    return get_part_helper( *this, id, &bodypart::is_at_max_hp );
}

bodypart_id Creature::get_random_body_part( bool main ) const
{
    // TODO: Refuse broken limbs, adjust for mutations
    const bodypart_id &part = get_anatomy()->random_body_part();
    return main ? part->main_part.id() : part;
}

static void sort_body_parts( std::vector<bodypart_id> &bps, const Creature *c )
{
    // We want to dynamically sort the parts based on their connections as
    // defined in json.
    // The goal is to performa a pre-order depth-first traversal starting
    // with the root part (the head) and prioritising children with fewest
    // descendants.

    // First build a map with the reverse connections
    std::unordered_map<bodypart_id, cata::flat_set<bodypart_id>> parts_connected_to;
    bodypart_id root_part;
    for( const bodypart_id &bp : bps ) {
        bodypart_id conn = c->get_part_id( bp->connected_to );
        if( conn == bp ) {
            root_part = bp;
        } else {
            parts_connected_to[conn].insert( bp );
        }
    }

    if( root_part == bodypart_id() ) {
        debugmsg( "No root part in body" );
        return;
    }

    // Topo-sort the parts from the extremities towards the head
    std::unordered_map<bodypart_id, cata::flat_set<bodypart_id>> unaccounted_parts =
                parts_connected_to;
    cata::flat_set<bodypart_id> parts_with_no_connections;

    for( const bodypart_id &bp : bps ) {
        if( unaccounted_parts[bp].empty() ) {
            parts_with_no_connections.insert( bp );
        }
    }

    std::vector<bodypart_id> topo_sorted_parts;
    while( !parts_with_no_connections.empty() ) {
        auto last = parts_with_no_connections.end();
        --last;

        bodypart_id bp = *last;
        parts_with_no_connections.erase( last );
        unaccounted_parts.erase( bp );
        topo_sorted_parts.push_back( bp );
        bodypart_id conn = c->get_part_id( bp->connected_to );
        if( conn == bp ) {
            break;
        }
        auto conn_it = unaccounted_parts.find( conn );
        cata_assert( conn_it != unaccounted_parts.end() );
        conn_it->second.erase( bp );
        if( conn_it->second.empty() ) {
            parts_with_no_connections.insert( conn );
        }
    }

    if( !unaccounted_parts.empty() || !parts_with_no_connections.empty() ) {
        debugmsg( "Error in topo-sorting bodyparts: unaccounted_parts.size() == %d; "
                  "parts_with_no_connections.size() == %d", unaccounted_parts.size(),
                  parts_with_no_connections.size() );
        return;
    }

    // Using the topo-sorted parts, we can count the descendants of each
    // part
    std::unordered_map<bodypart_id, int> num_descendants;
    for( const bodypart_id &bp : topo_sorted_parts ) {
        int this_num_descendants = 1;
        for( const bodypart_id &child : parts_connected_to[bp] ) {
            this_num_descendants += num_descendants[child];
        }
        num_descendants[bp] = this_num_descendants;
    }

    // Finally, we can do the depth-first traversal:
    std::vector<bodypart_id> result;
    std::stack<bodypart_id> pending;
    pending.push( root_part );

    const auto compare_children = [&]( const bodypart_id & l, const bodypart_id & r ) {
        std::string l_name = l->name.translated();
        std::string r_name = r->name.translated();
        bodypart_id l_opp = l->opposite_part;
        bodypart_id r_opp = r->opposite_part;
        // Sorting first on the min of the name and opposite's name ensures
        // that we put pairs together in the list.
        std::string l_min_name = std::min( l_name, l_opp->name.translated(), localized_compare );
        std::string r_min_name = std::min( r_name, r_opp->name.translated(), localized_compare );
        // We delibarately reverse the comparison because the elements get
        // reversed below when they are transferred from the vector to the
        // stack.
        return localized_compare(
                   std::make_tuple( num_descendants[r], r_min_name, r_name ),
                   std::make_tuple( num_descendants[l], l_min_name, l_name ) );
    };

    while( !pending.empty() ) {
        bodypart_id next = pending.top();
        pending.pop();
        result.push_back( next );

        const cata::flat_set<bodypart_id> &children_set = parts_connected_to.at( next );
        std::vector<bodypart_id> children( children_set.begin(), children_set.end() );
        std::sort( children.begin(), children.end(), compare_children );
        for( const bodypart_id &child : children ) {
            pending.push( child );
        }
    }

    cata_assert( bps.size() == result.size() );
    bps = result;
}

std::vector<bodypart_id> Creature::get_all_body_parts( get_body_part_flags flags ) const
{
    bool only_main( flags & get_body_part_flags::only_main );
    bool only_minor( flags & get_body_part_flags::only_minor );
    std::vector<bodypart_id> all_bps;
    all_bps.reserve( body.size() );
    for( const std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        if( ( only_main && elem.first->main_part != elem.first ) || ( only_minor &&
                elem.first->main_part == elem.first ) ) {
            continue;
        }
        all_bps.emplace_back( elem.first );
    }

    if( flags & get_body_part_flags::sorted ) {
        sort_body_parts( all_bps, this );
    }

    return  all_bps;
}

bodypart_id Creature::get_root_body_part() const
{
    for( const bodypart_id &part : get_all_body_parts() ) {
        if( part->connected_to == part->id ) {
            return part;
        }
    }
    debugmsg( "ERROR: character has no root part" );
    return body_part_head;
}

std::vector<bodypart_id> Creature::get_all_body_parts_of_type(
    bp_type part_type, get_body_part_flags flags ) const
{
    const bool only_main( flags & get_body_part_flags::only_main );
    const bool primary( flags & get_body_part_flags::primary_type );

    std::vector<bodypart_id> bodyparts;
    for( const std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        if( only_main && elem.first->main_part != elem.first ) {
            continue;
        }
        if( primary ) {
            if( elem.first->primary_limb_type() == part_type ) {
                bodyparts.emplace_back( elem.first );
            }
        } else if( elem.first->has_type( part_type ) ) {
            bodyparts.emplace_back( elem.first );
        }
    }

    if( flags & get_body_part_flags::sorted ) {
        sort_body_parts( bodyparts, this );
    }

    return bodyparts;
}

bodypart_id Creature::get_only_body_part_of_type( bp_type part_type ) const
{
    std::vector<bodypart_id> all_parts = get_all_body_parts_of_type( part_type );

    if( all_parts.size() != 1 ) {
        debugmsg( "get_only_body_part_of_type( %s ) was called, but '%s' has %d bodyparts of this type",
                  io::enum_to_string( part_type ), get_name(), all_parts.size() );
    }

    return get_all_body_parts_of_type( part_type ).front();
}

bodypart_id Creature::get_random_body_part_of_type( bp_type part_type ) const
{
    return random_entry( get_all_body_parts_of_type( part_type ) );
}

std::vector<bodypart_id> Creature::get_all_body_parts_with_flag( const json_character_flag &flag )
const
{
    std::vector<bodypart_id> bodyparts;

    for( const std::pair<const bodypart_str_id, bodypart> &elem : body ) {
        if( elem.first->has_flag( flag ) ) {
            bodyparts.emplace_back( elem.first );
        }
    }
    return bodyparts;
}

body_part_set Creature::get_drenching_body_parts( bool upper, bool mid, bool lower ) const
{
    body_part_set ret;
    // Need to exclude stuff - start full and reduce?
    ret.fill( get_all_body_parts() );
    // Diving
    if( upper && mid && lower ) {
        return ret;
    }
    body_part_set upper_limbs;
    body_part_set lower_limbs;
    upper_limbs.fill( get_all_body_parts_with_flag( json_flag_LIMB_UPPER ) );
    lower_limbs.fill( get_all_body_parts_with_flag( json_flag_LIMB_LOWER ) );
    // Rain?
    if( upper && mid ) {
        ret.substract_set( lower_limbs );
    }
    // Swimming with your head out
    if( !upper ) {
        ret.substract_set( upper_limbs );
    }
    // Wading in water
    if( !upper && !mid && lower ) {
        ret = lower_limbs;
    }
    return ret;
}

std::vector<bodypart_id> Creature::get_ground_contact_bodyparts( bool arms_legs ) const
{
    std::vector<bodypart_id> arms = get_all_body_parts_of_type( bp_type::arm );
    std::vector<bodypart_id> legs = get_all_body_parts_of_type( bp_type::leg );
    std::vector<bodypart_id> hands = get_all_body_parts_of_type( bp_type::hand );
    std::vector<bodypart_id> feet = get_all_body_parts_of_type( bp_type::foot );

    if( has_effect( effect_quadruped_full ) || has_effect( effect_quadruped_half ) ) {
        if( arms_legs == true ) {
            std::vector<bodypart_id> bodyparts( arms.size() + legs.size() );
            std::merge( arms.begin(), arms.end(), legs.begin(), legs.end(), bodyparts.begin() );
            return bodyparts;
        } else {
            std::vector<bodypart_id> bodyparts( hands.size() + feet.size() );
            std::merge( hands.begin(), hands.end(), feet.begin(), feet.end(), bodyparts.begin() );
            return bodyparts;
        }
    } else {
        std::vector<bodypart_id> bodyparts;
        if( arms_legs == true ) {
            bodyparts = get_all_body_parts_of_type( bp_type::leg );
        } else {
            bodyparts = get_all_body_parts_of_type( bp_type::foot );
        }
        return bodyparts;
    }
}


std::string Creature::string_for_ground_contact_bodyparts( const std::vector<bodypart_id> &bps )
const
{
    //Taken of "body_part_names" function in armor_layers.cpp
    std::vector<std::string> names;
    names.reserve( bps.size() );
    for( bodypart_id part : bps ) {
        bool can_be_consolidated = false;
        std::string current_part = body_part_name_accusative( part );
        std::string opposite_part = body_part_name_accusative( part->opposite_part );
        std::string part_group = body_part_name_accusative( part, 2 );
        for( const std::string &already_listed : names ) {
            if( already_listed == opposite_part ) {
                can_be_consolidated = true;
                break;
            }
        }
        if( can_be_consolidated ) {
            std::replace( names.begin(), names.end(), opposite_part, part_group );
        } else {
            names.push_back( current_part );
        }
    }

    return enumerate_as_string( names );
}

int Creature::get_num_body_parts_of_type( bp_type part_type ) const
{
    return static_cast<int>( get_all_body_parts_of_type( part_type ).size() );
}

int Creature::get_num_broken_body_parts_of_type( bp_type part_type ) const
{
    int ret = 0;
    for( const bodypart_id &bp : get_all_body_parts_of_type( part_type ) ) {
        if( get_part_hp_cur( bp ) == 0 ) {
            ret++;
        }
    }
    return ret;
}

int Creature::get_hp( const bodypart_id &bp ) const
{
    if( bp != bodypart_str_id::NULL_ID() ) {
        return get_part_hp_cur( bp );
    }
    int hp_total = 0;
    for( const std::pair<const bodypart_str_id, bodypart> &elem : get_body() ) {
        hp_total += elem.second.get_hp_cur();
    }
    return hp_total;
}

int Creature::get_hp() const
{
    return get_hp( bodypart_str_id::NULL_ID() );
}

int Creature::get_hp_max( const bodypart_id &bp ) const
{
    if( bp != bodypart_str_id::NULL_ID() ) {
        return get_part_hp_max( bp );
    }
    int hp_total = 0;
    for( const std::pair<const bodypart_str_id, bodypart> &elem : get_body() ) {
        hp_total += elem.second.get_hp_max();
    }
    return hp_total;
}

int Creature::get_hp_max() const
{
    return get_hp_max( bodypart_str_id::NULL_ID() );
}

int Creature::get_speed_base() const
{
    return speed_base;
}
int Creature::get_speed_bonus() const
{
    return speed_bonus;
}
float Creature::get_dodge_bonus() const
{
    return dodge_bonus;
}
int Creature::get_block_bonus() const
{
    return block_bonus; //base is 0
}
float Creature::get_hit_bonus() const
{
    return hit_bonus; //base is 0
}
int Creature::get_bash_bonus() const
{
    return bash_bonus;
}
int Creature::get_cut_bonus() const
{
    return cut_bonus;
}

float Creature::get_bash_mult() const
{
    return bash_mult;
}
float Creature::get_cut_mult() const
{
    return cut_mult;
}

bool Creature::get_melee_quiet() const
{
    return melee_quiet;
}

int Creature::get_throw_resist() const
{
    return throw_resist;
}

void Creature::mod_stat( const std::string &stat, float modifier )
{
    if( stat == "speed" ) {
        mod_speed_bonus( modifier );
    } else if( stat == "dodge" ) {
        mod_dodge_bonus( modifier );
    } else if( stat == "block" ) {
        mod_block_bonus( modifier );
    } else if( stat == "hit" ) {
        mod_hit_bonus( modifier );
    } else if( stat == "bash" ) {
        mod_bash_bonus( modifier );
    } else if( stat == "cut" ) {
        mod_cut_bonus( modifier );
    } else if( stat == "pain" ) {
        mod_pain( modifier );
    } else if( stat == "moves" ) {
        mod_moves( modifier );
    } else {
        debugmsg( "Tried to modify a nonexistent stat %s.", stat.c_str() );
    }
}

void Creature::set_num_blocks_bonus( int nblocks )
{
    num_blocks_bonus = nblocks;
}

void Creature::mod_num_blocks_bonus( int nblocks )
{
    num_blocks_bonus += nblocks;
}

void Creature::mod_num_dodges_bonus( int ndodges )
{
    num_dodges_bonus += ndodges;
}

void Creature::set_armor_res_bonus( int narm, const damage_type_id &dt )
{
    armor_bonus[dt] = narm;
}

void Creature::set_speed_base( int nspeed )
{
    speed_base = nspeed;
}
void Creature::set_speed_bonus( int nspeed )
{
    speed_bonus = nspeed;
}
void Creature::set_dodge_bonus( float ndodge )
{
    dodge_bonus = ndodge;
}

void Creature::set_block_bonus( int nblock )
{
    block_bonus = nblock;
}
void Creature::set_hit_bonus( float nhit )
{
    hit_bonus = nhit;
}
void Creature::set_bash_bonus( int nbash )
{
    bash_bonus = nbash;
}
void Creature::set_cut_bonus( int ncut )
{
    cut_bonus = ncut;
}
void Creature::mod_speed_bonus( int nspeed )
{
    speed_bonus += nspeed;
}
void Creature::mod_dodge_bonus( float ndodge )
{
    dodge_bonus += ndodge;
}
void Creature::mod_block_bonus( int nblock )
{
    block_bonus += nblock;
}
void Creature::mod_hit_bonus( float nhit )
{
    hit_bonus += nhit;
}
void Creature::mod_bash_bonus( int nbash )
{
    bash_bonus += nbash;
}
void Creature::mod_cut_bonus( int ncut )
{
    cut_bonus += ncut;
}
void Creature::mod_size_bonus( int nsize )
{
    nsize = clamp( nsize, creature_size::tiny - get_size(), creature_size::huge - get_size() );
    size_bonus += nsize;
}

void Creature::set_bash_mult( float nbashmult )
{
    bash_mult = nbashmult;
}
void Creature::set_cut_mult( float ncutmult )
{
    cut_mult = ncutmult;
}

void Creature::set_melee_quiet( bool nquiet )
{
    melee_quiet = nquiet;
}
void Creature::set_throw_resist( int nthrowres )
{
    throw_resist = nthrowres;
}

units::mass Creature::weight_capacity() const
{
    units::mass base_carry = 13_kilogram;
    switch( get_size() ) {
        case creature_size::tiny:
            base_carry /= 4;
            break;
        case creature_size::small:
            base_carry /= 2;
            break;
        case creature_size::medium:
        default:
            break;
        case creature_size::large:
            base_carry *= 2;
            break;
        case creature_size::huge:
            base_carry *= 4;
            break;
    }

    return base_carry;
}

/*
 * Drawing-related functions
 */
void Creature::draw( const catacurses::window &w, const point_bub_ms &origin, bool inverted ) const
{
    draw( w, tripoint_bub_ms( origin, posz() ), inverted );
}

void Creature::draw( const catacurses::window &w, const tripoint_bub_ms &origin,
                     bool inverted ) const
{
    map &here = get_map();
    const tripoint_bub_ms pos = pos_bub( here );

    if( is_draw_tiles_mode() ) {
        return;
    }

    point draw( point( getmaxx( w ) / 2 + pos.x(), getmaxy( w ) / 2 + pos.y() ) - origin.xy().raw() );
    if( inverted ) {
        mvwputch_inv( w, draw, basic_symbol_color(), symbol() );
    } else if( is_symbol_highlighted() ) {
        mvwputch_hi( w, draw, basic_symbol_color(), symbol() );
    } else {
        mvwputch( w, draw, symbol_color(), symbol() );
    }
}

bool Creature::is_symbol_highlighted() const
{
    return false;
}

global_variables::impl_t &Creature::get_values()
{
    return values;
}

bodypart_id Creature::get_max_hitsize_bodypart() const
{
    return anatomy( get_all_body_parts() ).get_max_hitsize_bodypart();
}

bodypart_id Creature::select_body_part( int min_hit, int max_hit, bool can_attack_high,
                                        int hit_roll ) const
{
    add_msg_debug( debugmode::DF_CREATURE, "hit roll = %d", hit_roll );
    if( !is_monster() && !can_attack_high ) {
        can_attack_high = as_character()->is_on_ground();
    }

    return anatomy( get_all_body_parts() ).select_body_part( min_hit, max_hit, can_attack_high,
            hit_roll );
}

bodypart_id Creature::select_blocking_part( bool arm, bool leg, bool nonstandard ) const
{
    return anatomy( get_all_body_parts() ).select_blocking_part( this, arm, leg, nonstandard );
}

bodypart_id Creature::random_body_part( bool main_parts_only ) const
{
    const bodypart_id &bp = get_anatomy()->random_body_part();
    return  main_parts_only ? bp->main_part : bp ;
}

std::vector<bodypart_id> Creature::get_all_eligable_parts( int min_hit, int max_hit,
        bool can_attack_high ) const
{
    return anatomy( get_all_body_parts() ).get_all_eligable_parts( min_hit, max_hit, can_attack_high );
}

void Creature::add_damage_over_time( const damage_over_time_data &DoT )
{
    damage_over_time_map.emplace_back( DoT );
}

void Creature::process_damage_over_time()
{
    for( auto DoT = damage_over_time_map.begin(); DoT != damage_over_time_map.end(); ) {
        if( DoT->duration > 0_turns ) {
            for( const bodypart_id &bp : DoT->bps ) {
                const double dmg_amount = DoT->amount;
                if( dmg_amount < 0.0 ) {
                    heal_bp( bp.id(), roll_remainder( -dmg_amount ) );
                } else if( dmg_amount > 0.0 ) {
                    deal_damage( nullptr, bp.id(), damage_instance( DoT->type, roll_remainder( dmg_amount ) ) );
                }
            }
            DoT->duration -= 1_turns;
            ++DoT;
        } else {
            DoT = damage_over_time_map.erase( DoT );
        }
    }
}

void Creature::check_dead_state( map *here )
{
    if( is_dead_state() ) {
        die( here, killer );
    }
}

std::string Creature::attitude_raw_string( Attitude att )
{
    switch( att ) {
        case Attitude::HOSTILE:
            return "hostile";
        case Attitude::NEUTRAL:
            return "neutral";
        case Attitude::FRIENDLY:
            return "friendly";
        default:
            return "other";
    }
}

const std::pair<translation, nc_color> &Creature::get_attitude_ui_data( Attitude att )
{
    using pair_t = std::pair<translation, nc_color>;
    static const std::array<pair_t, 5> strings {
        {
            pair_t {to_translation( "Hostile" ), c_red},
            pair_t {to_translation( "Neutral" ), h_white},
            pair_t {to_translation( "Friendly" ), c_green},
            pair_t {to_translation( "Any" ), c_yellow},
            pair_t {to_translation( "BUG: Behavior unnamed.  (Creature::get_attitude_ui_data)" ), h_red}
        }
    };

    if( static_cast<int>( att ) < 0 || static_cast<int>( att ) >= static_cast<int>( strings.size() ) ) {
        return strings.back();
    }

    return strings[static_cast<int>( att )];
}

std::string Creature::replace_with_npc_name( std::string input ) const
{
    replace_substring( input, "<npcname>", disp_name(), true );
    return input;
}

void Creature::knock_back_from( const tripoint_bub_ms &p )
{
    map &here = get_map();
    const tripoint_bub_ms pos = pos_bub( here );

    if( p == pos ) {
        return; // No effect
    }
    if( hallucination_die( &here, nullptr ) ) {
        return;
    }
    tripoint_bub_ms to = pos;
    if( p.x() < pos.x() ) {
        to.x()++;
    }
    if( p.x() > pos.x() ) {
        to.x()--;
    }
    if( p.y() < pos.y() ) {
        to.y()++;
    }
    if( p.y() > pos.y() ) {
        to.y()--;
    }

    knock_back_to( to );
}

double Creature::calculate_by_enchantment( double modify, enchant_vals::mod value,
        bool round_output ) const
{
    modify += enchantment_cache->get_value_add( value );
    modify *= 1.0 + enchantment_cache->get_value_multiply( value );
    if( round_output ) {
        modify = std::round( modify );
    }
    return modify;
}

void Creature::adjust_taken_damage_by_enchantments( damage_unit &du ) const
{
    //If we're not dealing any damage of the given type, don't even bother.
    if( du.amount < 0.1f ) {
        return;
    }

    double total = enchantment_cache->modify_damage_units_by_armor_protection( du.type, du.amount );
    if( !du.type->no_resist ) {
        total = calculate_by_enchantment( total, enchant_vals::mod::ARMOR_ALL );
    }

    du.amount = std::max( 0.0, total );
}

void Creature::adjust_taken_damage_by_enchantments_post_absorbed( damage_unit &du ) const
{
    du.amount = std::max( 0.0, enchantment_cache->modify_damage_units_by_extra_damage( du.type,
                          du.amount ) );
}

void Creature::add_msg_if_player( const translation &msg ) const
{
    add_msg_if_player( msg.translated() );
}

void Creature::add_msg_if_player( const game_message_params &params, const translation &msg ) const
{
    add_msg_if_player( params, msg.translated() );
}

void Creature::add_msg_if_npc( const translation &msg ) const
{
    add_msg_if_npc( msg.translated() );
}

void Creature::add_msg_if_npc( const game_message_params &params, const translation &msg ) const
{
    add_msg_if_npc( params, msg.translated() );
}

void Creature::add_msg_player_or_npc( const translation &pc, const translation &npc ) const
{
    add_msg_player_or_npc( pc.translated(), npc.translated() );
}

void Creature::add_msg_player_or_npc( const game_message_params &params, const translation &pc,
                                      const translation &npc ) const
{
    add_msg_player_or_npc( params, pc.translated(), npc.translated() );
}

void Creature::add_msg_player_or_say( const translation &pc, const translation &npc ) const
{
    add_msg_player_or_say( pc.translated(), npc.translated() );
}

void Creature::add_msg_player_or_say( const game_message_params &params, const translation &pc,
                                      const translation &npc ) const
{
    add_msg_player_or_say( params, pc.translated(), npc.translated() );
}

std::vector <int> Creature::dispersion_for_even_chance_of_good_hit = { {
        1731, 859, 573, 421, 341, 286, 245, 214, 191, 175,
        151, 143, 129, 118, 114, 107, 101, 94, 90, 78,
        78, 78, 74, 71, 68, 66, 62, 61, 59, 57,
        46, 46, 46, 46, 46, 46, 45, 45, 44, 42,
        41, 41, 39, 39, 38, 37, 36, 35, 34, 34,
        33, 33, 32, 30, 30, 30, 30, 29, 28
    }
};

void Creature::load_hit_range( const JsonObject &jo )
{
    if( jo.has_array( "even_good" ) ) {
        jo.read( "even_good", dispersion_for_even_chance_of_good_hit );
    }
}

tripoint_abs_ms Creature::pos_abs() const
{
    return location;
}

tripoint_abs_sm Creature::pos_abs_sm() const
{
    return project_to<coords::sm>( location );
}

tripoint_abs_omt Creature::pos_abs_omt() const
{
    return project_to<coords::omt>( location );
}

std::unique_ptr<talker> get_talker_for( Creature &me )
{
    if( me.is_monster() ) {
        return std::make_unique<talker_monster>( me.as_monster() );
    } else if( me.is_npc() ) {
        return std::make_unique<talker_npc>( me.as_npc() );
    } else if( me.is_avatar() ) {
        return std::make_unique<talker_avatar>( me.as_avatar() );
    }
    debugmsg( "Invalid creature type %s.", me.get_name() );
    return std::make_unique<talker>();
}

std::unique_ptr<const_talker> get_const_talker_for( const Creature &me )
{
    if( me.is_monster() ) {
        return std::make_unique<talker_monster_const>( me.as_monster() );
    } else if( me.is_npc() ) {
        return std::make_unique<talker_npc_const>( me.as_npc() );
    } else if( me.is_avatar() ) {
        return std::make_unique<talker_avatar_const>( me.as_avatar() );
    }

    debugmsg( "Invalid creature type %s.", me.get_name() );
    return std::make_unique<talker>();
}

std::unique_ptr<talker> get_talker_for( Creature *me )
{
    if( !me ) {
        debugmsg( "Null creature type." );
        return std::make_unique<talker>();
    }
    return get_talker_for( *me );
}

void Creature::migrate_effects()
{
    std::vector<efftype_id> removed_effects;
    effects_map new_effects;

    for( const auto &[eff_id, bp_effect_map] : *effects ) {
        const effect_migration *em = effect_migration::find_migration( eff_id );

        if( em != nullptr ) {
            if( em->id_new.has_value() ) {
                // if new id is presented, make new bp_effect_map, nuke old one, insert new one
                std::map<bodypart_id, effect> new_bp_effect_map;
                for( const auto &[bp_id, eff] : bp_effect_map ) {
                    effect new_effect( eff.get_source(), &em->id_new.value().obj(), eff.get_duration(), bp_id.id(),
                                       eff.is_permanent(), eff.get_intensity(), eff.get_start_time() );
                    new_bp_effect_map.emplace( bp_id, new_effect );
                }

                removed_effects.emplace_back( eff_id );
                new_effects.emplace( em->id_new.value(), new_bp_effect_map );
            } else {
                // if no id_new, just nuke entire effect from character
                removed_effects.emplace_back( eff_id );
            }
        }
    }

    for( const efftype_id e : removed_effects ) {
        effects->erase( e );
    }

    effects->merge( new_effects );

}
