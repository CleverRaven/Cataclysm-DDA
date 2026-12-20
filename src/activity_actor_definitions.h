#pragma once
#ifndef CATA_SRC_ACTIVITY_ACTOR_DEFINITIONS_H
#define CATA_SRC_ACTIVITY_ACTOR_DEFINITIONS_H

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "activity_handlers.h"
#include "activity_type.h"
#include "butchery.h"
#include "calendar.h"
#include "character.h"
#include "clone_ptr.h"
#include "contents_change_handler.h"
#include "game.h"
#include "handle_liquid.h"
#include "item.h"
#include "itype.h"
#include "item_location.h"
#include "iuse_actor.h"
#include "memory_fast.h"
#include "npctalk.h"
#include "pickup.h"
#include "point.h"
#include "recipe.h"
#include "string_id.h"
#include "type_id.h"
#include "uistate.h"
#include "units.h"
#include "units_fwd.h"
#include "vehicle.h"
#include "veh_interact.h"

#include "activity_actor.h"

class Character;
class Creature;
class JsonOut;
class avatar;
class npc;
class SkillLevel;
class player_activity;

struct islot_book;
struct pulp_data;

enum zone_activity_stage : int {
    UNINIT = -1,
    INIT,
    THINK,
    DO,
    LAST
};
template<>
struct enum_traits<zone_activity_stage> {
    static constexpr zone_activity_stage last = LAST;
};

enum class open_tile_result {
    OPEN_FAIL,
    OPEN_DOOR,
    OPEN_VEHICLE_SINGLE,
    OPEN_VEHICLE_ALL,
    OPEN_TILE_RESULT_LAST
};
enum class close_tile_result {
    CLOSE_FAIL,
    CLOSE_DOOR,
    CLOSE_VEHICLE,
    CLOSE_TILE_RESULT_LAST
};

enum class repair_stage : int {
    // INIT should be zero. In some scenarios (vehicle welder), activity value default to zero.
    INIT = 0,       // Haven't found repeat value yet.
    ONCE = 1,       // Attempt repair (and refit if possible) just once
    // value 2 obsolete - previously used for reinforcement
    FULL = 3,       // Continue repairing until damage==0 (and until refitted if possible)
    EVENT = 4,      // Continue repairing (and refit if possible) until something interesting happens
    REFIT_ONCE = 5, // Try refitting once, but don't repair
    REFIT_FULL = 6, // Continue refitting until item fits, but don't repair
    CANCEL = 7,     // Stop repeating
    LAST = 8
};

template<>
struct enum_traits<open_tile_result> {
    static constexpr open_tile_result last = open_tile_result::OPEN_TILE_RESULT_LAST;
};
template<>
struct enum_traits<close_tile_result> {
    static constexpr close_tile_result last = close_tile_result::CLOSE_TILE_RESULT_LAST;
};
template<>
struct enum_traits<repair_stage> {
    static constexpr repair_stage last =
        repair_stage::LAST;
};

/**
* Any activity that does operations in one or more zone types.
*/
class zone_activity_actor : public activity_actor
{
    public:
        zone_activity_actor() = default;
        explicit zone_activity_actor( int moves ) : moves( moves ) {}

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &act, Character &you ) override;
        void finish( player_activity &, Character & ) override;

        // INIT: determine types of zones to use, coordinates of those zones
        virtual void stage_init( player_activity &act, Character &you ) = 0;
        // THINK: determine what to DO next
        //if false, abort the current activity turn
        virtual bool stage_think( player_activity &act, Character &you ) = 0;
        // DO: run activity operation
        virtual void stage_do( player_activity &act, Character &you ) = 0;

        void serialize( JsonOut &jsout ) const override;

        std::unique_ptr<activity_actor> clone() const override = 0;

        void update_vehicle_zone_cache();

        // called when a run of DO passes stops making progress, before the stage
        // resets. base does nothing; overriders release what the stage held
        virtual void on_no_progress( Character & ) {}

    protected:
        int moves;
        int num_processed;
        zone_activity_stage stage = UNINIT;
        std::unordered_set<tripoint_abs_ms> coord_set;
        tripoint_abs_ms placement;

        // DO passes in one turn that spent no moves. the caller re-enters
        // do_turn while moves remain, so an unbroken run of these never ends the
        // turn. stamped with its turn so a stale count cannot outlive it
        int zero_move_dispatches = 0; // NOLINT(cata-serialize)
        time_point zero_move_turn = calendar::turn_zero; // NOLINT(cata-serialize)

        // call from stage_do wherever real progress happens: route_to_destination
        // copies the activity, so a clone taken later in the same pass carries
        // the cleared count
        void note_progress() {
            zero_move_dispatches = 0;
        }

        // zero-move dispatches tolerated in one turn. one per source tile is
        // legitimate, so twice that plus a margin
        int zero_move_budget() const {
            return 2 * static_cast<int>( coord_set.size() ) + 8;
        }
};

/*
* General forwarding activity to handle single-tile activities performed in zones.
* This forwarding works in two ways:
* 1) when travelling to a destination zone tile, storing this multi-activity in Character::destination_activity,
*    which is restarted when the player reaches the destination
* 2) when doing the single-tile activity, backlogging a copy of the multi-activity actor in Character::backlog,
*    which is then restarted from the single-tile activity with activity_handlers::resume_for_multi_activities()
* An important point to note is that in no case does multi_zone_activity_actor store state.
*
* TODO: unify zone_activity_actor and multi_zone_activity_actor?
*/
class multi_zone_activity_actor : public activity_actor
{
    public:
        explicit multi_zone_activity_actor( bool check_only = false ) : check_only( check_only ) {}

        void start( player_activity &, Character & ) override {};
        void do_turn( player_activity &act, Character &you ) override;
        void finish( player_activity &, Character & ) override {};
        // for allowing a return value from do_turn
        // @return whether this activity should continue to the next turn
        bool simulate_turn( player_activity &act, Character &you, bool check_only );

        /** Check whether activity can be done immediately if it has requirements */
        requirement_check_result check_requirements( Character &you, activity_reason_info &act_info,
                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc,
                const std::unordered_set<tripoint_abs_ms> &src_set, bool &missing_items_reported,
                bool check_only = false );
        // assigns fetch activity to find provided requirements
        requirement_check_result fetch_requirements( Character &you, requirement_id what_we_need,
                activity_reason_info &act_info, const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc,
                const std::unordered_set<tripoint_abs_ms> &src_set );
        // @return equal types
        bool can_resume_with_internal( const activity_actor &,
                                       const Character & ) const override;

        // BEGIN interface block
        virtual std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you );
        virtual activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) = 0;
        // specific requirements for the activity, used in `check_requirements`
        virtual std::optional<requirement_id> multi_activity_requirements( Character &,
                activity_reason_info &, const tripoint_bub_ms &, const zone_data *zone = nullptr );
        // main activity body, once zone locations and requirements are satisfied
        // @return whether activity was NOT successful
        virtual bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                        const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) = 0;
        std::unique_ptr<activity_actor> clone() const override = 0;
        void serialize( JsonOut &jsout ) const override;
        // END interface block
        bool check_only = false;
};

class multi_mine_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_MINE( "ACT_MULTIPLE_MINE" );
            return ACT_MULTIPLE_MINE;
        }
        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_mine_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_mop_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_MOP( "ACT_MULTIPLE_MOP" );
            return ACT_MULTIPLE_MOP;
        }
        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_mop_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_chop_planks_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_CHOP_PLANKS( "ACT_MULTIPLE_CHOP_PLANKS" );
            return ACT_MULTIPLE_CHOP_PLANKS;
        }
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_chop_planks_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_chop_trees_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_CHOP_TREES( "ACT_MULTIPLE_CHOP_TREES" );
            return ACT_MULTIPLE_CHOP_TREES;
        }
        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_chop_trees_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_vehicle_deconstruct_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_VEHICLE_DECONSTRUCTION( "ACT_VEHICLE_DECONSTRUCTION" );
            return ACT_VEHICLE_DECONSTRUCTION;
        }
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_vehicle_deconstruct_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_vehicle_repair_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_VEHICLE_REPAIR( "ACT_VEHICLE_REPAIR" );
            return ACT_VEHICLE_REPAIR;
        }
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_vehicle_repair_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_fish_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_FISH( "ACT_MULTIPLE_FISH" );
            return ACT_MULTIPLE_FISH;
        }
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_fish_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_farm_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_FARM( "ACT_MULTIPLE_FARM" );
            return ACT_MULTIPLE_FARM;
        }
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        static std::optional<itype_id> query_fertilizer( Character &you );
        static ret_val<void> can_fertilize( Character &you, const tripoint_bub_ms &tile );

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_farm_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_read_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_READ( "ACT_MULTIPLE_READ" );
            return ACT_MULTIPLE_READ;
        }
        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_read_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_study_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_STUDY( "ACT_MULTIPLE_STUDY" );
            return ACT_MULTIPLE_STUDY;
        }
        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_study_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_craft_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_CRAFT( "ACT_MULTIPLE_CRAFT" );
            return ACT_MULTIPLE_CRAFT;
        }
        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_craft_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_disassemble_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_DIS( "ACT_MULTIPLE_DIS" );
            return ACT_MULTIPLE_DIS;
        }
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_disassemble_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_build_construction_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_CONSTRUCTION( "ACT_MULTIPLE_CONSTRUCTION" );
            return ACT_MULTIPLE_CONSTRUCTION;
        }
        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_build_construction_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_butchery_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_BUTCHER( "ACT_MULTIPLE_BUTCHER" );
            return ACT_MULTIPLE_BUTCHER;
        }
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_butchery_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class multi_dissection_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_MULTIPLE_DISSECT( "ACT_MULTIPLE_DISSECT" );
            return ACT_MULTIPLE_DISSECT;
        }
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        std::optional<requirement_id> multi_activity_requirements( Character &you,
                activity_reason_info &act_info, const tripoint_bub_ms &src_loc,
                const zone_data *zone = nullptr ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &src, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<multi_dissection_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

// find and retrieve items for the front multi-activity of the backlog
// NOTE: ACT_FETCH_REQUIRED is not a multi-activity but still uses the framework
class fetch_required_activity_actor : public multi_zone_activity_actor
{
    public:
        using multi_zone_activity_actor::multi_zone_activity_actor;
        explicit fetch_required_activity_actor( requirement_id fetch_requirements,
                                                do_activity_reason act_reason, tripoint_abs_ms fetched_item_destination,
                                                tripoint_abs_ms fetch_for_activity_position ) :
            fetch_requirements( fetch_requirements ), act_reason( act_reason ),
            fetched_item_destination( fetched_item_destination ),
            fetch_for_activity_position( fetch_for_activity_position ) {
        };
        const activity_id &get_type() const override {
            static const activity_id ACT_FETCH_REQUIRED( "ACT_FETCH_REQUIRED" );
            return ACT_FETCH_REQUIRED;
        }

        // from last requirements_map call
        enum class fetch_plan : int { met, fetching, cannot_supply };
        fetch_plan last_plan = fetch_plan::fetching; // NOLINT(cata-serialize)

        void set_npc_fetch_history( Character &you );
        std::vector<std::tuple<tripoint_bub_ms, itype_id, int>> requirements_map( Character &you,
                int distance = MAX_VIEW_DISTANCE );
        // true when this turn's fetch step is over: item moved or task called off
        bool fetch_activity( Character &you, const tripoint_bub_ms &src_loc,
                             const activity_id &activity_to_restore, int distance = MAX_VIEW_DISTANCE );
        // is the front of the activity backlog a multi-activity?
        bool fetch_activity_valid( const Character &you ) const;

        std::unordered_set<tripoint_abs_ms> multi_activity_locations( Character &you ) override;
        activity_reason_info multi_activity_can_do( Character &you,
                const tripoint_bub_ms &src_loc ) override;
        bool multi_activity_do( Character &you, const activity_reason_info &act_info,
                                const tripoint_abs_ms &, const tripoint_bub_ms &src_loc ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<fetch_required_activity_actor>( *this );
        }
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
    private:
        requirement_id fetch_requirements;
        do_activity_reason act_reason = do_activity_reason::UNKNOWN_ACTIVITY;
        // where should this item be placed
        tripoint_abs_ms fetched_item_destination;
        // what zone tile was the fetching multi-activity currently processing?
        tripoint_abs_ms fetch_for_activity_position;
};

class aim_activity_actor : public activity_actor
{
    private:
        std::optional<item> fake_weapon;
        std::vector<tripoint_bub_ms> fin_trajectory;

    public:
        std::string action;
        int aif_duration = 0; // Counts aim-and-fire duration
        bool aiming_at_critter = false; // Whether aiming at critter or a tile
        bool should_unload_RAS = false;
        bool snap_to_target = false;
        /* Item location for RAS weapon reload */
        item_location reload_loc;
        bool shifting_view = false;
        tripoint_rel_ms initial_view_offset;
        /** Target UI requested to abort aiming */
        bool aborted = false;
        /** if true abort if no targets are available when re-entering aiming ui after shooting */
        bool abort_if_no_targets = false;
        /**
         * Target UI requested to abort aiming and reload weapon
         * Implies aborted = true
         */
        bool reload_requested = false;
        /**
         * A friendly creature may enter line of fire during aim-and-shoot,
         * and that generates a warning to proceed/abort. If player decides to
         * proceed, that creature is saved in this vector to prevent the same warning
         * from popping up on the following turn(s).
         */
        std::vector<weak_ptr_fast<Creature>> acceptable_losses; // NOLINT(cata-serialize)

        aim_activity_actor();

        /** Aiming wielded gun */
        static aim_activity_actor use_wielded();

        /** Aiming fake gun provided by a bionic */
        static aim_activity_actor use_bionic( const item &fake_gun );

        /** Aiming fake gun provided by a mutation */
        static aim_activity_actor use_mutation( const item &fake_gun );

        const activity_id &get_type() const override {
            static const activity_id ACT_AIM( "ACT_AIM" );
            return ACT_AIM;
        }

        void start( player_activity &act, Character &who ) override;
        bool check_gun_ability_to_shoot( Character &who, item &it );
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<aim_activity_actor>( *this );
        }
        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }
        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        item_location get_weapon();
        void restore_view() const;
        // Load/unload a RELOAD_AND_SHOOT weapon
        bool load_RAS_weapon();
        void unload_RAS_weapon();
};

class autodrive_activity_actor : public activity_actor
{
    private:
        // The player's vehicle, updated at the very start.
        // Will be updated again if, e.g., the player gets unboarded,
        // to make sure the pointer is still valid; the pointer might be invalid due to summoning despawn.
        vehicle *player_vehicle = nullptr;

        // Update player_vehicle; will set it to nullptr if the player no longer has a vehicle.
        void update_player_vehicle( Character & );

    public:
        autodrive_activity_actor() = default;

        const activity_id &get_type() const override {
            static const activity_id ACT_AUTODRIVE( "ACT_AUTODRIVE" );
            return ACT_AUTODRIVE;
        }

        void start( player_activity &, Character & ) override;
        void do_turn( player_activity &, Character & ) override;
        void canceled( player_activity &, Character & ) override;
        void finish( player_activity &act, Character & ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<autodrive_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

/**
* Currently contains no state data;
* see Character::omt_path and related functions
*/
class autotravel_activity_actor : public activity_actor
{
    public:
        autotravel_activity_actor() = default;

        const activity_id &get_type() const override {
            static const activity_id ACT_TRAVELLING( "ACT_TRAVELLING" );
            return ACT_TRAVELLING;
        }

        void start( player_activity &, Character & ) override {};
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &, Character & ) override {};

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<autotravel_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class bash_activity_actor : public activity_actor
{
    private:
        tripoint_bub_ms target;

    public:
        explicit bash_activity_actor( const tripoint_bub_ms &where ) : target( where ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_BASH( "ACT_BASH" );
            return ACT_BASH;
        };

        void start( player_activity &, Character & ) override {}
        void canceled( player_activity &, Character & ) override {}
        void finish( player_activity &, Character & ) override {}

        void do_turn( player_activity &, Character & ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<bash_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class gunmod_remove_activity_actor : public activity_actor
{
    private:
        int moves_total;
        item_location gun;
        int gunmod_idx;

    public:
        gunmod_remove_activity_actor(
            int moves_total,
            const item_location &gun,
            int gunmod_idx
        ) : moves_total( moves_total ), gun( gun ), gunmod_idx( gunmod_idx ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_GUNMOD_REMOVE( "ACT_GUNMOD_REMOVE" );
            return ACT_GUNMOD_REMOVE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<gunmod_remove_activity_actor>( *this );
        }

        static bool gunmod_unload( Character &who, item &gunmod );
        static void gunmod_remove( Character &who, item_location gun, item &mod );

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class hacksaw_activity_actor : public activity_actor
{
    public:
        explicit hacksaw_activity_actor( const tripoint_bub_ms &target,
                                         const item_location &tool ) : target( target ), tool( tool ) {};
        explicit hacksaw_activity_actor( const tripoint_bub_ms &target, const itype_id &type,
                                         const tripoint_bub_ms &veh_pos ) : target( target ), type( type ), veh_pos( veh_pos ) {};
        const activity_id &get_type() const override {
            static const activity_id ACT_HACKSAW( "ACT_HACKSAW" );
            return ACT_HACKSAW;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &/*act*/, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;
        float exertion_level() const override;
        int get_tool_quality() const;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<hacksaw_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        int moves_left = 0;
        // debugmsg causes a backtrace when fired during cata_test
        bool testing = false;  // NOLINT(cata-serialize)
    private:
        tripoint_bub_ms target;
        item_location tool;
        std::optional<itype_id> type;
        std::optional<tripoint_bub_ms> veh_pos;

        bool can_resume_with_internal( const activity_actor &other,
                                       const Character &/*who*/ ) const override {
            const hacksaw_activity_actor &actor = static_cast<const hacksaw_activity_actor &>
                                                  ( other );
            return actor.target == target;
        }

        void set_resume_values_internal( const activity_actor &other,
                                         const Character &/*who*/ ) override;
};

class hacking_activity_actor : public activity_actor
{
    public:
        explicit hacking_activity_actor( const item_location &tool ): tool( tool ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_HACKING( "ACT_HACKING" );
            return ACT_HACKING;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<hacking_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }
        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        item_location tool;
};

class bookbinder_copy_activity_actor: public activity_actor
{
    private:
        item_location book_binder;
        recipe_id rec_id;
        int pages = 0;

    public:

        bookbinder_copy_activity_actor() = default;
        bookbinder_copy_activity_actor(
            const item_location &book_binder,
            const recipe_id &rec_id
        ) : book_binder( book_binder ), rec_id( rec_id ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_BINDER_COPY_RECIPE( "ACT_BINDER_COPY_RECIPE" );
            return ACT_BINDER_COPY_RECIPE;
        }

        bool can_resume_with_internal( const activity_actor &other, const Character & ) const override {
            const bookbinder_copy_activity_actor &act = static_cast<const bookbinder_copy_activity_actor &>
                    ( other );
            return rec_id == act.rec_id && book_binder == act.book_binder;
        }

        static int pages_for_recipe( const recipe &r ) {
            return 1 + r.difficulty / 2;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character &p ) override;
        void finish( player_activity &act, Character &p ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<bookbinder_copy_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class hotwire_car_activity_actor : public activity_actor
{
    private:
        int moves_total;

        /**
         * Position of first vehicle part; used to identify the vehicle
         * TODO: find something more reliable (to cover cases when vehicle is moved/damaged)
         */
        tripoint_abs_ms target;

        bool can_resume_with_internal( const activity_actor &other, const Character & ) const override {
            const hotwire_car_activity_actor &a = static_cast<const hotwire_car_activity_actor &>( other );
            return target == a.target && moves_total == a.moves_total;
        }

    public:
        hotwire_car_activity_actor( int moves_total,
                                    const tripoint_abs_ms &target ): moves_total( moves_total ),
            target( target ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_HOTWIRE_CAR( "ACT_HOTWIRE_CAR" );
            return ACT_HOTWIRE_CAR;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<hotwire_car_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class glide_activity_actor : public activity_actor
{
    private:
        int jump_direction;
        int glide_distance;
        int moved_tiles = 0;
        int moves_total = to_moves<int>( 1_seconds );
        explicit glide_activity_actor() = default;

    public:
        explicit glide_activity_actor( Character *you, int jump_direction, int glide_distance );

        const activity_id &get_type() const override {
            static const activity_id ACT_GLIDE( "ACT_GLIDE" );
            return ACT_GLIDE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &you ) override;
        void finish( player_activity &act, Character &you ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<glide_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

// Creature::longpull(), but with a waiting period
class pull_creature_activity_actor : public activity_actor
{
    private:
        time_duration initial_moves; // NOLINT(cata-serialize)
        trait_id mutation_pulling;
        explicit pull_creature_activity_actor() = default;

    public:
        explicit pull_creature_activity_actor( time_duration initial_moves, trait_id mutation_pulling )
            : initial_moves( initial_moves ), mutation_pulling( mutation_pulling ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_PULL_CREATURE( "ACT_PULL_CREATURE" );
            return ACT_PULL_CREATURE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<pull_creature_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class bikerack_racking_activity_actor : public activity_actor
{
    private:
        int moves_total = to_moves<int>( 5_minutes );
        tripoint_bub_ms parent_vehicle_pos;
        tripoint_bub_ms racked_vehicle_pos;
        std::vector<int> racks;

        explicit bikerack_racking_activity_actor() = default;
    public:
        explicit bikerack_racking_activity_actor( const vehicle &parent_vehicle,
                const vehicle &racked_vehicle, const std::vector<int> &racks );

        const activity_id &get_type() const override {
            static const activity_id ACT_BIKERACK_RACKING( "ACT_BIKERACK_RACKING" );
            return ACT_BIKERACK_RACKING;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character & ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<bikerack_racking_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class bikerack_unracking_activity_actor : public activity_actor
{
    private:
        int moves_total = to_moves<int>( 5_minutes );
        tripoint_bub_ms parent_vehicle_pos;
        std::vector<int> parts;
        std::vector<int> racks;

        explicit bikerack_unracking_activity_actor() = default;
    public:
        explicit bikerack_unracking_activity_actor( const vehicle &parent_vehicle,
                const std::vector<int> &parts, const std::vector<int> &racks );

        const activity_id &get_type() const override {
            static const activity_id ACT_BIKERACK_UNRACKING( "ACT_BIKERACK_UNRACKING" );
            return ACT_BIKERACK_UNRACKING;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character & ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<bikerack_unracking_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

// the act of (un)installing a CBM into a subject through surgery (operation)
// TODO: split into two separate actors for uninstall/install?
class bionic_operation_activity_actor : public activity_actor
{
    public:
        const activity_id &get_type() const override {
            static const activity_id ACT_OPERATION( "ACT_OPERATION" );
            return ACT_OPERATION;
        }
        //install
        bionic_operation_activity_actor( bool installing, int operation_success, bool operation_autodoc,
                                         int operation_skill, int operation_difficulty, bionic_id installed_bionic,
                                         bionic_uid uninstalled_bionic, const std::string &installer_name = std::string() ) :
            installing( installing ), operation_success( operation_success ),
            operation_autodoc( operation_autodoc ), operation_skill( operation_skill ),
            operation_difficulty( operation_difficulty ), installed_bionic( installed_bionic ),
            uninstalled_bionic( uninstalled_bionic ), installer_name( installer_name ) {};

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<bionic_operation_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        explicit bionic_operation_activity_actor() = default;

        bool installing;
        // see Character::bionics_uninstall_failure
        int operation_success;
        bool operation_autodoc;
        int operation_skill;
        int operation_difficulty;
        bionic_id installed_bionic;
        bionic_uid uninstalled_bionic;
        std::string installer_name;
};

class read_activity_actor : public activity_actor
{
    public:
        enum class book_type : int { normal, martial_art };

        read_activity_actor() = default;

        explicit read_activity_actor(
            time_duration read_time, item_location &book, item_location &ereader,
            bool continuous = false, int learner_id = -1 )
            : moves_total( to_moves<int>( read_time ) ), book( book ), ereader( ereader ),
              continuous( continuous ), learner_id( learner_id ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_READ( "ACT_READ" );
            return ACT_READ;
        }

        static void read_book( Character &learner, const cata::value_ptr<islot_book> &islotbook,
                               SkillLevel &skill_level, double penalty );

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::string get_progress_message( const player_activity & ) const override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<read_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves_total;
        item_location book;
        std::optional<book_type> bktype; // NOLINT(cata-serialize)

        // Using an electronic book reader
        item_location ereader;
        bool using_ereader = false;

        // Read until the learner with this ID gets a level
        bool continuous = false;
        int learner_id = -1;

        // Will return true if activity must be set to null
        bool player_read( avatar &you );
        bool player_readma( avatar &you );  // Martial arts book
        bool npc_read( npc &learner );

        bool can_resume_with_internal( const activity_actor &other,
                                       const Character & ) const override;
};

class study_spell_activity_actor : public activity_actor
{
    public:
        //learn
        explicit study_spell_activity_actor( spell_id selected_spell ) :
            selected_spell( selected_spell ), learning( true )
        {};
        //study for duration
        explicit study_spell_activity_actor(
            spell_id selected_spell, time_duration initial_moves ) :
            selected_spell( selected_spell ), initial_moves( initial_moves ), learning( false )
        {};
        //study until next level
        explicit study_spell_activity_actor(
            spell_id selected_spell, int next_spell_level ) :
            selected_spell( selected_spell ), learning( false ), next_spell_level( next_spell_level ),
            until_level_gained( true )
        {};

        const activity_id &get_type() const override {
            static const activity_id ACT_STUDY_SPELL( "ACT_STUDY_SPELL" );
            return ACT_STUDY_SPELL;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<study_spell_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        study_spell_activity_actor() = default;
        spell_id selected_spell;
        time_duration initial_moves;
        // false = learn, true = study
        bool learning;

        int next_spell_level = 0;
        bool until_level_gained = false;
        int xp_gained = 0;
        bool cancelled = false;
};

class spellcasting_activity_actor : public activity_actor
{
    public:
        explicit spellcasting_activity_actor( time_duration initial_moves, spell_id spell_selected,
                                              std::optional<tripoint_abs_ms> spell_target = std::nullopt,
                                              std::optional<int> fake_spell_level = std::nullopt,
                                              bool always_succeeds = false, bool mana_cost_override = false,
                                              const item_location &spell_item_casting = item_location::nowhere ) :
            initial_moves( initial_moves ), spell_selected( spell_selected ), spell_target( spell_target ),
            fake_spell_level( fake_spell_level ), always_succeeds( always_succeeds ),
            mana_cost_override( mana_cost_override ), spell_item_casting( spell_item_casting )
        {};

        const activity_id &get_type() const override {
            static const activity_id ACT_SPELLCASTING( "ACT_SPELLCASTING" );
            return ACT_SPELLCASTING;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::string get_progress_message( const player_activity & ) const override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<spellcasting_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        spellcasting_activity_actor() = default;
        time_duration initial_moves;
        spell_id spell_selected;
        // if not provided, spell prompts to select target
        std::optional<tripoint_abs_ms> spell_target;
        // if provided, constructs a standalone `spell_selected` with this given level
        // for items/bionics
        std::optional<int> fake_spell_level;
        bool always_succeeds; // if true, the spell never fails
        bool mana_cost_override; // if true, spell does not consume mana
        // for handling cleanup of item passed from cast_spell_actor::use()
        item_location spell_item_casting;
};

class move_items_activity_actor : public activity_actor
{
    private:
        std::vector<item_location> target_items;
        std::vector<int> quantities;
        bool to_vehicle;
        tripoint_rel_ms relative_destination;
        bool hauling_mode;

    public:
        move_items_activity_actor( std::vector<item_location> target_items, std::vector<int> quantities,
                                   bool to_vehicle, tripoint_rel_ms relative_destination, bool hauling_mode = false ) :
            target_items( std::move( target_items ) ), quantities( std::move( quantities ) ),
            to_vehicle( to_vehicle ),
            relative_destination( relative_destination ),
            hauling_mode( hauling_mode ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_MOVE_ITEMS( "ACT_MOVE_ITEMS" );
            return ACT_MOVE_ITEMS;
        }

        void start( player_activity &, Character & ) override {}
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &, Character & ) override {}

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<move_items_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class pickup_activity_actor : public activity_actor
{
    private:
        /** Target items and the quantities thereof */
        std::vector<item_location> target_items;
        std::vector<int> quantities;
        Pickup::pick_info info;

        /**
         * Position of the character when the activity is started. This is
         * stored so that we can cancel the activity if the player moves
         * (e.g. if the player is in a moving vehicle). This should be null
         * if not grabbing from the ground.
         */
        std::optional<tripoint_bub_ms> starting_pos;

    public:
        pickup_activity_actor( const std::vector<item_location> &target_items,
                               const std::vector<int> &quantities,
                               const std::optional<tripoint_bub_ms> &starting_pos,
                               bool autopickup ) : target_items( target_items ),
            quantities( quantities ), starting_pos( starting_pos ), stash_successful( true ),
            autopickup( autopickup ) {
            info = Pickup::pick_info();
        }
        pickup_activity_actor( const std::vector<item_location> &target_items,
                               const std::vector<int> &quantities,
                               const std::optional<tripoint_bub_ms> &starting_pos,
                               bool autopickup, Pickup::pick_info &info ) : target_items( target_items ),
            quantities( quantities ), info( info ), starting_pos( starting_pos ), stash_successful( true ),
            autopickup( autopickup ) {}

        /**
          * Used to check at the end of a pickup activity if the character was able
          * to stash everything. If not, a message is displayed to clarify.
          */
        bool stash_successful;
        bool autopickup;

        const activity_id &get_type() const override {
            static const activity_id ACT_PICKUP( "ACT_PICKUP" );
            return ACT_PICKUP;
        }

        void start( player_activity &, Character & ) override {}
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &, Character & ) override {}

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<pickup_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }

        bool do_drop_invalid_inventory() const override {
            return false;
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class boltcutting_activity_actor : public activity_actor
{
    public:
        explicit boltcutting_activity_actor( const tripoint_bub_ms &target,
                                             const item_location &tool ) : target( target ), tool( tool ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_BOLTCUTTING( "ACT_BOLTCUTTING" );
            return ACT_BOLTCUTTING;
        }

        void start( player_activity &act, Character &/*who*/ ) override;
        void do_turn( player_activity &/*act*/, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<boltcutting_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        // debugmsg causes a backtrace when fired during cata_test
        bool testing = false; // NOLINT(cata-serialize)

    private:
        tripoint_bub_ms target;
        item_location tool;

        bool can_resume_with_internal( const activity_actor &other,
                                       const Character &/*who*/ ) const override {
            const boltcutting_activity_actor &actor = static_cast<const boltcutting_activity_actor &>
                    ( other );
            return actor.target == target && actor.tool == tool;
        }
};

class lockpick_activity_actor : public activity_actor
{
    private:
        int moves_total;
        std::optional<item_location> lockpick;
        std::optional<item> fake_lockpick;
        tripoint_abs_ms target;

        lockpick_activity_actor(
            int moves_total,
            const std::optional<item_location> &lockpick,
            const std::optional<item> &fake_lockpick,
            const tripoint_abs_ms &target
        ) : moves_total( moves_total ), lockpick( lockpick ), fake_lockpick( fake_lockpick ),
            target( target ) {}

    public:
        /** Use regular lockpick. */
        static lockpick_activity_actor use_item(
            const item_location &lockpick,
            const tripoint_abs_ms &target,
            const Character &who
        );

        /** Use bionic lockpick. */
        static lockpick_activity_actor use_bionic(
            const tripoint_abs_ms &target
        );

        static int lockpicking_moves( const item_location &lockpick, const Character &who );

        const activity_id &get_type() const override {
            static const activity_id ACT_LOCKPICK( "ACT_LOCKPICK" );
            return ACT_LOCKPICK;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        static std::optional<tripoint_bub_ms> select_location( avatar &you );

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<lockpick_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class ebooksave_activity_actor : public activity_actor
{
    public:
        explicit ebooksave_activity_actor( const std::vector<item_location> &books,
                                           const item_location &ereader ) :
            books( books ), ereader( ereader ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_EBOOKSAVE( "ACT_EBOOKSAVE" );
            return ACT_EBOOKSAVE;
        }

        static int total_pages( const std::vector<item_location> &books );
        static time_duration required_time( const std::vector<item_location> &books );
        static int required_charges( const std::vector<item_location> &books,
                                     const item_location &ereader );

        void start( player_activity &act, Character &/*who*/ ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<ebooksave_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        /**
         * All remaining books left to scan.
         * After a book is fully scanned to ereader, this list is modified so that the scanned book is removed from here.
        */
        std::vector<item_location> books;
        item_location ereader;
        /** How many books this activity has scanned to ereader so far. */
        int handled_books = 0;
        /** How much time is left on this book until it is fully scanned and we can move on to the next book. */
        int turns_left_on_current_book = 0;

        static constexpr time_duration time_per_page = 5_seconds;
        // Every 120 pages requires one charge of the ereader (equivalent of 1500 mWh, so roughly 6 charges per hour )
        static constexpr int pages_per_charge = 120;

        void start_scanning_next_book( player_activity &act );
        void completed_scanning_current_book( player_activity &act, Character &who );
};

/**
Handles any e-file processing on an e-device
*/

enum efile_action : int {
    EF_BROWSE,
    EF_READ,
    EF_MOVE_FROM_THIS,
    EF_MOVE_ONTO_THIS,
    EF_COPY_FROM_THIS,
    EF_COPY_ONTO_THIS,
    EF_WIPE,
    EF_INVALID,
    EF_ACTION_COUNT
};
template<>
struct enum_traits<efile_action> {
    static constexpr efile_action last = efile_action::EF_ACTION_COUNT;
};
enum efile_combo : int {
    COMBO_MOVE_ONTO_BROWSE,
    COMBO_NONE,
    EFILE_COMBO_COUNT
};
template<>
struct enum_traits<efile_combo> {
    static constexpr efile_combo last = efile_combo::EFILE_COMBO_COUNT;
};

namespace io
{
template<>
std::string enum_to_string<efile_action>( efile_action data );

template<>
std::string enum_to_string<efile_combo>( efile_combo data );

template<>
std::string enum_to_string<open_tile_result>( open_tile_result data );

template<>
std::string enum_to_string<close_tile_result>( close_tile_result data );
} // namespace io

/**
Holds an e-file transfer's devices
*/
struct efile_transfer {
    //the e-device initiating the action -- always usable
    const item_location &used_edevice;
    //the e-device receiving the action -- optionally usable
    const item_location &target_edevice;

    efile_transfer( const item_location &used_edevice, const item_location &target_edevice ) :
        used_edevice( used_edevice ),
        target_edevice( target_edevice ) {};
};

/**
* This activity handles electronic file browsing/transferring for electronic devices.
* On a per-turn basis:
* e-devices are "booted" until success or failure.
* for each e-device, e-files are processed until success or failure.
* See related functions: iuse::efiledevice, game_menus::inv::edevice_select/efile_select
*/
class efile_activity_actor : public activity_actor
{
    public:
        explicit efile_activity_actor() = default;
        /**
        * @param action_type - which sub-activity to do
        * @param combo_type - which sub-activity to do immediately after action_type
        * @param used_edevice - the edevice used from iuse::efiledevice
        * @param target_edevices - all e-devices to perform e-file operation with
        * @param selected_efiles - if provided, action only uses the given files
        */
        explicit efile_activity_actor(
            const item_location &used_edevice,
            const std::vector<item_location> &target_edevices,
            const std::vector<item_location> &selected_efiles,
            efile_action action_type,
            efile_combo combo_type
        ) : used_edevice( used_edevice ),
            target_edevices( target_edevices ), selected_efiles( selected_efiles ),
            action_type( action_type ), combo_type( combo_type ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_E_FILE( "ACT_E_FILE" );
            return ACT_E_FILE;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<efile_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        //TODO: base all of these constants on actual statistics?
        /** Abstract flat time to look at a file's filename and extension,
        determine whether it's junk or not, and open it to verify its contents */
        static constexpr time_duration time_per_browsed_efile = 15_seconds;
        /** One charge consumed per 4 minutes*/
        static constexpr time_duration charge_per_transfer_time = 4_minutes;
        /** One charge consumed per 32 files (8 minutes) */
        static constexpr time_duration charge_per_browse_time = time_per_browsed_efile * 32;
        /** Time required to boot an e-device */
        static constexpr time_duration device_bootup_time = 10_seconds;
        /** Generic local file transfer speed */
        static constexpr units::ememory local_etransfer_rate = 200_MB;

        /** Converts `efile_action` enum to human-readable string
        * @param extended - for move/copy actions, e.g. "move files onto" */
        static std::string efile_action_name( efile_action action_type, bool past_tense = false,
                                              bool extended = false );
        /** Returns if the action automatically excludes the used e-device with its target e-devices */
        static bool efile_action_exclude_used( efile_action action_type );
        /** Returns if the action is moving files from an e-device */
        static bool efile_action_is_from( efile_action action_type );
        /** Returns if we can skip transfering this file because a copy of it already exists */
        static bool efile_skip_copy( const efile_transfer &transfer, const item &efile );
        /** Returns time needed to process the given file with the given transfer */
        static time_duration efile_processing_time( const item_location &efile,
                const efile_transfer &transfer,
                efile_action action_type, Character &who, bool computer_low_skill );
        /** Returns time needed to process all given e-devices with the given transfer */
        static time_duration total_processing_time( const item_location &used_edevice,
                const std::vector<item_location> &currently_processed_edevices,
                const std::vector<item_location> &selected_efiles,
                efile_action action_type, Character &who, bool computer_low_skill );
        /** Returns the effective electronic transfer rate with `external_transfer_rate` factored in */
        static units::ememory current_etransfer_rate( Character &who, const efile_transfer &transfer,
                const item_location &efile );
        /** Returns all e-files on this device that are in the filter_files list,
        * and removes matching efiles from filter_files list
        * @param filter_files list of e-files to use, usually selected_files */
        static std::vector<item_location> filter_edevice_efiles( const item_location &edevice,
                std::vector<item_location> &filter_files );
        /** Returns the most optimal estorage (if needed) for improving transfer speed given the two edevices provided */
        static item_location find_external_transfer_estorage( Character &p,
                const item_location &efile, const item_location &ed1, const item_location &ed2 );
        /** Returns whether the given edevice can process files (expand later if needed) */
        static bool edevice_has_use( const item *edevice );
        enum edevice_compatible {
            ECOMPAT_NONE,
            ECOMPAT_SLOW,
            ECOMPAT_FAST
        };
        /** Returns the given edevices' compatibility type based on their itypes and e_port_banned */
        static edevice_compatible edevices_compatible( const item_location &ed1, const item_location &ed2 );
        static edevice_compatible edevices_compatible( const item &ed1, const item &ed2 );
    private:
        item_location used_edevice;
        std::vector<item_location> target_edevices;
        /** Held for combo activity */
        std::vector<item_location> target_edevices_copy;
        /** e-files that have yet to be processed, across all devices */
        std::vector<item_location> selected_efiles;
        efile_action action_type = EF_INVALID;
        efile_combo combo_type = COMBO_NONE;
        /** e-files currently processed on current e-device */
        std::vector<item_location> currently_processed_efiles;
        /** How many e-devices this activity started with. */
        int target_edevices_count = 0;
        /** How many e-devices this activity has successfully processed so far. */
        int processed_edevices = 0;
        /** How many e-devices this activity has failed to process so far. */
        int failed_edevices = 0;
        /** How many e-files this activity has successfully processed so far. */
        int processed_efiles = 0;
        /** How many e-files this activity has failed to process so far. */
        int failed_efiles = 0;
        /** Have we started processing e-devices? */
        bool started_processing = false;
        /** Have we finished processing e-devices? */
        bool done_processing = false;
        /** Have we finished booting the current e-device? */
        bool next_edevice_booted = false;
        /** actor computer skill < 1 */
        bool computer_low_skill = false;
        /** How many turns left on this e-device until it is fully proccessed.
        If empty, no e-device is currently being processed */
        std::optional<int> turns_left_on_current_edevice;
        /** How many turns left on this file until it is fully proccessed. */
        int turns_left_on_current_efile = 0;

        void start_processing_next_edevice();
        void start_processing_next_efile( player_activity &/*act*/, Character &who );
        void failed_processing_current_edevice();
        void completed_processing_current_edevice();
        void failed_processing_current_efile( player_activity &act, Character &who );
        /** Action upon completing processing an e-file (depends on action_type) */
        void completed_processing_current_efile( player_activity &/*act*/, Character &who );

        item_location &get_currently_processed_edevice();
        item_location &get_currently_processed_efile();
        bool processed_edevices_remain() const;
        bool processed_efiles_remain() const;

        /** Segway to the next player activity for a combo type */
        void combo_next_activity( Character &who );
        time_duration charge_time( efile_action action_type );
};

enum atm_options : int {
    cancel,
    // these have no do_turn, only finish
    purchase_card,
    deposit_money,
    withdraw_money,
    // these have do_turn
    exchange_cash,
    transfer_all_money
};

// all items for ATMs are automatically obtained through the inventory cache
class atm_activity_actor : public activity_actor
{
    public:
        explicit atm_activity_actor( atm_options option_selected, int cash_amount = 0 ) :
            option_selected( option_selected ), cash_amount( cash_amount ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_ATM( "ACT_ATM" );
            return ACT_ATM;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<atm_activity_actor>( *this );
        }
        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        atm_activity_actor() = default;
        atm_options option_selected;
        // for deposit/withdrawal only
        int cash_amount;
};

class fish_activity_actor : public activity_actor
{
    public:
        fish_activity_actor() = default;
        fish_activity_actor( const item_location &fishing_rod,
                             const std::unordered_set<tripoint_abs_ms> &fishing_zone,
                             time_duration fishing_duration ) :
            fishing_rod( fishing_rod ), fishing_zone( fishing_zone ), fishing_duration( fishing_duration ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_FISH( "ACT_FISH" );
            return ACT_FISH;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<fish_activity_actor>( *this );
        }
        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        item_location fishing_rod;
        std::unordered_set<tripoint_abs_ms> fishing_zone;
        time_duration fishing_duration;
};

class target_practice_activity_actor : public activity_actor
{
    public:
        target_practice_activity_actor() = default;

        const activity_id &get_type() const override {
            static const activity_id ACT_TARGET_PRACTICE( "ACT_TARGET_PRACTICE" );
            return ACT_TARGET_PRACTICE;
        }

        // return false if fails
        bool check_character( Character &who );
        // return false if fails
        bool get_gun( Character &who );
        // return false if fails
        bool check_character_and_gun( Character &who );
        // return false if fails
        bool get_round_qty();
        // return false if fails
        bool get_trajectory( Character &who );

        bool check_target_valid( Character &who );

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &act, Character &who ) override;
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<target_practice_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override;

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        item_location gun_loc;
        tripoint_abs_ms target_position;
        int rounds_planned = -1;
        int rounds_fired = 0;
        int delay_between_shots = 0;
        character_id coach_id;
        bool is_spinner_target = false;

        bool check_weapon_valid( Character &who );
        // todo: when activity within activity will be possible, switch to reload_activity_actor
        bool attempt_reload( Character &who );
        void fire_shot( Character &who, player_activity &act );
        void show_flavor_message( Character &who, float effective_skill ) const;
        npc *find_coach( Character &who, const skill_id &weapon_skill );
        void apply_coaching( Character &who, const skill_id &weapon_skill );
        void apply_skill_modifiers( Character &who, const skill_id &weapon_skill,
                                    float effective_skill ) const;
};

class migration_cancel_activity_actor : public activity_actor
{
    public:
        migration_cancel_activity_actor() = default;
        explicit migration_cancel_activity_actor( activity_id migrated_id ) : migrated_id( migrated_id ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_MIGRATION_CANCEL( "ACT_MIGRATION_CANCEL" );
            return ACT_MIGRATION_CANCEL;
        }

        void start( player_activity &, Character & ) override {}
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &, Character & ) override {}

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<migration_cancel_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }

        // some migrated activities need to revert behavior
        // e.g. effects set by an activity
        void revert( player_activity &, Character &who );

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        activity_id migrated_id = activity_id::NULL_ID();
};

class mine_activity_actor : public activity_actor
{
    public:
        mine_activity_actor() = default;
        mine_activity_actor( const item_location &mining_tool,
                             const tripoint_abs_ms &mined_location, time_duration mining_duration ) :
            mining_tool( mining_tool ), mined_location( mined_location ), mining_duration( mining_duration ) {};

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override = 0;
        void finish( player_activity &act, Character &who ) override;

        //TODO: This is only for pickaxes and shouldn't be handled so specifically here
        virtual void mining_strain( Character & ) {};

        std::unique_ptr<activity_actor> clone() const override = 0;
        void serialize( JsonOut &jsout ) const override;
        // extending classes must implement static deserialize
        JsonObject deserialize_base( JsonValue &jsin );

    protected:
        item_location mining_tool;
        tripoint_abs_ms mined_location;
        time_duration mining_duration;
};

class pickaxe_activity_actor : public mine_activity_actor
{
    public:
        using mine_activity_actor::mine_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_PICKAXE( "ACT_PICKAXE" );
            return ACT_PICKAXE;
        }
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<pickaxe_activity_actor>( *this );
        }
        void mining_strain( Character &who ) override;
        void do_turn( player_activity &, Character & ) override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class jackhammer_activity_actor : public mine_activity_actor
{
    public:
        using mine_activity_actor::mine_activity_actor;
        const activity_id &get_type() const override {
            static const activity_id ACT_JACKHAMMER( "ACT_JACKHAMMER" );
            return ACT_JACKHAMMER;
        }
        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<jackhammer_activity_actor>( *this );
        }
        void do_turn( player_activity &, Character & ) override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class open_gate_activity_actor : public activity_actor
{
    private:
        int moves_total;
        tripoint_bub_ms placement;

        /**
         * @pre @p other is a open_gate_activity_actor
         */
        bool can_resume_with_internal( const activity_actor &other, const Character & ) const override {
            const open_gate_activity_actor &og_actor = static_cast<const open_gate_activity_actor &>( other );
            return placement == og_actor.placement;
        }

    public:
        open_gate_activity_actor( int gate_moves, const tripoint_bub_ms &gate_placement ) :
            moves_total( gate_moves ), placement( gate_placement ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_OPEN_GATE( "ACT_OPEN_GATE" );
            return ACT_OPEN_GATE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character & ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<open_gate_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

// open a terrain, furniture, or vehicle tile if possible
class open_tile_activity_actor : public activity_actor
{
    public:
        open_tile_activity_actor() = default;
        explicit open_tile_activity_actor( std::optional<tripoint_bub_ms> tile_location ) : tile_location(
                tile_location ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_OPEN_TILE( "ACT_OPEN_TILE" );
            return ACT_OPEN_TILE;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<open_tile_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        std::optional<tripoint_bub_ms> tile_location;
        open_tile_result open_success;
        int opened_vehicle_part = -1;
};

// close a terrain, furniture, or vehicle tile if possible
class close_tile_activity_actor : public activity_actor
{
    public:
        close_tile_activity_actor() = default;
        explicit close_tile_activity_actor( tripoint_bub_ms tile_location ) : tile_location(
                tile_location ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_CLOSE_TILE( "ACT_CLOSE_TILE" );
            return ACT_CLOSE_TILE;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<close_tile_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        tripoint_bub_ms tile_location;
        close_tile_result close_success;
        int closed_vehicle_part = -1;
};

class consume_activity_actor : public activity_actor
{
    private:
        liquid_wrapper consume_location; // NOLINT(cata-serialize)
        item consume_item;
        bool was_canceled = false;
        // whether to show the consume menu after this activity finishes
        bool reprompt_consume_menu = false;

        /**
         * @pre @p other is a consume_activity_actor
         */
        bool can_resume_with_internal( const activity_actor &other, const Character & ) const override {
            const consume_activity_actor &c_actor = static_cast<const consume_activity_actor &>( other );
            return consume_location.standard_item == c_actor.consume_location.standard_item &&
                   was_canceled == c_actor.was_canceled && &consume_item == &c_actor.consume_item;
        }
    public:
        explicit consume_activity_actor( const item_location &consume_location,
                                         bool reprompt_consume_menu = false ) :
            consume_location( consume_location ), reprompt_consume_menu( reprompt_consume_menu ) {}

        explicit consume_activity_actor( const item &consume_item, bool reprompt_consume_menu = false ) :
            consume_item( consume_item ), reprompt_consume_menu( reprompt_consume_menu ) {}

        //explicitly copies the item from the liquid_wrapper but decrements the wrapper item's charges
        explicit consume_activity_actor( const liquid_wrapper &consume_location,
                                         bool reprompt_consume_menu = false ) :
            consume_location( consume_location ), reprompt_consume_menu( reprompt_consume_menu ) {
        }

        const item_location &location() const {
            return consume_location.standard_item;
        }
        // false once food is gone, taken or not found by a load
        bool has_food() const {
            return consume_location || !consume_item.is_null();
        }

        const activity_id &get_type() const override {
            static const activity_id ACT_CONSUME( "ACT_CONSUME" );
            return ACT_CONSUME;
        }

        void start( player_activity &act, Character &guy ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character & ) override;
        void canceled( player_activity &, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<consume_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

// meal from a camp's larder, eaten over its consume time; portion leaves the larder only when
// the meal ends, so an interrupted meal takes nothing
class camp_meal_activity_actor : public activity_actor
{
    private:
        tripoint_abs_omt camp;
        int kcal = 0;

    public:
        camp_meal_activity_actor( const tripoint_abs_omt &camp, int kcal ) : camp( camp ), kcal( kcal ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_CAMP_MEAL( "ACT_CAMP_MEAL" );
            return ACT_CAMP_MEAL;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<camp_meal_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class try_sleep_activity_actor : public activity_actor
{
    private:
        bool disable_query = false;
        time_duration duration;

    public:
        /*
         * @param dur Total duration, from when the character starts
         * trying to fall asleep toexplicit explicit when they're supposed to wake up
         */
        explicit try_sleep_activity_actor( const time_duration &dur ) : duration( dur ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_TRY_SLEEP( "ACT_TRY_SLEEP" );
            return ACT_TRY_SLEEP;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &, Character &who ) override;

        void query_keep_trying( player_activity &act, Character &who );

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<try_sleep_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class safecracking_activity_actor : public activity_actor
{
    public:
        explicit safecracking_activity_actor( const tripoint_bub_ms &safe ) : safe( safe ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_CRACKING( "ACT_CRACKING" );
            return ACT_CRACKING;
        }

        static time_duration safecracking_time( const Character &who );

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<safecracking_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        tripoint_bub_ms safe;
        int exp_step = 0;

        bool can_resume_with_internal( const activity_actor &other,
                                       const Character &/*who*/ ) const override {
            const safecracking_activity_actor &actor = static_cast<const safecracking_activity_actor &>
                    ( other );
            return actor.safe == safe;
        }
};

// for unloading items from the inventory
class unload_activity_actor : public activity_actor
{
    private:
        int moves_total;
        item_location target;
    public:
        unload_activity_actor( int moves_total, const item_location &target ) :
            moves_total( moves_total ), target( target ) {}
        const activity_id &get_type() const override {
            static const activity_id ACT_UNLOAD( "ACT_UNLOAD" );
            return ACT_UNLOAD;
        }

        bool can_resume_with_internal( const activity_actor &other, const Character & ) const override {
            const unload_activity_actor &act = static_cast<const unload_activity_actor &>( other );
            return target == act.target;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        /** Unloads the magazine instantly. Can be called without an activity. May destroy the item. */
        static void unload( Character &who, item_location &target );

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<unload_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

/**
* moving a liquid from a source to a destination
* see handle_liquid.cpp
* TODO: this activity is effectively unused; once we have better activity queueing,
* it needs to handle liquids on a per-turn basis instead of instantaneously;
* construct an actor and call actor.handle_liquid() directly
*/
class fill_liquid_activity_actor : public activity_actor
{
    private:
        fill_liquid_activity_actor() = default;
        liquid_wrapper source;
        liquid_dest_opt destination;
        int dest_container_search_radius;

    public:
        explicit fill_liquid_activity_actor( const liquid_wrapper &source,
                                             const liquid_dest_opt &destination, int dest_container_search_radius = 0 ) :
            source( source ), destination( destination ),
            dest_container_search_radius( dest_container_search_radius ) {
        };
        const activity_id &get_type() const override {
            static const activity_id ACT_FILL_LIQUID( "ACT_FILL_LIQUID" );
            return ACT_FILL_LIQUID;
        }

        void start( player_activity &, Character & ) override {};
        void do_turn( player_activity &, Character &who ) override;
        void handle_liquid( Character &who );
        void finish( player_activity &, Character & ) override {};
        void finish();

        void reprompt();

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<fill_liquid_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class craft_activity_actor : public activity_actor
{
    public:
        enum class mode : uint8_t { active, waiting };
    private:
        craft_activity_actor() = default;

        item_location craft_item;
        bool is_long;
        mode mode_ = mode::active;

        float activity_override = NO_EXERCISE;
        std::optional<requirement_data> cached_continuation_requirements; // NOLINT(cata-serialize)
        float cached_crafting_speed; // NOLINT(cata-serialize)
        int cached_assistants; // NOLINT(cata-serialize)
        crafting_cost_context cached_cost_ctx; // NOLINT(cata-serialize)
        bool cost_ctx_ready = false; // NOLINT(cata-serialize)
        double cached_base_total_moves; // NOLINT(cata-serialize)
        double cached_cur_total_moves; // NOLINT(cata-serialize)
        float cached_workbench_multiplier; // NOLINT(cata-serialize)
        bool use_cached_workbench_multiplier; // NOLINT(cata-serialize)
        bool check_if_craft_okay( item_location &craft_item, Character &crafter );

        // Legacy migration: older saves have step recipes with item_counter but no
        // current_step/step_progress. Derive step state once, before any work or
        // exertion computation. Guard ensures this runs at most once.
        void migrate_craft_step( Character &crafter );
        // Mode is derived from craft state every turn so wakeup handlers that
        // advance current_step do not need to reach into the live actor.
        mode derive_mode() const;
        // returns whether we abort do_turn early
        bool unattended_craft_step( player_activity &act, Character &crafter );
    public:
        craft_activity_actor( item_location &it, bool is_long );

        const activity_id &get_type() const override {
            static const activity_id ACT_CRAFT( "ACT_CRAFT" );
            static const activity_id ACT_CRAFT_WAIT( "ACT_CRAFT_WAIT" );
            return mode_ == mode::waiting ? ACT_CRAFT_WAIT : ACT_CRAFT;
        }

        void start( player_activity &act, Character &crafter ) override;
        void do_turn( player_activity &act, Character &crafter ) override;
        void finish( player_activity &act, Character &crafter ) override;
        void canceled( player_activity &/*act*/, Character &/*who*/ ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<craft_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override;

        float exertion_level() const override;

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class workout_activity_actor : public activity_actor
{
    private:
        bool disable_query = false; // disables query, continue as long as possible
        bool rest_mode = false; // work or rest during training session
        time_duration duration;
        tripoint_bub_ms location;
        time_point stop_time; // can resume if time apart is not above
        activity_id act_id = activity_id( "ACT_WORKOUT_LIGHT" ); // variable activities
        int intensity_modifier = 1;
        int elapsed = 0;

    public:
        explicit workout_activity_actor( const tripoint_bub_ms &loc ) : location( loc ) {}

        // can assume different sub-activities
        const activity_id &get_type() const override {
            return act_id;
        }

        bool can_resume_with_internal( const activity_actor &other, const Character & ) const override {
            const workout_activity_actor &w_actor = static_cast<const workout_activity_actor &>( other );
            return ( location == w_actor.location && calendar::turn - stop_time <= 10_minutes );
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &/*act*/, Character &/*who*/ ) override;

        bool query_keep_training( player_activity &act, Character &who );

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<workout_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class drop_or_stash_item_info
{
    public:
        drop_or_stash_item_info()
            : _loc( item_location::nowhere ) {}
        drop_or_stash_item_info( const item_location &_loc, const int _count )
            : _loc( _loc ), _count( _count ) {}

        void serialize( JsonOut &jsout ) const;
        void deserialize( const JsonObject &jsobj );

        const item_location &loc() const {
            return _loc;
        }

        int count() const {
            return _count;
        }
    private:
        item_location _loc;
        int _count = 0;
};

/**
 * Activity to drop items to the ground or into a vehicle cargo part.
 * @items is the list of items to drop
 * @placement is the offset to the current position of the actor (use tripoint::zero for current pos)
 * @force_ground should the items be forced to the ground instead of e.g. a container at the position
 */
class drop_activity_actor : public activity_actor
{
    public:
        drop_activity_actor() = default;
        drop_activity_actor( const std::vector<drop_or_stash_item_info> &items,
                             const tripoint_rel_ms &placement, const bool force_ground )
            : items( items ), placement( placement ), force_ground( force_ground ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_DROP( "ACT_DROP" );
            return ACT_DROP;
        }

        void start( player_activity &/*act*/, Character &/*who*/ ) override {}
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &/*act*/, Character &/*who*/ ) override {}
        void canceled( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<drop_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        std::vector<drop_or_stash_item_info> items;
        contents_change_handler handler;
        tripoint_rel_ms placement;
        bool force_ground = false;
        bool current_bulk_unload = false;
};

class stash_activity_actor: public activity_actor
{
    public:
        stash_activity_actor() = default;
        stash_activity_actor( const std::vector<drop_or_stash_item_info> &items,
                              const tripoint_rel_ms &placement )
            : items( items ), placement( placement ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_STASH( "ACT_STASH" );
            return ACT_STASH;
        }

        void start( player_activity &/*act*/, Character &/*who*/ ) override {}
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &/*act*/, Character &/*who*/ ) override {}
        void canceled( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<stash_activity_actor>( *this );
        }

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        std::vector<drop_or_stash_item_info> items;
        contents_change_handler handler;
        tripoint_rel_ms placement;
        bool current_bulk_unload = false;
};

class harvest_activity_actor : public activity_actor
{
    public:
        explicit harvest_activity_actor( const tripoint_abs_ms &target,
                                         bool auto_forage = false ) :
            target( target ), auto_forage( auto_forage ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_HARVEST( "ACT_HARVEST" );
            return ACT_HARVEST;
        }

        void start( player_activity &/*act*/, Character &/*who*/ ) override;
        void do_turn( player_activity &/*act*/, Character &/*who*/ ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<harvest_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        tripoint_abs_ms target;
        bool exam_furn = false;
        bool nectar = false;
        bool auto_forage = false;

        bool can_resume_with_internal( const activity_actor &other,
                                       const Character &/*who*/ ) const override {
            const harvest_activity_actor &actor = static_cast<const harvest_activity_actor &>
                                                  ( other );
            return target == actor.target && auto_forage == actor.auto_forage &&
                   exam_furn == actor.exam_furn && nectar == actor.nectar;
        }
};


class plant_seed_activity_actor : public activity_actor
{
    public:
        plant_seed_activity_actor() = default;
        explicit plant_seed_activity_actor( tripoint_abs_ms plant_location, itype_id seed_type,
                                            time_duration plant_duration ) :
            plant_location( plant_location ), seed_type( seed_type ), plant_duration( plant_duration ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_PLANT_SEED( "ACT_PLANT_SEED" );
            return ACT_PLANT_SEED;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<plant_seed_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        tripoint_abs_ms plant_location;
        itype_id seed_type;
        time_duration plant_duration;
};

class reload_activity_actor : public activity_actor
{
    public:
        explicit reload_activity_actor( item::reload_option &&opt, int extra_moves = 0 );

        const activity_id &get_type() const override {
            static const activity_id ACT_RELOAD( "ACT_RELOAD" );
            return ACT_RELOAD;
        }

        void start( player_activity &/*act*/, Character &/*who*/ ) override;
        void do_turn( player_activity &/*act*/, Character &/*who*/ ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &act, Character &who ) override;

        void reload_msg( Character &who, bool finished = false );
        void reload( player_activity &act, Character &who, int load_qty = 1 );

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<reload_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        explicit reload_activity_actor() = default;
        int moves_total = 0;
        int quantity = 0;
        int seconds_per_round = 0;
        int already_loaded = 0;
        // MAGAZINE_WELL pocket index in target_loc->contents. Negative =
        // first-compatible-well fallback.
        int pocket_index = -1;
        // cache ammo because reloading deletes the location
        itype_id ammo_id; // NOLINT(cata-serialize)
        item_location target_loc;
        item_location ammo_loc;

        bool can_reload() const;
        static void make_reload_sound( Character &who, item &reloadable );

};

class milk_activity_actor : public activity_actor
{
    public:
        milk_activity_actor() = default;
        milk_activity_actor( int target_units, time_duration time_per_unit, tripoint_abs_ms coords,
                             liquid_dest_opt &target, bool milking_tie = true ) : target_units( target_units ),
            time_per_unit( time_per_unit ), monster_coords( coords ), target( target ),
            milking_tie( milking_tie ) {
        };
        const activity_id &get_type() const override {
            static const activity_id ACT_MILK( "ACT_MILK" );
            return ACT_MILK;
        }

        void start( player_activity &, Character & ) override;
        void do_turn( player_activity &, Character & ) override;
        void finish( player_activity &act, Character & ) override;
        void canceled( player_activity &, Character & ) override {};

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<milk_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int target_units;
        time_duration time_per_unit;
        tripoint_abs_ms monster_coords;
        liquid_dest_opt target;
        bool milking_tie = true; // was the monster tied due to milking.
        int turns_until_next_unit = 0;
};

class shearing_activity_actor : public activity_actor
{
    private:
        tripoint_bub_ms mon_coords;    // monster is tied for the duration
        bool shearing_tie;      // was the monster tied due to shearing

    public:
        explicit shearing_activity_actor(
            const tripoint_bub_ms &mon_coords, bool shearing_tie = true )
            : mon_coords( mon_coords ), shearing_tie( shearing_tie ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_SHEARING( "ACT_SHEARING" );
            return ACT_SHEARING;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &/*act*/, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &/*act*/, Character &/*who*/ ) override;

        bool can_resume_with_internal( const activity_actor &other,
                                       const Character &/*who*/ ) const override {
            const shearing_activity_actor &actor = static_cast<const shearing_activity_actor &>
                                                   ( other );
            return actor.mon_coords == mon_coords;
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<shearing_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class disassemble_activity_actor : public activity_actor
{
    private:
        int moves_total;
        float activity_override = NO_EXERCISE; // NOLINT(cata-serialize)
        float cached_workbench_multiplier; // NOLINT(cata-serialize)
        bool use_cached_workbench_multiplier = false; // NOLINT(cata-serialize)
    public:
        item_location target;

        explicit disassemble_activity_actor( int moves_total ) :
            moves_total( moves_total ) {}
        const activity_id &get_type() const override {
            static const activity_id ACT_DISASSEMBLE( "ACT_DISASSEMBLE" );
            return ACT_DISASSEMBLE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override;
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &act, Character &who ) override;

        float exertion_level() const override;

        std::string get_progress_message( const player_activity & ) const override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<disassemble_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class move_furniture_on_vehicle_activity_actor : public activity_actor
{
    private:
        tripoint_rel_ms dp;
        bool via_ramp;

    public:
        move_furniture_on_vehicle_activity_actor( const tripoint_rel_ms &dp, bool via_ramp ) :
            dp( dp ), via_ramp( via_ramp ) {}
        const activity_id &get_type() const override {
            static const activity_id ACT_FURNITURE_MOVE( "ACT_FURNITURE_MOVE" );
            return ACT_FURNITURE_MOVE;
        }

        bool can_move_furn_on_veh_to( map &, const tripoint_bub_ms & ) const;
        // false = move player, true = don't move player
        bool move_furniture( Character & ) const;

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<move_furniture_on_vehicle_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class move_furniture_activity_actor : public activity_actor
{
    private:
        tripoint_rel_ms dp;
        bool via_ramp;

    public:
        move_furniture_activity_actor( const tripoint_rel_ms &dp, bool via_ramp ) :
            dp( dp ), via_ramp( via_ramp ) {}
        const activity_id &get_type() const override {
            static const activity_id ACT_FURNITURE_MOVE( "ACT_FURNITURE_MOVE" );
            return ACT_FURNITURE_MOVE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<move_furniture_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class insert_item_activity_actor : public activity_actor
{
    private:
        item_location holster;
        drop_locations items;
        contents_change_handler handler;
        bool all_pockets_rigid = false;
        bool reopen_menu;
        // allow put charge items into holster's nested pocket
        bool allow_fill_count_by_charge_item_nested;

    public:

        insert_item_activity_actor() = default;
        insert_item_activity_actor( const item_location &holster, const drop_locations &holstered_list,
                                    bool reopen_menu = false, bool allow_fill_count_by_charge_item_nested = true ) : holster( holster ),
            items( holstered_list ),
            reopen_menu( reopen_menu ), allow_fill_count_by_charge_item_nested(
                allow_fill_count_by_charge_item_nested ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_INSERT_ITEM( "ACT_INSERT_ITEM" );
            return ACT_INSERT_ITEM;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &/*act*/, Character &/*who*/ ) override {};
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &/*act*/, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<insert_item_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class tent_placement_activity_actor : public activity_actor
{
    private:
        int moves_total;
        tripoint_rel_ms target;
        int radius = 1;
        item it;
        string_id<furn_t> wall;
        string_id<furn_t> floor;
        std::optional<string_id<furn_t>> floor_center;
        string_id<furn_t> door_closed;

    public:
        tent_placement_activity_actor( int moves_total, tripoint_rel_ms target, int radius, const item &it,
                                       string_id<furn_t> wall, string_id<furn_t> floor, std::optional<string_id<furn_t>> floor_center,
                                       string_id<furn_t> door_closed ) : moves_total( moves_total ), target( target ), radius( radius ),
            it( it ), wall( wall ), floor( floor ), floor_center( floor_center ),
            door_closed( door_closed ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_TENT_PLACE( "ACT_TENT_PLACE" );
            return ACT_TENT_PLACE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &p ) override;
        void canceled( player_activity &, Character &p ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<tent_placement_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class oxytorch_activity_actor : public activity_actor
{
    public:
        explicit oxytorch_activity_actor( const tripoint_bub_ms &target,
                                          const item_location &tool ) : target( target ), tool( tool ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_OXYTORCH( "ACT_OXYTORCH" );
            return ACT_OXYTORCH;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &/*act*/, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<oxytorch_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        // debugmsg causes a backtrace when fired during cata_test
        bool testing = false;  // NOLINT(cata-serialize)
    private:
        tripoint_bub_ms target;
        item_location tool;

        void set_resume_values_internal( const activity_actor &other,
                                         const Character &/*who*/ ) override {
            const oxytorch_activity_actor &actor = static_cast<const oxytorch_activity_actor &>
                                                   ( other );
            tool = actor.tool;
        }
        bool can_resume_with_internal( const activity_actor &other,
                                       const Character &/*who*/ ) const override {
            const oxytorch_activity_actor &actor = static_cast<const oxytorch_activity_actor &>
                                                   ( other );
            return actor.target == target;
        }
};

class outfit_swap_actor : public activity_actor
{
    public:
        explicit outfit_swap_actor( const item_location &outfit_item ) : outfit_item( outfit_item ) {};
        const activity_id &get_type() const override {
            static const activity_id ACT_OUTFIT_SWAP( "ACT_OUTFIT_SWAP" );
            return ACT_OUTFIT_SWAP;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<outfit_swap_actor>( *this );
        }

        void serialize( JsonOut & ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
    private:
        item_location outfit_item;

        bool can_resume_with_internal( const activity_actor &, const Character & ) const override {
            return false;
        }
};

class meditate_activity_actor : public activity_actor
{
    public:
        meditate_activity_actor() = default;
        const activity_id &get_type() const override {
            static const activity_id ACT_MEDITATE( "ACT_MEDITATE" );
            return ACT_MEDITATE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<meditate_activity_actor>( *this );
        }

        void serialize( JsonOut & ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

// become one with the trees, providing mapping, socialization, and morale benefits
// this activity continues indefinitely or until all forest tiles are mapped
class tree_communion_activity_actor : public activity_actor
{
    public:
        explicit tree_communion_activity_actor( int root_stage_turns ) : root_stage_turns(
                root_stage_turns ) {};
        const activity_id &get_type() const override {
            static const activity_id ACT_TREE_COMMUNION( "ACT_TREE_COMMUNION" );
            return ACT_TREE_COMMUNION;
        }

        void start( player_activity &, Character & ) override {};
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &, Character & ) override {};

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<tree_communion_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        tree_communion_activity_actor() = default;
        // how many turns remain in the preliminary "root" stage
        // once the "root" stage is finished, communion begins
        int root_stage_turns;
};

class play_with_pet_activity_actor : public activity_actor
{
    private:
        std::string pet_name;
        std::string playstr;
    public:
        play_with_pet_activity_actor() = default;
        explicit play_with_pet_activity_actor( const std::string &pet_name ) :
            pet_name( pet_name ) {};
        explicit play_with_pet_activity_actor( const std::string &pet_name, const std::string &playstr ) :
            pet_name( pet_name ), playstr( playstr ) {};
        const activity_id &get_type() const override {
            static const activity_id ACT_PLAY_WITH_PET( "ACT_PLAY_WITH_PET" );
            return ACT_PLAY_WITH_PET;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<play_with_pet_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class prying_activity_actor : public activity_actor
{
    public:
        explicit prying_activity_actor( const tripoint_bub_ms &target,
                                        const item_location &tool ) : target( target ), tool( tool ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_PRYING( "ACT_PRYING" );
            return ACT_PRYING;
        }

        static time_duration prying_time( const activity_data_common &data, const item_location &tool,
                                          const Character &who );

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &/*act*/, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<prying_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        // debugmsg causes a backtrace when fired during cata_test
        bool testing = false;  // NOLINT(cata-serialize)
    private:
        tripoint_bub_ms target;
        item_location tool;
        bool prying_nails = false;

        bool can_resume_with_internal( const activity_actor &other,
                                       const Character &/*who*/ ) const override {
            const prying_activity_actor &actor = static_cast<const prying_activity_actor &>
                                                 ( other );
            return actor.target == target;
        }

        // regular prying has lots of conditionals...
        void handle_prying( Character &who );
        // prying nails is much simpler
        void handle_prying_nails( Character &who );
};

class tent_deconstruct_activity_actor : public activity_actor
{
    private:
        int moves_total;
        int radius;
        tripoint_bub_ms target;
        itype_id tent;

    public:
        tent_deconstruct_activity_actor( int moves_total, int radius, tripoint_bub_ms target,
                                         itype_id tent ) : moves_total( moves_total ), radius( radius ), target( target ), tent( tent ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_TENT_DECONSTRUCT( "ACT_TENT_DECONSTRUCT" );
            return ACT_TENT_DECONSTRUCT;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character & ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<tent_deconstruct_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class build_construction_activity_actor : public activity_actor
{
    public:
        build_construction_activity_actor() = default;
        explicit build_construction_activity_actor( const tripoint_abs_ms &construction_location ) :
            construction_location( construction_location ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_BUILD( "ACT_BUILD" );
            return ACT_BUILD;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &you ) override;
        void finish( player_activity &, Character & ) override {};

        void complete_construction( player_activity &act, Character &you );
        std::string get_progress_message( const player_activity & ) const override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<build_construction_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        tripoint_abs_ms construction_location;
        // not saved; the first turn after loading sets it again
        construction_id building = construction_id( -1 ); // NOLINT(cata-serialize)

};

class reel_cable_activity_actor : public activity_actor
{
    private:
        int moves_total;
        item_location cable;
    public:
        reel_cable_activity_actor( int moves_total, const item_location &cable ) :
            moves_total( moves_total ), cable( cable ) {}
        const activity_id &get_type() const override {
            static const activity_id ACT_REEL_CABLE( "ACT_REEL_CABLE" );
            return ACT_REEL_CABLE;
        }

        bool can_resume_with_internal( const activity_actor &other,
                                       const Character &/*who*/ ) const override {
            const reel_cable_activity_actor &actor = static_cast<const reel_cable_activity_actor &>
                    ( other );
            return actor.cable == cable;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<reel_cable_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class shave_activity_actor : public activity_actor
{
    public:
        shave_activity_actor() = default;
        const activity_id &get_type() const override {
            static const activity_id ACT_SHAVE( "ACT_SHAVE" );
            return ACT_SHAVE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<shave_activity_actor>( *this );
        }

        void serialize( JsonOut & ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

class haircut_activity_actor : public activity_actor
{
    public:
        haircut_activity_actor() = default;
        const activity_id &get_type() const override {
            static const activity_id ACT_HAIRCUT( "ACT_HAIRCUT" );
            return ACT_HAIRCUT;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<haircut_activity_actor>( *this );
        }

        void serialize( JsonOut & ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

/** TODO: split up further by vehicle_action
* vehicle_activity_actor currently handles all possible vehicle activities.
* This was a carry-over from the legacy activity_handler
* Notably, none of these activities use start/do_turn, just finish
*/
class vehicle_activity_actor : public activity_actor
{
    public:
        vehicle_activity_actor() = default;
        explicit vehicle_activity_actor(
            vehicle_action sub_activity,
            time_duration vehicle_act_duration,
            vehicle *vehicle_target,
            const tripoint_abs_ms &vp_location,
            const tripoint_rel_ms &vp_mount_location,
            int vp_index,
            vpart_id vp_id,
            const item_location &refill_location = item_location() ) :
            sub_activity( sub_activity ), vehicle_act_duration( vehicle_act_duration ),
            vp_location( vp_location ),
            vp_mount_location( vp_mount_location ), vp_mount_location_opp( -vp_mount_location ),
            vp_index( vp_index ), vp_id( vp_id ), refill_location( refill_location ) {
            if( vehicle_target != nullptr ) {
                for( const tripoint_abs_ms &pt : vehicle_target->get_points( true ) ) {
                    vehicle_points.insert( pt );
                }
            }
        };

        const activity_id &get_type() const override {
            static const activity_id ACT_VEHICLE( "ACT_VEHICLE" );
            return ACT_VEHICLE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &you ) override;

        /**
         * Called when the activity timer for installing parts, repairing, etc times
         * out and the action is complete.
         */
        void complete_vehicle( player_activity &act, Character &you );

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<vehicle_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        //index
        vehicle_action sub_activity;
        //moves parameter
        time_duration vehicle_act_duration;

        //formerly coord_set
        std::unordered_set<tripoint_abs_ms> vehicle_points;
        //values[0/1] x/y AND placement[0]???, absolute mount
        tripoint_abs_ms vp_location;
        //values[2/3] x/y, mount, NEVER USED!?
        tripoint_rel_ms vp_mount_location;
        //values[4/5] x/y, -mount, referenced only in veh_interact::complete
        tripoint_rel_ms vp_mount_location_opp;
        //values[6]; index of vehicle part in vehicle
        int vp_index;
        //str_values[0]
        vpart_id vp_id;
        //targets[0]
        item_location refill_location;

};


class vehicle_folding_activity_actor : public activity_actor
{
    private:
        // position of vehicle; used to identify the vehicle
        tripoint_bub_ms target_pos;
        // time folding the vehicle should take
        time_duration folding_time;
        // This tries folding, optionally bailing early and only checking for errors
        // @param check_only if true stops early, only checking if folding is possible
        // @returns ( check_only && folding is possible ) || ( !check_only and successfully folded )
        bool fold_vehicle( Character &p, bool check_only ) const;

        // private empty constructor for deserialization
        explicit vehicle_folding_activity_actor() = default;
    public:
        explicit vehicle_folding_activity_actor( const vehicle &target );

        const activity_id &get_type() const override {
            static const activity_id ACT_VEHICLE_FOLD( "ACT_VEHICLE_FOLD" );
            return ACT_VEHICLE_FOLD;
        }

        void start( player_activity &act, Character &p ) override;
        void do_turn( player_activity &act, Character &p ) override;
        void finish( player_activity &act, Character &p ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<vehicle_folding_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class vehicle_unfolding_activity_actor : public activity_actor
{
    private:
        // folded item to restore from
        item it;
        // time unfolding the vehicle should take
        time_duration unfolding_time;
        // This tries unfolding, optionally bailing early and only checking for errors
        // @param check_only if true stops early, only checking if unfolding is possible
        // @returns ( check_only && unfolding is possible ) || ( !check_only and successfully unfolded )
        bool unfold_vehicle( Character &p, bool check_only ) const;

        // private empty constructor for deserialization
        explicit vehicle_unfolding_activity_actor() = default;
    public:
        explicit vehicle_unfolding_activity_actor( const item &it );

        const activity_id &get_type() const override {
            static const activity_id ACT_VEHICLE_UNFOLD( "ACT_VEHICLE_UNFOLD" );
            return ACT_VEHICLE_UNFOLD;
        }

        void start( player_activity &act, Character &p ) override;
        void do_turn( player_activity &act, Character &p ) override;
        void finish( player_activity &act, Character &p ) override;
        void canceled( player_activity &act, Character &p ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<vehicle_unfolding_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class start_engines_activity_actor : public activity_actor
{
    private:
        time_duration initial_moves; // NOLINT(cata-serialize)
        tripoint_rel_ms engine_position;
        bool take_control;

        // private empty constructor for deserialization
        explicit start_engines_activity_actor() = default;
    public:
        explicit start_engines_activity_actor( time_duration initial_moves,
                                               tripoint_rel_ms engine_position, bool take_control ) :
            initial_moves( initial_moves ), engine_position( engine_position ), take_control( take_control ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_START_ENGINES( "ACT_START_ENGINES" );
            return ACT_START_ENGINES;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<start_engines_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

// strictly for the avatar talking to an npc
// TODO: support for NPCs talking to each other
class socialize_activity_actor : public activity_actor
{
    public:
        explicit socialize_activity_actor( time_duration initial_moves, character_id socialize_partner ) :
            initial_moves( initial_moves ), socialize_partner( socialize_partner ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_SOCIALIZE( "ACT_SOCIALIZE" );
            return ACT_SOCIALIZE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<socialize_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        time_duration initial_moves; // NOLINT(cata-serialize)
        character_id socialize_partner;

        explicit socialize_activity_actor() = default;
};

// for a Character teaching or learning from a teacher:
// skill, proficiency, martial arts technique, spell
class training_activity_actor : public activity_actor
{
    public:
        //teaching
        explicit training_activity_actor( time_duration initial_moves, talk_function::teach_domain subject,
                                          const std::vector<character_id> &trainees ) :
            initial_moves( initial_moves ), subject( subject ), teaching( true ), trainees( trainees ) {};
        //learning
        explicit training_activity_actor( time_duration initial_moves, talk_function::teach_domain subject,
                                          character_id teacher ) :
            initial_moves( initial_moves ), subject( subject ), teaching( false ), teacher( teacher ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_TRAIN( "ACT_TRAIN" );
            return ACT_TRAIN;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        void train_spell( Character &who, spell_id trained_spell );
        void train_skill( Character &who, skill_id trained_skill );
        void train_proficiency( Character &who, proficiency_id trained_proficiency );
        void train_martial_art( Character &who, matype_id trained_martial_art );

        //clean up students' ACT_TRAIN
        void canceled( player_activity &, Character & ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<training_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        training_activity_actor() = default;
        time_duration initial_moves; // NOLINT(cata-serialize)
        talk_function::teach_domain subject;
        bool teaching; // false = learning
        character_id teacher;
        std::vector<character_id> trainees;
};

// Any entertainment action involving an item for a duration with one or more people
class generic_entertainment_activity_actor : public activity_actor
{
    public:
        generic_entertainment_activity_actor() = default;
        explicit generic_entertainment_activity_actor(
            time_duration entertain_duration,
            const item_location &entertain_item,
            const std::vector<character_id> &entertain_players,
            int winner_index = -1 ) :
            entertain_duration( entertain_duration ),
            entertain_item( entertain_item ),
            entertain_players( entertain_players ),
            winner_index( winner_index ) {};

        const activity_id &get_type() const override = 0;

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::string get_name() const;
        virtual int get_morale_bonus() const = 0;
        virtual int get_morale_bonus_max() const = 0;

        std::unique_ptr<activity_actor> clone() const override = 0;

        void serialize( JsonOut &jsout ) const override;
        JsonObject deserialize_base( JsonValue &jsin );
    private:
        time_duration entertain_duration;
        item_location entertain_item;
        std::vector<character_id> entertain_players;
        // index of player that won in `entertain_players`
        int winner_index;
};

class portable_game_activity_actor : public generic_entertainment_activity_actor
{
    public:
        using generic_entertainment_activity_actor::generic_entertainment_activity_actor;

        const activity_id &get_type() const override {
            static const activity_id ACT_GAME( "ACT_GAME" );
            return ACT_GAME;
        }

        int get_morale_bonus() const override {
            return 1;
        };
        int get_morale_bonus_max() const override {
            return 100;
        };

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<portable_game_activity_actor>( *this );
        };

        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

// or otherwise non-portable game
class tabletop_game_activity_actor : public generic_entertainment_activity_actor
{
    public:
        using generic_entertainment_activity_actor::generic_entertainment_activity_actor;

        const activity_id &get_type() const override {
            static const activity_id ACT_GENERIC_GAME( "ACT_GENERIC_GAME" );
            return ACT_GENERIC_GAME;
        }

        int get_morale_bonus() const override {
            return 4;
        };
        int get_morale_bonus_max() const override {
            return 60;
        };

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<tabletop_game_activity_actor>( *this );
        };

        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};


// self-pleasure
class vibe_activity_actor : public activity_actor
{
    public:
        const activity_id &get_type() const override {
            static const activity_id ACT_VIBE( "ACT_VIBE" );
            return ACT_VIBE;
        }
        //install
        vibe_activity_actor() = default;
        explicit vibe_activity_actor( time_duration vibe_duration, const item_location &vibe_item ) :
            vibe_duration( vibe_duration ), vibe_item( vibe_item ) {};

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<vibe_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        time_duration vibe_duration; // NOLINT(cata-serialize)
        item_location vibe_item;
};


class wash_activity_actor : public activity_actor
{
    private:
        wash_activity_actor() = default;
    public:
        wash_activity_actor( drop_locations to_wash,
                             washing_requirements &requirements ) :
            to_wash( std::move( to_wash ) ),
            requirements( requirements ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_WASH( "ACT_WASH" );
            return ACT_WASH;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &p ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<wash_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        drop_locations to_wash;
        washing_requirements requirements;
};

class heat_activity_actor : public activity_actor
{
    private:
        heat_activity_actor() = default;
        int get_available_heater( Character &p, item_location &loc ) const;
    public:
        heat_activity_actor( drop_locations to_heat,
                             heating_requirements &requirements,
                             heater heater_data ) :
            to_heat( std::move( to_heat ) ), requirements( requirements ),
            heater_data( std::move( heater_data ) ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_HEATING( "ACT_HEATING" );
            return ACT_HEATING;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &p ) override;
        void finish( player_activity &act, Character &p ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<heat_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        drop_locations to_heat;
        heating_requirements requirements;
        heater heater_data;
};


class fire_start_activity_actor : public activity_actor
{
    private:
        fire_start_activity_actor() = default;
    public:
        fire_start_activity_actor( const tripoint_abs_ms &fire_placement, const item_location &fire_starter,
                                   int potential_skill_gain, int initial_moves,
                                   bool tinder_consumed = false ) :
            fire_placement( fire_placement ), fire_starter( fire_starter ),
            potential_skill_gain( potential_skill_gain ), initial_moves( initial_moves ),
            used_tinder( tinder_consumed ) {
        };
        const activity_id &get_type() const override {
            static const activity_id ACT_START_FIRE( "ACT_START_FIRE" );
            return ACT_START_FIRE;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<fire_start_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        tripoint_abs_ms fire_placement;
        item_location fire_starter;
        int potential_skill_gain;
        int initial_moves; // NOLINT(cata-serialize)
        bool used_tinder;
};

class wear_activity_actor : public activity_actor
{
    public:
        wear_activity_actor( std::vector<item_location> target_items, std::vector<int> quantities ) :
            target_items( std::move( target_items ) ),
            quantities( std::move( quantities ) ) {};
        const activity_id &get_type() const override {
            static const activity_id ACT_WEAR( "ACT_WEAR" );
            return ACT_WEAR;
        }

        void start( player_activity &, Character & ) override {};
        void do_turn( player_activity &, Character &who ) override;
        void finish( player_activity &, Character & ) override {};

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<wear_activity_actor>( *this );
        }

        void serialize( JsonOut & ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );

    private:
        std::vector<item_location> target_items;
        std::vector<int> quantities;
        contents_change_handler handler;
};

class wield_activity_actor : public activity_actor
{
    public:
        wield_activity_actor( item_location target_item, int quantity ) :
            target_item( std::move( target_item ) ),
            quantity( quantity ) {};
        const activity_id &get_type() const override {
            static const activity_id ACT_WIELD( "ACT_WIELD" );
            return ACT_WIELD;
        }

        void start( player_activity &, Character & ) override {};
        void do_turn( player_activity &, Character &who ) override;
        void finish( player_activity &, Character & ) override {};

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<wield_activity_actor>( *this );
        }

        void serialize( JsonOut & ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );

    private:
        item_location target_item;
        int quantity;
        contents_change_handler handler;
};

class invoke_item_activity_actor : public activity_actor
{
    public:
        invoke_item_activity_actor( item_location item, std::string method ) :
            item( std::move( item ) ),
            method( std::move( method ) ) {};
        const activity_id &get_type() const override {
            static const activity_id ACT_INVOKE_ITEM( "ACT_INVOKE_ITEM" );
            return ACT_INVOKE_ITEM;
        }

        void start( player_activity &, Character & ) override {};
        void do_turn( player_activity &, Character &who ) override;
        void finish( player_activity &, Character & ) override {};

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<invoke_item_activity_actor>( *this );
        }

        void serialize( JsonOut & ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );

    private:
        item_location item;
        std::string method;
};

class chop_logs_activity_actor : public activity_actor
{
    public:
        chop_logs_activity_actor() = default;
        chop_logs_activity_actor( int moves, const item_location &tool ) : moves( moves ), tool( tool ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_CHOP_LOGS( "ACT_CHOP_LOGS" );
            return ACT_CHOP_LOGS;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<chop_logs_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
        item_location tool;
};

class chop_planks_activity_actor : public activity_actor
{
    public:
        chop_planks_activity_actor() = default;
        explicit chop_planks_activity_actor( int moves ) : moves( moves ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_CHOP_PLANKS( "ACT_CHOP_PLANKS" );
            return ACT_CHOP_PLANKS;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<chop_planks_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
};

class chop_tree_activity_actor : public activity_actor
{
    public:
        chop_tree_activity_actor() = default;
        chop_tree_activity_actor( int moves, const item_location &tool ) : moves( moves ), tool( tool ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_CHOP_TREE( "ACT_CHOP_TREE" );
            return ACT_CHOP_TREE;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<chop_tree_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
        item_location tool;
};

class churn_activity_actor : public activity_actor
{
    public:
        churn_activity_actor() = default;
        churn_activity_actor( int moves, const item_location &tool ) : moves( moves ), tool( tool ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_CHURN( "ACT_CHURN" );
            return ACT_CHURN;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<churn_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
        item_location tool;
};

class fertilize_plant_activity_actor : public activity_actor
{
    public:
        fertilize_plant_activity_actor( time_duration initial_moves, const tripoint_bub_ms &plant_position,
                                        itype_id fertilizer ) :
            initial_moves( initial_moves ), plant_position( plant_position ), fertilizer( fertilizer ) { }

        const activity_id &get_type() const override {
            static const activity_id ACT_FERTILIZE_PLANT( "ACT_FERTILIZE_PLANT" );
            return ACT_FERTILIZE_PLANT;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<fertilize_plant_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        fertilize_plant_activity_actor() = default;
        time_duration initial_moves; // NOLINT(cata-serialize)
        tripoint_bub_ms plant_position;
        itype_id fertilizer;
};

class hand_crank_activity_actor : public activity_actor
{
    public:
        hand_crank_activity_actor() = default;
        hand_crank_activity_actor( time_duration initial_moves, const item_location &hand_crank_tool ) :
            initial_moves( initial_moves ), hand_crank_tool( hand_crank_tool ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_HAND_CRANK( "ACT_HAND_CRANK" );
            return ACT_HAND_CRANK;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &, Character & ) override {};

        std::string get_progress_message( const player_activity & ) const override {
            return std::string();
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<hand_crank_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        time_duration initial_moves; // NOLINT(cata-serialize)
        item_location hand_crank_tool;
};

class clear_rubble_activity_actor : public activity_actor
{
    public:
        clear_rubble_activity_actor() = default;
        explicit clear_rubble_activity_actor( int moves ) : moves( moves ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_CLEAR_RUBBLE( "ACT_CLEAR_RUBBLE" );
            return ACT_CLEAR_RUBBLE;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {}
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<clear_rubble_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
};

class disable_activity_actor : public activity_actor
{
    public:
        disable_activity_actor() = default;
        disable_activity_actor( const tripoint_bub_ms &target, int moves_total,
                                bool reprogram ) : target( target ), moves_total( moves_total ), reprogram( reprogram ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_DISABLE( "ACT_DISABLE" );
            return ACT_DISABLE;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity & /*&act*/, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<disable_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        /** Returns whether the given monster is a robot and can currently be disabled or reprogrammed */
        static bool can_disable_or_reprogram( const monster &monster );

        static int get_disable_turns();

    private:
        tripoint_bub_ms target;
        int moves_total;
        bool reprogram;
};

class robot_control_activity_actor : public activity_actor
{
    public:

        robot_control_activity_actor( time_duration initial_moves, int controlled_monster_temp_id ) :
            initial_moves( initial_moves ), controlled_monster_temp_id( controlled_monster_temp_id ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_ROBOT_CONTROL( "ACT_ROBOT_CONTROL" );
            return ACT_ROBOT_CONTROL;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<robot_control_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        robot_control_activity_actor() = default;
        time_duration initial_moves; // NOLINT(cata-serialize)
        // obtained through creature_tracker::temporary_id()
        std::optional<int> controlled_monster_temp_id;
};

class firstaid_activity_actor : public activity_actor
{
    public:
        firstaid_activity_actor() = default;
        firstaid_activity_actor( int moves, std::string name, character_id patientID ) : moves( moves ),
            name( std::move( name ) ), patientID( patientID ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_FIRSTAID( "ACT_FIRSTAID" );
            return ACT_FIRSTAID;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;
        void canceled( player_activity &, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<firstaid_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
        std::string name;
        character_id patientID;
};

class forage_activity_actor : public activity_actor
{
    public:
        forage_activity_actor() = default;
        explicit forage_activity_actor( int moves ) : moves( moves ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_FORAGE( "ACT_FORAGE" );
            return ACT_FORAGE;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<forage_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
};

// mends item faults
class mend_item_activity_actor : public activity_actor
{
    public:
        mend_item_activity_actor( time_duration initial_moves, const item_location &mended_item,
                                  fault_id mended_fault, fault_fix_id mending_method ) :
            initial_moves( initial_moves ), mended_item( mended_item ),
            mended_fault( mended_fault ), mending_method( mending_method ) { }

        const activity_id &get_type() const override {
            static const activity_id ACT_MEND_ITEM( "ACT_MEND_ITEM" );
            return ACT_MEND_ITEM;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<mend_item_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        mend_item_activity_actor() = default;
        time_duration initial_moves; // NOLINT(cata-serialize)
        item_location mended_item;
        fault_id mended_fault;
        fault_fix_id mending_method;
};

/*
* HACK: Provides vehicle power to pseudo items for repair_item_activity_actor
* An item_location for vehicle-mounted tools would be preferable!
*/
struct weldrig_hack {
    std::optional<vpart_reference> part_with_pseudo_tool;
    item pseudo_tool;

    weldrig_hack() : part_with_pseudo_tool( std::nullopt ) {}

    bool init( itype_id vp_tool_id, const tripoint_bub_ms &vp_pos );
    // get pointer to either `pseudo` or the tool used at `part`
    // should be called every time access to the item is needed
    item *get_item();
    // drains ammo used in `pseudo` from `part`
    void vehicle_drain();
};

// mends item degradation, refits if necessary
class repair_item_activity_actor : public activity_actor
{
    public:
        explicit repair_item_activity_actor( const item_location &repaired_item = item_location::nowhere,
                                             const item_location &tool_to_repair_with = item_location::nowhere,
                                             std::optional<std::pair<itype_id, tripoint_bub_ms>> vp_tool = std::nullopt,
                                             const std::string &repair_iuse_actor_name = "repair_item",
                                             repair_stage stage = repair_stage::INIT,
                                             bool no_menu = false ) :
            repaired_item( repaired_item ), tool_to_repair_with( tool_to_repair_with ), vp_tool( vp_tool ),
            repair_iuse_actor_name( repair_iuse_actor_name ), stage( stage ), no_menu( no_menu ) {
        };

        const activity_id &get_type() const override {
            static const activity_id ACT_REPAIR_ITEM( "ACT_REPAIR_ITEM" );
            return ACT_REPAIR_ITEM;
        }

        static repair_stage repeat_menu( const std::string &title, repair_stage last_selection,
                                         bool can_refit );

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override;
        void finish( player_activity &act, Character &who ) override;

        // every activity turn the repaired item AND repair tool must be re-validated
        // TODO: no way to item_location wrap a weldrig_hack pseudo-item
        item *get_repair_tool( player_activity &act );

        void init_repair( player_activity &act, Character &who, const repair_item_actor *repair_iuse,
                          item &repair_tool );
        void do_repair( player_activity &act, Character &who, const repair_item_actor *repair_iuse,
                        item &repair_tool );

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<repair_item_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        item_location repaired_item;
        item_location tool_to_repair_with;
        // for `weldrig_hack`
        std::optional<std::pair<itype_id, tripoint_bub_ms>> vp_tool;
        std::string repair_iuse_actor_name;
        repair_stage stage;
        // whether to prompt the repair menu during the activity
        bool no_menu;

        weldrig_hack w_hack; // NOLINT(cata-serialize)
};

class fix_wound_activity_actor : public activity_actor
{
    public:
        fix_wound_activity_actor( time_duration initial_moves, bodypart_id healed_bp,
                                  wound_type_id mended_wound, wound_fix_id mending_method, int amount ) :
            initial_moves( initial_moves ), healed_bp( healed_bp ),
            mended_wound( mended_wound ), mending_method( mending_method ), amount( amount ) { }

        const activity_id &get_type() const override {
            static const activity_id ACT_TREAT_WOUND( "ACT_TREAT_WOUND" );
            return ACT_TREAT_WOUND;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<fix_wound_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        fix_wound_activity_actor() = default;
        time_duration initial_moves; // NOLINT(cata-serialize)
        bodypart_id healed_bp;
        // todo: pass std::<vector> instead of a single id
        wound_type_id mended_wound;
        wound_fix_id mending_method;
        int amount;
};

class gunmod_add_activity_actor : public activity_actor
{
    public:
        gunmod_add_activity_actor() = default;
        gunmod_add_activity_actor( int moves, std::string name ) : moves( moves ),
            name( std::move( name ) ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_GUNMOD_ADD( "ACT_GUNMOD_ADD" );
            return ACT_GUNMOD_ADD;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<gunmod_add_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
        std::string name;
};

class toolmod_add_activity_actor : public activity_actor
{
    public:
        toolmod_add_activity_actor( time_duration initial_moves, const item_location &tool_to_mod,
                                    const item_location &mod_installed ) :
            initial_moves( initial_moves ), tool_to_mod( tool_to_mod ), mod_installed( mod_installed ) {};

        const activity_id &get_type() const override {
            static const activity_id ACT_TOOLMOD_ADD( "ACT_TOOLMOD_ADD" );
            return ACT_TOOLMOD_ADD;
        }

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<toolmod_add_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        toolmod_add_activity_actor() = default;
        time_duration initial_moves; // NOLINT(cata-serialize)
        item_location tool_to_mod;
        item_location mod_installed;
};

class longsalvage_activity_actor : public activity_actor
{
    public:
        longsalvage_activity_actor() = default;
        explicit longsalvage_activity_actor( const item_location &salvage_tool ) : salvage_tool(
                salvage_tool ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_LONGSALVAGE( "ACT_LONGSALVAGE" );
            return ACT_LONGSALVAGE;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<longsalvage_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        item_location salvage_tool;
};

class mop_activity_actor : public activity_actor
{
    public:
        mop_activity_actor() = default;
        explicit mop_activity_actor( int moves ) : moves( moves ) {}

        const activity_id &get_type() const override {
            static const activity_id ACT_MOP( "ACT_MOP" );
            return ACT_MOP;
        }

        void start( player_activity &act, Character &who ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<mop_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int moves;
};

// for unloading items from zones
class unload_loot_activity_actor : public zone_activity_actor
{
    public:
        unload_loot_activity_actor() = default;

        const activity_id &get_type() const override {
            static const activity_id ACT_UNLOAD_LOOT( "ACT_UNLOAD_LOOT" );
            return ACT_UNLOAD_LOOT;
        }

        void stage_init( player_activity &, Character &you ) override;
        bool stage_think( player_activity &act, Character &you ) override;
        void stage_do( player_activity &, Character &you ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<unload_loot_activity_actor>( *this );
        }

        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class pulp_activity_actor : public activity_actor
{
    public:
        pulp_activity_actor() = default;
        explicit pulp_activity_actor( const tripoint_abs_ms placement ) : placement( { placement } ) {}
        explicit pulp_activity_actor( const std::set<tripoint_abs_ms> &placement ) : placement(
                placement ) {}
        explicit pulp_activity_actor( const item_location &corpses ) : corpses( { corpses } ) {}
        explicit pulp_activity_actor( const std::vector<item_location> &corpses ) : corpses( corpses ) {}
        const activity_id &get_type() const override {
            static const activity_id ACT_PULP( "ACT_PULP" );
            return ACT_PULP;
        }

        void start( player_activity &act, Character &you ) override;
        void do_turn( player_activity &act, Character &you ) override;
        bool punch_corpse_once( item &corpse, Character &you, tripoint_bub_ms pos, map &here );
        void finish( player_activity &, Character & ) override;

        bool can_pulp( item &corpse, Character &you );
        void send_final_message( Character &you ) const;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<pulp_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        // list of corpses we are iterating over, from last
        // if not provided, is constructed from `placement`
        std::vector<item_location> corpses;

        // tripoints with corpses we need to pulp;
        // either single tripoint shoved into set, or 3x3 zone around u/npc
        std::set<tripoint_abs_ms> placement; // NOLINT(cata-serialize)

        float float_corpse_damage_accum = 0.0f; // NOLINT(cata-serialize)

        int unpulped_corpses_qty = 0;

        // query player if they want to pulp corpses that cost more than 10 minutes to pulp
        bool too_long_to_pulp = false;
        bool too_long_to_pulp_interrupted = false;
        // if corpse cost more than hour to pulp, drop it
        bool way_too_long_to_pulp = false;

        bool acid_corpse = false;

        // how many corpses we pulped
        int num_corpses = 0;

        pulp_data pd;
};

class butchery_activity_actor : public activity_actor
{
    public:
        butchery_activity_actor() = default;
        explicit butchery_activity_actor( butchery_data bd ) : bd( { std::move( bd ) } ) {}
        explicit butchery_activity_actor( std::vector<butchery_data> bd ) : bd( std::move( bd ) ) {}

        const activity_id &get_type() const override;
        void start( player_activity & /* act */, Character & /* you */ ) override {};
        void do_turn( player_activity &act, Character &you ) override;
        void finish( player_activity &act, Character & /* you */ ) override;
        void canceled( player_activity &act, Character &you ) override;

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<butchery_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        // store said data in this_bd
        void calculate_butchery_data( Character &you, butchery_data &this_bd );
        // return false if preparation failed for some reason
        bool initiate_butchery( player_activity &act, Character &you, butchery_data &this_bd );

    private:
        // list of butcheries we want to perform in this activity
        // we iterate over it, starting from last, and pop_back() when instance is finished
        // when vector is empty, we are done
        std::vector<butchery_data> bd;
};

/**
* NPC-only activity to find and mount the nearest mountable creature
* TODO: serialize ID of monster found; this activity does not serialize
* TODO: fails often because routing destination is equal to mounting destination,
* and the mounted monster can move in-between the start and end of the route
*/
class find_mount_activity_actor : public activity_actor
{
    public:
        find_mount_activity_actor() = default;

        void start( player_activity &, Character & ) override {};
        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &, Character & ) override {};

        const activity_id &get_type() const override {
            static const activity_id ACT_FIND_MOUNT( "ACT_FIND_MOUNT" );
            return ACT_FIND_MOUNT;
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<find_mount_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );
};

/**
* Wait (do nothing) for a given duration (indefinitely by default)
*/
class wait_activity_actor : public activity_actor
{

    public:
        wait_activity_actor() = default;
        explicit wait_activity_actor( time_duration initial_wait_time ) :
            initial_wait_time( initial_wait_time ) {};

        void start( player_activity &act, Character & ) override;
        void do_turn( player_activity &, Character & ) override {};
        void finish( player_activity &act, Character &who ) override;

        const activity_id &get_type() const override {
            static const activity_id ACT_WAIT( "ACT_WAIT" );
            return ACT_WAIT;
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<wait_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue & );

    protected:
        time_duration initial_wait_time = time_duration::from_turns( calendar::INDEFINITELY_LONG );
};

class wait_stamina_activity_actor : public wait_activity_actor
{

    public:
        // Wait until stamina is at the maximum.
        wait_stamina_activity_actor() = default;

        // If we're given a threshold, wait until stamina is at least this value.
        explicit wait_stamina_activity_actor( int stamina_threshold ) : stamina_threshold(
                stamina_threshold ) {};

        void do_turn( player_activity &act, Character &you ) override;
        void finish( player_activity &act, Character &you ) override;

        const activity_id &get_type() const override {
            static const activity_id ACT_WAIT_STAMINA( "ACT_WAIT_STAMINA" );
            return ACT_WAIT_STAMINA;
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<wait_stamina_activity_actor>( *this );
        }

        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

    private:
        int stamina_threshold = -1;
        int initial_stamina = -1;
};

class wait_followers_activity_actor : public wait_activity_actor
{
    public:
        wait_followers_activity_actor() = default;

        void do_turn( player_activity &act, Character &you ) override;
        void finish( player_activity &act, Character &you ) override;

        static std::vector<npc *> get_absent_followers( Character &you );

        const activity_id &get_type() const override {
            static const activity_id ACT_WAIT_FOLLOWERS( "ACT_WAIT_FOLLOWERS" );
            return ACT_WAIT_FOLLOWERS;
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<wait_followers_activity_actor>( *this );
        }

        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

// wait_activity_actor, but takes an NPC name to display on finish
// used mostly for NPC talk functions
class wait_npc_activity_actor : public wait_activity_actor
{
    public:
        wait_npc_activity_actor( time_duration initial_wait_time,
                                 const std::string &waiting_for_npc_name ) :
            wait_activity_actor( initial_wait_time ), waiting_for_npc_name( waiting_for_npc_name ) {
        };

        void finish( player_activity &act, Character &who ) override;

        const activity_id &get_type() const override {
            static const activity_id ACT_WAIT_NPC( "ACT_WAIT_NPC" );
            return ACT_WAIT_NPC;
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<wait_npc_activity_actor>( *this );
        }

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
    private:
        std::string waiting_for_npc_name;
        // private empty constructor for deserialization
        explicit wait_npc_activity_actor() = default;
};

class wait_weather_activity_actor : public wait_activity_actor
{

    public:
        wait_weather_activity_actor() = default;

        void do_turn( player_activity &act, Character &who ) override;
        void finish( player_activity &act, Character &who ) override;

        const activity_id &get_type() const override {
            static const activity_id ACT_WAIT_WEATHER( "ACT_WAIT_WEATHER" );
            return ACT_WAIT_WEATHER;
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<wait_weather_activity_actor>( *this );
        }

        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );
};

class zone_sort_activity_actor : public zone_activity_actor
{
    public:
        zone_sort_activity_actor() = default;

        const activity_id &get_type() const override {
            static const activity_id ACT_MOVE_LOOT( "ACT_MOVE_LOOT" );
            return ACT_MOVE_LOOT;
        }

        std::unique_ptr<activity_actor> clone() const override {
            return std::make_unique<zone_sort_activity_actor>( *this );
        }

        void do_turn( player_activity &act, Character &you ) override;
        void canceled( player_activity &act, Character &you ) override;

        void stage_init( player_activity &, Character &you ) override;
        bool stage_think( player_activity &act, Character &you ) override;
        void stage_do( player_activity &act, Character &you ) override;

        void serialize( JsonOut &jsout ) const override;
        static std::unique_ptr<activity_actor> deserialize( JsonValue &jsin );

        void update_other_activity_items();

        void on_no_progress( Character &you ) override;

        // Viewport lock: restore zoom and clear Character viewport state.
        void restore_viewport( Character &you );

        const std::unordered_set<tripoint_abs_ms> &get_coord_set() const {
            return coord_set;
        }
        const std::vector<tripoint_abs_ms> &get_dropoff_coords() const {
            return dropoff_coords;
        }

        // Viewport lock state -- serialized for save/load zoom restoration
        bool viewport_was_active = false;
        int viewport_saved_zoom = DEFAULT_TILESET_ZOOM;

    private:
        std::vector<item_location> other_activity_items;
        // Items we've picked up and are queued to drop at their sorted destination
        std::vector<item_location> picked_up_stuff;
        // Place(s) that the current stuff can be dropped off at.
        std::vector<tripoint_abs_ms> dropoff_coords;
        bool pickup_failure_reported = false;
        bool spillable_skip_reported = false; // NOLINT(cata-serialize)
        // Tracks whether current batch used virtual pickup (items left on cart).
        // Batch-scoped: captured and cleared in pre-loop section of stage_do.
        bool virtual_pickup_active = false;
        // Source tiles where routing failed or cart blocked pickup this cycle.
        // Cleared when player position or grab state changes (per stage_think).
        // Destination reachability is probed fresh per-source in stage_do.
        std::unordered_set<tripoint_abs_ms> unreachable_sources; // NOLINT(cata-serialize)

        // State for position-based clearing of unreachable_sources.
        // When position or grab orientation changes, sources are re-probed.
        tripoint_abs_ms last_think_position; // NOLINT(cata-serialize)
        object_type last_think_grab_type = object_type::NONE; // NOLINT(cata-serialize)
        tripoint_rel_ms last_think_grab_point; // NOLINT(cata-serialize)
        // Forces a clear on first stage_think call (fresh construction or deserialization).
        // Avoids edge case where default-initialized values match real game state.
        bool force_clear_unreachable = true; // NOLINT(cata-serialize)
        // Persists across do_turn calls so batching fires even when the initial
        // pickup exhausted moves. Reset after the batching check evaluates.
        bool picked_up_this_pass = false; // NOLINT(cata-serialize)
        // Worst terrain tile on route to destination for drag feasibility checks.
        // Computed once when dropoff_coords is first populated in stage_do,
        // persists across do_turn re-entries within the same source.
        std::optional<tripoint_bub_ms> drag_worst_tile; // NOLINT(cata-serialize)

        // Returns all picked up items to the source tile and clears sorting state.
        // Used when routing to a destination fails.
        void return_items_to_source( Character &you, const tripoint_bub_ms &src_bub );
};

#endif // CATA_SRC_ACTIVITY_ACTOR_DEFINITIONS_H
