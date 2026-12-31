#pragma once
#ifndef CATA_SRC_ITEM_H
#define CATA_SRC_ITEM_H

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "calendar.h"
#include "cata_lazy.h"
#include "cata_utility.h"
#include "character_id.h"
#include "coordinates.h"
#include "craft_command.h"
#include "craft_reservation.h"
#include "crafting_enums.h"
#include "enum_bitset.h"
#include "enums.h"
#include "flat_set.h"
#include "global_vars.h"
#include "gun_mode.h"
#include "io_tags.h"
#include "item_components.h"
#include "item_contents.h"
#include "item_location.h"
#include "item_pocket.h"
#include "item_tname.h"
#include "item_uid.h"
#include "material.h"
#include "math_parser_diag_value.h"
#include "pocket_type.h"
#include "point.h"
#include "requirements.h"
#include "rng.h"
#include "safe_reference.h"
#include "type_id.h"
#include "units.h"
#include "value_ptr.h"
#include "visitable.h"

class Character;
class Creature;
class JsonObject;
class JsonOut;
struct desired_wakeup;
enum class item_wakeup_kind : uint8_t;
class book_proficiency_bonuses;
class enchant_cache;
class enchantment;
class gun_type_type;
class gunmod_location;
class item;
class iteminfo_query;
class map;
class monster;
class nc_color;
class optional_vpart_position;
class recipe;
class relic;
class vehicle;
struct armor_portion_data;
struct islot_comestible;
struct itype;
struct itype_variant_data;
struct pocket_consumption_entry;
struct mtype;
struct part_material;
template<typename T>
class ret_val;
template <typename T> struct enum_traits;

namespace enchant_vals
{
enum class mod : int;
} // namespace enchant_vals

using bodytype_id = std::string;
class body_part_set;
class item_category;
enum class side : int;
enum clothing_mod_type : int;
struct damage_instance;
struct damage_unit;
struct fire_data;
struct islot_armor;
struct use_function;

struct light_emission {
    unsigned short luminance;
    short width;
    short direction;
};
extern light_emission nolight;

/**
 *  Value and metadata for one property of an item
 *
 *  Contains the value of one property of an item, as well as various metadata items required to
 *  output that value.  This is used primarily for user output of information about an item, for
 *  example in the various inventory menus.  See @ref item::info() for the main example of how a
 *  class desiring to provide user output might obtain a class of this type.
 *
 *  As an example, if the item being queried was a piece of clothing, then several properties might
 *  be returned.  All would have sType "ARMOR".  There would be one for the coverage stat with
 *  sName "Coverage: ", another for the warmth stat with sName "Warmth: ", etc.
 */
struct iteminfo {
    public:
        /** Category of item that owns this iteminfo.  See @ref item_category. */
        std::string sType;

        /** Main text of this property's name */
        std::string sName;

        /** Formatting text to be placed between the name and value of this item. */
        std::string sFmt;

        /** Numerical value of this property. Set to -999 if no compare value is present */
        std::string sValue;

        /** Internal double floating point version of value, for numerical comparisons */
        double dValue;

        /** Same as dValue, adjusted for the minimum unit (for numerical comparisons) */
        double dUnitAdjustedVal;

        /** Flag indicating type of sValue.  True if integer, false if single decimal */
        bool is_int;

        /** Flag indicating whether a newline should be printed after printing this item */
        bool bNewLine;

        /** Reverses behavior of red/green text coloring; smaller values are green if true */
        bool bLowerIsBetter;

        /** Whether to print sName.  If false, use for comparisons but don't print for user. */
        bool bDrawName;

        /** Whether to print a sign on positive values */
        bool bShowPlus;

        /** Flag indicating decimal with three points of precision.  */
        bool three_decimal;

        /** info is ASCII art (prefer monospaced font) */
        bool bIsArt;

        /** info is displayed as a table */
        bool isTable;

        enum flags {
            no_flags = 0,
            is_decimal = 1 << 0, ///< Print as decimal rather than integer
            is_three_decimal = 1 << 1, ///< Print as decimal with three points of precision
            no_newline = 1 << 2, ///< Do not follow with a newline
            lower_is_better = 1 << 3, ///< Lower values are better for this stat
            no_name = 1 << 4, ///< Do not print the name
            show_plus = 1 << 5, ///< Use a + sign for positive values
            is_art = 1 << 6, ///< is ascii art (prefer monospaced font)
            is_table = 1 << 7, ///< is displayed as table
        };

        /**
         *  @param Type The item type of the item this iteminfo belongs to.
         *  @param Name The name of the property this iteminfo describes.
         *  @param Fmt Formatting text desired between item name and value
         *  @param Flags Additional flags to customize this entry
         *  @param Value Numerical value of this property, -999 for none.
         */
        iteminfo( const std::string &Type, const std::string &Name, const std::string &Fmt = "",
                  flags Flags = no_flags, double Value = -999, double UnitVal = 0 );
        iteminfo( const std::string &Type, const std::string &Name, flags Flags );
        iteminfo( const std::string &Type, const std::string &Name, double Value, double UnitVal = 0 );
};

template<>
struct enum_traits<iteminfo::flags> {
    static constexpr bool is_flag_enum = true;
};

iteminfo vol_to_info( const std::string &type, const std::string &left,
                      const units::volume &vol, int decimal_places = 2, bool lower_is_better = true );
iteminfo weight_to_info( const std::string &type, const std::string &left,
                         const units::mass &weight, int decimal_places = 2, bool lower_is_better = true );

inline bool is_crafting_component( const item &component );

struct stacking_info {
    tname::segment_bitset bits;
    // NOLINTNEXTLINE(google-explicit-constructor)
    operator bool() const {
        return bits.all();
    }
};

class item
{
    public:
        using FlagsSetType = cata::flat_set<flag_id>;

        item();

        item( item && ) noexcept;
        item( const item & );
        item &operator=( item && ) noexcept;
        item &operator=( const item & );

        explicit item( const itype_id &id, time_point turn = calendar::turn, int qty = -1 );
        explicit item( const itype *type, time_point turn = calendar::turn, int qty = -1 );

        /** Suppress randomization and always start with default quantity of charges */
        struct default_charges_tag {};
        item( const itype_id &id, time_point turn, default_charges_tag );
        item( const itype *type, time_point turn, default_charges_tag );

        /** Default (or randomized) charges except if counted by charges then only one charge */
        struct solitary_tag {};
        item( const itype_id &id, time_point turn, solitary_tag );
        item( const itype *type, time_point turn, solitary_tag );

        /** For constructing in-progress crafts */
        item( const recipe *rec, int qty, item_components items, std::vector<item_comp> selections,
              bool should_add_faults = false );

        /** For constructing in-progress disassemblies */
        item( const recipe *rec, int qty, item &component );

        ~item();

        /** Return a pointer-like type that's automatically invalidated if this
         * item is destroyed or assigned-to */
        safe_reference<item> get_safe_reference();

        /** Persistent unique identifier for this item instance.
         * Returns const ref to avoid triggering item_uid's copy-generates-new semantics. */
        const item_uid &uid() const {
            return uid_;
        }

        /**
         * Filter converting this instance to another type preserving all other aspects
         * @param new_type the type id to convert to
         * @param carrier A pointer to the character that's carrying the item, nullptr if none, which is the default.
         * @return same instance to allow method chaining
         */
        item &convert( const itype_id &new_type, Character *carrier = nullptr );

        /**
         * Filter converting this instance to the inactive type
         * If the item is either inactive or cannot be deactivated is a no-op
         * @param ch character currently possessing or acting upon the item (if any)
         * @param alert whether to display any messages
         * @return same instance to allow method chaining
         */
        item &deactivate( Character *ch = nullptr, bool alert = true );

        /** Filter converting instance to active state */
        item &activate();

        /**
         * Invoke use function on a thrown item that had "ACT_ON_RANGED_HIT" flag.
         * The function is called on the spot where the item landed.
         * @param pos position
         * @return true if the item was destroyed (exploded)
         */
        bool activate_thrown( const tripoint_bub_ms &pos );

        /**
         * Add or remove energy from a battery.
         * If adding the specified energy quantity would go over the battery's capacity fill
         * the battery and ignore the remainder.
         * If adding the specified energy quantity would reduce the battery's charge level
         * below 0 do nothing and return how far below 0 it would have gone.
         * @param qty energy quantity to add (can be negative)
         * @return 0 valued energy quantity on success
         */
        units::energy mod_energy( const units::energy &qty );

        /**
         * Filter setting the ammo for this instance
         * Any existing ammo is removed. If necessary a magazine is also added.
         * @param ammo specific type of ammo (must be compatible with item ammo type)
         * @param qty maximum ammo (capped by item capacity) or negative to fill to capacity
         * @return same instance to allow method chaining
         */
        item &ammo_set( const itype_id &ammo, int qty = -1 );

        /**
         * Filter removing all ammo from this instance
         * If the item is neither a tool, gun nor magazine is a no-op
         * For items reloading using magazines any empty magazine remains present.
         */
        item &ammo_unset();

        /**
         * Set item damage constrained by [@ref degradation and @ref max_damage].
         */
        void set_damage( int qty );

        /**
        * Same as set_damage, but bypasses any checks and just sets value to desired level
        */
        void force_set_damage( int qty );
        /**
         * Set item degradation constrained by [0 and @ref max_damage].
         * If item damage is lower it is raised up to @ref degradation.
         */
        void set_degradation( int qty );

        /**
         * Splits a count-by-charges item always leaving source item with minimum of 1 charge
         * @param qty number of required charges to split from source
         * @return new instance containing exactly qty charges or null item if splitting failed
         */
        item split( int qty );

        /**
         * Make a corpse of the given monster type.
         * The monster type id must be valid (see @ref MonsterGenerator::get_all_mtypes).
         *
         * The turn parameter sets the birthday of the corpse, in other words: the turn when the
         * monster died. Because corpses are removed from the map when they reach a certain age,
         * one has to be careful when placing corpses with a birthday of 0. They might be
         * removed immediately when the map is loaded without been seen by the player.
         *
         * The name parameter can be used to give the corpse item a name. This is
         * used instead of the monster type name ("corpse of X" instead of "corpse of bear").
         *
         * With the default parameters it makes a human corpse, created at the current turn.
         */
        /*@{*/
        static item make_corpse( const mtype_id &mt = string_id<mtype>::NULL_ID(),
                                 time_point turn = calendar::turn, const std::string &name = "", int upgrade_time = -1 );
        /*@}*/
        /**
         * @return The monster type associated with this item (@ref corpse). It is usually the
         * type that this item is made of (e.g. corpse, meat or blood of the monster).
         * May return a null-pointer.
         */
        const mtype *get_mtype() const;
        /**
         * Sets the monster type associated with this item (@ref corpse). You must not pass a
         * null pointer.
         * TODO: change this to take a reference instead.
         */
        void set_mtype( const mtype *m );
        /**
         * Whether this is a corpse item. Corpses always have valid monster type (@ref corpse)
         * associated (@ref get_mtype return a non-null pointer) and have been created
         * with @ref make_corpse.
         */
        bool is_corpse() const;
        /**
         * Whether this is a corpse that can be revived.
         */
        bool can_revive() const;
        /**
         * Whether this corpse should revive now. Note that this function includes some randomness,
         * the return value can differ on successive calls.
         * @param pos The location of the item (see REVIVE_SPECIAL flag).
         */
        bool ready_to_revive( map &here, const tripoint_bub_ms &pos ) const;

        bool is_money() const;
    private:
        bool is_money( const std::set<ammotype> &ammo ) const;
    public:

        bool is_cash_card() const;

        bool is_estorage() const;
        /** Above, along with checks for power, browsed, use action */
        bool is_estorage_usable( const Character &who ) const;
        bool is_estorable() const;
        bool is_estorable_exclusive() const;
        bool is_browsed() const;
        void set_browsed( bool browsed );
        /** @return if item can be copied as an e-file */
        bool is_ecopiable() const;
        /** @return if all contained e - files are browsed, or if this item is browsed */
        bool efiles_all_browsed() const;
        /** @return current total electronic memory size of current item */
        units::ememory ememory_size() const;
        /** @return total electronic memory size of the first E_FILE_STORAGE pocket */
        units::ememory total_ememory() const;
        /** @return total electronic memory size of all contained e-files on this e-device */
        units::ememory occupied_ememory() const;
        /** @return remaining electronic memory on this e-device */
        units::ememory remaining_ememory() const;
        /** Returns the recipe catalog for this item if it exists, otherwise returns nullptr */
        item *get_recipe_catalog();
        const item *get_recipe_catalog() const;
        /** Returns the photo gallery for this item if it exists, otherwise returns nullptr */
        item *get_photo_gallery();
        const item *get_photo_gallery() const;
        /** @return total number of photos this item holds */
        int total_photos() const;
        /** @return does this item have category `software`?*/
        bool is_software() const;

        /**
         * Checks whether the item's components (and sub-components if deep_search) are food items
         * Used for calculating nutrients of crafted food
         */
        bool made_of_any_food_components( bool deep_search = false ) const;

        /**
         * A heuristic on whether it's a good idea to use this as a melee weapon.
         * Used for nicer messages only.
         */
        bool is_maybe_melee_weapon() const;

        /**
         * Returns whether this weapon does any damage type suitable for diamond coating.
         */
        bool has_edged_damage() const;

        /**
         * Returns a symbol for indicating the current dirt or fouling level for a gun.
         */
        std::string dirt_symbol() const;

        /**
         * Returns a symbol for indicating the overheat level for a gun.
         */
        std::string overheat_symbol() const;

        /**
         * Returns a symbol indicating the current degradation of the item.
         */
        std::string degradation_symbol() const;

        /**
         * Returns the default color of the item (e.g. @ref itype::color).
         */
        nc_color color() const;
        /**
         * Returns the color of the item depending on usefulness for the player character,
         * e.g. differently if it is an unread book or a spoiling food item etc.
         * This should only be used for displaying data, it should not affect game play.
         */
        nc_color color_in_inventory( const Character *ch = nullptr ) const;
        /**
         * Returns the base color, overridden when this item has a fault with a defined severity.
         */
        nc_color get_fault_color( nc_color base_color ) const;
        /**
         * Return the (translated) item name.
         * @param quantity used for translation to the proper plural form of the name, e.g.
         * returns "rock" for quantity 1 and "rocks" for quantity > 0.
         * @param segments determines which tname elements are included
         */
        std::string tname( unsigned int quantity = 1,
                           tname::segment_bitset const &segments = tname::default_tname,
                           bool color_faults = false ) const;
        std::string tname( unsigned int quantity, bool with_prefix, bool color_faults = false ) const;
        static std::string tname( const itype_id &id, unsigned int quantity = 1,
                                  tname::segment_bitset const &segments = tname::default_tname );
        std::string display_money( unsigned int quantity, unsigned int total,
                                   const std::optional<unsigned int> &selected = std::nullopt ) const;
        /**
         * Returns the item name and the charges or contained charges (if the item can have
         * charges at all). Calls @ref tname with given quantity and with_prefix being true.
         */
        std::string display_name( unsigned int quantity = 1, bool color_faults = false ) const;

        std::vector<iteminfo> get_info( bool showtext ) const;
        std::vector<iteminfo> get_info( bool showtext, int batch ) const;
        std::vector<iteminfo> get_info( const iteminfo_query *parts, int batch ) const;

        /**
         * Return all the information about the item and its type.
         *
         * This includes the different
         * properties of the @ref itype (if they are visible to the player). The returned string
         * is already translated and can be *very* long.
         * @param showtext If true, shows the item description, otherwise only the properties item type.
         */
        std::string info( bool showtext = false ) const;

        /**
         * Return all the information about the item and its type, and dump to vector.
         *
         * This includes the different
         * properties of the @ref itype (if they are visible to the player). The returned string
         * is already translated and can be *very* long.
         * @param showtext If true, shows the item description, otherwise only the properties item type.
         * @param iteminfo The properties (encapsulated into @ref iteminfo) are added to this vector,
         * the vector can be used to compare them to properties of another item.
         */
        std::string info( bool showtext, std::vector<iteminfo> &iteminfo ) const;

        /**
         * Return all the information about the item and its type, and dump to vector.
         *
         * This includes the different
         * properties of the @ref itype (if they are visible to the player). The returned string
         * is already translated and can be *very* long.
         * @param showtext If true, shows the item description, otherwise only the properties item type.
         * @param iteminfo The properties (encapsulated into @ref iteminfo) are added to this vector,
         * the vector can be used to compare them to properties of another item.
         * @param batch The batch crafting number to multiply data by
         */
        std::string info( bool showtext, std::vector<iteminfo> &iteminfo, int batch ) const;

        /**
         * Return all the information about the item and its type, and dump to vector.
         *
         * This includes the different
         * properties of the @ref itype (if they are visible to the player). The returned string
         * is already translated and can be *very* long.
         * @param parts controls which parts of the iteminfo to return.
         * @param info The properties (encapsulated into @ref iteminfo) are added to this vector,
         * the vector can be used to compare them to properties of another item.
         * @param batch The batch crafting number to multiply data by
         */
        std::string info( std::vector<iteminfo> &info, const iteminfo_query *parts = nullptr,
                          int batch = 1 ) const;
        /** Type specific helper functions for info() that should probably be in itype(). */
        void basic_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                         bool debug ) const;
        void debug_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                         bool debug ) const;
        void med_info( const item *med_item, std::vector<iteminfo> &info, const iteminfo_query *parts,
                       int batch, bool debug ) const;
        void food_info( const item *food_item, std::vector<iteminfo> &info, const iteminfo_query *parts,
                        int batch, bool debug ) const;
        void rot_info( const item *food_item, std::vector<iteminfo> &info, const iteminfo_query *parts,
                       int batch, bool debug ) const;
        void magazine_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                            bool debug ) const;
        void ammo_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                        bool debug ) const;
        std::string print_compatible_mags_or_flags() const;
        void gun_info( const item *mod, std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                       bool debug ) const;
        void gunmod_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                          bool debug ) const;
        void armor_protection_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                                    bool debug, const sub_bodypart_id &sbp = sub_bodypart_id() ) const;
        void armor_material_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                                  bool debug, const sub_bodypart_id &sbp = sub_bodypart_id() ) const;
        void armor_attribute_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                                   bool debug, const sub_bodypart_id &sbp = sub_bodypart_id() ) const;
        void pet_armor_protection_info( std::vector<iteminfo> &info, const iteminfo_query *parts ) const;
        void armor_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                         bool debug ) const;
        void animal_armor_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                                bool debug ) const;
        void armor_fit_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                             bool debug ) const;
        void book_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                        bool debug ) const;
        void battery_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                           bool debug ) const;
        void tool_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                        bool debug ) const;
        void actions_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                           bool debug ) const;
        void component_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                             bool debug ) const;
        void enchantment_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                               bool debug ) const;
        void repair_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                          bool debug ) const;
        void disassembly_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                               bool debug ) const;
        void qualities_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                             bool debug ) const;
        void use_methods_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int, bool ) const;
        void bionic_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                          bool debug ) const;
        void melee_combat_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                                bool debug ) const;
        void contents_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                            bool debug ) const;
        void properties_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                              bool debug ) const;
        void ascii_art_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                             bool debug ) const;
        void final_info( std::vector<iteminfo> &info, const iteminfo_query *parts, int batch,
                         bool debug ) const;

        /**
         * @return human readable, translated string.
         */
        static std::string layer_to_string( layer_level data );

        /**
         * Calculate all burning calculations, but don't actually apply them to item.
         * DO apply them to @ref fire_data argument, though.
         * @return Amount of "burn" that would be applied to the item.
         */
        float simulate_burn( fire_data &frd ) const;
        /** The burn that @ref burn would apply to the item; 0 for an UNBREAKABLE item. */
        float burn_amount( fire_data &frd ) const;
        /** Burns the item. Returns true if the item was destroyed. */
        bool burn( fire_data &frd );

        // Returns the category of this item, regardless of contents.
        const item_category &get_category_shallow() const;
        // Returns the dominant category of items inside this one.
        // "can of meat" would be food, instead of container.
        const item_category &get_category_of_contents( int depth = 0, int maxdepth = 2 ) const;

        class reload_option
        {
            public:
                reload_option() = default;

                reload_option( const reload_option & );
                reload_option &operator=( const reload_option & );

                reload_option( const Character *who, const item_location &target, const item_location &ammo,
                               int pocket_index );

                // pocket_index sentinel: defer well choice to reload runtime.
                static constexpr int POCKET_FALLBACK = -1;

                const Character *who = nullptr;
                item_location target;
                item_location ammo;
                bool is_reload_one = false;
                // MAGAZINE_WELL index in target->contents, or POCKET_FALLBACK.
                int pocket_index = POCKET_FALLBACK;

                int qty() const {
                    return qty_;
                }
                void qty( int val );

                int moves() const;

                explicit operator bool() const {
                    return who && target && ammo && qty_ > 0;
                }
            private:
                int qty_ = 0;
                int max_qty = INT_MAX;
        };

        /**
         * Reload item using ammo from location returning true if successful
         * @param u Player doing the reloading
         * @param ammo Location of ammo to be reloaded
         * @param qty caps reloading to this (or fewer) units
         * @param pocket_index Optional index in this->contents identifying
         *        which MAGAZINE_WELL pocket to reload. Negative falls
         *        through to first-compatible-well selection.
         */
        bool reload( Character &u, item_location ammo, int qty, int pocket_index = -1 );
        // is this speedloader compatible with this item?
        bool allows_speedloader( const itype_id &speedloader_id ) const;

        template<typename Archive>
        void io( Archive & );
        using archive_type_tag = io::object_archive_tag;

        void serialize( JsonOut &json ) const;
        void deserialize( const JsonObject &data );

        const std::string &symbol() const;
        /**
         * Returns the monetary value of an item.
         * If `practical` is false, returns pre-Cataclysm market value,
         * otherwise returns approximate post-cataclysm value.
         */
        int price( bool practical ) const;

        /**
         * Returns the monetary value of an item by itself.
         * If `practical` is false, returns pre-Cataclysm market value,
         * otherwise returns approximate post-cataclysm value.
         */
        int price_no_contents( bool practical, std::optional<int> price_override = std::nullopt ) const;

        /**
         * Whether two items should stack when displayed in an inventory menu.
         * This is different from stacks_with, when two previously non-stackable
         * items are now stackable and mergeable because, for example, they
         * reaches the same temperature. This is necessary to avoid misleading
         * stacks like "3 items-count-by-charge (5)".
         */
        bool display_stacked_with( const item &rhs, bool check_components = false ) const;
        /**
         * Check whether each element of tname::segments stacks, ie. whether the respective
         * pieces of information are considered equal for display purposes
         *
         * stacking_info is implicitly convertible to bool and will be true only if ALL segments stack
         */
        stacking_info stacks_with( const item &rhs, bool check_components = false,
                                   bool combine_liquid = false, bool check_cat = false,
                                   int depth = 0, int maxdepth = 2, bool precise = false ) const;

        /**
         * Whether the two items have same contents.
         * Checks the contents and the contents of the contents.
         */
        bool same_contents( const item &rhs ) const;

        /**
         * Whether item is the same as `rhs` for RLE compression purposes.
         * Essentially a stricter version of `stacks_with`.
         * @return true if items are same, i.e. *this is "equal" to `item(rhs)`
         * @note false negative results are OK
         * @note must be transitive
         */
        bool same_for_rle( const item &rhs ) const;
        /** combines two items together if possible. returns false if it fails. */
        bool combine( const item &rhs );
        bool can_combine( const item &rhs ) const;
        /**
         * Merge charges of the other item into this item.
         * @return true if the items have been merged, otherwise false.
         * Merging is only done for items counted by charges (@ref count_by_charges) and
         * items that stack together (@ref stacks_with).
         */
        bool merge_charges( const item &rhs );

        /**
         * Total weight of an item accounting for all contained/integrated items.
         * @param include_contents if true include weight of contained items.
         * @param integral if true return effective weight if this item was integrated into another.
         */
        units::mass weight( bool include_contents = true, bool integral = false ) const;

        /**
         * Total volume of an item accounting for all contained/integrated items
         * NOTE: Result is rounded up to next nearest milliliter when working with stackable (@ref count_by_charges) items that have fractional volume per charge.
         * If trying to determine how many of an item can fit in a given space, @ref charges_per_volume should be used instead.
         * @param integral if true return effective volume if this item was integrated into another
         * @param ignore_contents if true return effective volume for the item alone, ignoring its contents
         * @param charges_in_vol if specified, get the volume for this many charges instead of current charges
         */
        units::volume volume( bool integral = false, bool ignore_contents = false,
                              int charges_in_vol = -1 ) const;

        units::length length() const;
        units::length barrel_length() const;
        units::length sawn_off_reduction() const;

        /**
         * Simplified, faster volume check for when processing time is important and exact volume is not.
         * NOTE: Result is rounded up to next nearest milliliter when working with stackable (@ref count_by_charges) items that have fractional volume per charge.
         * If trying to determine how many of an item can fit in a given space, @ref charges_per_volume should be used instead.
         */
        units::volume base_volume() const;

        /** Volume check for corpses, helper for base_volume(). */
        units::volume corpse_volume( const mtype *corpse ) const;

        /**
         * Volume to subtract when the item is collapsed or folded.
         * @result positive value when the item increases in volume when wielded and 0 if no change.
         */
        units::volume collapsed_volume_delta() const;

        /** Required strength to be able to successfully lift the item unaided by equipment */
        int lift_strength() const;

        /**
         * @name Melee
         *
         * The functions here assume the item is used in melee, even if it's a gun or not a weapon at
         * all. Because the functions apply to all types of items, several of the is_* functions here
         * may return true for the same item. This only indicates that it can be used in various ways.
         */
        /*@{*/
        /**
         * Base number of moves (@ref Creature::moves) that a single melee attack with this items
         * takes. The actual time depends heavily on the attacker, see melee.cpp.
         */
        int attack_time( const Character &you ) const;

        /** Damage of given type caused when this item is used as melee weapon */
        int damage_melee( const damage_type_id &dt ) const;

        /** All damage types this item deals when used in melee (no skill modifiers etc. applied). */
        damage_instance base_damage_melee() const;
        /** All damage types this item deals when thrown (no skill modifiers etc. applied). */
        damage_instance base_damage_thrown() const;

        /**
         * Calculate the item's effective damage per second past armor when wielded by a
         * character against a monster.
         */
        double effective_dps( const Character &guy, Creature &mon ) const;
        /**
         * calculate effective dps against a stock set of monsters.  by default, assume g->u
         * is wielding
         * for_display - include monsters intended for display purposes
         * for_calc - include monsters intended for evaluation purposes
         * for_display and for_calc are inclusive
         */
        std::map<std::string, double> dps( bool for_display, bool for_calc, const Character &guy ) const;
        std::map<std::string, double> dps( bool for_display, bool for_calc ) const;
        /** return the average dps of the weapon against evaluation monsters */
        double average_dps( const Character &guy ) const;

        /**
         * Whether the character needs both hands to wield this item.
         */
        bool is_two_handed( const Character &guy ) const;

        /** Is this item an effective melee weapon for the given damage type? */
        bool is_melee( const damage_type_id &dt ) const;

        /**
         * Is this item an effective melee weapon for any damage type?
         * @see item::is_gun().
         * @note an item can be both a gun and melee weapon concurrently.
         */
        bool is_melee() const;

        /**
         * The most relevant skill used with this melee weapon. Can be "null" if this is not a weapon.
         * Note this function returns null if the item is a gun for which you can use gun_skill() instead.
         */
        skill_id melee_skill() const;
        /*@}*/

        /*
         * Max range of melee attack this weapon can be used for.
         * First value is horizontal range, latter is vertical range
         * Accounts for character's abilities and installed gun mods.
         * Guaranteed to be at least 1
         */
        std::pair<int, int> reach_range( const Character &guy ) const;

        /*
         * Max range of melee attack this weapon can be used for in its current state.
         * First value is horizontal range, latter is vertical range
         * Accounts for character's abilities and installed gun mods.
         * Guaranteed to be at least 1
         */
        std::pair<int, int> current_reach_range( const Character &guy ) const;

        /**
         * Sets time until activation for an item that will self-activate in the future.
         */
        void set_countdown( int num_turns );

        /**
         * Consumes specified charges (or fewer) from this and any contained items
         * @param what specific type of charge required, e.g. 'battery'
         * @param qty maximum charges to consume. On return set to number of charges not found (or zero)
         * @param used filled with duplicates of each item that provided consumed charges
         * @param pos position at which the charges are being consumed
         * @param filter Must return true for use to occur.
         * @return true if this item should be deleted (count-by-charges items with no remaining charges)
         */
        bool use_charges( const item_location &self, const itype_id &what, int &qty, std::list<item> &used,
                          const tripoint_bub_ms &pos, const std::function<bool( const item & )> &filter = return_true<item>,
                          bool in_tools = false );

        /**
         * Invokes item type's @ref itype::drop_action.
         * This function can change the item.
         * @param pos Where is the item being placed. Note: the item isn't there yet.
         * @return true if the item was destroyed during placement.
         */
        bool on_drop( const tripoint_bub_ms &pos );

        /**
         * Invokes item type's @ref itype::drop_action.
         * This function can change the item.
         * @param pos Where is the item being placed. Note: the item isn't there yet.
         * @param map A map object associated with that position.
         * @return true if the item was destroyed during placement.
         */
        bool on_drop( const tripoint_bub_ms &pos, map &map );

        /**
         * Consume a specific amount of items of a specific type.
         * This includes this item, and any of its contents (recursively).
         * @see item::use_charges - this is similar for items, not charges.
         * @param it Type of consumable item.
         * @param quantity How much to consumed.
         * @param used On success all consumed items will be stored here.
         * @param filter Must return true for use to occur.
         */
        bool use_amount( item_location self, const itype_id &it, int &quantity, std::list<item> &used,
                         const std::function<bool( const item & )> &filter = return_true<item> );

        /** Permits filthy components, should only be used as a helper in creating filters */
        bool allow_crafting_component() const;

        /** Seal the item's pockets. Used for crafting and spawning items. */
        bool seal();

        bool all_pockets_sealed() const;
        bool any_pockets_sealed() const;
        /**
         * Whether this is a container. Note that container does not necessarily means it's
         * suitable for liquids.
         */
        bool is_container() const;
        /** Whether it is a container, and if it is has some restrictions */
        bool is_container_with_restriction() const;
        /** Whether it is a container with only one pocket, and if it is has some restrictions */
        bool is_single_container_with_restriction() const;
        /** Whether contents has a pocket with @param pk_type type. */
        bool has_pocket_type( pocket_type pk_type ) const;
        bool has_any_with( const std::function<bool( const item & )> &filter,
                           pocket_type pk_type ) const;

        /** True if every pocket is rigid or we have no pockets */
        bool all_pockets_rigid() const;

        bool container_type_pockets_empty() const;

        std::vector<item_pocket *> get_pockets( const std::function<bool( const item_pocket &pocket )> &
                                                include_pocket );
        std::vector<const item_pocket *> get_pockets( const
                std::function<bool( const item_pocket &pocket )> &
                include_pocket ) const;
        /** Get all CONTAINER/is_standard_type/ablative/etc pockets that are part of this item */
        std::vector<const item_pocket *> get_container_pockets() const;
        std::vector<item_pocket *> get_container_pockets();
        std::vector<const item_pocket *> get_standard_pockets() const;
        std::vector<item_pocket *> get_standard_pockets();
        std::vector<item_pocket *> get_ablative_pockets();
        std::vector<const item_pocket *> get_ablative_pockets() const;
        std::vector<const item_pocket *> get_container_and_mod_pockets() const;
        std::vector<item_pocket *> get_container_and_mod_pockets();
        /**
         * Updates the pockets of this item to be correct based on the mods that are installed.
         * Pockets which are modified that contain an item will be spilled
         * NOTE: This assumes that there is always one and only one pocket where ammo goes (mag or mag well)
         */
        void update_modified_pockets();
        /** debugmsg if a mod references an unknown host pocket id, or two live pockets
         *  share an id (by-id targeting then nondeterministic). */
        void validate_mod_pocket_refs() const;
        /**
         * For pocket update stuff.
         * @return which pocket @contained is in.
         * return a nullptr if the item is not contained, and print a debug message.
         */
        item_pocket *contained_where( const item &contained );
        const item_pocket *contained_where( const item &contained ) const;
        /** Whether this is a container which can be used to store liquids. */
        bool is_watertight_container() const;
        /** Whether this item has no contents at all. */
        bool is_container_empty() const;
        /**
         * Whether this item has no more free capacity for its current content.
         * @param allow_bucket Allow filling non-sealable containers
         */
        bool is_container_full( bool allow_bucket = false ) const;

        /**
         * Whether the magazine pockets of this item have room for additional items
         */
        bool is_magazine_full() const;

        /**
         * Fill item with an item up to @amount number of items. This works for any item with container pockets.
         * @param contained item to fill the container with.
         * @param amount Amount to fill item with, capped by remaining capacity
         * @param unseal_pockets If true, unseal the final pocket thar contained fill with if it is sealed
         * @param allow_sealed Allow filling contained into a sealed pocket
         * @param ignore_settings Ignore each pocket's setting
         * @param into_bottom Insert item to pocket content list end
         * @param allow_nested Allow fill contained nested pocket in item's pockets
         * @returns amount of contained that was put into it
         */
        int fill_with( const item &contained, int amount = INFINITE_CHARGES,
                       bool unseal_pockets = false,
                       bool allow_sealed = false,
                       bool ignore_settings = false,
                       bool into_bottom = false,
                       bool allow_nested = true,
                       Character *carrier = nullptr );

        /**
         * How much more of this liquid (in charges) can be put in this container.
         * If this is not a container (or not suitable for the liquid), it returns 0.
         * Note that mixing different types of liquid is not possible.
         * Also note that this works for guns and tools that accept liquid ammo.
         * @param liquid Liquid to check capacity for
         * @param allow_bucket Allow filling non-sealable containers
         * @param err Message to print if no more material will fit
         */
        int get_remaining_capacity_for_liquid( const item &liquid, bool allow_bucket = false,
                                               rem_cap_return *err = nullptr ) const;
        int get_remaining_capacity_for_liquid( const item &liquid, const Character &p,
                                               rem_cap_return *err = nullptr ) const;

        /**
         * Returns total capacity of pockets belonging to this item
         */
        units::volume get_volume_capacity( const std::function<bool( const item_pocket & )> &include_pocket
                                           =
                                               item_pocket::ok_default_containers ) const;
        units::volume get_volume_capacity_recursive( const std::function<bool( const item_pocket & )> &
                include_pocket,
                const std::function<bool( const item_pocket & )> &check_pocket_tree,
                units::volume &out_volume_expansion ) const;
        units::mass get_total_weight_capacity( bool unrestricted_pockets_only = false ) const;

        units::volume get_remaining_volume( const std::function<bool( const item_pocket & )> &include_pocket
                                            =
                                                item_pocket::ok_default_containers ) const;
        units::volume get_remaining_volume_recursive( const std::function<bool( const item_pocket & )> &
                include_pocket,
                const std::function<bool( const item_pocket & )> &check_pocket_tree,
                units::volume &out_volume_expansion ) const;
        units::mass get_remaining_weight_capacity( bool unrestricted_pockets_only = false ) const;

        units::volume get_contents_volume( const std::function<bool( const item_pocket & )> &include_pocket
                                           =
                                               item_pocket::ok_default_containers ) const;
        units::mass get_total_contained_weight( bool unrestricted_pockets_only = false ) const;

        /**
         * Return capacity of the biggest pocket. Ignore blacklist restrictions etc.
         *
         * Useful for quick can_contain rejection.
         */
        units::volume get_biggest_pocket_capacity() const;

        bool has_unrestricted_pockets() const;

        /**
         * Return the abstract 'size' of the pocket.
         * Used for attaching to molle items.
         */
        int get_pocket_size() const;

        /**
         * Returns true if the item can be attached with PALS straps
         */
        bool can_attach_as_pocket() const;
        /**
         * @return the move cost of taking @it out of this container.
         * Should only be used from item_location if possible, to account for
         * player inventory handling penalties from traits.
         */
        int obtain_cost( const item &it ) const;
        /** @return the move cost of storing @it into a CONTAINER pocket of this container. */
        int insert_cost( const item &it ) const;

        /**
         * Puts the given item into this one. When @p quiet is true, failure
         * returns silently instead of triggering a debugmsg.
         */
        ret_val<void> put_in( const item &payload, pocket_type pk_type,
                              bool unseal_pockets = false, Character *carrier = nullptr,
                              bool quiet = false );
        // Leaves `payload` untouched if insertion fails.
        ret_val<void> put_in( item &&payload, pocket_type pk_type,
                              bool unseal_pockets = false, Character *carrier = nullptr,
                              bool quiet = false );
        void force_insert_item( const item &it, pocket_type pk_type );
        void force_insert_item( item &&it, pocket_type pk_type );

        /**
         * Returns this item into its default container. If it does not have a default container,
         * returns this. It's intended to be used like \code newitem = newitem.in_its_container();\endcode
         * qty <= 0 means the current quantity of the item will be used. Any quantity exceeding the capacity
         * of the container will be ignored.
         */
        item in_its_container( int qty = 0 ) const;
        item in_container( const itype_id &container_type, int qty = 0, bool sealed = true,
                           const std::string &container_variant = "" ) const;
        void add_automatic_whitelist();
        void clear_automatic_whitelist();

        /**
         * True if item and its contents have any uses.
         * @param contents_only Set to true to ignore the item itself and check only its contents.
         */
        bool item_has_uses_recursive( bool contents_only = false ) const;

        /*@{*/
        /**
         * Funnel related functions. See weather.cpp for their usage.
         */
        bool is_funnel_container( units::volume &bigger_than ) const;
        void add_rain_to_container( int charges = 1 );
        /*@}*/

        /**
         * Returns true if this item itself is of at least quality level
         * This version is non-recursive and does not check the item contents.
         */
        bool has_quality_nonrecursive( const quality_id &qual, int level = 1 ) const;

        /**
         * Return the level of a given quality the tool may have, or INT_MIN if it
         * does not have that quality, or lacks enough charges to have that quality.
         * This version is non-recursive and does not check the item contents.
         * @param strict_boiling True if containers must be empty to have BOIL quality
         */
        int get_quality_nonrecursive( const quality_id &id, bool strict_boiling = true ) const;

        /**
         * Return the level of a given quality the tool may have, or INT_MIN if it
         * does not have that quality, or lacks enough charges to have that quality.
         * This version is recursive and will check the item contents as well.
         * @param strict_boiling True if containers must be empty to have BOIL quality
         */
        int get_quality( const quality_id &id, bool strict_boiling = true ) const;
        /**
         * Speed modifier for a quality this item provides at >= level.
         * Mirrors get_quality() resolution: inherent, charged (if crafter provided),
         * BOIL special case, contained items.
         * Returns 1.0f if item doesn't qualify or has no speed modifier.
         */
        float get_quality_speed( const quality_id &id, int level,
                                 const Character *crafter = nullptr ) const;

        /**
         * Return true if this item's type is counted by charges
         * (true for stackable, ammo, or non-solid comestible)
         */
        bool count_by_charges() const;

        /**
         * Compress liquids and counted-by-charges items into one item.
         * They are added together on the map anyway and handle_liquid
         * should only be called once to put it all into a container at once.
         */
        void compress_charges_or_liquid( int &compcount );

        /**
         * If count_by_charges(), returns charges, otherwise 1
         */
        int count() const;
        bool craft_has_charges() const;

        /**
         * Modify the charges of this item, only use for items counted by charges!
         * The item must have enough charges for this (>= quantity) and be counted
         * by charges.
         * @param mod How many charges should be removed.
         */
        void mod_charges( int mod );

        /**
         * Store items current location into spawn_location, if flag PRESERVE_SPAWN_LOC is present. Works
         * recursively.
         */
        void preserve_location( const tripoint_abs_ms &location );

        /**
         * Returns rate of rot (rot/h) at the given temperature
         */
        float calc_hourly_rotpoints_at_temp( const units::temperature &temp ) const;

        /**
         * Accumulate rot of the item since last rot calculation.
         * This function should not be called directly. since it does not have all the needed checks or temperature calculations.
         * If you need to calc rot of item call process_temperature_rot instead.
         * @param time Time point to which rot is calculated
         * @param temp Temperature at which the rot is calculated
         */
        void calc_rot( units::temperature temp, float spoil_modifier, const time_duration &time_delta );

        /**
         * This is part of a workaround so that items don't rot away to nothing if the smoking rack
         * is outside the reality bubble.
         * @param processing_duration
         */
        void calc_rot_while_processing( time_duration processing_duration );

        /**
         * Update temperature for things like food
         * Update rot for things that perish
         * All items that rot also have temperature
         * @param insulation Amount of insulation item has from surroundings
         * @param pos The current position
         * @param carrier The current carrier
         * @param flag to specify special temperature situations
         * @return true if the item is fully rotten and is ready to be removed
         */
        bool process_temperature_rot( float insulation, const tripoint_bub_ms &pos, map &here,
                                      Character *carrier,
                                      temperature_flag flag = temperature_flag::NORMAL, float spoil_modifier = 1.0f,
                                      bool watertight_container = false );

        /** Set the item to HOT and resets last_temp_check */
        void heat_up();

        /** Set the item to COLD and resets last_temp_check*/
        void cold_up();

        /** Sets the item temperature and item energy from new temperature and resets last_temp_check */
        void set_item_temperature( units::temperature new_temperature );

        /** Sets the item to new temperature and energy based new specific energy (J/g) and resets last_temp_check*/
        void set_item_specific_energy( const units::specific_energy &specific_energy );

        /**
         * Get the thermal energy of the item in Joules.
         */
        float get_item_thermal_energy() const;

        /** reset the last_temp_check used when crafting new items and the like */
        void reset_temp_check();

        int get_comestible_fun() const;

        /** whether an item is perishable (can rot) */
        bool goes_bad() const;

        /** Get the shelf life of the item*/
        time_duration get_shelf_life() const;

        /** Get @ref rot value relative to shelf life (or 0 if item does not spoil) */
        double get_relative_rot() const;

        /** Set current item @ref rot relative to shelf life (no-op if item does not spoil) */
        void set_relative_rot( double val );

        void set_rot( time_duration val );

        /**
         * Set item @ref rot to a random value. If the item is a container
         * (such as MRE) - processes its contents recursively.
         */
        void randomize_rot();

        /**
         * Get minimum time for this item or any of its contents to rot, ignoring
         * fridge. If this item is a container, its spoil multiplier is taken into
         * account, but the spoil multiplier of the parent container of this item,
         * if any, is not.
         *
         * If this item does not rot and none of its contents rot either, the function
         * returns INT_MAX - N,
         *
         * where N is
         * 3 for food,
         * 2 for medication,
         * 1 for other comestibles,
         * 0 otherwise.
         */
        int spoilage_sort_order() const;

        /** an item is fresh if it is capable of rotting but still has a long shelf life remaining */
        bool is_fresh() const {
            return goes_bad() && get_relative_rot() < 0.1;
        }

        /** an item is about to become rotten when shelf life has nearly elapsed */
        bool is_going_bad() const {
            return get_relative_rot() > 0.9;
        }

        /** returns true if item is now rotten after all shelf life has elapsed */
        bool rotten() const {
            return get_relative_rot() > 1.0;
        }

        /**
         * Whether the item has enough rot that it should get removed.
         * Regular shelf life perishable foods rot away completely at 2x shelf life. Corpses last 10 days
         * @return true if the item has enough rot to be removed, false otherwise.
         */
        bool has_rotten_away() const;

        /** remove frozen tag and if it takes freezerburn, applies mushy/rotten */
        void apply_freezerburn();

        time_duration get_rot() const {
            return rot;
        }
        void mod_rot( const time_duration &val ) {
            rot += val;
        }

        bool is_smokable() const;

        /** Time for this item to be fully fermented. */
        time_duration brewing_time() const;
        /** The results of fermenting this item. */
        const std::map<std::pair<itype_id, std::string>, int> &brewing_results() const;

        /** Time for this item to be fully fermented. */
        time_duration composting_time() const;
        /** The results of fermenting this item. */
        const std::map<std::pair<itype_id, std::string>, int> &composting_results() const;

        /**
         * Detonates the item and adds remains (if any) to drops.
         * Returns true if the item actually detonated,
         * potentially destroying other items and invalidating iterators.
         * Should NOT be called on an item on the map, but on a local copy.
         */
        bool detonate( const tripoint_bub_ms &p, std::vector<item> &drops );

        bool will_explode_in_fire() const;

        /**
         * @name Material(s) of the item
         *
         * Each item is made of one or more materials (@ref material_type). Materials have
         * properties that affect properties of the item (e.g. resistance against certain
         * damage types).
         *
         * Additionally, items have a phase property (@ref phase_id). This is independent of
         * the material types (there can be solid items made of X and liquid items made of the same
         * material).
         *
         * Corpses inherit the material of the monster type.
         */
        /*@{*/
        /**
         * Get a material reference to a random material that this item is made of.
         * This might return the null-material, you may check this with @ref material_type::ident.
         * Note that this may also return a different material each time it's invoked (if the
         * item is made from several materials).
         */
        const material_type &get_random_material() const;
        /**
         * Get the basic (main) material of this item. May return the null-material.
         * This is the material with the highest "portion" value.
         */
        const material_type &get_base_material() const;
        /**
         * The ids of all the materials this is made of.
         * This may return an empty map.
         * The returned map does not contain the null id.
         */
        const std::map<material_id, int> &made_of() const;
        /**
         * The ids of the materials a specific portion is made of. The specific
         * portion is the part of the armour covering the specified body part.
         * This may return an empty vector.
         * The returned vector does not contain the null id.
         */
        std::vector<const part_material *> armor_made_of( const bodypart_id &bp ) const;
        std::vector<const part_material *> armor_made_of( const sub_bodypart_id &bp ) const;
        /**
         * Same as @ref made_of(), but returns the @ref material_type directly.
         */
        std::vector<const material_type *> made_of_types() const;
        /**
         * Check we are made of at least one of a set (e.g. true if at least
         * one item of the passed in set matches any material).
         * @param mat_idents Set of material ids.
         */
        bool made_of_any( const std::set<material_id> &mat_idents ) const;
        /**
         * Check we are made of only the materials (e.g. false if we have
         * one material not in the set or no materials at all).
         * @param mat_idents Set of material ids.
         */
        bool only_made_of( const std::set<material_id> &mat_idents ) const;
        /**
         * Check we are made of this material (e.g. matches at least one
         * in our set.)
         * @return The portion of this item made up by the material
         */
        int made_of( const material_id &mat_ident ) const;
        /**
         * Check we can repair with this material (e.g. matches at least one
         * in our set.)
         */
        bool can_repair_with( const material_id &mat_ident ) const;
        /**
         * Are we solid, liquid, gas, plasma?
         */
        bool made_of( phase_id phase ) const;
        bool made_of_from_type( phase_id phase ) const;
        /**
         * Returns a list of components used to craft this item or the default
         * components if it wasn't player-crafted.
         */
        std::vector<item_comp> get_uncraft_components() const;
        /**
         * Whether the items is conductive.
         */
        bool conductive() const;
        /**
         * Whether the items is flammable. (Make sure to keep this in sync with
         * fire code in fields.cpp)
         * @param threshold Item is flammable if it provides more fuel than threshold.
         */
        bool flammable( int threshold = 0 ) const;

        /**
         * Helper function to retrieve any applicable resistance bonuses from item mods.
         * @param dmg_type Damage type.
         * @return Amount of additional modded resistance.
         */
        float get_clothing_mod_val_for_damage_type( const damage_type_id &dmg_type ) const;

        /**
         * Helper function to check whether a damage_type can damage items for forward-declared
         * damage_type.
         */
        bool damage_type_can_damage_items( const damage_type_id &dmg_type ) const;

        /**
         * Resistance against different damage types (@ref damage_type).
         * Larger values means more resistance are thereby better, but there is no absolute value to
         * compare them to. The values can be interpreted as chance (@ref one_in) of damaging the item
         * when exposed to the type of damage.
         * @param dmg_type The type of incoming damage
         * @param to_self If this is true, it returns item's own resistance, not one it gives to wearer.
         * @param bodypart_target The bodypart_id or sub_bodypart_id of the target bodypart.
         * @param resist_value A supplied roll against coverage for physical attacks. A value of -1 causes rolls
         *                     against each item material individually. For environmental type damage such as
         *                     fire and acid, this value can be used to allow hypothetical calculations for
         *                     environmental protection items such as gas masks.
         */
        /*@{*/

        template<typename bodypart_target = bodypart_id>
        float resist( const damage_type_id &dmg_type, bool to_self = false,
                      const bodypart_target &bp = bodypart_target(),
                      int resist_value = 0 ) const;

    private:
        float _resist( const damage_type_id &dmg_type, bool to_self = false, int resist_value = 0,
                       bool bp_null = true,
                       const std::vector<const part_material *> &armor_mats = {},
                       float avg_thickness = 1.0f ) const;
        /**
         * Handles the special rules regarding environmental type damage such as fire and acid.
         * Currently does not damage items as damage to items from fire is handled elsewhere, and
         * acid is currently not intended to cause item damage.
         * @param dmg_type The type of incoming damage
         * @param to_self If this is true, it returns item's own resistance, not one it gives to wearer.
         * @param bodypart_target The bodypart_id or sub_bodypart_id of the target bodypart.
         * @param base_env_resist Will override the base environmental
         * resistance (to allow hypothetical calculations for gas masks).
         */
        float _environmental_resist( const damage_type_id &dmg_type, bool to_self = false,
                                     int base_env_resist = 0,
                                     bool bp_null = true,
                                     const std::vector<const part_material *> &armor_mats = {} ) const;
        /*@}*/
    public:

        /**
         * Breathability is the ability of a fabric to allow moisture vapor to be transmitted through the material.
         * range 0 - 100 (no breathability - full breathability)
         * takes as a value the body part to check
         * @return armor data consolidated breathability
         */
        int breathability( const bodypart_id &bp ) const;
        int breathability() const;

        /**
         * Assuming that specified du hit the armor, reduce du based on the item's resistance to the
         * damage type. This will never reduce du.amount below 0.
         * roll is normally set to 0 which means all materials protect for legacy
         * giving a roll between 0-99 will influence the covered materials with a fixed roll
         * giving a roll of -1 (< 0) will mean each material is rolled individually
         */
        void mitigate_damage( damage_unit &du, const bodypart_id &bp = bodypart_id(), int roll = 0 ) const;
        void mitigate_damage( damage_unit &du, const sub_bodypart_id &bp, int roll = 0 ) const;

        /**
         * Returns resistance to being damaged by attack against the item itself.
         * Calculated from item's materials.
         * @param worst If this is true, the worst resistance is used. Otherwise the best one.
         */
        int chip_resistance( bool worst = false, const bodypart_id &bp = bodypart_id() ) const;

        /** How much damage has the item sustained? */
        int damage() const;

        /** How much degradation has the item accumulated? */
        int degradation() const;

        /** Set a random degradation within [0, damage). Used when spawning the item. */
        void rand_degradation();

        /** @see itype::damage_level(). */
        int damage_level( bool precise = false ) const;

        /** Whether activation of an item should be successful based on it's damage level and chance
        * Note that it does not perform any activation: that's up to the caller. Also, it's based
        * on damage only, without any considerations for faults.
        */
        bool activation_success() const;

        /** Multiplier for attack speed from item's faults. Always 1.0 if faults aren't present. */
        double attack_time_modifier_from_faults() const;
        /** Modifiy melee weapon damage to account for item's damage, faults. */
        float damage_adjusted_melee_weapon_damage( float value, const damage_type_id &dt ) const;
        /** Modifiy gun damage to account for item's damage. */
        float damage_adjusted_gun_damage( float value ) const;
        /** Modifiy armor resist to account for item's damage. */
        float damage_adjusted_armor_resist( float value, const damage_type_id &dmg_type ) const;

        /** @return 0 if item is count_by_charges() or 4000 ( value of itype::damage_max_ ). */
        int max_damage() const;

        /**
         * Return how many damage levels can be repaired on this item.
         * Example: item with  100 damage returns 1 (  100 -> 0 ).
         * Example: item with 2100 damage returns 3 ( 2100 -> 1100 -> 100 -> 0 ).
         */
        int repairable_levels() const;

        /** @return 1 for undamaged items or remaining hp divided by max hp in range [0, 1). */
        float get_relative_health() const;

        /**
         * Apply damage to const itemrained by @ref min_damage and @ref max_damage
         * @param qty maximum amount by which to adjust damage (negative permissible)
         * @param holder character who is wearing/wielding/carrying this item, used to
         *               surface a player-facing fault message when the avatar owns it.
         *               Pass nullptr (default) for silent application.
         * @return whether item should be destroyed
         */
        bool mod_damage( int qty, const Character *holder = nullptr );

        /**
         * Same as mod_damage( itype::damage_scale ), advances item to next damage level
         * @param holder see mod_damage. Pass nullptr (default) for silent application.
         * @return whether item should be destroyed
         */
        bool inc_damage( const Character *holder = nullptr );

        enum class armor_status {
            UNDAMAGED,
            DAMAGED,
            DESTROYED,
            TRANSFORMED
        };

        /**
         * Damage related logic for armor items, wraps mod_damage with needed logic
         * This version is for items with durability
         * @param holder see mod_damage. Pass nullptr (default) for silent application.
         * @return the state of the armor
         */
        armor_status damage_armor_durability( damage_unit &du, damage_unit &premitigated,
                                              const bodypart_id &bp,
                                              double enchant_multiplier = 1,
                                              const Character *holder = nullptr );

        /**
         * Damage related logic for armor items that warp and transform instead of degrading.
         * Items such as ablative plates are considered with this.
         * @return the state of the armor
         */
        armor_status damage_armor_transforms( damage_unit &du, double enchant_multiplier = 1 ) const;

        /** @return colorize()-ed damage indicator as string, e.g. "<color_green>++</color>". */
        std::string damage_indicator() const;

        /**
         * Provides a prefix for the durability state of the item.
         * With ITEM_HEALTH set to:
         *     "bars": returns a symbol with color tag already applied.
         *     "descriptions": returns an adjective.
         *     "both": returns a symbol as well as an adjective.
         * if include_intact is true, this provides a string for the corner case of a player
         *     with ITEM_HEALTH set to "descriptions", but we need still a string for some reason.
         */
        std::string durability_indicator( bool include_intact = false ) const;

        /** If possible to repair this item what tools could potentially be used for this purpose? */
        const std::set<itype_id> &repaired_with() const;

        /**
         * Check whether the item has been marked (by calling mark_as_used_by_player)
         * as used by this specific player.
         */
        bool already_used_by_player( const Character &p ) const;
        /**
         * Marks the item as being used by this specific player, it remains unmarked
         * for other players. The player is identified by its id.
         */
        void mark_as_used_by_player( const Character &p );
        /** Marks the item as filthy, so characters with squeamish trait can't wear it.
        */
        bool is_filthy() const;
        /**
         * This is called once each turn. It's usually only useful for active items,
         * but can be called for inactive items without problems.
         * It is recursive, and calls process on any contained items.
         * @param carrier The player / npc that carries the item. This can be null when
         * the item is not carried by anyone (laying on ground)!
         * @param pos The location of the item on the map, same system as
         * @ref player::pos used. If the item is carried, it should be the
         * location of the carrier.
         * @param activate Whether the item should be activated (true), or
         * processed as an active item.
         * @param spoil_multiplier_parent is the spoilage multiplier passed down from any parent item
         * @return true if the item has been destroyed by the processing. The caller
         * should than delete the item wherever it was stored.
         * Returns false if the item is not destroyed.
         */
        bool process( map &here, Character *carrier, const tripoint_bub_ms &pos,
                      const item_location &loc, float insulation = 1,
                      temperature_flag flag = temperature_flag::NORMAL, float spoil_multiplier_parent = 1.0f,
                      bool watertight_container = false, bool recursive = true );

        bool leak( map &here, Character *carrier, const tripoint_bub_ms &pos,
                   item_pocket *pocke = nullptr );

        // Producer for the wakeup scheduler.  Default empty.  `loc` lets
        // producers vary their wakeups by where the item lives.
        std::vector<desired_wakeup> enumerate_scheduled_wakeups( const item_location &loc ) const;

        // Idempotent: receiving (kind, now) twice must not corrupt state.
        void actualize_scheduled( item_wakeup_kind kind, time_point now,
                                  const item_location &loc );

        struct link_data {
            /// State of the link's source connection, the end usually represented by the device/cable item itself. @ref link_state.
            link_state source = link_state::no_link;
            /// State of the link's target connection, the end represented by t_abs_pos. @ref link_state.
            link_state target = link_state::no_link;
            /// A safe reference to the link's target vehicle. Will recreate itself whenever possible.
            safe_reference<vehicle> t_veh; // NOLINT(cata-serialize)
            /// Absolute position of the linked target vehicle/appliance.
            tripoint_abs_ms t_abs_pos = tripoint_abs_ms::invalid;
            /// The linked part's mount offset on the target vehicle.
            point_rel_ms t_mount = point_rel_ms::zero;
            /// Absolute position of the link's source cable item when the length was last checked.
            tripoint_abs_ms s_abs_pos = tripoint_abs_ms::invalid; // NOLINT(cata-serialize)
            /// The last turn process_link was called on this cable. Used to find how much time the cable spends outside the reality bubble.
            time_point last_processed = calendar::turn;
            /// The current slack of the cable.
            int length = 0;
            /// The maximum length of the cable.
            int max_length = 2;
            /// The cable's power capacity in watts, affects battery charge rate.
            int charge_rate = 0;
            /// (this) out of 1.0 chance to successfully add 1 charge every charge interval.
            float efficiency = 0.0f;
            /// How long it takes to charge 1 kW, the unit batteries use.
            int charge_interval = 0;

            void serialize( JsonOut &jsout ) const;
            void deserialize( const JsonObject &data );
        };
        /// Disconnecting a cable beyond this length will leave it unspooled, requiring respooling to be usable again.
        static const int LINK_RESPOOL_THRESHOLD = 6;

        /// Gets the item's link data, initializing it if needed. Will throw an error if used on items that fail can_link_up().
        /// To avoid unnecessary link_data initialization, simple boolean link functions should be used instead if possible.
        item::link_data &link();
        const item::link_data &link() const;
        /// Returns true if the item has valid link_data. Does not mean the link actually connects to anything; use has_no_links() for that.
        bool has_link_data() const;
        /// Returns true if the item is/has a cable that can link up to other things. Should usually be called before using link().
        bool can_link_up() const;

        /// Returns true if either of the link's ends have the specified state.
        bool link_has_state( link_state state ) const;
        /// Returns true if both of the item's link connections match the specified states.
        /// link_state::automatic will always match.
        bool link_has_states( link_state source, link_state target ) const;
        /// Returns true if the item has no active link, or if both link states are link_state::no_link.
        bool has_no_links() const;

        /// Name to use for describing the link, whether it's its own item, like "extension cord", or secondary, like "smart phone's cable".
        std::string link_name() const;

        /**
         * @brief Initializes the item's link_data and starts a connection to the specified vehicle position.
         * @param linked_vp An optional_vpart_position to connect the item to.
         * @param link_type What type of connection to make. If set to link_state::automatic, will automatically determine which type to use. Defaults to link_state::no_link.
         * @return true if the item was successfully connected.
         */
        ret_val<void> link_to( const optional_vpart_position &linked_vp,
                               link_state link_type = link_state::no_link );
        /**
         * @brief Initializes the item's link_data and starts a connection between the first specified vehicle position and the second.
         * @param first_linked_vp An optional_vpart_position to connect the item to first.
         * @param second_linked_vp An optional_vpart_position to connect the item to second.
         * @param link_type What type of connection to make. If set to link_state::automatic, will automatically determine which type to use. Defaults to link_state::no_link.
         * @return true if the item was successfully connected.
         */
        ret_val<void> link_to( const optional_vpart_position &first_linked_vp,
                               const optional_vpart_position &second_linked_vp,
                               link_state link_type = link_state::no_link );
        /**
         * @brief Initializes the item's link_data and starts a connection to the specified vehicle and mount point.
         * @param veh The vehicle to connect the item to.
         * @param mount The mount point of the part being connected to.
         * @param link_type What type of connection to make. If set to link_state::automatic, will automatically determine which type to use. Defaults to link_state::no_link.
         * @return true if the item was successfully connected.
         */
        ret_val<void> link_to( vehicle &veh, const point_rel_ms &mount,
                               link_state link_type = link_state::no_link );

        /**
         * @brief Updates all parts of the item's link_data that don't have to do with its connection. Initializes the link if needed.
         * @brief * max_length is set to the sum of the cable and all its extensions' lengths.
         * @brief * efficiency is set to the product of the cable and all its extensions' efficiencies multiplied together.
         */
        void update_link_traits();

        /**
         * @return The link's current length.
         * @return `-1` if the item has link_data but needs reeling.
         * @return `-2` if the item has no active link.
         */
        int link_length() const;

        /**
         * @return The item's maximum possible link length, including extensions. Item doesn't need an active link.
         * @return `-2` if the item has no active link or extensions.
         */
        int max_link_length() const;

        /**
         * Value used for sorting linked items in inventory lists.
         */
        int link_sort_key() const;

        /**
         * Resets a cable item back to its initial state.
         * @param unspool_if_too_long If true, a long-enough cable will be put into an unspooled state instead of being fully reset.
         * @param p Set to character that's holding the linked item, nullptr if none.
         * @param vpart_index The index of the vehicle part the cable is attached to, so it can have `linked_flag` removed.
         * @param * At -1, the default, this function will look up the index itself. At -2, skip modifying the part's flags entirely.
         * @param loose_message If there should be a notification that the link was disconnected.
         * @param cable_position Position of the linked item, used to determine if the player can see the link becoming loose.
         * @return True if the cable should be deleted.
         */
        bool reset_link( bool unspool_if_too_long = true, Character *p = nullptr, int vpart_index = -1,
                         bool loose_message = false, tripoint_bub_ms cable_position = tripoint_bub_ms::zero );

        /**
         * @brief Exchange power between an item's batteries and the vehicle/appliance it's linked to.
         * @brief A positive link().charge_rate will charge the item at the expense of the vehicle,
         * while a negative link().charge_rate will charge the vehicle at the expense of the item.
         *
         * @param linked_veh The vehicle the item is connected to.
         * @param turns_elapsed The number of turns the link has spent outside the reality bubble. Default 1.
         * @return The amount of power given or taken to be displayed; ignores turns_elapsed and inefficiency.
         */
        int charge_linked_batteries( vehicle &linked_veh, int turns_elapsed = 1 );

        /**
         * Whether the item should be processed (by calling @ref process).
         */
        bool needs_processing() const;
        /**
         * The rate at which an item should be processed, in number of turns between updates.
         */
        int processing_speed() const;
        static constexpr int NO_PROCESSING = 10000;
        /**
         * Process and apply artifact effects. This should be called exactly once each turn, it may
         * modify character stats (like speed, strength, ...), so call it after those have been reset.
         * @param carrier The character carrying the artifact, can be null.
         * @param pos The location of the artifact (should be the player location if carried).
         */
        void process_relic( Character *carrier, const tripoint_bub_ms &pos );

        void overwrite_relic( const relic &nrelic );

        // Most of the is_whatever() functions call the same function in our itype
        bool is_null() const; // True if type is NULL, or points to the null item (id == 0)
        bool is_comestible() const;
        bool is_food() const;                // Ignoring the ability to eat batteries, etc.
        bool is_food_container() const;      // Ignoring the ability to eat batteries, etc.
        bool is_ammo_container() const; // does this item contain ammo? (excludes magazines)
        bool is_medication() const;            // Is it a medication that only pretends to be food?
        bool is_medical_tool() const;
        bool is_bionic() const;
        bool is_magazine() const;
        bool is_battery() const;
        bool is_vehicle_battery() const;
        bool is_ammo_belt() const;
        bool is_holster() const;
        bool is_ammo() const;
        // is this armor for a pet creature?  if on_pet is true, returns false if a pet isn't
        // wearing it
        bool is_pet_armor( bool on_pet = false ) const;
        bool is_armor() const;
        bool is_book() const;
        bool is_map() const;
        bool is_salvageable() const;
        bool is_disassemblable() const;
        bool is_craft() const;

        bool is_deployable() const;
        bool is_tool() const;
        bool is_transformable() const;
        bool is_relic() const;
        bool is_same_relic( item const &rhs ) const;
        bool is_same_temperature( item const &rhs ) const;
        bool is_bucket_nonempty() const;

        bool is_brewable() const;
        bool is_compostable() const;
        bool is_engine() const;
        bool is_wheel() const;
        bool is_fuel() const;
        bool is_toolmod() const;

        bool is_irremovable() const;

        /** Returns true if the item is identifiable */
        bool is_identifiable() const;

        /** Returns true if the item is broken and can't be activated or used in crafting */
        bool is_broken() const;

        /** Returns true if the item is broken or will be broken on activation */
        bool is_broken_on_active() const;

        bool has_temperature() const;

        /** Returns true if the item is SOLID and of type LIQUID. */
        bool is_frozen_liquid() const;

        /** Returns empty string if the book teach no skill */
        std::string get_book_skill() const;

        /** Returns specific heat of the item (J/g K). */
        float get_specific_heat_liquid() const;
        float get_specific_heat_solid() const;

        /** Returns latent heat of the item (J/g) */
        float get_latent_heat() const;

        units::temperature get_freeze_point() const;

        void set_last_temp_check( const time_point &pt );

        /** How resistant clothes made of this material are to wind (0-100) */
        int wind_resist() const;

        /** Return faults that can potentially occur with this item. */
        std::set<fault_id> faults_potential() const;

        std::set<fault_id> faults_potential_of_type( const std::string &fault_type ) const;

        /** Returns the total area of this wheel or 0 if it isn't one. */
        int wheel_area() const;

        /** Returns energy of single unit of this item as fuel for an engine. */
        units::energy fuel_energy() const;
        /** Returns the string of the id of the terrain that pumps this fuel, if any. */
        std::string fuel_pump_terrain() const;

        /**
         * returns whether any of the pockets is compatible with the specified item.
         * Does not check if the item actually fits volume/weight wise
         * Only checks CONTAINER, MAGAZINE and MAGAZINE WELL pockets
         * @param it the item being put in
         */
        ret_val<void> is_compatible( const item &it ) const;

        /**
         * Can the pocket contain the specified item?
         * @param it the item being put in
         * @param nested whether or not the current call is nested (used recursively).
         * @param ignore_pkt_settings whether to ignore pocket autoinsert settings
         * @param ignore_non_container_pocket ignore magazine pockets, such as weapon magazines
         * @param remaining_parent_volume the amount of space in the parent pocket,
         * @param allow_nested whether nested pockets should be checked
         * needed to make sure we don't try to nest items which can't fit in the nested pockets
         */
        /*@{*/
        ret_val<void> can_contain( const item &it, bool nested = false,
                                   bool ignore_rigidity = false,
                                   bool ignore_pkt_settings = true,
                                   bool ignore_non_container_pocket = false,
                                   const item_location &parent_it = item_location(),
                                   units::volume remaining_parent_volume = 10000000_ml,
                                   bool allow_nested = true ) const;
        ret_val<void> can_contain( const item &it, int &copies_remaining, bool nested = false,
                                   bool ignore_rigidity = false,
                                   bool ignore_pkt_settings = true,
                                   bool ignore_non_container_pocket = false,
                                   const item_location &parent_it = item_location(),
                                   units::volume remaining_parent_volume = 10000000_ml,
                                   bool allow_nested = true ) const;
        ret_val<void> can_contain( const itype &tp ) const;
        ret_val<void> can_contain_partial( const item &it ) const;
        ret_val<void> can_contain_partial( const item &it, int &copies_remaining,
                                           bool nested = false ) const;
        ret_val<void> can_contain_directly( const item &it ) const;
        ret_val<void> can_contain_partial_directly( const item &it ) const;
        /*@}*/
        /**
         * Return an item_location and a pointer to the best pocket that can contain the item @it.
         * if param allow_nested=true, Check all items contained in every pocket of CONTAINER pocket type,
         * otherwise, only check this item's pockets.
         * @param it the item that function will find the best pocket that can contain it
         * @param this_loc location of it
         * @param avoid item that will be avoided in recursive lookup item pocket
         * @param allow_sealed allow use sealed pocket
         * @param ignore_settings ignore pocket setting
         * @param nested whether the current call is nested (used recursively).
         * @param ignore_rigidity ignore pocket rigid
         * @param allow_nested whether nested pockets should be checked
         */
        std::pair<item_location, item_pocket *> best_pocket( const item &it, item_location &this_loc,
                const item *avoid = nullptr, bool allow_sealed = false, bool ignore_settings = false,
                bool nested = false, bool ignore_rigidity = false, bool allow_nested = true );

        units::length max_containable_length( bool unrestricted_pockets_only = false ) const;
        units::length min_containable_length() const;
        units::volume max_containable_volume() const;

        /**
         * Is it ever possible to reload this item?
         * Also checks for reloading installed gunmods
         * @see player::can_reload()
         */
        bool is_reloadable() const;

        /**
         * returns whether the item can be reloaded with the specified item.
         * @param ammo item to be loaded in
         * @param now whether the currently contained ammo/magazine should be taken into account
         */
        bool can_reload_with( const item &ammo, bool now ) const;

        /**
         * Return true if this doesn't have flag NO_UNLOAD, is not empty, is not sealed, is open,
         * and none contents are frozen.
         */
        bool can_unload() const;

        /**
         * Returns true if none of the contents are solid
         */
        bool contains_no_solids() const;

        /** Is it an active grenade or something similar that will hurt us? */
        bool is_dangerous() const;

        /** Is item derived from a zombie? */
        bool is_tainted() const;

        /**
         * Is this item flexible enough to be worn on body parts like antlers?
         */
        bool is_soft() const;

        /** Is any bit of the armor rigid? */
        bool is_rigid() const;
        /** Is any bit of the armor comfortable? */
        bool is_comfortable() const;
        template <typename T>
        bool is_bp_rigid( const T &bp ) const;
        /** Check if rigid and that it only cares about the layer it is on. */
        template <typename T>
        bool is_bp_rigid_selective( const T &bp ) const;
        template <typename T>
        bool is_bp_comfortable( const T &bp ) const;

        /**
         * Set the snippet text (description) of this specific item, using the snippet library.
         * @see snippet_library.
         */
        void set_snippet( const snippet_id &id );

        bool operator<( const item &other ) const;
        /**
         * List of all @ref components in printable form, empty if this item has
         * no components.
         */
        std::string components_to_string() const;

        /** Creates a hash from the itype_ids of this item's @ref components. */
        uint64_t make_component_hash() const;

        /** return the unique identifier of the items underlying type */
        itype_id typeId() const;

        /** Check if item affect fall. */
        bool affects_fall() const;

        /** Flat damage reduction (increase if negative) on fall (some logic may apply). */
        int fall_damage_reduction() const;
        /**
         * Will the item spill if placed into a container?
         */
        bool will_spill() const;
        bool will_spill_if_unsealed() const;
        /**
         * Unloads the item's contents.
         * @param c Character who receives the contents.
         *          If c is the player, liquids will be handled, otherwise they will be spilled.
         * @return If the item is now empty.
         */
        bool spill_contents( Character &c, const item_location &parent_container = item_location::nowhere );
        /**
         * Unloads the item's contents.
         * @param pos Position to dump the contents on.
         * @return If the item is now empty.
         */
        bool spill_contents( const tripoint_bub_ms &pos );
        bool spill_contents( map *here, const tripoint_bub_ms &pos );
        bool spill_open_pockets( Character &guy,
                                 const item_location &parent_container = item_location::nowhere );
        /** Spill items that don't fit in the container. */
        void overflow( map &here, const tripoint_bub_ms &pos,
                       const item_location &loc = item_location::nowhere );

        /**
         * Check if item is a holster and currently capable of storing obj.
         * @param obj object that we want to holster.
         */
        bool can_holster( const item &obj ) const;

        /**
         * Callback when a character starts wearing the item. The item is already in the worn
         * items vector and is called from there.
         */
        void on_wear( Character &p );
        /**
         * Callback when a character takes off an item. The item is still in the worn items
         * vector but will be removed immediately after the function returns
         */
        void on_takeoff( Character &p );

        /**
         * Calculate (but do not deduct) the number of moves required to wield this weapon
         */
        int on_wield_cost( const Character &you ) const;

        /**
         * Callback when a player starts wielding the item. The item is already in the weapon
         * slot and is called from there.
         * @param p player that has started wielding item
         * @param combat wielding for combat purposes
         */
        void on_wield( Character &you, bool combat = true );
        /**
         * Callback when a player starts carrying the item. The item is already in the inventory
         * and is called from there. This is not called when the item is added to the inventory
         * from worn vector or weapon slot. The item is considered already carried.
         */
        void on_pickup( Character &p );
        /**
         * Callback when contents of the item are affected in any way other than just processing.
         */
        void on_contents_changed();

        bool can_use_relic( const Character &guy ) const;
        bool use_relic( Character &guy, const tripoint_bub_ms &pos );
        bool has_relic_recharge() const;
        bool has_relic_activation() const;

        /**
         * Name of the item type (not the item), with proper plural.
         * This is only special when the item itself has a special name ("name" entry in
         * @ref item_tags) or is a named corpse.
         * It's effectively the same as calling @ref nname with the item type id. Use this when
         * the actual item is not meant, for example "The shovel" instead of "Your shovel".
         * Or "The jacket is too small", when it applies to all jackets, not just the one the
         * character tried to wear).
         */
        std::string type_name( unsigned int quantity = 1, bool use_variant = true,
                               bool use_cond_name = true, bool use_corpse = true ) const;

        /**
         * Number of (charges of) this item that fit into the given volume.
         * May return 0 if not even one charge fits into the volume. Only depends on the *type*
         * of this item not on its current charge count.
         *
         * For items not counted by charges, this returns vol / this->volume().
         */
        int charges_per_volume( const units::volume &vol, bool suppress_warning = false ) const;
        int charges_per_weight( const units::mass &m, bool suppress_warning = false ) const;

        /**
         * @name Item variables
         *
         * Item variables can be used to store any value in the item. The storage is persistent,
         * it remains through saving & loading, it is copied when the item is moved etc.
         * Each item variable is referred to by its name, so make sure you use a name that is not
         * already used somewhere.
         */
        /*@{*/
        double get_var( std::string_view key, double default_value ) const;
        std::string get_var( std::string_view key, std::string default_value = {} ) const;
        tripoint_abs_ms get_var( std::string_view key, tripoint_abs_ms default_value ) const;

        void set_var( const std::string &key, diag_value value );
        template <typename... Args>
        void set_var( const std::string &key, Args... args ) {
            set_var( key, diag_value{ std::forward<Args>( args )... } );
        }

        void remove_var( const std::string &key );
        diag_value const &get_value( std::string_view name ) const;
        diag_value const *maybe_get_value( std::string_view name ) const;
        /** Whether the variable is defined at all. */
        bool has_var( std::string_view name ) const;
        /** Erase the value of the given variable. */
        void erase_var( const std::string &name );
        /** Removes all item variables. */
        void clear_vars();
        /*@}*/

        struct extended_photo_def {
            int quality = 0;
            std::string name;
            std::string description;

            void deserialize( const JsonObject &obj );
            void serialize( JsonOut &jsout ) const;
        };
        bool read_extended_photos( std::vector<extended_photo_def> &extended_photos,
                                   std::string_view var_name, bool insert_at_begin ) const;
        void write_extended_photos( const std::vector<extended_photo_def> &, const std::string & );

        /**
         * @name Item flags
         *
         * If you use any new flags, add them to `flags.json`,
         * add a comment to doc/JSON/JSON_FLAGS.md and make sure your new
         * flag does not conflict with any existing flag.
         *
         * Item flags are taken from the item type (@ref itype::item_tags), but also from the
         * item itself (@ref item_tags). The item has the flag if it appears in either set.
         *
         * Gun mods that are attached to guns also contribute their flags to the gun item.
         */
        /*@{*/
        bool has_flag( const flag_id &flag ) const;

        template<typename Container, typename T = std::decay_t<decltype( *std::declval<const Container &>().begin() )>>
        bool has_any_flag( const Container &flags ) const {
            return std::any_of( flags.begin(), flags.end(), [&]( const T & flag ) {
                return has_flag( flag );
            } );
        }

        template<typename Container, typename T = std::decay_t<decltype( *std::declval<const Container &>().begin() )>>
        bool has_any_vitamin( const Container &vitamins ) const {
            return std::any_of( vitamins.begin(), vitamins.end(), [&]( const T & vitamin ) {
                return has_vitamin( vitamin );
            } );
        }

        /**
         * Checks whether item itself has given flag (doesn't check item type or gunmods).
         * Essentially get_flags().count(f).
         * Works faster than `has_flag`
         */
        bool has_own_flag( const flag_id &f ) const;

        /** returns read-only set of flags of this item (not including flags from item type or gunmods) */
        const FlagsSetType &get_flags() const;

        /** returns read-only set of flags of this item that will add prefixes to this item. */
        const FlagsSetType &get_prefix_flags() const;

        /** returns read-only set of flags of this item that will add suffixes to this item. */
        const FlagsSetType &get_suffix_flags() const;

        /** Idempotent filter setting an item specific flag. */
        item &set_flag( const flag_id &flag );

        /** Check if item can have a fault, and if yes, applies it.
         * `force`, if true, bypasses the check and applies the fault item do not define.
         * `holder`, when non-null and indicating the avatar carrying this item,
         * surfaces the fault's "message" JSON (with %s substituted by tname()) to the
         * player log. Pass nullptr (default) for silent application. Some callers that
         * already emit bespoke per-damage text should pass nullptr to avoid duplicates.
         */
        bool set_fault( const fault_id &f_id, bool force = false,
                        const Character *holder = nullptr );

        /** Check if item can have any fault of type, and if yes, applies it.
        * `force`, if true, bypasses the check and applies the fault item do not define.
        * `holder`, see set_fault. Pass nullptr (default) for silent application.
        */
        void set_random_fault_of_type( const std::string &fault_type, bool force = false,
                                       const Character *holder = nullptr );

        /** Removes the fault from the item, if such is presented. Returns true if a fault was removed */
        bool remove_fault( const fault_id &fault_id );

        /** Checks all the faults in item, and if there is any of this type, removes it. */
        void remove_single_fault_of_type( const std::string &fault_type );

        // Check if adding this fault is possible
        bool can_have_fault( const fault_id &f_id );

        /** Idempotent filter removing an item specific flag */
        item &unset_flag( const flag_id &flag );

        /** Idempotent filter recursively setting an item specific flag on this item and its components. */
        item &set_flag_recursive( const flag_id &flag );

        /** Removes all item specific flags. */
        void unset_flags();
        /*@}*/

        /** Does this item have the specified vitamin? */
        bool has_vitamin( const vitamin_id &vitamin ) const;

        std::string get_fault_description( const fault_id &f_id ) const;

        /** Does this item have the specified fault? */
        bool has_fault( const fault_id &fault ) const;

        bool has_fault_of_type( const std::string &fault_type ) const;

        /** Does this item part have a fault with this flag */
        bool has_fault_flag( const std::string &searched_flag ) const;

        /**
         * @name Item properties
         *
         * Properties are specific to an item type so unlike flags the meaning of a property
         * may not be the same for two different item types. Each item type can have multiple
         * properties however duplicate property names are not permitted.
         *
         */
        /*@{*/
        bool has_property( const std::string &prop ) const;
        /**
         * Get typed property for item.
         * Return same type as the passed default value, or string where no default provided.
         */
        std::string get_property_string( const std::string &prop, const std::string &def = "" ) const;
        int64_t get_property_int64_t( const std::string &prop, int64_t def = 0 ) const;
        /*@}*/

        /**
         * @name Light emitting items
         *
         * Items can emit light either through the definition of their type
         * (@ref itype::light_emission) or through an item specific light data (@ref light).
         */
        /*@{*/
        /**
         * Directional light emission of the item.
         * @param luminance The amount of light (see lightmap.cpp)
         * @param width If greater 0, the light is emitted in an arc, this is the angle of it.
         * @param direction The direction of the light arc. In degrees.
         */
        bool getlight( float &luminance, units::angle &width, units::angle &direction ) const;
        /**
         * How much light (see lightmap.cpp) the item emits (it's assumed to be circular).
         */
        int getlight_emit() const;
        /**
         * Whether the item emits any light at all.
         */
        bool is_emissive() const;
        /*@}*/

        /**
         * @name Seed data.
         */
        /*@{*/
        /**
         * Whether this is actually a seed, the seed functions won't be of much use for non-seeds.
         */
        bool is_seed() const;
        /**
         * The name of the plant as it appears in the various informational menus. This should be
         * translated. Returns an empty string for non-seed items.
         */
        std::string get_plant_name() const;
        /*@}*/
        /**
         * @name Armor related functions.
         *
         * The functions here refer to values from @ref islot_armor. They only apply to armor items,
         * those items can be worn. The functions are safe to call for any item, for non-armor they
         * return a default value.
         */
        /*@{*/
        /**
         * Whether this item (when worn) covers the given body part.
         */
        bool covers( const bodypart_id &bp, bool check_ablative_armor = true ) const;
        /**
         * Returns true if all bodyparts of this type are covered
         */
        bool covers( const Character &p, const bp_type &bp_type, bool check_ablative_armor = true ) const;
        /**
         * Whether this item (when worn) covers the given sub body part.
         */
        bool covers( const sub_bodypart_id &bp, bool check_ablative_armor = true ) const;
        /** Do both items overlap a bodypart at all? Return the side that conflicts via rhs. */
        std::optional<side> covers_overlaps( const item &rhs ) const;
        /**
         * Bitset of all covered body parts.
         *
         * If the bit is set, the body part is covered by this
         * item (when worn). The index of the bit should be a body part, for example:
         * @code if( some_armor.get_covered_body_parts().test( bp_head ) ) { ... } @endcode
         * For testing only a single body part, use @ref covers instead. This function allows you
         * to get the whole covering data in one call.
         */
        body_part_set get_covered_body_parts() const;
        /**
         * Bitset of all covered body parts, from a specific side.
         *
         * If the bit is set, the body part is covered by this
         * item (when worn). The index of the bit should be a body part, for example:
         * @code if( some_armor.get_covered_body_parts().test( bp_head ) ) { ... } @endcode
         * For testing only a single body part, use @ref covers instead. This function allows you
         * to get the whole covering data in one call.
         *
         * @param s Specifies the side. Will be ignored for non-sided items.
         */
        body_part_set get_covered_body_parts( side s ) const;

        /**
         * returns a vector of all the sub_body_parts of this item
         */
        std::vector<sub_bodypart_id> get_covered_sub_body_parts() const;

        /**
         * returns a vector of all the sub_body_parts of this item accounting for a specific side
         */
        std::vector<sub_bodypart_id> get_covered_sub_body_parts( side s ) const;

        /**
         * returns true if the item has armor and if it has sub location coverage
         */
        bool has_sublocations() const;

        /**
         * Return true if item is armor and can be worn on different sides of the body.
         */
        bool is_sided() const;
        /**
         *  Returns side item currently worn on. Returns BOTH if item is not sided or no side currently set
         */
        side get_side() const;
        /**
         * Change the side on which the item is worn. Return false if the item is not sided.
         */
        bool set_side( side s );

        /**
         * Swap the side on which the item is worn. Returns false if the item is not sided
         */
        bool swap_side();
        /**
         * Returns if the armor has ablative pockets
         */
        bool is_ablative() const;
        /**
         * Returns if the armor has pockets with additional encumbrance
         */
        bool has_additional_encumbrance() const;
        /**
         * Returns if the armor has pockets with a chance to be ripped off
         */
        bool has_ripoff_pockets() const;
        /**
         * Returns if the armor has pockets with a chance to make noise when moving
         */
        bool has_noisy_pockets() const;
        /**
         * Returns the warmth value that this item has when worn. See player class for temperature
         * related code, or @ref player::warmth. Returned values should be positive. A value
         * of 0 indicates no warmth from this item at all (this is also the default for non-armor).
         */
        int get_warmth() const;
        /** Returns the warmth on the body part of the item on a specific bp. */
        int get_warmth( const bodypart_id &bp ) const;
        /** Clears and fills @p result with the warmth provided by this item for each covered body part. */
        void get_warmth_by_bodypart( std::vector<std::pair<bodypart_id, int>> &result ) const;
        /**
         * Returns the @ref islot_armor::thickness value, or 0 for non-armor. Thickness is are
         * relative value that affects the items resistance against bash / cutting / bullet damage.
         */
        float get_thickness() const;
        /**
         * Returns the average thickness value for the specified bodypart, or 0 for non-armor. Thickness is a
         * relative value that affects the items resistance against bash / cutting / bullet damage.
         */
        float get_thickness( const bodypart_id &bp ) const;
        /**
         * Returns the average thickness value for the specified sub-bodypart, or 0 for non-armor. Thickness
         * is a relative value that affects the items resistance against bash / cutting / bullet damage.
         */
        float get_thickness( const sub_bodypart_id &bp ) const;

        /**
        * Used by items that do not have actual coverage, but has to cover some location still (like tourniquets)
        */
        std::optional<bodypart_id> get_pseudo_cover_location() const;
        /**
         * Returns clothing layer for item.
         */
        std::vector<layer_level> get_layer() const;

        /**
         * Returns clothing layer for body part.
         */
        std::vector<layer_level> get_layer( bodypart_id bp ) const;

        /**
         * Returns clothing layer for sub bodypart .
         */
        std::vector<layer_level> get_layer( sub_bodypart_id sbp ) const;

        /**
         * Returns true if an item has a given layer level on a specific part.
         * matches to any layer within the vector input.
         */
        bool has_layer( const std::vector<layer_level> &ll, const bodypart_id &bp ) const;

        /**
         * Returns true if an item has a given layer level on a specific subpart.
         */
        bool has_layer( const std::vector<layer_level> &ll, const sub_bodypart_id &sbp ) const;

        /**
         * Returns true if an item has any of the given layer levels.
         */
        bool has_layer( const std::vector<layer_level> &ll ) const;

        /**
         * Returns highest layer of an item
         */
        layer_level get_highest_layer( const sub_bodypart_id &sbp ) const;

        enum class cover_type {
            COVER_DEFAULT,
            COVER_MELEE,
            COVER_RANGED,
            COVER_VITALS
        };
        static cover_type get_cover_type( const damage_type_id &type );

        /*
         * Returns the average coverage of each piece of data this item
         */
        int get_avg_coverage( const cover_type &type = cover_type::COVER_DEFAULT ) const;
        // Filtered overload: only counts body parts present in relevant_parts
        int get_avg_coverage( const body_part_set &relevant_parts,
                              const cover_type &type = cover_type::COVER_DEFAULT ) const;
        /**
         * Returns the highest coverage that any piece of data that this item has that covers the bodypart.
         * Values range from 0 (not covering anything) to 100 (covering the whole body part).
         * Items that cover more are more likely to absorb damage from attacks.
         */
        int get_coverage( const bodypart_id &bodypart,
                          const cover_type &type = cover_type::COVER_DEFAULT ) const;

        int get_coverage( const sub_bodypart_id &bodypart,
                          const cover_type &type = cover_type::COVER_DEFAULT ) const;

        enum class encumber_flags : int {
            none = 0,
            assume_full = 1,
            assume_empty = 2
        };

        const armor_portion_data *portion_for_bodypart( const bodypart_id &bodypart ) const;

        const armor_portion_data *portion_for_bodypart( const sub_bodypart_id &bodypart ) const;

        /**
         * Returns the average encumbrance value that this item across all portions
         * Returns 0 if this is can not be worn at all.
         */
        int get_avg_encumber( const Character &, encumber_flags = encumber_flags::none ) const;

        /**
         * Returns the encumbrance value that this item has when worn by given
         * player.
         * Returns 0 if this is can not be worn at all.
         */
        int get_encumber( const Character &, const bodypart_id &bodypart,
                          encumber_flags = encumber_flags::none ) const;

        /**
         * Returns the resistance to environmental effects (@ref islot_armor::env_resist) that this
         * item provides when worn. See @ref player::get_env_resist. Higher values are better.
         * For non-armor it returns 0.
         *
         * @param override_base_resist Pass this to artificially increase the
         * base resistance, so that the function can take care of other
         * modifications to resistance for you. Note that this parameter will
         * never decrease base resistance.
         */
        int get_env_resist( int override_base_resist = 0 ) const;
        /**
         * Returns the base resistance to environmental effects if an item (for example a gas mask)
         * requires a gas filter to operate and this filter is installed. Used in iuse::gasmask to
         * change protection of a gas mask if it has (or don't has) filters. For other applications
         * use get_env_resist() above.
         */
        int get_base_env_resist_w_filter() const;
        /**
         * Whether this is a power armor item. Not necessarily the main armor, it could be a helmet
         * or similar.
         */
        bool is_power_armor() const;

        /**
         * The maximum amount of this item that can be worn at the same time.  Defaults to MAX_WORN_PER_TYPE if not defined for the item.
         */
        int max_worn() const;
        /**
         * If this is an armor item, return its armor data. You should probably not use this function,
         * use the various functions above (like @ref get_storage) to access armor data directly.
         */
        const islot_armor *find_armor_data() const;
        /**
         * Returns true whether this item can be worn only when @param it is worn.
         */
        bool is_worn_only_with( const item &it ) const;
        /**
         * Return true if this item is worn by the player.
         */
        bool is_worn_by_player() const;

        /**
         * @name Pet armor related functions.
         *
         * The functions here refer to values from @ref islot_pet_armor. They only apply to pet
         * armor items, those items can be worn by pets. The functions are safe to call for any
         * item, for non-pet armor they return a default value.
         */
        units::volume get_pet_armor_max_vol() const;
        units::volume get_pet_armor_min_vol() const;
        bodytype_id get_pet_armor_bodytype() const;
        /*@}*/

        /**
         * @name Books
         *
         * Book specific functions, apply to items that are books.
         */
        /*@{*/
        /**
         * translates the vector of proficiency bonuses into the container. returns an empty object if it's not a book
         */
        book_proficiency_bonuses get_book_proficiency_bonuses() const;

        /**
        * An approximation based on weight for how any pages the book has in total.
        * Will be 0 if the item is not a book.
        */
        static int pages_in_book( const itype &type );
        /**
         * How many chapters the book has (if any). Will be 0 if the item is not a book, or if it
         * has no chapters at all.
         * Each reading will "consume" a chapter, if the book has no unread chapters, it's less fun.
         */
        int get_chapters() const;
        /**
         * Get the number of unread chapters. If the item is no book or has no chapters, it returns 0.
         * This is a per-character setting, different characters may have different number of
         * unread chapters.
         */
        int get_remaining_chapters( const Character &u ) const;
        /**
         * Mark one chapter of the book as read by the given player. May do nothing if the book has
         * no unread chapters. This is a per-character setting, see @ref get_remaining_chapters.
         */
        void mark_chapter_as_read( Character &u );
        /**
         * Returns recipes stored on the item (laptops, smartphones, sd cards etc)
         * Filters out !is_valid() recipes
         */
        std::set<recipe_id> get_saved_recipes() const;
        /**
         * Set recipes stored on the item (laptops, smartphones, sd cards etc).
         */
        void set_saved_recipes( const std::set<recipe_id> &recipes );

        /**
        * Generate and save recipes based on memory_card_data
        */
        void generate_recipes();

        /**
         * Enumerates recipes available from this book and the skill level required to use them.
         */
        std::vector<std::pair<const recipe *, int>> get_available_recipes( const Character &u ) const;
        /*@}*/

        /**
         * @name Martial art techniques
         *
         * See martialarts.h for further info.
         */
        /*@{*/
        /**
         * Whether the item supports a specific martial art technique (either through its type, or
         * through its individual @ref techniques).
         */
        bool has_technique( const matec_id &tech ) const;
        /**
         * Returns all the martial art techniques that this items supports.
         */
        std::set<matec_id> get_techniques() const;
        /**
         * Add the given technique to the item specific @ref techniques. Note that other items of
         * the same type are not affected by this.
         */
        void add_technique( const matec_id &tech );
        /*@}*/

        /** Returns all toolmods currently attached to this item (always empty if item not a tool) */
        std::vector<item *> toolmods();
        std::vector<const item *> toolmods() const;

        /**
         * @name Gun and gunmod functions
         *
         * Gun and gun mod functions. Anything stated to apply to guns, applies to auxiliary gunmods
         * as well (they are some kind of gun). Non-guns are items that are neither gun nor
         * auxiliary gunmod.
         */
        /*@{*/
        bool is_gunmod() const;

        /**
         *  Can this item be used to perform a ranged attack?
         *  @see item::is_melee()
         *  @note an item can be both a gun and melee weapon concurrently
         */
        bool is_gun() const;

        /**
         * Does this item have a variant associated with it
         * If check_option, the return of this is dependent on the SHOW_x_VARIANTS option
         */
        bool has_itype_variant( bool check_option = true ) const;

        /**
         * The variant associated with this item
         */
        const itype_variant_data &itype_variant() const;

        /**
         * Set the variant of this item
         */
        void set_itype_variant( const std::string &variant );

        void clear_itype_variant();

        /** Description of the item provided by the variant, or an empty string. */
        std::string variant_description() const;

        /**
         * Quantity of shots in the gun. Looks at both ammo and available energy.
         * @param carrier is used for UPS and bionic power
         */
        int shots_remaining( const map &here, const Character *carrier ) const;

        /** Return true if this uses electrical or a different kind of energy. */
        bool uses_energy() const;
        /** Return true if this item is chargeable with additional energy. */
        bool is_chargeable() const;
        /**
         * Energy available from battery/UPS/bionics
         * @param carrier is used for UPS and bionic power.
         * Set second parameter to true to ignore vehicle batteries, UPS and bionic power when checking
         */

        units::energy energy_remaining( const Character *carrier = nullptr ) const;
        units::energy energy_remaining( const Character *carrier, bool ignoreExternalSources ) const;

        /**
         * Quantity of ammunition currently loaded in tool, gun or auxiliary gunmod.
         * @param here is the map used, which is used to determine linked power (e.g. electricity)
         * @param carrier is used for UPS and bionic power for tools
         * @param include_linked Add cable-linked vehicles' ammo to the ammo count
         */
        int ammo_remaining_linked( const map &here, const Character *carrier ) const;
        // Similar to the operation above, but doesn't look for external sources.
        int ammo_remaining( const Character *carrier ) const;
        // Looking for "ammo" via links (e.g. electricity).
        int ammo_remaining_linked( const map &here ) const;
        // Only looking for ammo locally.
        int ammo_remaining() const;

    private:
        units::energy energy_per_second() const;
        // The map parameter is only used if include_linked is true. Somewhat stupid
        // parameter profile, but the operation is only used internally in order not
        // to duplicate most of the code.
        int ammo_remaining( const map &here, const std::set<ammotype> &ammo,
                            const Character *carrier,
                            bool include_linked ) const;
    public:

        /**
         * ammo capacity for a specific ammo
         * @param ammo The ammo type to get the capacity for
         * @param include_linked If linked up, return linked electricity grid's capacity
         */
        int ammo_capacity( const ammotype &ammo, bool include_linked = false ) const;

        /**
         * how much more ammo can fit into this item
         * if this item is not loaded, gives remaining capacity of its default ammo
         */
        int remaining_ammo_capacity() const;

        /**
         * Per-MAGAZINE_WELL-pocket overloads. The index is the pocket position
         * in this->contents (insertion order). Out-of-range or non-MAGAZINE_WELL
         * indices return 0. Use these to ask about a specific well on items
         * with more than one MAGAZINE_WELL pocket.
         */
        int ammo_remaining( int well_idx ) const;
        int ammo_capacity( int well_idx ) const;
        int remaining_ammo_capacity( int well_idx ) const;

        /** Quantity of ammunition consumed per usage of tool or with each shot of gun */
        int ammo_required() const;
        item &first_ammo();
        const item &first_ammo() const;
        /**
         * Spill liquid and other contents from the container. Contents may remain
         * in the container if the player cancels spilling. Removing liquid from
         * a magazine requires unload logic.
         */
        void handle_liquid_or_spill( Character &guy,
                                     const item_location &parent_container = item_location::nowhere );

        /**
         * Check if sufficient ammo is loaded for given number of uses
         * or given number of gun shots.
         * UPS and bionic may be also used as ammo if carrier provides it.
         *
         * Using this function for this check is preferred
         * because we expect to add support for items consuming multiple ammo types in
         * the future.  Users of this function will not need to be refactored when this
         * happens.
         *
         * @param carrier holder of the item, used for getting UPS and bionic power
         * @param qty Number of uses
         * @returns true if ammo sufficient for number of uses is loaded, false otherwise
         */
        bool ammo_sufficient( const Character *carrier, int qty = 1 ) const;
        bool ammo_sufficient( const Character *carrier, const std::string &method, int qty = 1 ) const;

        /**
         * Consume ammo (if available) and return the amount of ammo that was consumed
         * Consume order: loaded items, UPS, bionic
         * @param qty maximum amount of ammo that should be consumed
         * @param pos current location of item, used for ejecting magazines and similar effects
         * @param carrier holder of the item, used for getting UPS and bionic power
         * @param fuel_efficiency if this is a generator of some kind the efficiency at which it consumes fuel
         * @return amount of ammo consumed which will be between 0 and qty
         */
        int ammo_consume( int qty, const tripoint_bub_ms &pos, Character *carrier );
        int ammo_consume( int qty, map &here, const tripoint_bub_ms &pos, Character *carrier );

        /**
         * Consume energy (if available) and return the amount of energy that was consumed
         * Consume order: battery, UPS, bionic
         * When consuming energy from batteries the consumption will round up by adding 1 kJ. More energy may be consumed than required.
         * @param qty amount of energy that should be consumed
         * @param pos current location of item, used for ejecting magazines and similar effects
         * @param carrier holder of the item, used for getting UPS and bionic power
         * @return amount of energy consumed which will be between 0 kJ and qty+1 kJ
         */
        units::energy energy_consume( units::energy qty, const tripoint_bub_ms &pos, Character *carrier,
                                      float fuel_efficiency = -1.0 );
        units::energy energy_consume( units::energy qty, map *here, const tripoint_bub_ms &pos,
                                      Character *carrier,
                                      float fuel_efficiency = -1.0 );

        /**
         * Consume ammo to activate item qty times (if available) and return the amount of ammo that was consumed
         * Consume order: loaded items, UPS, bionic
         * @param qty number of times to consume item activation charges
         * @param pos current location of item, used for ejecting magazines and similar effects
         * @param carrier holder of the item, used for getting UPS and bionic power
         * @return amount of ammo consumed which will be between 0 and qty
         */
        int activation_consume( int qty, const tripoint_bub_ms &pos, Character *carrier );

        /**
         * Return whether the item has ammo in it, either directly or via a selected magazine, which
         * contrasts with ammo_data(), which just returns the magazine data if a magazine is selected,
         * regardless of whether that magazine is empty.
         */
        bool has_ammo() const;
        /** A cheaper way to check if ammo_data exists. Useful when the data would be discarded afterwards. */
        bool has_ammo_data() const;
        /** Specific ammo data, returns nullptr if item is neither ammo nor loaded with any */
        const itype *ammo_data() const;
        /** Specific ammo type, returns "null" if item is neither ammo nor loaded with any */
        itype_id ammo_current() const;
        /**
         * Get currently loaded ammo, if any.
         * @return item reference or null item if not loaded.
         */
        const item &loaded_ammo() const;
        /**
         * @return ammotype of ammo item or a null id if the item is not ammo.
         */
        ammotype ammo_type() const;

        /**
         * Ammo types (@ref ammunition_type) the item magazine pocket can contain.
         * @param conversion whether to include the effect of any flags or mods which convert the type.
         * @return empty set if item does not have a magazine for a specific ammo type.
         */
        std::set<ammotype> ammo_types( bool conversion = true ) const;
        /**
         * Default ammo for the item magazine pocket, if item has ammo_types().
         * @param conversion whether to include the effect of any flags or mods which convert the type.
         * @return itype_id::NULL_ID() if item does have a magazine for a specific ammo type.
         */
        itype_id ammo_default( bool conversion = true ) const;
        /** Format a string with all the ammo that this mag can use. */
        std::string print_ammo( ammotype at, const item *gun = nullptr ) const;

        /**
         * Get default ammo for the first ammotype common to an item and its current magazine or "NULL" if none exists.
         * @param conversion whether to include the effect of any flags or mods which convert the type.
         * @return itype_id of said ammo or "NULL" if none exists.
         */
        itype_id common_ammo_default( bool conversion = true ) const;

        /** Get ammo effects for item optionally inclusive of any resulting from the loaded ammo */
        std::set<ammo_effect_str_id> ammo_effects( bool with_ammo = true ) const;

        /** Get the name to be used when sorting this item by ammo type. */
        std::string ammo_sort_name() const;

        /** How many spent casings are contained within this item? */
        int casings_count() const;

        /** Apply predicate to each contained spent casing removing it if predicate returns true */
        void casings_handle( const std::function<bool( item & )> &func );

        /** Can item load ammo like a magazine (has magazine pocket) */
        bool magazine_integral() const;

        /** Does item have magazine well */
        bool uses_magazine() const;

        /**
         * Get the default magazine type (if any) for the current effective ammo type.
         * @param conversion whether to include the effect of any flags or mods which convert item's ammo type.
         * @return magazine type or "null" if item has integral magazine or no magazines for current ammo type.
         */
        itype_id magazine_default( bool conversion = false ) const;

        /**
         * Default magazine of every MAGAZINE_WELL pocket directly on this item.
         * Wells with no default contribute NULL_ID. Does not walk into gunmods'
         * own internal pockets; spawn-time and ambiguity checks operate on the
         * host's own wells (mod-supplied wells are folded in via
         * update_modified_pockets).
         */
        std::vector<itype_id> magazines_default() const;

        /**
         * Every MAGAZINE_WELL pocket directly on this item. Same scope rule as
         * magazines_default().
         */
        std::vector<item_pocket *> all_magazine_well_pockets();
        std::vector<const item_pocket *> all_magazine_well_pockets() const;

        /**
         * Spawn-time dressing for every MAGAZINE_WELL on this item.
         * Empty wells get the default magazine when insert_default_mag is true;
         * present-but-empty magazines get default ammo when fill_with_default_ammo
         * is true; loaded magazines are untouched.
         */
        void dress_magazine_wells( bool insert_default_mag, bool fill_with_default_ammo );

        /**
         * Get compatible magazines (if any) for this item.
         * @return magazine compatibility which is always empty if item has integral magazine.
         * @see item::magazine_integral.
         */
        std::set<itype_id> magazine_compatible() const;

        /**
         * Get currently loaded magazine (if any).
         * @return current magazine or nullptr if either no magazine loaded or item has integral magazine.
         * @see item::magazine_integral.
         */
        item *magazine_current();
        const item *magazine_current() const;

        std::vector<item *> magazines_current();
        std::vector<const item *> magazines_current() const;

        item_pocket *pocket_by_id( const std::string &id );
        const item_pocket *pocket_by_id( const std::string &id ) const;

        int ammo_remaining_in_pocket( const std::string &id ) const;
        int ammo_consume_in_pocket( const std::string &id, int qty, map &here,
                                    const tripoint_bub_ms &pos );

        bool uses_firing_requirements() const;
        // Combined "needs any kind of charge" predicate for multimag,
        // legacy energy-only guns, and legacy charge-tools.
        bool needs_charges_to_use() const;

        // Multimag gun: prefer a loaded MAGAZINE_WELL whose ammo intersects
        // gun.ammo, then any such well, then any loaded well, then any well.
        // nullptr if no MAGAZINE_WELL exists.
        const item_pocket *primary_ammo_pocket() const;

        // Pocket (well or integral mag) that accepts `at`. Beats
        // magazine_current() which returns the first loaded mag regardless
        // of ammotype.
        const item_pocket *pocket_for_ammo( const ammotype &at ) const;

        // Magazine driving ammo-identity queries: primary_ammo_pocket's mag
        // for multimag guns, magazine_current otherwise.
        const item *ammo_identity_mag() const;

        bool pocket_accepts_battery( const item_pocket *p ) const;
        bool pocket_is_primary_ammo( const item_pocket *p ) const;

        // Per-shot qty after gunmod modifiers: ammo_to_fire_* on
        // primary-ammo entries, energy_drain_* on battery-but-not-primary.
        // Sub-1 positive results round up to 1; non-positive disables the
        // entry entirely.
        int effective_qty( const pocket_consumption_entry &e ) const;

        std::string format_consumption_requirements(
            const std::string &method = "",
            const gun_mode_id &mode = gun_mode_id( "DEFAULT" ),
            int uses = 1 ) const;

        // Ranking-only scalar; never call for actual consumption.
        int expected_cost_per_use( const std::string &method = "" ) const;

        // _local excludes external pool so inventory aggregation does not
        // sum the same UPS/bionic/cable once per matching item.
        int tool_uses_remaining( map &here, const Character *carrier ) const;
        int tool_uses_remaining_local() const;

        // Multimag uses given an arbitrary external (cable / UPS / bionic)
        // budget. Used by inventory aggregation to greedily allocate a shared
        // pool across multiple matching tools.
        int feasible_tool_uses( int external_pool ) const;

        int available_cable_charges( map &here ) const;
        int available_ups_charges( const Character *carrier ) const;
        int available_bionic_charges( const Character *carrier ) const;

        int consume_shots( const gun_mode_id &mode, int shots, map &here,
                           const tripoint_bub_ms &pos, Character *carrier );
        int consume_tool_uses( int uses, map &here, const tripoint_bub_ms &pos,
                               Character *carrier );
        int consume_one_shot( map &here, const tripoint_bub_ms &pos, Character *carrier );

        /** Returns all gunmods currently attached to this item (always empty if item not a gun) */
        std::vector<item *> gunmods();
        std::vector<const item *> gunmods() const;

        std::vector<const item *> mods() const;

        std::vector<const item *> softwares() const;

        std::vector<const item *> ebooks() const;

        std::vector<item *> efiles();
        std::vector<const item *> efiles() const;

        std::vector<const item *> cables() const;

        /** Get first attached gunmod matching type or nullptr if no such mod or item is not a gun */
        item *gunmod_find( const itype_id &mod );
        const item *gunmod_find( const itype_id &mod ) const;
        /** Get first attached gunmod with flag or nullptr if no such mod or item is not a gun */
        item *gunmod_find_by_flag( const flag_id &flag );

        /**
         * Check if a mod can be applied to this item considering any current state (jammed, loaded etc.).
         * @param msg message describing reason for any incompatibility
         */
        ret_val<void> is_gunmod_compatible( const item &mod ) const;

        /** Get all possible modes for this gun inclusive of any attached gunmods */
        std::map<gun_mode_id, gun_mode> gun_all_modes() const;

        /** Check if gun supports a specific mode returning an invalid/empty mode if not */
        gun_mode gun_get_mode( const gun_mode_id &mode ) const;

        /** Get the current mode for this gun (or an invalid mode if item is not a gun) */
        gun_mode gun_current_mode() const;

        /** Get id of mode a gun is currently set to, e.g. DEFAULT, AUTO, BURST */
        gun_mode_id gun_get_mode_id() const;

        /** Try to set the mode for a gun, returning false if no such mode is possible */
        bool gun_set_mode( const gun_mode_id &mode );

        /** Switch to the next available firing mode */
        void gun_cycle_mode();

        /** True if @p mode cannot be fired: not live (all modes hidden), or an aux
         *  gunmod mode targeting the aux item on a multimag gun (aux cost out of scope). */
        bool firing_mode_blocked( const gun_mode_id &mode ) const;

        /** Get lowest actual and effective dispersion of either integral or any attached sights for specific character */
        std::pair<int, int> sight_dispersion( const Character &character ) const;

        struct sound_data {
            /** Volume of the sound. Can be 0 if the gun is silent (or not a gun at all). */
            int volume;
            /** Sound description, can be used with @ref sounds::sound, it is already translated. */
            std::string sound;
        };
        /**
         * Returns the sound of the gun being fired.
         * @param burst Whether the gun was fired in burst mode (the sound string is usually different).
         */
        sound_data gun_noise( bool burst = false ) const;
        /** Whether this is a (nearly) silent gun (a tiny bit of sound is allowed). Non-guns are always silent. */
        bool is_silent() const;

        /**
         * The weapons range in map squares. If the item has an active gunmod, it returns the range
         * of that gunmod, the guns range is returned only when the item has no active gunmod.
         * This function applies to guns and auxiliary gunmods. For other items, 0 is returned.
         * It includes the range given by the ammo.
         * @param p The player that uses the weapon, their strength might affect this.
         * It's optional and can be null.
         */
        int gun_range( const Character *p ) const;
        /**
         * Summed range value of a gun, including values from mods. Returns 0 on non-gun items.
         */
        int gun_range( bool with_ammo = true ) const;

        /**
         * Get effective recoil considering handling, loaded ammo and effects of attached gunmods.
         * @param p player stats such as STR can alter effective recoil.
         * @param bipod whether any bipods should be considered.
         * @return effective recoil (per shot) or zero if gun uses ammo and none is loaded.
         */
        int gun_recoil( const Character &p, bool bipod = false, bool ideal_strength = false ) const;

        /**
         * Summed ranged damage, armor piercing, and multipliers for both, of a gun, including values from mods.
         * Returns empty instance on non-gun items.
         */
        damage_instance gun_damage( bool with_ammo = true, bool shot = false ) const;
        damage_instance gun_damage( itype_id ammo ) const;
        /**
         * The base weight of a gun plus mod integral weight.
         */
        units::mass gun_base_weight() const;
        /**
         * The minimum force required to cycle the gun, can be overridden by mods
         */
        int min_cycle_recoil() const;
        /**
         * Summed dispersion of a gun, including values from mods. Returns 0 on non-gun items.
         */
        int gun_dispersion( bool with_ammo = true, bool with_scaling = true ) const;
        /**
         * Summed shot spread from mods. Return 0 on non-gun items.
         */
        float gun_shot_spread_multiplier() const;
        /**
         * The skill used to operate the gun. Can be "null" if this is not a gun.
         */
        skill_id gun_skill() const;

        /** Get the type of a ranged weapon (e.g. "rifle", "crossbow"), or empty string if non-gun */
        gun_type_type gun_type() const;

        /** Get mod locations, including those added by other mods */
        std::map<gunmod_location, int> get_mod_locations() const;
        /**
         * Number of mods that can still be installed into the given mod location,
         * for non-guns it always returns 0.
         */
        int get_free_mod_locations( const gunmod_location &location ) const;
        /**
         * Does it require gunsmithing tools to repair.
         */
        bool is_firearm() const;
        /**
         * Returns the reload time of the gun. Returns 0 if not a gun.
         */
        int get_reload_time() const;
        /*@}*/

        /**
         * @name Bionics / CBMs
         * Functions specific to CBMs
         */
        /*@{*/
        /**
         * Whether the CBM is an upgrade to another bionic module
         */
        bool is_upgrade() const;
        /*@}*/

        /**
         * Returns the pointer to use_function with name use_name assigned to the type of
         * this item or any of its contents. Checks contents recursively.
         * Returns nullptr if not found.
         */
        const use_function *get_use( const std::string &use_name ) const;
        /**
         * Checks this item and its contents (recursively) for types that have
         * use_function with type use_name. Returns the first item that does have
         * such type or nullptr if none found.
         */
        const item *get_usable_item( const std::string &use_name ) const;
        item *get_usable_item( const std::string &use_name );
        item_location get_usable_item_loc( const item_location &loc, const std::string &use_name ) const;


        /**
         * Returns name of deceased being if it had any or empty string if not
         */
        std::string get_corpse_name() const;
        /**
         * Returns the translated item name for the item with given id.
         * The name is in the proper plural form as specified by the
         * quantity parameter. This is roughly equivalent to creating an item instance and calling
         * @ref tname, however this function does not include strings like "(fresh)".
         */
        static std::string nname( const itype_id &id, unsigned int quantity = 1 );
        /**
         * Returns the item type of the given identifier. Never returns null.
         */
        static const itype *find_type( const itype_id &type );
        // Ammotype of id's ammo slot, or nullopt when it has none. Null-safe for
        // NULL-ammo guns and pocket-defined magazines.
        static std::optional<ammotype> ammotype_of( const itype_id &id );
        /**
         * Whether the item is counted by charges, this is a static wrapper
         * around @ref count_by_charges, that does not need an items instance.
         */
        static bool count_by_charges( const itype_id &id );
        /**
         * Check whether the type id refers to a known type.
         * This should be used either before instantiating an item when it's possible
         * that the item type is unknown and the caller can do something about it (e.g. the
         * uninstall-bionics function checks this to see if there is a CBM item type and has
         * logic to handle the case when that item type does not exist).
         * Or one can use this to check that type ids from json refer to valid items types (e.g.
         * the items that make up the vehicle parts must be defined somewhere, or the result of
         * crafting recipes must be valid type ids).
         */
        static bool type_is_defined( const itype_id &id );

        /**
         * Return true if item has "item_label" itemvar.
         */
        bool has_label() const;
        /**
         * Return label from "item_label" itemvar and quantity, if it has a label.
         * Use type_name method with passed parameters otherwise.
         */
        std::string label( unsigned int quantity = 0, bool use_variant = true,
                           bool use_cond_name = true, bool use_corpse = true ) const;

        bool has_infinite_charges() const;

        /** Puts the skill in context of the item */
        skill_id contextualize_skill( const skill_id &id ) const;

        // returns itype to_hit, modified by stuff like gunmods
        // todo tie faults here
        int get_to_hit() const;

        /**
         * Remove a monster from this item and spawn it.
         * See @game::place_critter for meaning of @p target and @p pos.
         * @return Whether the monster has been spawned (may fail if no space available).
         */
        bool release_monster( const tripoint_bub_ms &target, int radius = 0 );
        /** Add the monster at target to this item, despawning it. */
        int contain_monster( const tripoint_bub_ms &target );

        time_duration age() const;
        void set_age( const time_duration &age );
        time_point birthday() const;
        void set_birthday( const time_point &bday );
        void handle_pickup_ownership( Character &c );

        /**
        * Traits contained for interaction with a genemill furniture.
        */
        std::vector<trait_id> template_traits;

        /**
         * Get gun energy drain. Includes modifiers from gunmods.
         * @return energy drained per shot
         */
        units::energy get_gun_energy_drain() const;
        units::energy get_gun_ups_drain() const;
        units::energy get_gun_bionic_drain() const;

        void validate_ownership() const;
        inline void set_old_owner( const faction_id &temp_owner ) {
            old_owner = temp_owner;
        }
        inline void remove_old_owner() const {
            old_owner = faction_id::NULL_ID();
        }
        void set_owner( const faction_id &new_owner );
        void set_owner( const Character &c );
        inline void remove_owner() const {
            owner = faction_id::NULL_ID();
        }
        faction_id get_owner() const;
        faction_id get_old_owner() const;
        bool is_owned_by( const Character &c, bool available_to_take = false ) const;
        bool is_owned_by( const monster &m, bool available_to_take = false ) const;
        bool is_old_owner( const Character &c, bool available_to_take = false ) const;
        std::string get_old_owner_name() const;
        std::string get_owner_name() const;
        int get_min_str() const;

        const cata::value_ptr<islot_comestible> &get_comestible() const;

        /**
         * Get the stored recipe for in progress crafts.
         * Causes a debugmsg if called on a non-craft and returns the null recipe.
         * @return the recipe in progress
         */
        const recipe &get_making() const;
        int get_making_batch_size() const;

        /**
         * Format craft's name and primary skill for display in a list.
         * eg. 50% medium steel spear [fabrication 4]
         * eg. 95% disassembly of wedding ring
         * Causes a debugmsg if called on a non-craft and returns the tname.
         * @return craft/disassembly name in uilist format
         */
        std::string get_craft_listing_name( const Character &crafter ) const;

        /**
         * Get the failure point stored in this item.
         * returns INT_MAX if the failure point is unset.
         * Causes a debugmsg and returns INT_MAX if called on a non-craft.
         * @return an integer >= 0 representing a percent to 5 decimal places.
         *         67.32 percent would be represented as 6732000
         */
        int get_next_failure_point() const;

        /**
         * Calculates and sets the next failure point for an in progress craft.
         * Causes a debugmsg if called on non-craft.
         * @param crafter the crafting player
         */
        void set_next_failure_point( const Character &crafter );

        /**
         * Handle failure during crafting.
         * Destroy components, lose progress, and set a new failure point.
         * @param crafter the crafting player.
         * @return whether the craft being worked on should be entirely destroyed
         */
        bool handle_craft_failure( Character &crafter );

        /**
         * Returns requirement data representing what is needed to resume work on an in progress craft.
         * Causes a debugmsg and returns empty requirement data if called on a non-craft
         * @return what is needed to continue craft, may be empty requirement data
         */
        requirement_data get_continue_reqs() const;

        /**
         * @brief Inherit applicable flags from the given parent item.
         *
         * @param parent Item to inherit from
         */
        void inherit_flags( const item &parent, const recipe &making );

        /**
         * @brief Inherit applicable flags from the given list of parent items.
         *
         * @param parents Items to inherit from
         */
        void inherit_flags( const item_components &parents, const recipe &making );

        void set_tools_to_continue( bool value );
        bool has_tools_to_continue() const;
        // Per-step tool allocations, indexed by recipe step (single entry for
        // stepless recipes).
        void set_step_tool_allocs( const std::vector<std::vector<step_tool_alloc>> &allocs );
        const std::vector<std::vector<step_tool_alloc>> &get_step_tool_allocs() const;

        // Step iteration state for step recipes.
        // get_current_step clamps to valid range as a defensive measure.
        int get_current_step() const;
        void set_current_step( int step );
        double get_step_progress() const;
        void set_step_progress( double progress );
        void mod_step_progress( double delta );

        // Get displayable progress percentage [0-100] for in-progress crafts.
        int get_display_progress_percent() const;

        // Per-step plan from the craft planning modal.
        const std::vector<attention_plan> &get_step_plans() const;
        void set_step_plans( std::vector<attention_plan> plans );

        // Calendar tracking for the active passive step.
        time_point get_passive_started_at() const;
        void set_passive_started_at( time_point t );
        time_point get_ready_at() const;
        void set_ready_at( time_point t );
        time_point get_alarm_at() const;
        void set_alarm_at( time_point t );
        time_point get_fail_at() const;
        void set_fail_at( time_point t );
        time_point get_pause_started_at() const;
        void set_pause_started_at( time_point t );
        time_point get_saved_ready_at() const;
        void set_saved_ready_at( time_point t );
        time_point get_saved_alarm_at() const;
        void set_saved_alarm_at( time_point t );
        time_point get_saved_fail_at() const;
        void set_saved_fail_at( time_point t );
        time_point get_env_check_at() const;
        void set_env_check_at( time_point t );

        character_id get_crafter_id() const;
        void set_crafter_id( character_id id );

        int get_passive_start_counter() const;
        void set_passive_start_counter( int c );
        int get_passive_end_counter() const;
        void set_passive_end_counter( int c );

        bool is_awaiting_collection() const;
        void set_awaiting_collection( bool v );

        const std::vector<craft_reservation::binding> &get_reservations() const;
        void set_reservations( std::vector<craft_reservation::binding> b );
        std::optional<tripoint_abs_ms> get_reserved_tile() const;
        void set_reserved_tile( std::optional<tripoint_abs_ms> tile );
        // Allocates on first call.
        int64_t reservation_owner_token();
        int64_t peek_reservation_owner_token() const;
        time_point get_reservation_expiry() const;
        void set_reservation_expiry( time_point t );
        uint8_t get_reservation_search_attempts() const;
        void set_reservation_search_attempts( uint8_t n );
        uint64_t get_reservation_pool_fingerprint() const;
        void set_reservation_pool_fingerprint( uint64_t f );
        uint8_t get_reservation_pause_reason() const;
        void set_reservation_pause_reason( uint8_t r );

        std::vector<enchant_cache> get_proc_enchantments() const;
        std::vector<enchantment> get_defined_enchantments() const;
        // calculates the enchantment value as if this item were wielded.
        double calculate_by_enchantment_wield( const Character &owner, double modify,
                                               enchant_vals::mod value,
                                               bool round_value = false ) const;

        /**
         * Compute the number of moves needed to disassemble this item and its components
         * @param guy The character performing the disassembly
         * @return The number of moves to recursively disassemble this item
         */
        int get_recursive_disassemble_moves( const Character &guy ) const;

        // this is outdated, deprecate me!!
        VisitResponse visit_items( const std::function<VisitResponse( item *, item * )> &func ) const;

        // "parent" will be self plus the required other ref for the item_location constructor
        VisitResponse visit_contents( const std::function<VisitResponse( const item_location & )> &func,
                                      const item_location &parent,
                                      enum_bitset<pocket_type> allowed_pockets = { pocket_type::CONTAINER, pocket_type::E_FILE_STORAGE } );
        VisitResponse visit_contents_legacy( const std::function<VisitResponse( item *, item * )> &func,
                                             item *parent,
                                             enum_bitset<pocket_type> allowed_pockets = { pocket_type::CONTAINER, pocket_type::E_FILE_STORAGE } );
        std::vector<const item *> items_with( const item_filter &filter ) const;
        bool has_quality( const quality_id &qual, int level = 1, int qty = 1 ) const;
        bool has_item_with( const std::function<bool( const item & )> &filter ) const;
        bool has_item( const item & ) const;
        int amount_of( const itype_id &what, bool pseudo = true, int limit = INT_MAX,
                       const item_filter &filter = return_true<item> ) const;
        int charges_of( const itype_id &what, int limit = INT_MAX,
                        const item_filter &filter = return_true<item>,
                        const std::function<void( int )> &visitor = nullptr, bool in_tools = false ) const;
        void remove_internal( const std::function<bool( item & )> &filter,
                              int &count, std::list<item> &res );

        /** returns a list of pointers to all top-level items in standard pockets */
        std::list<const item *> all_items_top() const;
        /** returns a list of pointers to all top-level items in standard pockets */
        std::list<item *> all_items_top();
        /** returns a list of pointers to all top-level items in container-like pockets */
        std::list<const item *> all_items_container_top() const;
        /** returns a list of pointers to all top-level items in container-like pockets */
        std::list<item *> all_items_container_top();
        /** returns a list of pointers to all top-level items in pk_type pockets only */
        std::list<const item *> all_items_top( pocket_type pk_type ) const;
        /**
         * Return a list of pointers to all top-level items in pk_type pockets only
         * If unloading is true ignore items in pockets flagged not to be unloaded.
         */
        std::list<item *> all_items_top( pocket_type pk_type, bool unloading = false );

        item const *this_or_single_content() const;
        bool contents_only_one_type() const;
        struct aggregate_t {
            stacking_info info;
            item const *header{};
            unsigned int count{};

            aggregate_t() = default;
            explicit aggregate_t( item const *i )
                : header( i ), count( 1 ) {
                info.bits.set();
            };

            explicit operator bool() const noexcept {
                return header != nullptr;
            }
        };
        aggregate_t aggregated_contents( int depth = 0, int maxdepth = 2 ) const;

        /**
         * returns a list of pointers to *all items in all pockets* inside recursively
         * includes mods.  used for item_location::unpack()
         */
        std::list<const item *> all_items_ptr() const;
        std::list<item *> all_items_ptr();
        /** returns a list of pointers to all items inside recursively */
        std::list<const item *> all_items_ptr( pocket_type pk_type ) const;
        /** returns a list of pointers to all items inside recursively */
        std::list<item *> all_items_ptr( pocket_type pk_type );

        /** returns a list of pointers to all visible or remembered
        * top-level items in standard pockets */
        std::list<item *> all_known_contents();
        std::list<const item *> all_known_contents() const;

        std::list<item *> all_holstered_items();
        std::list<const item *> all_holstered_items() const;

        std::list<item *> all_ablative_armor();
        std::list<const item *> all_ablative_armor() const;

        void clear_items();
        /** Engage bulk-fill mode on this container's pockets. See item_pocket::begin_bulk_fill. */
        void begin_bulk_fill();
        void end_bulk_fill();
        bool empty() const;
        /** Check if contents is empty. Checking only CONTAINER pockets. */
        bool empty_container() const;

        /** Get the item contained IFF one item is contained in CONTAINER pocket, otherwise a null item reference. */
        item &only_item();
        const item &only_item() const;
        item *get_item_with( const std::function<bool( const item & )> &filter );
        const item *get_item_with( const std::function<bool( const item & )> &filter ) const;

        /**
         * returns the number of items stacks in contents
         * each item that is not count_by_charges,
         * plus whole stacks of items that are
         */
        size_t num_item_stacks() const;
        /**
         * This function is to aid migration to using nested containers.
         * The call sites of this function need to be updated to search the
         * pockets of the item, or not assume there is only one pocket or item.
         */
        item &legacy_front();
        const item &legacy_front() const;

        /**
         * Open a menu for the player to set pocket favorite settings for the pockets in this item_contents
         */
        void favorite_settings_menu( item_location il );

        void combine( const item_contents &read_input, bool convert = false );

        bool is_collapsed() const;

    private:
        /** migrates an item into this item. */
        void migrate_content_item( const item &contained );

        bool use_amount_internal( const itype_id &it, int &quantity, std::list<item> &used,
                                  const std::function<bool( const item & )> &filter = return_true<item> );
        const use_function *get_use_internal( const std::string &use_name ) const;
        template<typename Item>
        static Item *get_usable_item_helper( Item &self, const std::string &use_name );
        bool process_internal( map &here, Character *carrier, const tripoint_bub_ms &pos,
                               const item_location &loc, float insulation,
                               temperature_flag flag, float spoil_modifier, bool watertight_container );
        void iterate_covered_body_parts_internal( side s,
                const std::function<void( const bodypart_id & )> &cb,
                bool check_ablative_armor = true ) const;
        void iterate_covered_sub_body_parts_internal( side s,
                const std::function<void( const sub_bodypart_id & )> &cb,
                bool check_ablative_armor = true ) const;
        /**
         * Calculate the thermal energy and temperature change of the item
         * @param temp Temperature of surroundings
         * @param insulation Amount of insulation item has
         * @param time_delta time duration from previous temperature calculation
         */
        void calc_temp( const units::temperature &temp, float insulation, const time_duration &time_delta );

        /** Calculate item specific energy (J/g) from temperature. */
        units::specific_energy get_specific_energy_from_temperature( const units::temperature
                &new_temperature )
        const;

        /** Update flags associated with temperature */
        void set_temp_flags( units::temperature new_temperature, float freeze_percentage );

        std::list<item *> all_items_top_recursive( pocket_type pk_type );
        std::list<const item *> all_items_top_recursive( pocket_type pk_type ) const;

        /** Returns true if protection info was printed as well */
        bool armor_full_protection_info( std::vector<iteminfo> &info, const iteminfo_query *parts ) const;

        void update_inherited_flags();
        /**
         * Update prefix_tags_cache and suffix_tags_cache.
         */
        void update_prefix_suffix_flags();
        void update_prefix_suffix_flags( const flag_id &flag );

        void inherit_rot_from_components( item &it );

    public:
        enum class sizing : int {
            human_sized_human_char = 0,
            big_sized_human_char,
            small_sized_human_char,
            big_sized_big_char,
            human_sized_big_char,
            small_sized_big_char,
            small_sized_small_char,
            human_sized_small_char,
            big_sized_small_char,
            ignore
        };

        sizing get_sizing( const Character & ) const;

    protected:
        // Sub-functions of @ref process, they handle the processing for different
        // processing types, just to make the process function cleaner.
        // The interface is the same as for @ref process.
        bool process_corpse( map &here, Character *carrier, const tripoint_bub_ms &pos );
        bool process_wet( Character *carrier, const tripoint_bub_ms &pos );
        bool process_litcig( map &here, Character *carrier, const tripoint_bub_ms &pos,
                             const item_location &loc );
        bool process_extinguish( map &here, Character *carrier, const tripoint_bub_ms &pos,
                                 const item_location &loc );
        // Place conditions that should remove fake smoke item in this sub-function
        bool process_fake_smoke( map &here, Character *carrier, const tripoint_bub_ms &pos );
        bool process_fake_mill( map &here, Character *carrier, const tripoint_bub_ms &pos );
        bool process_link( map &here, Character *carrier, const tripoint_bub_ms &pos );
        bool process_linked_item( Character *carrier, const tripoint_bub_ms &pos,
                                  link_state required_state );
        bool process_blackpowder_fouling( Character *carrier );
        bool process_gun_cooling( Character *carrier );
        bool process_tool( map &here, Character *carrier, const tripoint_bub_ms &pos,
                           const item_location &loc );
        bool process_decay_in_air( map &here, Character *carrier, const tripoint_bub_ms &pos,
                                   int max_air_exposure_hours,
                                   time_duration time_delta );


    public:
        static const int INFINITE_CHARGES;

        const itype *type;
        item_components components;
        /** What faults (if any) currently apply to this item */
        cata::heap<std::set<fault_id>> faults;
        const mtype *get_corpse_mon() const;

    private:
        template<typename ItemRef>
        ret_val<void> put_in_impl( ItemRef &&payload, pocket_type pk_type,
                                   bool unseal_pockets, Character *carrier, bool quiet );
        item_contents contents;
        /**
         * `true` if item has any of the flags that require processing in item::process_internal.
         * This flag is reset to `true` if item tags are changed.
         */
        bool requires_tags_processing = true;
        uint64_t hot_flags_own = 0;
        uint64_t hot_flags_inherited = 0;
    public:
        // Combined hot-flag bits across type, instance, and inherited contents.
        uint64_t combined_hot_flags() const;
        uint64_t own_hot_flags() const {
            return hot_flags_own;
        }
    private:
        cata::heap<FlagsSetType> item_tags; // generic item specific flags
        cata::heap<FlagsSetType> inherited_tags_cache;
        cata::heap<FlagsSetType> prefix_tags_cache; // flags that will add prefixes to this item
        cata::heap<FlagsSetType> suffix_tags_cache; // flags that will add suffixes to this item
        lazy<safe_reference_anchor> anchor;
        cata::heap<global_variables::impl_t> item_vars;
        const mtype *corpse = nullptr;
        std::string corpse_name;       // Name of the late lamented
        cata::heap<std::set<matec_id>> techniques; // item specific techniques

        /**
         * Select a random variant from the possibilities.
         * Intended to be called when no explicit variant is set.
         */
        void select_itype_variant();

        bool can_have_itype_variant() const;

        /** Does this have a variant with this id? */
        bool possible_itype_variant( const std::string &test ) const;

        /** If the item has a gun variant, this points to it. */
        const itype_variant_data *_itype_variant = nullptr;

        /**
         * Data for items that represent in-progress crafts.
         */
        class craft_data
        {
            public:
                const recipe *making = nullptr;
                int next_failure_point = -1;
                std::vector<item_comp> comps_used;
                // If the crafter has insufficient tools to continue to the next 5% progress step
                bool tools_to_continue = false;
                int batch_size = -1;
                std::vector<std::vector<step_tool_alloc>> step_tool_allocs;
                std::optional<units::mass> cached_weight; // NOLINT(cata-serialize)
                std::optional<units::volume> cached_volume; // NOLINT(cata-serialize)

                // Step iteration state for step recipes.
                // Authoritative: advanced by tracking consumed work against step budgets.
                int current_step = 0;
                double step_progress = 0.0; // base-speed moves consumed within current step

                // Per-step plan from the planning modal.  Aligned with recipe steps_.
                std::vector<attention_plan> step_plans;

                // Calendar tracking for the active passive step.
                // before_time_starts when no passive step is in flight.
                time_point passive_started_at = calendar::before_time_starts;
                time_point ready_at  = calendar::before_time_starts;
                time_point alarm_at  = calendar::before_time_starts;
                time_point fail_at   = calendar::before_time_starts;
                // While paused, ready_at is the polling cursor; saved_* park
                // the originals for restoration on unpause (slid by paused
                // duration).  Without saving ready_at too, multiple pause
                // polls would mutate it and lose the original deadline.
                time_point pause_started_at = calendar::before_time_starts;
                time_point saved_ready_at = calendar::before_time_starts;
                time_point saved_alarm_at = calendar::before_time_starts;
                time_point saved_fail_at  = calendar::before_time_starts;
                // Periodic env-check cursor while step is live, has env
                // reqs, and is not env-paused.  before_time_starts otherwise
                // (during pause, ready_at is the 1-minute polling cursor).
                time_point env_check_at = calendar::before_time_starts;

                // Counter bounds snapshotted at passive-step entry; item_tname
                // projects linearly between them without mutation.
                int passive_start_counter = 0;
                int passive_end_counter = 0;

                // Terminal unattended liquid step finished; held at full progress
                // until the player explicitly collects (pours) it.
                bool awaiting_collection = false;

                std::vector<craft_reservation::binding> reservations;
                // Empty while the craft is ultimately character-held.  Derived, not
                // owned: a craft can change tile without changing uid.
                std::optional<tripoint_abs_ms> reserved_tile;
                // Not an item_uid, so it survives the copy that picking a craft up
                // performs.
                int64_t reservation_owner = 0;
                // Set at commit, slid by a tick that ends without pausing, untouched by
                // a pause.  Persisted so a reload cannot re-mint a lapsed lease.
                time_point reservation_expires_at = calendar::before_time_starts;
                // Raises the budget on the next attempt.  Persisted, or a reload would
                // restart from the value that already failed.
                uint8_t reservation_search_attempts = 0;
                // A capped craft re-runs its search only when this changes.
                uint64_t reservation_pool_fingerprint = 0;
                // Persisted so a pause explains itself after a reload and announces on
                // transition rather than every minute.
                uint8_t reservation_pause_reason = 0;

                // Original crafter (for env-check fallback when craft is on
                // map/vehicle and the crafter is no longer on top of it).
                character_id crafter_id;

                // if this is an in progress disassembly as opposed to craft
                bool disassembly = false;
                void serialize( JsonOut &jsout ) const;
                void deserialize( const JsonObject &obj );
        };

        cata::value_ptr<craft_data> craft_data_;
    public:
        // any relic data specific to this item
        cata::value_ptr<relic> relic_data;
        units::energy energy = 0_mJ; // Amount of energy currently stored in a battery
        int charges = 0;
        int recipe_charges = 1;    // The number of charges a recipe creates.
        int burnt = 0;             // How badly we're burnt
        int poison = 0;            // How badly poisoned is it?
        snippet_id snip_id = snippet_id::NULL_ID(); // Associated dynamic text snippet id.
        int frequency = 0;         // Radio frequency
        int irradiation = 0;       // Tracks radiation dosage.
        int item_counter = 0;      // generic counter to be used with item flags

        // Time point at which countdown_action is triggered
        time_point countdown_point = calendar::turn_max;

        units::specific_energy specific_energy = units::from_joule_per_gram(
                    -10 ); // Specific energy J/g. Negative value for unprocessed.
        units::temperature temperature = units::from_kelvin( 0 );       // Temperature of the item .
        int mission_id = -1;       // Refers to a mission in game's master list
        int player_id = -1;        // Only give a mission to the right player!
        int wetness = 0;           // Turns until this item is completely dry.

        int seed = rng( 0, INT_MAX );  // A random seed for layering and other options

        harvest_drop_type_id dropped_from =
            harvest_drop_type_id::NULL_ID(); // The drop type this item spawned from

        /**
         * Set when the item / its content changes. Used for worn item with
         * encumbrance depending on their content.
         * This part is not serialized or compared on purpose!
         */
        bool encumbrance_update_ = false;

        item_contents &get_contents() {
            return contents;
        };

        const item_contents &get_contents() const {
            return contents;
        };

        bool ethereal = false;

    private:
        light_emission light = nolight;
        /**
         * Accumulated rot, expressed as time the item has been in standard temperature.
         * It is compared to shelf life (@ref islot_comestible::spoils) to decide if
         * the item is rotten.
         */
        time_duration rot = 0_turns;
        /** the last time the temperature was updated for this item */
        time_point last_temp_check = calendar::turn_zero;
        /// The time the item was created.
        time_point bday;
        /**
         * Current phase state, inherits a default at room temperature from
         * itype and can be changed through item processing.  This is a static
         * cast to avoid importing the entire enums.h header here, zero is
         * PNULL.
         */
        phase_id current_phase = static_cast<phase_id>( 0 );
        /** persistent unique identifier, survives save/load */
        item_uid uid_;
        /** The faction that owns this item. */
        mutable faction_id owner = faction_id::NULL_ID();
        /** The faction that previously owned this item. */
        mutable faction_id old_owner = faction_id::NULL_ID();
        int damage_ = 0;
        int degradation_ = 0;
        mutable std::optional<float> cached_relative_encumbrance;
        mutable cata::value_ptr<link_data> link_;

        struct cat_cache {
            item_category_id id;
            time_point timestamp = calendar::turn_max;
        };
        mutable cat_cache cached_category;

        /** Additional encumbrance this item, not itype, has. */
        units::volume additional_encumbrance = 0_ml;
        /** Is this item electronically browsed? */
        bool browsed;

    public:
        char invlet = 0;      // Inventory letter
        bool active = false; // If true, it has active effects to be processed
        // for item cache
        bool is_active() const {
            return active;
        }
        bool is_favorite = false;

        void set_favorite( bool favorite );
        bool has_clothing_mod() const;
        float get_clothing_mod_val( clothing_mod_type type ) const;
        void update_clothing_mod_val();
};

extern template float item::resist<bodypart_id>( const damage_type_id &dmg_type, bool to_self,
        const bodypart_id &bp,
        int resist_value ) const;
extern template float item::resist<sub_bodypart_id>( const damage_type_id &dmg_type,
        bool to_self,
        const sub_bodypart_id &bp,
        int resist_value ) const;

template<>
struct enum_traits<item::encumber_flags> {
    static constexpr bool is_flag_enum = true;
};

bool item_compare_by_charges( const item &left, const item &right );
bool item_ptr_compare_by_charges( const item *left, const item *right );

/**
 * Hint value used for item examination screen and filtering items by action.
 * Represents whether an item permits given action (reload, wear, read, etc.).
 */
enum class hint_rating {
    /** Item permits this action */
    good,
    /** Item permits this action, but circumstances don't */
    iffy,
    /** Item does not permit this action */
    cant
};

// Weight per level of LIFT/JACK tool quality
constexpr units::mass TOOL_LIFT_FACTOR = 500_kilogram;

inline units::mass lifting_quality_to_mass( int quality_level )
{
    return TOOL_LIFT_FACTOR * quality_level;
}

/**
 * Default filter for crafting component searches
 */
inline bool is_crafting_component( const item &component )
{
    return ( component.allow_crafting_component() || component.count_by_charges() ) &&
           !component.is_filthy();
}

/**
 * Filter for crafting components first pass searches excluding undesirable properties.
 */
bool is_preferred_component( const item &component );

struct disp_mod_by_barrel {
    units::length barrel_length;
    int dispersion_modifier;

    disp_mod_by_barrel();
    disp_mod_by_barrel( units::length bl, int disp ) : barrel_length( bl ),
        dispersion_modifier( disp ) {}
    void deserialize( const JsonObject &jo );
};

/**
 * Given an iterable of `const item* ` (such as obtained from `all_items_top()`),
 * returns the vector of each unique item in the iterable, and the amount of times it
 * was encountered.
 * For display purposes only.
 */
std::vector<std::pair<const item *, int>> get_item_duplicate_counts(
        const std::list<const item *> &items );

#endif // CATA_SRC_ITEM_H
