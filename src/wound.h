#pragma once
#ifndef CATA_SRC_WOUND_H
#define CATA_SRC_WOUND_H

#include <climits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "calendar.h"
#include "requirements.h"
#include "translation.h"
#include "type_id.h"
#include "value_ptr.h"

class Character;
class JsonObject;
class JsonOut;
class wound_type;
enum class bp_type;
struct bp_wounds;
struct dealt_damage_instance;
template <typename E> struct enum_traits;
struct wound_progress_timer;

using wound_type_progress_timer_id = std::string;

using prog_timer_list = std::map<wound_type_progress_timer_id, wound_progress_timer>;
using prog_timer_instance = prog_timer_list::value_type;

// todo cleanup and switch flag_ids with wound_flag_id and wound_timer_flag_id, for better clarity
using wound_flag_id = flag_id;
using wound_timer_flag_id = flag_id;

// worsening wound when the same wound is hit again
// todo rename to something like wound_damage_progress
struct wound_progress {
    wound_type_id id;
    int chance;

    void deserialize( const JsonObject &jo );
};

struct wound_limb_score {
    limb_score_id score;
    // additive, ie `0.1` will reduce score by 0.1, so so 1.00 -> 0.90 and 0.5 -> 0.4
    float value = 0.f;
    // multiplicative, ie `0.9` will multiply score, so 1.00 -> 0.90 and 0.5 -> 0.45
    float mod = 0.f;
    // computed at finalization for smooth interpolation
    float next_val = 0.f; // NOLINT(cata-serialize)
    float next_mod = 0.f; // NOLINT(cata-serialize)

    void deserialize( const JsonObject &jo );
};

// replacing wound A with wound B over time
struct wound_type_progress_timer {
    // id, if not assigned, is constructed at finalization
    wound_type_progress_timer_id id;

    std::optional<wound_type_id> to_wound;
    // how long this timer will last
    std::pair<time_duration, time_duration> time;

    translation message;
    // flags defined within the wound timer itself, like MAIN_TIMER
    std::set<flag_id> flags;
    // flags this timer provides to wound it is inside of, like BANDAGED
    std::set<flag_id> provides_flags;

    // 0 to 100% chance to apply effects of this progress
    int chance = 100;

    // if used, and timer is added via wound fix, this is how much time character has
    // to reapply the wound fix before it will expire
    time_duration grace_period = 0_seconds;

    // timer is dynamic if it is inserted into wound rather than being part of wound initially
    // maybe make it flag instead of bool?
    bool dynamic = false;
    std::vector<effect_on_condition_id> eocs;

    time_duration evaluate_time() const;
    std::string get_message() const;
    bool has_flag( flag_id fl ) const {
        return flags.count( fl ) > 0;
    };
    bool provides_flag( flag_id fl ) const {
        return provides_flags.count( fl ) > 0;
    }

    // id suffix is provided by what reads the timer, like wound or wound_fix
    void deserialize( const JsonObject &jo, const std::string &id_suffix,
                      bool is_dynamic = false );
};

struct wound_timer_filter {
    std::vector<flag_id> whitelist_timer_flags;
    std::vector<flag_id> excluded_wound_flags;

    std::vector<bp_type> whitelist_bp_types;
    std::vector<bp_type> blacklist_bp_types;
    std::vector<json_character_flag> whitelist_bp_flags;
    std::vector<json_character_flag> blacklist_bp_flags;

    bool matches_wound( const wound_type &wt ) const;
    bool matches_timer( const wound_type_progress_timer &timer_type ) const;

    bool matches_bodypart( const bodypart_id &bp ) const;

};

enum class wound_mod_value_type {
    PAIN,
    BLEED, // drips blood field
    VITAMIN,
    LAST
};

template<>
struct enum_traits<wound_mod_value_type> {
    static constexpr wound_mod_value_type last = wound_mod_value_type::LAST;
};

struct wound_mod_values {

    wound_mod_value_type type;
    std::optional<vitamin_id> vitamin;
    time_duration rate;
    int amount;
    int cap_min = INT_MIN;
    int cap_max = INT_MAX;

    bool operator==( const wound_mod_values &rhs ) const {
        return type == rhs.type && vitamin == rhs.vitamin;
    }

    void deserialize( const JsonObject &jo );
};

//TODO maybe expand to NPC shouting as well?
struct wound_periodic_message {
    translation message;
    time_duration rate;

    void deserialize( const JsonObject &jo );
};

enum class wound_severity {
    MINOR,
    MAJOR,
    CRITICAL,
    LAST,
};

template<>
struct enum_traits<wound_severity> {
    static constexpr wound_severity last = wound_severity::LAST;
};

class wound_type
{
    public:
        bool was_loaded = false;
        wound_type_id id;

        static void load_wounds( const JsonObject &jo, const std::string &src );
        void load( const JsonObject &jo, const std::string_view &src );
        static void reset();
        static void check_consistency();
        void check() const;
        void deserialize( const JsonObject &jo );
        static void finalize_all();
        void finalize_hp_retention();
        void finalize_pain_retention();
        void finalize_limb_score_penalty();

        //
        float get_hp_retention() const {
            return hp_retention;
        }
        float get_pain_retention() const {
            return pain_retention;
        }
        void finalize();
        static const std::vector<wound_type> &get_all();

        // conditions that can be checked on loading of wounds
        bool allowed_on_bodypart( bodypart_id bp_id ) const;
        bool assign_bleeding_wound() const;
        bool is_bleeding_wound() const;

        std::string get_name() const;
        std::string get_description() const;
        // assigns the pain to the wound. Is modified by effects that work at wound application
        int evaluate_pain( const Character *who, bodypart_id bp ) const;

        prog_timer_list assign_progress_timers() const;

        int get_limit() const;

        std::vector<wound_limb_score> get_limb_scores() const;

        std::vector<wound_mod_values> get_modify_values() const;

        std::optional<wound_periodic_message> get_periodic_message() const;

        bool can_be_applied( const Character *who, const bp_wounds &pt_wd,
                             const bodypart_id &bp, const dealt_damage_instance &d ) const;

        // what damage types can apply this wound
        std::vector<damage_type_id> damage_types;
        // how much damage an attack should deal to apply this wound, lower and upper bound
        std::pair<int, int> damage_required;
        // general weight of this wound comparing to another wounds, smaller = lesser chance to got one
        int weight;

        wound_severity severity = wound_severity::MINOR;

        // this wound can or cannot be applied to this bodyparts
        std::vector<json_character_flag> whitelist_bp_with_flag;
        std::vector<json_character_flag> blacklist_bp_with_flag;

        std::vector<bp_type> whitelist_body_part_types;
        std::vector<bp_type> blacklist_body_part_types;

        // condiitons that are checked every time applying wound is called
        std::vector<json_character_flag> blacklist_flags;
        std::vector<json_character_flag> whitelist_flags;

        // all wound fixes applicable to this wound. Populated at finalization
        std::set<wound_fix_id> fixes;

        bool has_flag( const flag_id &fl ) const {
            return flags.count( fl ) > 0;
        }

        // list of wounds this wound can lead to
        std::vector<wound_progress> wound_progression;

        std::vector<wound_type_progress_timer_id> progress_timer;
    private:
        translation name_;
        translation description_;

        // how many of this specific wound character can receive
        // 0 means any amount
        unsigned int limit = 0;

        // is assigned at finalization
        bool _is_bleeding_wound = false;

        float pain_retention = 0.f;

        std::optional<wound_periodic_message> periodic_message;

        std::vector<wound_limb_score> limb_scores;

        // if applied, how much pain it might provide to you
        std::pair<int, int> pain_;

        std::unordered_map<damage_type_id, float> armor_penalty;

        // variety of effects and character modifications that happen when this wound is present
        std::vector<wound_mod_values> mod_values;

        friend class medical_ui;
        friend class wound;

        std::set<flag_id> flags;
        float hp_retention = 0.f;
};

struct wound_update_return {
    std::vector<wound_type_progress_timer_id> completed_timers;
};

struct wound_progress_timer {
    wound_progress_timer() = default;
    explicit wound_progress_timer( wound_type_progress_timer_id t_id );

    wound_type_progress_timer_id id;
    time_duration duration = calendar::INDEFINITELY_LONG_DURATION;
    // progress in seconds, same as time_duration, but made float to work with fractional amounts
    float progress = 0.f;

    const wound_type_progress_timer *get() const;

    bool operator==( const wound_progress_timer &rhs ) const {
        return id == rhs.id && duration == rhs.duration && progress == rhs.progress;
    }

    void serialize( JsonOut &jsout ) const;
    void deserialize( const JsonObject &jsin );
};

struct wound_advance_result {
    wound_update_return update;
    float seconds_used = 0.f;
};

class wound
{
    public:
        wound() = default;
        explicit wound( wound_type_id wd, const Character *who, bodypart_id bp,
                        dealt_damage_instance &di );
        explicit wound( wound_type_id wd, const Character *who, bodypart_id bp,
                        float hp_damage );

        wound_type_id type;

        void serialize( JsonOut &jsout ) const;
        void deserialize( const JsonObject &jsin );
        float healing_percentage() const;
        void mod_pain( int mod );
        // return how much pain this specific wound gives you
        // not affected by limb pain_mod since this one was applied at evaluation
        // painkillers are not applied as well, they are applied at character as a whole
        int get_pain( const Character *who ) const;
        // interpolated pain before PAIN_IMMUNE / narcosis masking
        float get_pain_scaled() const;
        // accessor to raw wound pain.
        float get_pain_raw() const;
        // returns interpolated {flat, mult} penalty for the given limb score
        std::pair<float, float> get_limb_score_penalty( const limb_score_id &score ) const;
        time_duration get_healing_time() const;
        float get_healing_progress() const;
        // main timer is one that counts from wound appearing to it's complete disappearence
        // which is not always correct, as some wounds may tick into their weaker form
        // so wounds would need to have a dummy one
        const wound_progress_timer *get_main_timer() const;
        float get_hp_damage() const;
        float get_armor_penalty( const damage_type_id &dt ) const;
        // update the wound healing progress
        wound_update_return update_wound( const Character *who, time_duration time_passed );
        wound_advance_result advance_timers( const Character *who, float dt_seconds,
                                             const wound_timer_filter &filter, bool is_passive );

        void add_progress_timer( const wound_type_progress_timer_id &t );
        void add_progress_timer( const wound_progress_timer &t );

        bool treatable_by( const Character &c ) const;
        // checks if there are possible wound_fix and if any wound_fix_timers are in grace period to allow their wound_fix reapplication
        bool is_fixable() const;

        float get_wound_healing_modifier( const Character *who ) const;

        bool matches_filter( const wound_timer_filter &filter ) const;

        // creates a new wound, inheriting whichever properties new wound has to have to be a proper continuation of passed wound
        // effectively a glorified constructor
        wound handle_wound_transform( const wound_type_progress_timer &timer, const Character &who,
                                      bodypart_id bp ) const;

        wound &operator+=( const wound &wd ) {
            pain += wd.get_pain_scaled();
            hp_damage += wd.get_hp_damage();

            return *this;
        }

        bool operator==( const wound &wd ) const {
            return type == wd.type && pain == wd.pain && hp_damage == wd.hp_damage &&
                   progress_timer == wd.progress_timer;
        }

        bool has_flag( const flag_id &fl ) const {
            return type->has_flag( fl );
        }

        bool has_timer_flag( const wound_timer_flag_id &fl ) const;

        float interpolate( float start, float end ) const;

    private:
        // how much pain this specific wound provide.
        float pain = 0.f;

        // how much hp this wound takes from the bodypart. Supposed to be equal to amount of damage that caused this wound
        float hp_damage = 0;

    public:

        // handles some additional flags applied to wound while timer present,
        // or transforms it into another type
        prog_timer_list progress_timer;

        friend class medical_ui;
};

struct wound_skill {
    skill_id skill;
    int level;
    float time_save = 1.f;
    bool is_mandatory = false;

    void deserialize( const JsonObject &jo );
};

struct wound_proficiency {
    proficiency_id prof;
    float time_save = 1.f;
    bool is_mandatory = false;

    void deserialize( const JsonObject &jo );
};

class wound_fix
{
    public:
        wound_fix_id id;
        translation name;
        translation description;
        translation success_msg; // message to print on applying successfully
        time_duration time = 0_seconds;
        // amount of hp that will be added to limb once the wound is fixes. Mainly for bionic
        int mod_hp = 0;
        std::vector<wound_skill> skills; // skills necessary for using this wound fix
        // this profs make stuff faster, TODO safer?, and may be mandatory to perform the treatment
        std::vector<wound_proficiency> proficiencies;
        std::set<wound_type_id> wounds_removed; // which wounds are removed on applying
        std::set<wound_type_id> wounds_added; // which wounds are added on applying
        // which wounds can use this fix (if it doesn't remove them)
        std::set<wound_type_id> wounds_applicable;

        std::vector<wound_type_progress_timer_id> timers_added; // insert these timers into wound

        const requirement_data &get_requirements() const;

        bool was_loaded = false; // used by generic_factory
        static void load_wound_fixes( const JsonObject &jo, const std::string &src );

        // first is if it is doable at all, second is time multiplier due to skill, etc)
        // If first is false, the second won't necessarily be accurate.
        std::pair<bool, float> doable_by( const Character &c, const wound &wd ) const;

        bool timer_allows_fix( const wound &wd ) const;

        std::string get_name() const;
        std::string get_description() const;

        void finalize();
        void load( const JsonObject &jo, const std::string_view & );
        void check() const;
        static void reset();
        static void finalize_all();
        static void check_consistency();
    private:

        // used to store requirements, since requirement ids are unavailable at the moment of loading
        // transferred into requirements at finalization
        std::vector<std::pair<requirement_id, int>> pending_requirements;

        friend class wound;
        cata::value_ptr<requirement_data> requirements = cata::make_value<requirement_data>();
};

const wound_type_progress_timer *get_progress_timer( const
        wound_type_progress_timer_id &timer_id );

#endif // CATA_SRC_WOUND_H
