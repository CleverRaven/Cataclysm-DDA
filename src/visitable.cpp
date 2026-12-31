#include "visitable.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>

#include "bionics.h"
#include "bodypart.h"
#include "character.h"
#include "character_attire.h"
#include "colony.h"
#include "coordinates.h"
#include "craft_reservation.h"
#include "debug.h"
#include "enum_bitset.h"
#include "flag.h"
#include "item.h"
#include "item_contents.h"
#include "item_location.h"
#include "item_pocket.h"
#include "itype.h"
#include "map.h"
#include "map_selector.h"
#include "mapdata.h"
#include "mutation.h"
#include "pimpl.h"
#include "pocket_type.h"
#include "point.h"
#include "requirements.h"
#include "stomach.h"
#include "submap.h"
#include "temp_crafting_inventory.h"
#include "units.h"
#include "veh_type.h"
#include "vehicle.h"
#include "vehicle_selector.h"

static const bionic_id bio_ups( "bio_ups" );

static const flag_id json_flag_ITEM_BROKEN( "ITEM_BROKEN" );
static const flag_id json_flag_PSEUDO( "PSEUDO" );
static const flag_id json_flag_USES_BIONIC_POWER( "USES_BIONIC_POWER" );
static const flag_id json_flag_USE_UPS( "USE_UPS" );

static const gun_mode_id gun_mode_DEFAULT( "DEFAULT" );

static const itype_id itype_UPS( "UPS" );
static const itype_id itype_any( "any" );
static const itype_id itype_apparatus( "apparatus" );

static const quality_id qual_SMOKE_PIPE( "SMOKE_PIPE" );

using item_filter = std::function<bool( const item & )>;

/** @relates visitable */
item *read_only_visitable::find_parent( const item &it ) const
{
    item *res = nullptr;
    if( visit_items( [&]( const item_location & node ) {
    if( &*node == &it ) {
            res = node.parent_item().get_item();
            return VisitResponse::ABORT;
        }
        return VisitResponse::NEXT;
    } ) != VisitResponse::ABORT ) {
        debugmsg( "Tried to find item parent using an object that doesn't contain it" );
    }
    return res;
}

/** @relates visitable */
std::vector<item *> read_only_visitable::parents( const item &it ) const
{
    std::vector<item *> res;
    for( item *obj = find_parent( it ); obj; obj = find_parent( *obj ) ) {
        res.push_back( obj );
    }
    return res;
}

/** @relates visitable */
bool read_only_visitable::has_item( const item &it ) const
{
    return visit_items( [&it]( const item_location & node ) {
        return &*node == &it ? VisitResponse::ABORT : VisitResponse::NEXT;
    } ) == VisitResponse::ABORT;
}

/** @relates visitable */
bool read_only_visitable::has_item_with( const item_filter &filter ) const
{
    return visit_items( [&filter]( const item_location & node ) {
        return filter( *node ) ? VisitResponse::ABORT : VisitResponse::NEXT;
    } ) == VisitResponse::ABORT;
}

/** Sums the two terms, being careful to not trigger overflow.
 * Doesn't handle underflow.
 *
 * @param a The first addend.
 * @param b The second addend.
 * @return the sum of the addends, but truncated to std::numeric_limits<int>::max().
 */
template <typename T>
static T sum_no_wrap( T a, T b )
{
    if( a > std::numeric_limits<T>::max() - b ||
        b > std::numeric_limits<T>::max() - a ) {
        return std::numeric_limits<T>::max();
    }
    return a + b;
}

static int has_quality_internal_item( const item &self, const quality_id &qual, int level,
                                      int limit,
                                      const std::function<int( const item & )> &measure = {},
                                      const std::function<int( const item & )> &count = {} )
{
    int qty = 0;

    self.visit_items( [&qual, level, &limit, &qty, &measure, &count]( item * e, item * ) {
        const int supplied = measure ? measure( *e ) : e->get_quality( qual );
        if( supplied >= level ) {
            qty = sum_no_wrap( qty, count ? count( *e ) : static_cast<int>( e->count() ) );
            if( qty >= limit ) {
                // found sufficient items
                return VisitResponse::ABORT;
            }
        }
        return VisitResponse::NEXT;
    } );
    return std::min( qty, limit );
}

// `measure` decides what quality an item supplies, `count` how many providers it is worth.
// Empty falls back to get_quality and item::count().
template <typename T>
static int has_quality_internal( const T &self, const quality_id &qual, int level, int limit,
                                 const std::function<int( const item & )> &measure = {},
                                 const std::function<int( const item & )> &count = {} )
{
    int qty = 0;

    self.visit_items( [&qual, level, &limit, &qty, &measure, &count]( const item_location & e ) {
        qty = sum_no_wrap( qty, has_quality_internal_item( *e, qual, level, limit - qty, measure, count ) );
        return qty >= limit ? VisitResponse::ABORT : VisitResponse::SKIP;
    } );
    return std::min( qty, limit );
}

static int has_quality_from_vpart( const vehicle &veh, int part, const quality_id &qual, int level,
                                   int limit )
{
    int qty = 0;

    point_rel_ms pos = veh.part( part ).mount;
    for( const int n : veh.parts_at_relative( pos, true ) ) {
        const vehicle_part &vp = veh.part( n );
        // only unbroken parts can provide tool qualities
        if( !vp.is_broken() ) {
            auto tq = vp.info().qualities;
            auto iter = tq.find( qual );

            // does the part provide this quality?
            if( iter != tq.end() && iter->second >= level ) {
                qty = sum_no_wrap( qty, 1 );
            }
        }
    }
    return std::min( qty, limit );
}

bool read_only_visitable::has_quality( const quality_id &qual, int level, int qty ) const
{
    return has_quality_internal( *this, qual, level, qty ) == qty;
}

bool read_only_visitable::has_provider_quality( const quality_id &qual, int level, int qty,
        const Character *who, const quality_count mode ) const
{
    const provider_quality_key key{ qual, level, qty, who, mode };
    if( const std::optional<bool> known = recall_provider_quality( key ) ) {
        return *known;
    }
    const std::function<int( const item & )> measure = [&qual, who]( const item & it ) {
        return provider_quality_level( it, qual, who, true );
    };
    const std::function<int( const item & )> count = [mode]( const item & it ) {
        return mode == quality_count::units ? it.count() : 1;
    };
    const bool found = has_quality_internal( *this, qual, level, qty, measure, count ) == qty;
    remember_provider_quality( key, found );
    return found;
}

/** @relates visitable */
bool vehicle_selector::has_quality( const quality_id &qual, int level, int qty ) const
{
    for( const vehicle_cursor &cursor : *this ) {
        if( cursor.ignore_vpart ) {
            continue;
        }

        qty -= has_quality_from_vpart( cursor.veh, cursor.part, qual, level, qty );
        if( qty <= 0 ) {
            return true;
        }
    }
    return has_quality_internal( *this, qual, level, qty ) == qty;
}

/** @relates visitable */
bool vehicle_cursor::has_quality( const quality_id &qual, int level, int qty ) const
{
    if( !ignore_vpart ) {
        qty -= has_quality_from_vpart( veh, part, qual, level, qty );
    }
    return qty <= 0 ? true : has_quality_internal( *this, qual, level, qty ) == qty;
}

/** @relates visitable */
bool Character::has_quality( const quality_id &qual, int level, int qty ) const
{
    for( const bionic &bio : *this->my_bionics ) {
        if( bio.get_quality( qual ) >= level ) {
            if( qty <= 1 ) {
                return true;
            }

            qty--;
        }
    }

    for( const trait_id &mut : get_functioning_mutations() ) {
        const auto &q = mut->provided_qualities.find( qual );
        if( q != mut->provided_qualities.end() ) {
            return true;
        }
    }

    for( const bodypart_id &bp : get_all_body_parts() ) {
        for( const bp_qualities_provided &bp_q : bp->qualities ) {
            if( bp_q.quality == qual && bp_q.level >= level &&
                float( get_part_hp_cur( bp ) ) / float( get_part_hp_max( bp ) ) >= bp_q.disable_percent ) {
                return true;
            }
        }
    }

    return qty <= 0 ? true : has_quality_internal( *this, qual, level, qty ) == qty;
}

bool Character::has_unreserved_quality( const quality_id &qual, int level, int qty ) const
{
    // intrinsic branches are not filtered: a bionic or mutation is shared, so no craft can
    // take one.  only the item walk is, and per item rather than by ancestry, since the
    // selector returns one item and the action is node-local.
    for( const bionic &bio : *this->my_bionics ) {
        // Crafter-aware, or a charged bionic quality resolves through the avatar.
        if( provider_quality_level( bio.get_weapon(), qual, this,
                                    false ) >= level ) {
            if( qty <= 1 ) {
                return true;
            }
            qty--;
        }
    }

    // level/qty are deliberately ignored on this branch, matching Character::has_quality. an
    // automation caller must answer as that function does when no reservation is involved,
    // or converting a call site silently changes what an NPC will do. the crafting gate
    // counts occurrences instead, through has_intrinsic_quality
    for( const trait_id &mut : get_functioning_mutations() ) {
        const auto &q = mut->provided_qualities.find( qual );
        if( q != mut->provided_qualities.end() ) {
            return true;
        }
    }

    for( const bodypart_id &bp : get_all_body_parts() ) {
        for( const bp_qualities_provided &bp_q : bp->qualities ) {
            if( bp_q.quality == qual && bp_q.level >= level &&
                float( get_part_hp_cur( bp ) ) / float( get_part_hp_max( bp ) ) >= bp_q.disable_percent ) {
                return true;
            }
        }
    }

    if( qty <= 0 ) {
        return true;
    }
    // Nonrecursive, so a container is not credited for a tool inside it that the
    // selector would then decline to return.
    const auto measure = [&qual, this]( const item & it ) {
        return craft_reservation::usable_by_automation( it )
               ? provider_quality_level( it, qual, this, false )
               : INT_MIN;
    };
    return has_quality_internal( *this, qual, level, qty, measure ) == qty;
}

bool Character::has_intrinsic_quality( const quality_id &qual, int level, int qty ) const
{
    return static_cast<int>( intrinsic_quality_sources( qual, level ).size() ) >= qty;
}

bool read_only_visitable::has_tools( const itype_id &it, int quantity,
                                     const item_filter &filter ) const
{
    return has_amount( it, quantity, true, filter );
}

bool read_only_visitable::has_components( const itype_id &it, int quantity,
        const item_filter &filter ) const
{
    return has_amount( it, quantity, false, filter );
}

bool read_only_visitable::has_charges( const itype_id &it, int quantity,
                                       const item_filter &filter ) const
{
    return ( charges_of( it, INT_MAX, filter ) >= quantity );
}

template <typename T>
static int max_quality_internal( const T &self, const quality_id &qual )
{
    int res = INT_MIN;
    self.visit_items( [&res, &qual]( const item_location & e ) {
        res = std::max( res, e->get_quality( qual ) );
        return VisitResponse::NEXT;
    } );
    return res;
}

static int max_quality_from_vpart( const vehicle &veh, int part, const quality_id &qual )
{
    int res = INT_MIN;

    point_rel_ms pos = veh.part( part ).mount;
    for( const int &n : veh.parts_at_relative( pos, true ) ) {
        const vehicle_part &vp = veh.part( n );

        // only unbroken parts can provide tool qualities
        if( !vp.is_broken() ) {
            auto tq = vp.info().qualities;
            auto iter = tq.find( qual );

            // does the part provide this quality?
            if( iter != tq.end() ) {
                res = std::max( res, iter->second );
            }
        }
    }
    return res;
}

int read_only_visitable::max_quality( const quality_id &qual ) const
{
    return max_quality_internal( *this, qual );
}

/** @relates visitable */
int Character::max_quality( const quality_id &qual ) const
{
    int res = INT_MIN;

    for( const bionic &bio : *my_bionics ) {
        res = std::max( res, bio.get_quality( qual ) );
    }

    for( const trait_id &mut : get_functioning_mutations() ) {
        const auto &q = mut->provided_qualities.find( qual );
        if( q != mut->provided_qualities.end() ) {
            res = std::max( res, q->second );
        }
    }


    for( const bodypart_id &bp : get_all_body_parts() ) {
        for( const bp_qualities_provided &bp_q : bp->qualities ) {
            if( bp_q.quality == qual &&
                float( get_part_hp_cur( bp ) ) / float( get_part_hp_max( bp ) ) >= bp_q.disable_percent ) {
                res = std::max( res, bp_q.level );
            }
        }
    }

    return std::max( res, max_quality_internal( *this, qual ) );
}

int Character::max_quality( const quality_id &qual, int radius ) const
{
    int res = max_quality( qual );

    if( radius > 0 ) {
        res = std::max( res,
                        crafting_inventory( tripoint_bub_ms::zero, radius, true )
                        .max_quality( qual ) );
    }

    return res;
}

/** @relates visitable */
int vehicle_cursor::max_quality( const quality_id &qual ) const
{
    int vpart = ignore_vpart ? 0 : max_quality_from_vpart( veh, part, qual );
    return std::max( vpart, max_quality_internal( *this, qual ) );
}

/** @relates visitable */
int vehicle_selector::max_quality( const quality_id &qual ) const
{
    int res = INT_MIN;
    for( const vehicle_cursor &e : *this ) {
        res = std::max( res, e.max_quality( qual ) );
    }
    return res;
}

template<typename T, typename V>
static inline std::vector<T> items_with_internal( V &self, const item_filter
        &filter )
{
    std::vector<T> res;
    self.visit_items( [&res, &filter]( const item_location & node ) {
        if( filter( *node ) ) {
            res.push_back( const_cast<T>( node.get_item() ) );
        }
        return VisitResponse::NEXT;
    } );
    return res;
}

/** @relates visitable */
std::vector<const item *> read_only_visitable::items_with(
    const item_filter &filter ) const
{
    return items_with_internal<const item *>( *this, filter );
}
/** @relates visitable */
std::vector<item *> read_only_visitable::items_with(
    const item_filter &filter )
{
    return items_with_internal<item *>( *this, filter );
}

static constexpr enum_bitset<pocket_type> default_visit_pockets = {
    pocket_type::CONTAINER, pocket_type::E_FILE_STORAGE
};

template<typename Fn>
static bool has_item_matching( const item &node, const Fn &filter )
{
    if( filter( node ) ) {
        return true;
    }
    for( const item_pocket &pocket : node.get_contents().get_all_pockets() ) {
        if( !pocket.is_type( default_visit_pockets ) ) {
            continue;
        }
        for( const item &e : pocket.get_contents() ) {
            if( has_item_matching( e, filter ) ) {
                return true;
            }
        }
    }
    return false;
}

template<typename Fn>
static void collect_items_matching( const item &node, const Fn &filter,
                                    std::vector<const item *> &res )
{
    if( filter( node ) ) {
        res.push_back( &node );
    }
    for( const item_pocket &pocket : node.get_contents().get_all_pockets() ) {
        if( !pocket.is_type( default_visit_pockets ) ) {
            continue;
        }
        for( const item &e : pocket.get_contents() ) {
            collect_items_matching( e, filter, res );
        }
    }
}

static VisitResponse visit_internal( const std::function<VisitResponse( const item_location & )>
                                     &func,
                                     const item_location &node,
                                     const enum_bitset<pocket_type> allowed_pockets =
                                             default_visit_pockets )
{
    if( !node.valid() ) {
        return VisitResponse::NEXT;
    }
    switch( func( node ) ) {
        case VisitResponse::ABORT:
            return VisitResponse::ABORT;

        case VisitResponse::NEXT:
            if( node.visit_contents( func, allowed_pockets ) == VisitResponse::ABORT ) {
                return VisitResponse::ABORT;
            }
            [[fallthrough]];

        case VisitResponse::SKIP:
            return VisitResponse::NEXT;
    }

    /* never reached but suppresses GCC warning */
    return VisitResponse::ABORT;
}

VisitResponse item_location::visit_contents( const
        std::function<VisitResponse( const item_location & )>
        &func, const enum_bitset<pocket_type> allowed_pockets ) const
{
    return const_cast<item *>( get_item() )->visit_contents( func, *this, allowed_pockets );
}

static VisitResponse visit_internal_legacy( const std::function<VisitResponse( item *, item * )>
        &func, const item *node, item *parent = nullptr,
        const enum_bitset<pocket_type> allowed_pockets = default_visit_pockets )
{
    // hack to avoid repetition
    item *m_node = const_cast<item *>( node );

    switch( func( m_node, parent ) ) {
        case VisitResponse::ABORT:
            return VisitResponse::ABORT;

        case VisitResponse::NEXT:
            if( m_node->visit_contents_legacy( func, m_node, allowed_pockets ) == VisitResponse::ABORT ) {
                return VisitResponse::ABORT;
            }
            [[fallthrough]];

        case VisitResponse::SKIP:
            return VisitResponse::NEXT;
    }

    /* never reached but suppresses GCC warning */
    return VisitResponse::ABORT;
}

bool item::has_quality( const quality_id &qual, int level, int qty ) const
{
    return has_quality_internal_item( *this, qual, level, qty ) == qty;
}

std::vector<const item *> item::items_with( const item_filter &filter ) const
{
    std::vector<const item *> res;
    collect_items_matching( *this, filter, res );
    return res;
}

VisitResponse item::visit_contents_legacy( const std::function<VisitResponse( item *, item * )>
        &func, item *parent, const enum_bitset<pocket_type> allowed_pockets )
{
    return contents.visit_contents_legacy( func, parent, allowed_pockets );
}

VisitResponse item::visit_contents( const std::function<VisitResponse( const item_location & )>
                                    &func, const item_location &parent,
                                    const enum_bitset<pocket_type> allowed_pockets )
{
    return contents.visit_contents( func, parent, allowed_pockets );
}

VisitResponse item_contents::visit_contents_legacy( const
        std::function<VisitResponse( item *, item * )>
        &func, item *parent, const enum_bitset<pocket_type> allowed_pockets )
{
    for( item_pocket &pocket : contents ) {
        if( !pocket.is_type( allowed_pockets ) ) {
            continue;
        }
        if( pocket.visit_contents_legacy( func, parent, allowed_pockets ) == VisitResponse::ABORT ) {
            return VisitResponse::ABORT;
        }
    }
    return VisitResponse::NEXT;
}

VisitResponse item_contents::visit_contents( const
        std::function<VisitResponse( const item_location & )>
        &func, const item_location &parent, const enum_bitset<pocket_type> allowed_pockets )
{
    for( item_pocket &pocket : contents ) {
        if( !pocket.is_type( allowed_pockets ) ) {
            // anything that is not CONTAINER is accessible only via its specific accessor
            continue;
        }
        switch( pocket.visit_contents( func, parent, allowed_pockets ) ) {
            case VisitResponse::ABORT:
                return VisitResponse::ABORT;
            default:
                break;
        }
    }
    return VisitResponse::NEXT;
}

VisitResponse item_pocket::visit_contents_legacy( const
        std::function<VisitResponse( item *, item * )>
        &func, item *parent, const enum_bitset<pocket_type> allowed_pockets )
{
    for( item &e : contents ) {
        switch( visit_internal_legacy( func, &e, parent, allowed_pockets ) ) {
            case VisitResponse::ABORT:
                return VisitResponse::ABORT;
            default:
                break;
        }
    }
    return VisitResponse::NEXT;
}

VisitResponse item_pocket::visit_contents( const
        std::function<VisitResponse( const item_location & )>
        &func, const item_location &parent, const enum_bitset<pocket_type> allowed_pockets )
{
    for( item &e : contents ) {
        switch( visit_internal( func, item_location( parent, &e ), allowed_pockets ) ) {
            case VisitResponse::ABORT:
                return VisitResponse::ABORT;
            default:
                break;
        }
    }
    return VisitResponse::NEXT;
}

VisitResponse item::visit_items(
    const std::function<VisitResponse( item *, item * )> &func ) const
{
    return visit_internal_legacy( func, this );
}

bool item::has_item( const item &rhs ) const
{
    return has_item_matching( *this, [&rhs]( const item & lhs ) {
        return &rhs == &lhs;
    } );
}

bool item::has_item_with( const std::function<bool( const item & )> &filter ) const
{
    return has_item_matching( *this, filter );
}

/** @relates visitable */
VisitResponse item_location::visit_items(
    const std::function<VisitResponse( const item_location & )> &func ) const
{
    return visit_internal( func, *this );
}

/** @relates visitable */
VisitResponse temp_crafting_inventory::visit_items(
    const std::function<VisitResponse( const item_location & )> &func ) const
{
    for( const item_location &it : item_copies ) {
        if( visit_internal( func, it ) == VisitResponse::ABORT ) {
            return VisitResponse::ABORT;
        }
    }
    for( const item_location &loc : items_loc ) {
        if( visit_internal( func, loc ) == VisitResponse::ABORT ) {
            return VisitResponse::ABORT;
        }
    }
    return VisitResponse::NEXT;
}

VisitResponse outfit::visit_items( const Character &wearer,
                                   const std::function<VisitResponse( const item_location & )> &func )
const
{
    for( const item &e : worn ) {
        // i'm cheating with const_cast so i don't have to make a bunch of copies of this function
        if( visit_internal( func, item_location( const_cast<Character &>( wearer ),
                            const_cast<item *>( &e ) ) ) == VisitResponse::ABORT ) {
            return VisitResponse::ABORT;
        }
    }
    return VisitResponse::NEXT;
}

VisitResponse Character::visit_carried( const std::function<VisitResponse( const item_location & )>
                                        &func ) const
{
    if( !weapon.is_null() &&
        visit_internal( func, item_location( const_cast<Character &>( *this ),
                        const_cast<item *>( &weapon ) ) ) == VisitResponse::ABORT ) {
        return VisitResponse::ABORT;
    }

    if( worn.visit_items( *this, func ) == VisitResponse::ABORT ) {
        return VisitResponse::ABORT;
    }
    return VisitResponse::NEXT;
}
/** @relates visitable */
VisitResponse Character::visit_items( const std::function<VisitResponse( const item_location & )>
                                      &func )
const
{
    if( visit_carried( func ) == VisitResponse::ABORT ) {
        return VisitResponse::ABORT;
    }

    for( const item *e : get_pseudo_items() ) {
        if( visit_internal( func, item_location( const_cast<Character &>( *this ),
                            const_cast<item *>( e ) ) ) == VisitResponse::ABORT ) {
            return VisitResponse::ABORT;
        }
    }
    return VisitResponse::NEXT;
}

static VisitResponse visit_items_internal( map *here,
        const tripoint_bub_ms p, const std::function<VisitResponse( const item_location & )> &func )
{
    // check furniture pseudo items
    if( here->furn( p ) != furn_str_id::NULL_ID() ) {
        itype_id it_id = here->furn( p )->crafting_pseudo_item;
        if( it_id.is_valid() ) {
            item it( it_id );
            if( visit_internal( func, item_location( map_cursor( here, p ), &it ) ) == VisitResponse::ABORT ) {
                return VisitResponse::ABORT;
            }
        }
    }

    // skip inaccessible items
    if( here->has_flag( ter_furn_flag::TFLAG_SEALED, p ) &&
        !here->has_flag( ter_furn_flag::TFLAG_LIQUIDCONT, p ) ) {
        return VisitResponse::NEXT;
    }

    for( item &e : here->i_at( p ) ) {
        if( visit_internal( func, item_location( map_cursor( here, p ), &e ) ) == VisitResponse::ABORT ) {
            return VisitResponse::ABORT;
        }
    }
    return VisitResponse::NEXT;
}

/** @relates visitable */
VisitResponse map_cursor::visit_items(
    const std::function<VisitResponse( const item_location & )> &func ) const
{
    if( get_map().inbounds( pos_bub() ) ) {
        return visit_items_internal( &get_map(), pos_bub(), func );
    } else {
        tinymap here; // Tinymap is sufficient. Only looking at single location, so no Z level need.
        // pos returns the pos_bub location of the target relative to the reality bubble
        // even though the location isn't actually inside of it. Thus, we're loading a map
        // around that location to do our work.
        const tripoint_abs_ms abs_pos = pos_abs();
        here.load( project_to<coords::omt>( abs_pos ), false );
        tripoint_omt_ms p = here.get_omt( abs_pos );
        return visit_items_internal( here.cast_to_map(), rebase_bub( p ), func );
    }
}

/** @relates visitable */
VisitResponse map_selector::visit_items(
    const std::function<VisitResponse( const item_location & )> &func ) const
{
    for( map_cursor &cursor : * ( const_cast<map_selector *>( this ) ) ) {
        if( cursor.visit_items( func ) == VisitResponse::ABORT ) {
            return VisitResponse::ABORT;
        }
    }
    return VisitResponse::NEXT;
}

/** @relates visitable */
VisitResponse vehicle_cursor::visit_items(
    const std::function<VisitResponse( const item_location & )> &func ) const
{
    const vehicle_part &vp = veh.part( part );
    const int idx = veh.part_with_feature( vp.mount, "CARGO", true );
    if( idx >= 0 ) {
        for( item &e : veh.get_items( veh.part( idx ) ) ) {
            if( visit_internal( func, item_location( vehicle_cursor( veh, idx ),
                                &e ) ) == VisitResponse::ABORT ) {
                return VisitResponse::ABORT;
            }
        }
    }
    return VisitResponse::NEXT;
}

/** @relates visitable */
VisitResponse vehicle_selector::visit_items(
    const std::function<VisitResponse( const item_location & )> &func ) const
{
    for( const vehicle_cursor &cursor :  *this ) {
        if( cursor.visit_items( func ) == VisitResponse::ABORT ) {
            return VisitResponse::ABORT;
        }
    }
    return VisitResponse::NEXT;
}

/** @relates visitable */
item visitable::remove_item( item &it )
{
    auto obj = remove_items_with( [&it]( const item & e ) {
        return &e == &it;
    }, 1 );
    if( !obj.empty() ) {
        return obj.front();

    } else {
        debugmsg( "Tried removing item '%s' (typeId=%s, charges=%d) "
                  "from object which did not contain it",
                  it.tname(), it.typeId().str(), it.charges );
        return item();
    }
}

item_location visitable::only_item() const
{
    item_location ret;

    visit_items( [&ret]( const item_location & node ) {

        // if got valid, it means this is at least a second loop
        if( ret.valid() ) {
            debugmsg( "visitable::only_item() was called with more than one item in visitable" );
        }
        ret = node;

        return VisitResponse::NEXT;
    } );

    return ret;
}

/** @relates visitable */
std::list<item> item_location::remove_items_with( const std::function<bool( const item &e )>
        &filter, int count )
{
    std::list<item> res;

    if( count <= 0 || !valid() ) {
        // nothing to do
        return res;
    }

    get_item()->remove_internal( filter, count, res );

    // updating pockets is only necessary when removing mods,
    // but no way to determine where something got removed here
    get_item()->update_modified_pockets();

    if( !res.empty() ) {
        on_contents_changed();
    }

    return res;
}

item temp_crafting_inventory::remove_item( item &it )
{
    for( auto iter = item_copies.begin(); iter != item_copies.end(); ) {
        if( iter->get_item() == &it ) {
            item_copies.erase( iter );
            break;
        }
        ++iter;
    }
    for( auto iter = temp_owned_items.begin(); iter != temp_owned_items.end(); ) {
        if( &it == &*iter ) {
            item erase_it( *iter );
            temp_owned_items.erase( iter );
            return erase_it;
        }
        ++iter;
    }
    return item();
}

std::list<item> temp_crafting_inventory::remove_items_with( const
        std::function<bool( const item &e )> &filter, int count )
{
    drop_caches();
    std::list<item> res;

    if( count <= 0 ) {
        // nothing to do
        return res;
    }

    for( auto iter = item_copies.begin(); iter != item_copies.end(); ) {
        if( filter( **iter ) ) {
            const int c = ( *iter )->count();
            res.push_back( **iter );
            item_location loc = *iter;
            iter = item_copies.erase( iter );
            loc.remove_item();
            count -= c;
        } else {
            ++iter;
        }
        if( count <= 0 ) {
            if( count < 0 ) {
                debugmsg( "temp_crafting_inventory::remove_items_with removed too many item locs" );
            }
            return res;
        }
    }

    for( auto iter = items_loc.begin(); iter != items_loc.end(); ) {
        if( filter( **iter ) ) {
            const int c = ( *iter )->count();
            res.push_back( **iter );
            iter = items_loc.erase( iter );
            count -= c;
        } else {
            ++iter;
        }
        if( count <= 0 ) {
            if( count < 0 ) {
                debugmsg( "temp_crafting_inventory::remove_items_with removed too many item locs" );
            }
            return res;
        }
    }

    return res;
}

std::list<item> outfit::remove_items_with( Character &guy,
        const item_filter &filter, int &count )
{
    std::list<item> res;
    for( auto iter = worn.begin(); iter != worn.end(); ) {
        if( filter( *iter ) ) {
            iter->on_takeoff( guy );
            res.splice( res.end(), worn, iter++ );
            if( --count == 0 ) {
                return res;
            }
        } else {
            iter->remove_internal( filter, count, res );
            if( count == 0 ) {
                return res;
            }
            ++iter;
        }
    }
    return res;
}

/** @relates visitable */
std::list<item> Character::remove_items_with( const
        std::function<bool( const item &e )> &filter, int count )
{
    std::list<item> res;

    if( count <= 0 ) {
        // nothing to do
        return res;
    }

    invalidate_weight_carried_cache();

    // then try any worn items
    std::list<item> worn_res = worn.remove_items_with( *this, filter, count );
    res.insert( res.end(), worn_res.begin(), worn_res.end() );

    if( count > 0 ) {
        // finally try the currently wielded item (if any)
        if( filter( weapon ) ) {
            res.push_back( remove_weapon() );
            count--;
        } else {
            weapon.remove_internal( filter, count, res );
        }
    }

    return res;
}

/** @relates visitable */
std::list<item> map_cursor::remove_items_with( const
        std::function<bool( const item &e )> &filter, int count )
{
    std::list<item> res;

    if( count <= 0 ) {
        // nothing to do
        return res;
    }

    map &here = get_map();
    if( !here.inbounds( pos_bub() ) ) {
        debugmsg( "cannot remove items from map: cursor out-of-bounds" );
        return res;
    }

    // fetch the appropriate item stack
    point_sm_ms offset;
    submap *sub = here.get_submap_at( pos_bub(), offset );
    cata::colony<item> &stack = sub->get_items( offset );

    for( auto iter = stack.begin(); iter != stack.end(); ) {
        if( filter( *iter ) ) {
            // if necessary remove item from the luminosity map
            sub->update_lum_rem( offset, *iter );
            if( iter->is_emissive() ) {
                here.set_lightmap_cache_dirty( pos_bub().z() );
            }

            // finally remove the item
            res.push_back( *iter );
            iter = stack.erase( iter );

            if( --count == 0 ) {
                break;
            }
        } else {
            iter->remove_internal( filter, count, res );
            if( count == 0 ) {
                break;
            }
            ++iter;
        }
    }
    return res;
}

/** @relates visitable */
std::list<item> map_selector::remove_items_with( const
        std::function<bool( const item &e )> &filter, int count )
{
    std::list<item> res;

    for( map_cursor &cursor : *this ) {
        std::list<item> out = cursor.remove_items_with( filter, count );
        count -= out.size();
        res.splice( res.end(), out );
    }

    return res;
}

/** @relates visitable */
std::list<item> vehicle_cursor::remove_items_with( const
        std::function<bool( const item &e )> &filter, int count )
{
    std::list<item> res;

    if( count <= 0 ) {
        // nothing to do
        return res;
    }
    const vehicle_part &vp = veh.part( part );
    const int idx = veh.part_with_feature( vp.mount, "CARGO", false );
    if( idx < 0 ) {
        return res;
    }

    cata::colony<item> &items = veh.part( idx ).items;
    for( auto iter = items.begin(); iter != items.end(); ) {
        if( filter( *iter ) ) {
            if( iter->is_emissive() ) {
                map &here = get_map();
                here.set_lightmap_cache_dirty( veh.bub_part_pos( here, veh.part( part ) ).z() );
            }
            res.push_back( *iter );
            iter = items.erase( iter );

            if( --count == 0 ) {
                return res;
            }
        } else {
            iter->remove_internal( filter, count, res );
            if( count == 0 ) {
                return res;
            }
            ++iter;
        }
    }

    if( !res.empty() ) {
        // if we removed any items then invalidate the cached mass
        veh.invalidate_mass();
    }

    return res;
}

/** @relates visitable */
std::list<item> vehicle_selector::remove_items_with( const
        std::function<bool( const item &e )> &filter, int count )
{
    std::list<item> res;

    for( vehicle_cursor &cursor : *this ) {
        std::list<item> out = cursor.remove_items_with( filter, count );
        count -= out.size();
        res.splice( res.end(), out );
    }

    return res;
}

namespace
{
// Per-tool stock for charges_of dedup. Legacy contributes local charges;
// multimag records per-battery-pocket so shared-pool greedy can bill K uses
// without re-solving firing_requirements.
struct tool_stock_entry {
    enum class kind_t { LEGACY, MULTIMAG };
    kind_t kind = kind_t::LEGACY;
    bool uses_ups = false;
    bool uses_bionic = false;
    int local_charges = 0;
    const item *src = nullptr;
    std::vector<std::pair<int, int>> battery;
};
} // namespace

static tool_stock_entry build_multimag_entry( const item &e )
{
    tool_stock_entry out;
    out.kind = tool_stock_entry::kind_t::MULTIMAG;
    out.uses_ups = e.has_flag( json_flag_USE_UPS );
    out.uses_bionic = e.has_flag( json_flag_USES_BIONIC_POWER );
    out.src = &e;

    // Tools lower consumption_per_use into firing_requirements per_mode[DEFAULT].
    const std::vector<pocket_consumption_entry> *entries =
        e.type->firing_requirements.for_mode( gun_mode_DEFAULT );
    if( entries == nullptr ) {
        return out;
    }
    for( const pocket_consumption_entry &pce : *entries ) {
        const item_pocket *pkt = e.pocket_by_id( pce.pocket );
        if( pkt == nullptr || pce.qty < 1 ) {
            continue;
        }
        if( e.pocket_accepts_battery( pkt ) ) {
            out.battery.emplace_back( e.ammo_remaining_in_pocket( pce.pocket ), pce.qty );
        }
    }
    return out;
}

static void record_tool_charges( const item &e, const itype_id &id,
                                 const item_filter &filter, bool in_tools,
                                 const map &here, std::vector<tool_stock_entry> &entries,
                                 int &raw_ups_charges )
{
    if( ( id == e.typeId() || ( in_tools && id == e.ammo_current() ) ||
          ( id == itype_UPS && e.has_flag( flag_IS_UPS ) ) ) &&
        filter( e ) && !e.is_broken() ) {
        if( id == itype_UPS && e.has_flag( flag_IS_UPS ) ) {
            raw_ups_charges = sum_no_wrap( raw_ups_charges,
                                           e.ammo_remaining_linked( here, nullptr ) );
        } else if( id != itype_UPS ) {
            if( e.uses_firing_requirements() ) {
                entries.push_back( build_multimag_entry( e ) );
            } else {
                tool_stock_entry entry;
                entry.kind = tool_stock_entry::kind_t::LEGACY;
                if( e.count_by_charges() ) {
                    entry.local_charges = e.charges;
                } else {
                    entry.local_charges = e.ammo_remaining_linked( here, nullptr );
                    entry.uses_ups = e.has_flag( json_flag_USE_UPS );
                    entry.uses_bionic = e.has_flag( json_flag_USES_BIONIC_POWER );
                }
                entries.push_back( entry );
            }
        }
    }
}


template <typename T>
static void scan_tool_charges( const T &self, const itype_id &id,
                               const item_filter &filter,
                               bool in_tools, std::vector<tool_stock_entry> &entries,
                               int &raw_ups_charges )
{
    const map &here = get_map();
    self.visit_items( [&]( const item_location & e ) {
        record_tool_charges( *e, id, filter, in_tools, here, entries, raw_ups_charges );
        return e->is_container() ? VisitResponse::NEXT : VisitResponse::SKIP;
    } );
}

static void scan_tool_charges_item( const item &self, const itype_id &id,
                                    const item_filter &filter,
                                    bool in_tools, std::vector<tool_stock_entry> &entries,
                                    int &raw_ups_charges )
{
    const map &here = get_map();
    self.visit_items( [&]( const item * e, const item * ) {
        record_tool_charges( *e, id, filter, in_tools, here, entries, raw_ups_charges );
        return e->is_container() ? VisitResponse::NEXT : VisitResponse::SKIP;
    } );
}

template <typename M>
static int apply_external_pools_legacy( const M &main,
                                        const std::vector<tool_stock_entry> &entries, int limit,
                                        const std::function<void( int )> &visitor )
{
    int qty = 0;
    bool any_ups = false;
    bool any_bionic = false;
    for( const tool_stock_entry &e : entries ) {
        qty = sum_no_wrap( qty, e.local_charges );
        any_ups = any_ups || e.uses_ups;
        any_bionic = any_bionic || e.uses_bionic;
    }
    // bio_ups: USE_UPS tools also drain active bio_ups bionic energy.
    if( any_ups && qty < limit && get_player_character().has_active_bionic( bio_ups ) ) {
        qty = sum_no_wrap( qty, static_cast<int>( units::to_kilojoule(
                               get_player_character().get_power_level() ) ) );
    }
    if( any_bionic ) {
        qty = sum_no_wrap( qty, static_cast<int>( units::to_kilojoule(
                               get_player_character().get_power_level() ) ) );
    }
    if( qty < limit && any_ups ) {
        const int used_ups = main.charges_of( itype_UPS, limit - qty );
        qty += used_ups;
        if( visitor ) {
            visitor( used_ups );
        }
    }
    return std::min( qty, limit );
}

template <typename M>
static int apply_external_pools_multimag( const M &main,
        const std::vector<tool_stock_entry> &entries, int limit )
{
    bool any_ups = false;
    bool any_bionic = false;
    for( const tool_stock_entry &e : entries ) {
        any_ups = any_ups || e.uses_ups;
        any_bionic = any_bionic || e.uses_bionic;
    }
    // UPS goes through main so ground UPS in crafting_inventory is seen.
    // Character::charges_of(itype_UPS) strips bio_ups; add it back here.
    int external = 0;
    if( any_bionic ) {
        external = sum_no_wrap( external, static_cast<int>( units::to_kilojoule(
                                    get_player_character().get_power_level() ) ) );
    }
    if( any_ups ) {
        if( get_player_character().has_active_bionic( bio_ups ) ) {
            external = sum_no_wrap( external, static_cast<int>( units::to_kilojoule(
                                        get_player_character().get_power_level() ) ) );
        }
        external = sum_no_wrap( external, main.charges_of( itype_UPS, INT_MAX ) );
    }

    int total = 0;
    int external_remaining = external;
    map &here = get_map();
    for( const tool_stock_entry &e : entries ) {
        if( e.src == nullptr ) {
            continue;
        }
        // Cable to a linked vehicle battery is per-tool, not shared, so it
        // adds to this tool's budget without affecting the shared external.
        const int cable_pool = e.src->available_cable_charges( here );
        const int budget = sum_no_wrap( external_remaining, cable_pool );
        const int uses = e.src->feasible_tool_uses( budget );
        // Battery consumed for K uses is sum max(0, K * per_use - local) over
        // battery pockets. Drain cable first (matches firing-loop order), then
        // bill the remainder to the shared external pool.
        int64_t consumed = 0;
        for( const std::pair<int, int> &b : e.battery ) {
            const int64_t per = b.second;
            const int64_t local = b.first;
            consumed += std::max<int64_t>( 0, static_cast<int64_t>( uses ) * per - local );
        }
        const int64_t cable_used = std::min<int64_t>( consumed, cable_pool );
        const int64_t shared_used = consumed - cable_used;
        external_remaining -= static_cast<int>(
                                  std::min<int64_t>( shared_used, external_remaining ) );
        total = sum_no_wrap( total, uses );
        if( total >= limit ) {
            break;
        }
    }
    return std::min( total, limit );
}

template <typename M>
static int apply_external_pools( const M &main,
                                 const std::vector<tool_stock_entry> &entries, int limit,
                                 const std::function<void( int )> &visitor, int raw_ups_charges )
{
    if( raw_ups_charges > 0 ) {
        return std::min( raw_ups_charges, limit );
    }
    std::vector<tool_stock_entry> legacy;
    std::vector<tool_stock_entry> multi;
    legacy.reserve( entries.size() );
    multi.reserve( entries.size() );
    for( const tool_stock_entry &e : entries ) {
        if( e.kind == tool_stock_entry::kind_t::MULTIMAG ) {
            multi.push_back( e );
        } else {
            legacy.push_back( e );
        }
    }
    int total = 0;
    if( !legacy.empty() ) {
        total = sum_no_wrap( total, apply_external_pools_legacy( main, legacy, limit, visitor ) );
    }
    if( !multi.empty() && total < limit ) {
        total = sum_no_wrap( total, apply_external_pools_multimag( main, multi, limit - total ) );
    }
    return std::min( total, limit );
}

template <typename T, typename M>
static int charges_of_internal( const T &self, const M &main, const itype_id &id, int limit,
                                const item_filter &filter,
                                const std::function<void( int )> &visitor, bool in_tools )
{
    std::vector<tool_stock_entry> entries;
    int raw_ups_charges = 0;
    scan_tool_charges( self, id, filter, in_tools, entries, raw_ups_charges );
    return apply_external_pools( main, entries, limit, visitor, raw_ups_charges );
}

template <typename T>
static std::pair<int, int> kcal_range_of_internal( const T &self, const itype_id &id,
        const item_filter &filter, Character &player_character )
{
    std::pair<int, int> result( INT_MAX, INT_MIN );
    self.visit_items( [&result, &id, &filter, &player_character]( const item_location & e ) {
        if( e->typeId() == id && filter( *e ) ) {
            int kcal = player_character.compute_effective_nutrients( *e ).kcal();
            if( kcal < result.first ) {
                result.first = kcal;
            }
            if( kcal > result.second ) {
                result.second = kcal;
            }
        }
        return VisitResponse::NEXT;
    } );
    return result;
}

std::pair<int, int> read_only_visitable::kcal_range( const itype_id &id,
        const item_filter &filter, Character &player_character ) const
{
    return kcal_range_of_internal( *this, id, filter, player_character );
}

std::pair<int, int> Character::kcal_range( const itype_id &id,
        const item_filter &filter, Character &player_character ) const
{
    return kcal_range_of_internal( *this, id, filter, player_character );
}

/** @relates visitable */
int read_only_visitable::charges_of( const itype_id &what, int limit,
                                     const item_filter &filter,
                                     const std::function<void( int )> &visitor, bool in_tools ) const
{
    return charges_of_internal( *this, *this, what, limit, filter, visitor, in_tools );
}

/** @relates visitable */
int Character::charges_of( const itype_id &what, int limit,
                           const item_filter &filter,
                           const std::function<void( int )> &visitor, bool in_tools ) const
{
    if( what == itype_UPS ) {
        int ups_power = units::to_kilojoule( available_ups() );
        if( has_active_bionic( bio_ups ) ) {
            // Subtract bionic UPS as that is not handled here
            ups_power -= units::to_kilojoule( get_power_level() );
        }
        return std::min( ups_power, limit );
    }
    return charges_of_internal( *this, *this, what, limit, filter, visitor, in_tools );
}

template <typename T>
static int amount_of_internal( const T &self, const itype_id &id, bool pseudo, int limit,
                               const item_filter &filter )
{
    int qty = 0;
    self.visit_items( [&qty, &id, &pseudo, &limit, &filter]( const item_location & e ) {
        if( ( id == itype_any || e->typeId() == id ) &&
            !e->has_flag( json_flag_ITEM_BROKEN ) && filter( *e ) &&
            ( pseudo || !e->has_flag( json_flag_PSEUDO ) ) ) {
            qty = sum_no_wrap( qty, 1 );
        }
        return qty != limit ? VisitResponse::NEXT : VisitResponse::ABORT;
    } );
    return qty;
}

/** @relates visitable */
int read_only_visitable::amount_of( const itype_id &what, bool pseudo, int limit,
                                    const item_filter &filter ) const
{
    return amount_of_internal( *this, what, pseudo, limit, filter );
}

int item::amount_of( const itype_id &what, bool pseudo, int limit,
                     const item_filter &filter ) const
{
    int qty = 0;
    visit_items( [&qty, &what, &pseudo, &limit, &filter]( const item * e, const item * ) {
        if( ( what == itype_any || e->typeId() == what ) &&
            !e->has_flag( json_flag_ITEM_BROKEN ) && filter( *e ) &&
            ( pseudo || !e->has_flag( json_flag_PSEUDO ) ) ) {
            qty = sum_no_wrap( qty, 1 );
        }
        return qty != limit ? VisitResponse::NEXT : VisitResponse::ABORT;
    } );
    return qty;
}

int item::charges_of( const itype_id &what, int limit,
                      const std::function<bool( const item & )> &filter,
                      const std::function<void( int )> &visitor, bool in_tools ) const
{
    std::vector<tool_stock_entry> entries;
    int raw_ups_charges = 0;
    scan_tool_charges_item( *this, what, filter, in_tools, entries, raw_ups_charges );
    return apply_external_pools( *this, entries, limit, visitor, raw_ups_charges );
}

/** @relates visitable */
int temp_crafting_inventory::charges_of( const itype_id &what, int limit,
        const item_filter &filter,
        const std::function<void( int )> &visitor, bool in_tools ) const
{
    if( limit <= 0 ) {
        return 0;
    }
    if( what == itype_any ) {
        return read_only_visitable::charges_of( what, limit, filter, visitor, in_tools );
    }
    const type_index *idx = cached_index();
    if( idx == nullptr ) {
        return read_only_visitable::charges_of( what, limit, filter, visitor, in_tools );
    }
    const map &here = get_map();

    if( what == itype_UPS ) {
        int raw_ups_charges = 0;
        for( const item_location &loc : idx->ups ) {
            if( !loc ) {
                continue;
            }
            const item &e = *loc;
            if( filter( e ) && !e.is_broken() ) {
                raw_ups_charges = sum_no_wrap( raw_ups_charges,
                                               e.ammo_remaining_linked( here, nullptr ) );
                if( raw_ups_charges >= limit ) {
                    return limit;
                }
            }
        }
        return raw_ups_charges;
    }

    const auto found_type = idx->by_type.find( what );
    const auto found_ammo = in_tools ? idx->by_charge.find( what ) : idx->by_charge.end();
    const bool has_type = found_type != idx->by_type.end() &&
                          !found_type->second.charge_items.empty();
    const bool has_ammo = found_ammo != idx->by_charge.end();
    if( !has_type && !has_ammo ) {
        return 0;
    }

    int local_qty = 0;
    bool any_ups = false;
    bool any_bionic = false;
    std::vector<tool_stock_entry> entries;

    const auto visit_loc = [&]( const item_location & loc ) -> bool {
        if( !loc )
        {
            return false;
        }
        const item &e = *loc;
        if( !filter( e ) || e.is_broken() )
        {
            return false;
        }
        if( e.uses_firing_requirements() )
        {
            entries.push_back( build_multimag_entry( e ) );
            return false;
        }
        if( e.count_by_charges() )
        {
            local_qty = sum_no_wrap( local_qty, e.charges );
        } else
        {
            local_qty = sum_no_wrap( local_qty, e.ammo_remaining_linked( here, nullptr ) );
            any_ups = any_ups || e.has_flag( json_flag_USE_UPS );
            any_bionic = any_bionic || e.has_flag( json_flag_USES_BIONIC_POWER );
        }
        return local_qty >= limit;
    };

    if( has_type ) {
        for( const item_location &loc : found_type->second.charge_items ) {
            if( visit_loc( loc ) ) {
                return limit;
            }
        }
    }
    if( has_ammo ) {
        for( const item_location &loc : found_ammo->second ) {
            if( visit_loc( loc ) ) {
                return limit;
            }
        }
    }

    if( !any_ups && !any_bionic && entries.empty() ) {
        return std::min( local_qty, limit );
    }
    if( local_qty > 0 || any_ups || any_bionic ) {
        tool_stock_entry summary;
        summary.kind = tool_stock_entry::kind_t::LEGACY;
        summary.local_charges = local_qty;
        summary.uses_ups = any_ups;
        summary.uses_bionic = any_bionic;
        entries.push_back( summary );
    }
    return apply_external_pools( *this, entries, limit, visitor, 0 );
}

/** @relates visitable */
int temp_crafting_inventory::amount_of( const itype_id &what, bool pseudo, int limit,
                                        const item_filter &filter ) const
{
    // at limit zero the live walk stops early on a mismatch, which the index can't mirror
    if( what == itype_any || limit <= 0 ) {
        return read_only_visitable::amount_of( what, pseudo, limit, filter );
    }
    const type_index *idx = cached_index();
    if( idx == nullptr ) {
        return read_only_visitable::amount_of( what, pseudo, limit, filter );
    }
    const auto found = idx->by_type.find( what );
    if( found == idx->by_type.end() ) {
        return 0;
    }
    int qty = 0;
    for( const item_location &loc : found->second.items ) {
        if( qty >= limit ) {
            break;
        }
        if( !loc ) {
            continue;
        }
        if( !loc->has_flag( json_flag_ITEM_BROKEN ) &&
            ( pseudo || !loc->has_flag( json_flag_PSEUDO ) ) &&
            filter( *loc ) ) {
            qty = sum_no_wrap( qty, 1 );
        }
    }
    return qty;
}

/** @relates visitable */
int Character::amount_of( const itype_id &what, bool pseudo, int limit,
                          const item_filter &filter ) const
{
    if( pseudo ) {
        for( const item *pseudos : get_pseudo_items() ) {
            if( pseudos->typeId() == what ) {
                return 1;
            }
        }
    }

    if( what == itype_apparatus && pseudo ) {
        int qty = 0;
        visit_items( [&qty, &limit, &filter]( const item_location & e ) {
            if( e->get_quality( qual_SMOKE_PIPE ) >= 1 && filter( *e ) ) {
                qty = sum_no_wrap( qty, 1 );
            }
            return qty < limit ? VisitResponse::SKIP : VisitResponse::ABORT;
        } );
        return std::min( qty, limit );
    }

    return amount_of_internal( *this, what, pseudo, limit, filter );
}

/** @relates visitable */
bool read_only_visitable::has_amount( const itype_id &what, int qty, bool pseudo,
                                      const item_filter &filter ) const
{
    return amount_of( what, pseudo, qty, filter ) == qty;
}
