#if defined(TILES)
#include "cata_tiles.h"
#include "tileset_loader.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <unordered_set>
#include <variant>

#include "action.h"
#include "avatar.h"
#include "cached_options.h"
#include "calendar.h"
#include "cata_assert.h"
#include "cata_scope_helpers.h"
#include "cata_utility.h"
#include "catacharset.h"
#include "character.h"
#include "character_id.h"
#include "clzones.h"
#include "colony.h"
#include "color.h"
#include "creature_tracker.h"
#include "cursesdef.h"
#include "cursesport.h"
#include "debug.h"
#include "dialogue.h"
#include "enum_conversions.h"
#include "enums.h"
#include "field.h"
#include "field_type.h"
#include "flexbuffer_json.h"
#include "game.h"
#include "game_constants.h"
#include "sdl_gamepad.h"
#include "item.h"
#include "item_factory.h"
#include "itype.h"
#include "json.h"
#include "json_loader.h"
#include "level_cache.h"
#include "lightmap.h"
#include "line.h"
#include "magic_enchantment.h"
#include "map.h"
#include "map_extras.h"
#include "map_memory.h"
#include "map_scale_constants.h"
#include "mapdata.h"
#include "maptile_fwd.h"
#include "mdarray.h"
#include "monster.h"
#include "monstergenerator.h"
#include "mtype.h"
#include "mutation.h"
#include "npc.h"
#include "npc_attack.h"
#include "omdata.h"
#include "output.h"
#include "overlay_ordering.h"
#include "overmap.h"
#include "pixel_minimap.h"
#include "scent_map.h"
#include "sdl_renderer_recovery.h"
#include "sdl_utils.h"
#include "sdl_wrappers.h"
#include "sdltiles.h"
#include "smooth_lighting.h"
#include "sounds.h"
#include "string_formatter.h"
#include "submap.h"
#include "tile_tint.h"
#include "tileray.h"
#include "translation.h"
#include "trap.h"
#include "type_id.h"
#include "units_utility.h"
#include "value_ptr.h"
#include "veh_type.h"
#include "vehicle.h"
#include "viewer.h"
#include "vpart_position.h"
#include "weather.h"
#include "weather_type.h"
#include "weighted_list.h"

static const efftype_id effect_ridden( "ridden" );

static const itype_id itype_corpse( "corpse" );

static const trait_id trait_INATTENTIVE( "INATTENTIVE" );

static const trap_str_id tr_unfinished_construction( "tr_unfinished_construction" );

static const std::string ITEM_HIGHLIGHT( "highlight_item" );
static const std::string ZOMBIE_REVIVAL_INDICATOR( "zombie_revival_indicator" );

static const std::array<std::string, 8> multitile_keys = {{
        "center",
        "corner",
        "edge",
        "t_connection",
        "end_piece",
        "unconnected",
        "open",
        "broken"
    }
};

static const std::string empty_string;
static const std::array<std::string, 18> TILE_CATEGORY_IDS = {{
        "", // TILE_CATEGORY::NONE,
        "vehicle_part", // TILE_CATEGORY::VEHICLE_PART,
        "terrain", // TILE_CATEGORY::TERRAIN,
        "item", // TILE_CATEGORY::ITEM,
        "furniture", // TILE_CATEGORY::FURNITURE,
        "trap", // TILE_CATEGORY::TRAP,
        "field", // TILE_CATEGORY::FIELD,
        "lighting", // TILE_CATEGORY::LIGHTING,
        "monster", // TILE_CATEGORY::MONSTER,
        "bullet", // TILE_CATEGORY::BULLET,
        "hit_entity", // TILE_CATEGORY::HIT_ENTITY,
        "weather", // TILE_CATEGORY::WEATHER,
        "overmap_terrain", // TILE_CATEGORY::OVERMAP_TERRAIN
        "overmap_vision_level", // TILE_CATEGORY::OVERMAP_VISION_LEVEL
        "overmap_weather", // TILE_CATEGORY::OVERMAP_WEATHER
        "map_extra", // TILE_CATEGORY::MAP_EXTRA
        "overmap_note", // TILE_CATEGORY::OVERMAP_NOTE
        "portrait", // TILE_CATEGORY::PORTRAIT
    }
};

static_assert( TILE_CATEGORY_IDS.size() == static_cast<size_t>( TILE_CATEGORY::last ),
               "TILE_CATEGORY_IDS must match list of TILE_CATEGORY values" );

namespace
{

std::string get_ascii_tile_id( const uint32_t sym, const int FG, const int BG )
{
    return std::string( { 'A', 'S', 'C', 'I', 'I', '_', static_cast<char>( sym ),
                          static_cast<char>( FG ), static_cast<char>( BG )
                        } );
}

pixel_minimap_mode pixel_minimap_mode_from_string( const std::string &mode )
{
    if( mode == "solid" ) {
        return pixel_minimap_mode::solid;
    } else if( mode == "squares" ) {
        return pixel_minimap_mode::squares;
    } else if( mode == "dots" ) {
        return pixel_minimap_mode::dots;
    }

    debugmsg( "Unsupported pixel minimap mode \"" + mode + "\"." );
    return pixel_minimap_mode::solid;
}

// Generic function for hashing points. Untype them to use them.
auto simple_point_hash = []( const point &p )
{
    return p.x + p.y * 65536;
};

} // namespace

// Translate (lit_level, use_night_vision_tiles) to the variant_kind enum the
// GPU shader path consumes. Mirrors the atlas-variant branch in
// draw_sprite_at; keep them in lockstep when one moves.
cata_shader::variant_kind compute_variant_kind( lit_level ll, bool use_nv_tiles )
{
    if( ll == lit_level::MEMORIZED ) {
        return cata_shader::variant_kind::MEMORY;
    }
    if( use_nv_tiles ) {
        return ll == lit_level::LOW
               ? cata_shader::variant_kind::NIGHT
               : cata_shader::variant_kind::OVEREXPOSED;
    }
    if( ll == lit_level::LOW ) {
        return cata_shader::variant_kind::SHADOW;
    }
    return cata_shader::variant_kind::NORMAL;
}

static int msgtype_to_tilecolor( const game_message_type type, const bool bOldMsg )
{
    const int iBold = bOldMsg ? 0 : 8;

    switch( type ) {
        case m_good:
            return iBold + catacurses::green;
        case m_bad:
            return iBold + catacurses::red;
        case m_mixed:
        case m_headshot:
            return iBold + catacurses::magenta;
        case m_neutral:
            return iBold + catacurses::white;
        case m_warning:
        case m_critical:
            return iBold + catacurses::yellow;
        case m_info:
        case m_grazing:
            return iBold + catacurses::blue;
        default:
            break;
    }

    return -1;
}

formatted_text::formatted_text( const std::string &text, const int color,
                                const direction text_direction )
    : text( text ), color( color )
{
    switch( text_direction ) {
        case direction::NORTHWEST:
        case direction::WEST:
        case direction::SOUTHWEST:
            alignment = text_alignment::right;
            break;
        case direction::NORTH:
        case direction::CENTER:
        case direction::SOUTH:
            alignment = text_alignment::center;
            break;
        default:
            alignment = text_alignment::left;
            break;
    }
}

cata_tiles::cata_tiles( const SDL_Renderer_Ptr &renderer, const GeometryRenderer_Ptr &geometry,
                        tileset_cache &cache ) :
    renderer( renderer ),
    geometry( geometry ),
    cache( cache ),
    minimap( renderer, geometry )
{
    cata_assert( renderer );

    tile_height = 0;
    tile_width = 0;

    in_animation = false;
    do_draw_explosion = false;
    do_draw_custom_explosion = false;
    do_draw_bullet = false;
    do_draw_hit = false;
    do_draw_line = false;
    do_draw_cursor = false;
    do_draw_highlight = false;
    do_draw_weather = false;
    do_draw_sct = false;
    do_draw_zones = false;

    nv_goggles_activated = false;

    on_options_changed();
}

cata_tiles::~cata_tiles() = default;

void cata_tiles::on_options_changed()
{
    memory_map_mode = applied_tile_atlas_config().mode;

    pixel_minimap_settings settings;

    settings.mode =
        pixel_minimap_mode_from_string( get_option<std::string>( "PIXEL_MINIMAP_MODE" ) );
    settings.brightness = get_option<int>( "PIXEL_MINIMAP_BRIGHTNESS" );
    settings.beacon_size = get_option<int>( "PIXEL_MINIMAP_BEACON_SIZE" );
    settings.beacon_blink_interval = get_option<int>( "PIXEL_MINIMAP_BLINK" );
    settings.square_pixels = get_option<bool>( "PIXEL_MINIMAP_RATIO" );
    settings.scale_to_fit = get_option<bool>( "PIXEL_MINIMAP_SCALE_TO_FIT" );

    minimap->set_settings( settings );
}

void tileset::clear()
{
    tile_values.clear();
    shadow_tile_values.clear();
    night_tile_values.clear();
    overexposed_tile_values.clear();
    memory_tile_values.clear();
    silhouette_tile_values.clear();
    atlas_descriptors.clear();
    default_item_highlight_index.reset();
    renderer_instance_generation_at_upload = 0;
    gpu_textures_generation_at_upload = 0;
    duplicate_ids.clear();
    tile_ids.clear();
    for( std::unordered_map<std::string, season_tile_value> &m : tile_ids_by_season ) {
        m.clear();
    }
    item_layer_data.clear();
    field_layer_data.clear();
}

uint64_t compute_tileset_filter_fingerprint( const std::string &memory_map_mode )
{
    auto mix = []( uint64_t &h, uint64_t v ) {
        h ^= v + 0x9e3779b97f4a7c15ULL + ( h << 6 ) + ( h >> 2 );
    };
    uint64_t h = 0;
    // SCALING_MODE is stamped onto every texture at CreateTexture time via
    // the SDL default scale quality.
    mix( h, std::hash<std::string> {}( get_option<std::string>( "SCALING_MODE" ) ) );
    if( memory_map_mode == "color_pixel_custom" ) {
        mix( h, static_cast<uint64_t>( get_option<int>( "MEMORY_RGB_DARK_RED" ) ) );
        mix( h, static_cast<uint64_t>( get_option<int>( "MEMORY_RGB_DARK_GREEN" ) ) );
        mix( h, static_cast<uint64_t>( get_option<int>( "MEMORY_RGB_DARK_BLUE" ) ) );
        mix( h, static_cast<uint64_t>( get_option<int>( "MEMORY_RGB_BRIGHT_RED" ) ) );
        mix( h, static_cast<uint64_t>( get_option<int>( "MEMORY_RGB_BRIGHT_GREEN" ) ) );
        mix( h, static_cast<uint64_t>( get_option<int>( "MEMORY_RGB_BRIGHT_BLUE" ) ) );
        const float gamma = get_option<float>( "MEMORY_GAMMA" );
        uint32_t gamma_bits = 0;
        std::memcpy( &gamma_bits, &gamma, sizeof( gamma_bits ) );
        mix( h, static_cast<uint64_t>( gamma_bits ) );
    }
    return h;
}

const tile_type *tileset::find_tile_type( const std::string &id ) const
{
    const auto iter = tile_ids.find( id );
    return iter != tile_ids.end() ? &iter->second : nullptr;
}

std::optional<tile_lookup_res>
tileset::find_tile_type_by_season( const std::string &id, season_type season ) const
{
    cata_assert( season < season_type::NUM_SEASONS );
    const auto iter = tile_ids_by_season[season].find( id );

    if( iter == tile_ids_by_season[season].end() ) {
        return std::nullopt;
    }
    const tileset::season_tile_value &res = iter->second;
    if( res.season_tile ) {
        return res.season_tile;
    } else if( res.default_tile ) { // can skip this check, but just in case
        return tile_lookup_res( iter->first, *res.default_tile );
    }
    debugmsg( "empty record found in `tile_ids_by_season` for key: %s", id );
    return std::nullopt;
}

tile_type &tileset::create_tile_type( const std::string &id, tile_type &&new_tile_type )
{
    // Must overwrite existing tile
    // TODO: c++17 - replace [] + find() with insert_or_assign()
    tile_ids[id] = std::move( new_tile_type );
    auto inserted = tile_ids.find( id );

    const std::string &inserted_id = inserted->first;
    tile_type &inserted_tile = inserted->second;

    // populate cache by season
    constexpr size_t suffix_len = 15;
    // NOLINTNEXTLINE(cata-use-mdarray,modernize-avoid-c-arrays)
    constexpr char season_suffix[NUM_SEASONS][suffix_len] = {
        "_season_spring", "_season_summer", "_season_autumn", "_season_winter"
    };
    bool has_season_suffix = false;
    for( int i = 0; i < NUM_SEASONS; i++ ) {
        if( string_ends_with( id, season_suffix[i] ) ) {
            has_season_suffix = true;
            // key is id without _season suffix
            season_tile_value &value = tile_ids_by_season[i][id.substr( 0,
                                       id.size() - strlen( season_suffix[i] ) )];
            // value stores reference to string id with _season suffix
            value.season_tile = tile_lookup_res( inserted_id, inserted_tile );
            break;
        }
    }
    // tile doesn't have _season suffix, add it as "default" into all four seasons
    if( !has_season_suffix ) {
        for( auto &by_season_map : tile_ids_by_season ) {
            by_season_map[id].default_tile = &inserted_tile;
        }
    }

    return inserted_tile;
}

std::unordered_set<std::string> tileset::get_all_portrait_tile_ids( bool male ) const
{
    std::unordered_set<std::string> ret;
    for( const auto &pair : tile_ids ) {
        // NOLINTNEXTLINE(bugprone-branch-clone)
        if( male && pair.first.rfind( "GENERIC_MALE_PORTRAIT", 0 ) == 0 ) {
            ret.emplace( pair.first );
            // NOLINTNEXTLINE(bugprone-branch-clone)
        } else if( !male && pair.first.rfind( "GENERIC_FEMALE_PORTRAIT", 0 ) == 0 ) {
            ret.emplace( pair.first );
        }
    }
    return ret;
}

bool service_mode2_upload_interrupt( const atlas_upload_interrupt interrupt,
                                     atlas_replay_quarantine &quarantine,
                                     const uint64_t instance_before )
{
    if( interrupt == atlas_upload_interrupt::renderer_invalidated ) {
        // The drain is about to destroy the renderer; release the quarantined
        // handles without SDL_DestroyTexture.
        quarantine.abandon_pre_lost_renderer();
    } else if( interrupt == atlas_upload_interrupt::shader_boundary_lost ) {
        // boundary undefined, so renderer will be replaced: release quarantined
        // handles without SDL_DestroyTexture, queue loss
        quarantine.abandon_pre_lost_renderer();
        renderer_coordinator.request_recovery( renderer_recovery_severity::device_lost );
    } else if( interrupt == atlas_upload_interrupt::paused ) {
        // Wait out the background; the foreground event queues the rebuild.
        pump_until_renderer_foreground();
    }
    drain_renderer_recovery();
    const bool recovered = renderer_coordinator.state() == renderer_recovery_state::ready;
    if( !quarantine.empty() ) {
        // Destroy on the live renderer only when the drain left it healthy and the
        // instance is unchanged (a reset the renderer survived). A bumped instance
        // or unfinished recovery means the origin renderer is gone -- abandon,
        // since a loss teardown can destroy it before the instance bumps.
        if( recovered && renderer_coordinator.instance_generation() == instance_before ) {
            quarantine.drain_live_renderer();
        } else {
            quarantine.abandon_pre_lost_renderer();
        }
    }
    return recovered;
}

void cata_tiles::load_tileset( const std::string &tileset_id, const bool precheck,
                               const bool force, const bool pump_events, const bool terrain )
{
    renderer_texture_generations gens = renderer_coordinator.texture_generations();
    // Skip the reload only when the same tileset is already bound against the
    // current renderer, texture generations and memory-map configuration; a
    // generation bump from a device reset or loss invalidates the bundle and
    // must reload
    if( tileset_ptr && tileset_ptr->get_tileset_id() == tileset_id && !force
        && tileset_ptr->get_renderer_instance_generation_at_upload() == gens.instance
        && tileset_ptr->get_gpu_textures_generation_at_upload() == gens.textures
        && tileset_ptr->get_memory_map_mode_at_upload() == memory_map_mode
        && tileset_ptr->get_filter_fingerprint_at_upload()
        == compute_tileset_filter_fingerprint( memory_map_mode ) ) {
        return;
    }
    // Snapshot the global mutation-overlay ordering before the candidate parse
    // rewrites it: the ordering must match the bound tileset, so restore it if
    // the load aborts without publishing a new one.
    const std::map<std::string, int> overlay_ordering_snapshot = tileset_mutation_overlay_ordering;
    // TODO: move into clear or somewhere else.
    // reset the overlay ordering from the previous loaded tileset
    tileset_mutation_overlay_ordering.clear();

    // A reset/loss/pause mid-upload aborts the load and quarantines the partial
    // candidate; the live tileset stays bound. Drain outside the upload scope
    // (drains are refused while it owns candidate textures), dispose the
    // quarantine against the resulting renderer, and retry until the upload lands.
    atlas_replay_quarantine quarantine;
    const atlas_upload_poll poll = []() {
        return renderer_coordinator.mode2_upload_poll();
    };
    bool published = false;
    while( true ) {
        atlas_upload_interrupt interrupt = atlas_upload_interrupt::none;
        std::shared_ptr<const tileset> loaded;
        const uint64_t instance_before = gens.instance;
        {
            // Gate drains across the upload (see atlas_upload_scope). A precheck
            // does no GPU upload, so it is neither gated nor polled.
            atlas_upload_scope upload_guard( !precheck );
            loaded = cache.load_tileset( tileset_id, renderer, precheck, force, pump_events, terrain,
                                         memory_map_mode, gens.instance, gens.textures,
                                         precheck ? atlas_upload_poll{} : poll,
                                         precheck ? nullptr : &quarantine, &interrupt );
        }
        if( interrupt == atlas_upload_interrupt::none ) {
            tileset_ptr = loaded;
            published = true;
            break;
        }
        // Recover the renderer and dispose the quarantined candidate; stop when
        // the drain could not ready it rather than spinning on a failed recovery.
        if( !service_mode2_upload_interrupt( interrupt, quarantine, instance_before ) ) {
            break;
        }
        gens = renderer_coordinator.texture_generations();
    }

    if( !published ) {
        // The load aborted with the previous tileset still bound; restore the
        // overlay ordering that matched it.
        tileset_mutation_overlay_ordering = overlay_ordering_snapshot;
    }

    set_draw_scale( 16 );

    // Precalculate fog transparency
    // On isometric tilesets, fog intensity scales with zlevel_height in tile_config.json
    fog_alpha = is_isometric() ? std::min( std::max( int( 255.0f - 255.0f * pow( 155.0f / 255.0f,
                                           zlevel_height / 100.0f ) ), 40 ), 150 ) : 100;

    if( !precheck && published ) {
        // Service any recovery queued during the now-published upload. An
        // aborted load already drained inside service_mode2_upload_interrupt and
        // left recovery for the next outer boundary, so do not redrain here.
        drain_renderer_recovery();
    }
}

void cata_tiles::reinit()
{
    set_draw_scale( 16 );
    // Wrap so the clear lands on display_buffer rather than the null idle target.
    display_buffer_draw_scope draw_scope;
    if( !draw_scope.should_draw() ) {
        return;
    }
    RenderClear( renderer );
}

void cata_tiles::set_draw_scale( int scale )
{
    cata_assert( tileset_ptr );
    const int mult = tileset_ptr->get_tile_pixelscale() * scale;
    const int div = 16;
    tile_width = tileset_ptr->get_tile_width() * mult / div;
    tile_height = tileset_ptr->get_tile_height() * mult / div;
    max_tile_extent = tileset_ptr->get_max_tile_extent();
    // Rounding down because the extent may be negative
    max_tile_extent.p_min.x = divide_round_down( max_tile_extent.p_min.x * mult, div );
    max_tile_extent.p_min.y = divide_round_down( max_tile_extent.p_min.y * mult, div );
    max_tile_extent.p_max.x = divide_round_down( max_tile_extent.p_max.x * mult, div );
    max_tile_extent.p_max.y = divide_round_down( max_tile_extent.p_max.y * mult, div );
    zlevel_height = tileset_ptr->get_zlevel_height();
}

static std::map<tripoint_bub_ms, int> display_npc_attack_potential()
{
    avatar &you = get_avatar();
    npc avatar_as_npc;
    std::ostringstream os;
    JsonOut jsout( os );
    jsout.write( you );
    JsonValue jsin = json_loader::from_string( os.str() );
    jsin.read( avatar_as_npc );
    avatar_as_npc.regen_ai_cache();
    avatar_as_npc.evaluate_best_attack( nullptr );
    std::map<tripoint_bub_ms, int> effectiveness_map;
    std::vector<npc_attack_rating> effectiveness =
        avatar_as_npc.get_current_attack()->all_evaluations( avatar_as_npc, nullptr );
    for( const npc_attack_rating &effectiveness_at_point : effectiveness ) {
        if( !effectiveness_at_point.value() ) {
            continue;
        }
        effectiveness_map[effectiveness_at_point.target()] = *effectiveness_at_point.value();
    }
    return effectiveness_map;
}

// CATA_DISABLE_TINT_OVERLAY turns only the colored-light tint overlay off;
// memory comparison can hold everything else in the draw equal. Read once.
static bool tint_overlay_disabled()
{
    static const bool disabled = std::getenv( "CATA_DISABLE_TINT_OVERLAY" ) != nullptr;
    return disabled;
}

void cata_tiles::draw( const point &dest, const tripoint_bub_ms &center, int width, int height,
                       std::multimap<point, formatted_text> &overlay_strings,
                       color_block_overlay_container &color_blocks )
{
    display_buffer_draw_scope draw_scope;
    if( display_buffer_scope_is_invalid() || !g ||
        get_player_character().activity_limits_rendering() ) {
        return;
    }

#if defined(__ANDROID__)
    // Attempted bugfix for Google Play crash - prevent divide-by-zero if no tile
    // width/height specified
    if( tile_width == 0 || tile_height == 0 ) {
        return;
    }
#endif

    has_animated_tiles_ = false;

    {
        //set clipping to prevent drawing over stuff we shouldn't
        SDL_Rect clipRect = {dest.x, dest.y, width, height};
        RenderSetClipRect( renderer, &clipRect );

        // sprite shader can still be bound if the previous frame-end flush failed
        flush_sprite_shader_for_untextured_draw();
        //fill render area with opaque black to prevent artifacts where no new pixels are drawn.
        //alpha must be 255: the color-modulated geometry backend composites via a BLEND texture,
        //so an alpha-0 fill would be a no-op and leave the persistent display_buffer uncleared.
        geometry->rect( renderer, clipRect, SDL_Color{ 0, 0, 0, 255 } );
    }

    const point s = get_window_base_tile_counts( point( width, height ) );

    init_light();
    map &here = get_map();
    const visibility_variables &cache = here.get_visibility_variables_cache();

    o = is_isometric() ? center.xy().raw() : center.xy().raw() - point( POSX, POSY );

    op = dest;
    screentile_width = s.x;
    screentile_height = s.y;

    const int num_ranges = is_isometric() ? 1 + fov_3d_z_range : 1;
    std::vector<half_open_rectangle<point>> z_any_tile_range( num_ranges );
    for( int z = 0; z < num_ranges; ++z ) {
        z_any_tile_range[z] = get_window_any_tile_range( { width, height }, -z );
    }
    const half_open_rectangle<point> &top_any_tile_range = z_any_tile_range[0];
    const half_open_rectangle<point> &bottom_any_tile_range = z_any_tile_range[num_ranges - 1];
    cata_assert( top_any_tile_range.p_min.x == bottom_any_tile_range.p_min.x );
    cata_assert( top_any_tile_range.p_max.x == bottom_any_tile_range.p_max.x );
    cata_assert( top_any_tile_range.p_min.y >= bottom_any_tile_range.p_min.y );
    cata_assert( top_any_tile_range.p_max.y >= bottom_any_tile_range.p_max.y );
    const int min_col = top_any_tile_range.p_min.x;
    const int max_col = top_any_tile_range.p_max.x;
    const int min_row = bottom_any_tile_range.p_min.y;
    const int max_row = top_any_tile_range.p_max.y;

    avatar &you = get_avatar();
    //limit the render area to maximum view range (121x121 square centered on player)
    const tripoint_bub_ms you_pos = you.pos_bub( here );
    const point min_visible( you_pos.x() % SEEX, you_pos.y() % SEEY );
    const point max_visible( ( you_pos.x() % SEEX ) + ( MAPSIZE - 1 ) * SEEX,
                             ( you_pos.y() % SEEY ) + ( MAPSIZE - 1 ) * SEEY );
    const int draw_min_z = std::max( you.posz() - fov_3d_z_range, -OVERMAP_DEPTH );

    const level_cache &ch = here.access_cache( center.z() );
    // read before this frame's own draw_terrain calls, which re-dirty
    // connecting terrain on every visit
    const bool memory_writes_pending = ch.map_memory_sweep_pending;

    // Map memory should be at least the size of the view range
    // so that new tiles can be memorized, and at least the size of the display
    // since at farthest zoom displayed area may be bigger than view range.
    point min_mm_reg = min_visible;
    point max_mm_reg = max_visible;
    // map tiles the screen shows, over every z level drawn; the view range
    // when the screen corners fall off the map
    point screen_min = min_visible;
    point screen_max = max_visible;
    if( is_isometric() ) {
        std::optional<point> northmost = tile_to_player( { min_col, min_row } );
        if( !northmost.has_value() ) {
            northmost = tile_to_player( { min_col + 1, min_row } );
        }
        std::optional<point> southmost = tile_to_player( { max_col, max_row } );
        if( !southmost.has_value() ) {
            southmost = tile_to_player( { max_col - 1, max_row } );
        }
        std::optional<point> westmost = tile_to_player( { min_col, max_row } );
        if( !westmost.has_value() ) {
            westmost = tile_to_player( { min_col + 1, max_row } );
        }
        std::optional<point> eastmost = tile_to_player( { max_col, min_row } );
        if( !eastmost.has_value() ) {
            eastmost = tile_to_player( { max_col - 1, min_row } );
        }
        if( northmost.has_value() && southmost.has_value()
            && westmost.has_value() && eastmost.has_value() ) {
            min_mm_reg = point( std::min( min_mm_reg.x, westmost->x ),
                                std::min( min_mm_reg.y, northmost->y ) );
            max_mm_reg = point( std::max( max_mm_reg.x, eastmost->x ),
                                std::max( max_mm_reg.y, southmost->y ) );
            screen_min = point( westmost->x, northmost->y );
            screen_max = point( eastmost->x, southmost->y );
        }
    } else {
        std::optional<point> northwest = tile_to_player( { min_col, min_row } );
        std::optional<point> southeast = tile_to_player( { max_col, max_row } );
        if( northwest.has_value() && southeast.has_value() ) {
            screen_min = *northwest;
            screen_max = *southeast;
            min_mm_reg = point( std::min( min_mm_reg.x, northwest->x ),
                                std::min( max_mm_reg.y, northwest->y ) );
            max_mm_reg = point( std::max( max_mm_reg.x, southeast->x ),
                                std::max( max_mm_reg.y, southeast->y ) );
        }
    }

    //invalidate draw_points_cache if viewport dimensions have changed
    point_rel_ms top_left( min_col, min_row );
    point_rel_ms bottom_right( max_col, max_row );
    if( top_left != here.prev_top_left || bottom_right != here.prev_bottom_right || o != here.prev_o ) {
        set_draw_cache_dirty();
    }
    here.prev_top_left = top_left;
    here.prev_bottom_right = bottom_right;
    here.prev_o = o;

    you.prepare_map_memory_region(
        here.get_abs( tripoint_bub_ms( min_mm_reg.x, min_mm_reg.y, center.z() ) ),
        here.get_abs( tripoint_bub_ms( max_mm_reg.x, max_mm_reg.y, center.z() ) )
    );

    //set up a default tile for the edges outside the render area
    visibility_type offscreen_type = visibility_type::HIDDEN;
    if( cache.u_is_boomered ) {
        offscreen_type = visibility_type::BOOMER_DARK;
    }

    //retrieve night vision goggle status once per draw
    auto vision_cache = you.get_vision_modes();
    nv_goggles_activated = vision_cache[NV_GOGGLES];

    // check that the creature for which we'll draw the visibility map is still alive at that point
    if( g->display_overlay_state( ACTION_DISPLAY_VISIBILITY ) &&
        g->displaying_visibility_creature ) {
        const Creature *creature = g->displaying_visibility_creature;
        const auto is_same_creature_predicate = [&creature]( const Creature & c ) {
            return creature == &c;
        };
        if( g->get_creature_if( is_same_creature_predicate ) == nullptr )  {
            g->displaying_visibility_creature = nullptr;
        }
    }
    const point half_tile( tile_width / 2, 0 );
    const point quarter_tile( tile_width / 4, tile_height / 4 );
    const auto apply_visible = [&]( const tripoint_bub_ms & np, const level_cache & ch, map & here ) {
        return np.y() < min_visible.y || np.y() > max_visible.y ||
               np.x() < min_visible.x || np.x() > max_visible.x ||
               would_apply_vision_effects( here.get_visibility( ch.visibility_cache[np.x()][np.y()],
                                           cache ) );
    };
    std::map<tripoint_bub_ms, int> npc_attack_rating_map;
    int max_npc_effectiveness = 0;
    if( g->display_overlay_state( ACTION_DISPLAY_NPC_ATTACK_POTENTIAL ) ) {
        npc_attack_rating_map = display_npc_attack_potential();
        for( const std::pair<const tripoint_bub_ms, int> &pair : npc_attack_rating_map ) {
            max_npc_effectiveness = std::max( pair.second, max_npc_effectiveness );
        }
    }

    const bool draw_points_rebuilt = here.draw_points_cache_dirty;
    if( here.draw_points_cache_dirty ) {
        here.draw_points_cache_dirty = false;
        // overlay_strings and color_blocks are generated with draw_points and thus are cleared together
        here.draw_points_cache.clear();
        here.overlay_strings_cache.clear();
        here.color_blocks_cache = {};

        if( g->display_overlay_state( ACTION_DISPLAY_VEHICLE_AI ) ) {
            for( const wrapped_vehicle &elem : here.get_vehicles() ) {
                const vehicle &veh = *elem.v;
                const point_bub_ms veh_pos = veh.pos_bub( here ).xy();
                for( const auto &overlay_data : veh.get_debug_overlay_data() ) {
                    const point_bub_ms pt = veh_pos + std::get<0>( overlay_data );
                    const int color = std::get<1>( overlay_data );
                    const std::string &text = std::get<2>( overlay_data );
                    overlay_strings.emplace( player_to_screen( pt ),
                                             formatted_text( text, color,
                                                     text_alignment::left ) );
                }
            }
        }

        // Generate new draw points
        creature_tracker &creatures = get_creature_tracker();
        for( int row = min_row; row < max_row; row ++ ) {
            // Reserve columns on each row
            for( int zlevel = center.z(); zlevel >= draw_min_z; zlevel -- ) {
                here.draw_points_cache[zlevel][row].reserve( std::max( 0, max_col - min_col ) );
            }
            for( int col = min_col; col < max_col; col ++ ) {
                const std::optional<point> temp = tile_to_player( { col, row } );
                if( !temp.has_value() ) {
                    continue;
                }
                for( int zlevel = center.z(); zlevel >= draw_min_z; zlevel -- ) {
                    // todo: conversion slightly simplified, a couple of calls already use pos as tripoint_bub_ms
                    const tripoint_bub_ms pos( point_bub_ms( temp.value() ), zlevel );
                    const tripoint_abs_ms pos_global = here.get_abs( pos );
                    const int &x = pos.x();
                    const int &y = pos.y();
                    const bool is_center_z = zlevel == center.z();
                    const level_cache &ch2 = here.access_cache( zlevel );

                    // light level is used for choosing between grayscale filter and normal lit tiles.
                    lit_level ll;
                    // invisible to normal eyes
                    std::array<bool, 5> invisible;
                    invisible[0] = false;

                    if( y < min_visible.y || y > max_visible.y || x < min_visible.x || x > max_visible.x ) {
                        if( you.has_memory_at( pos_global ) ) {
                            ll = lit_level::MEMORIZED;
                            invisible[0] = true;
                        } else if( has_draw_override( pos ) ) {
                            ll = lit_level::DARK;
                            invisible[0] = true;
                        } else {
                            if( would_apply_vision_effects( offscreen_type ) ) {
                                here.draw_points_cache[zlevel][row].emplace_back( tile_render_info::common{ pos, 0},
                                        tile_render_info::vision_effect{ offscreen_type } );
                            }
                            break;
                        }
                    } else {
                        ll = ch2.visibility_cache[x][y];
                    }

                    if( is_center_z ) {
                        // Add scent value to the overlay_strings list for every visible tile when
                        // displaying scent
                        if( g->display_overlay_state( ACTION_DISPLAY_SCENT ) && !invisible[0] ) {
                            const int scent_value = get_scent().get( pos );
                            if( scent_value > 0 ) {
                                here.overlay_strings_cache.emplace( player_to_screen( point_bub_ms( x, y ) ) + half_tile,
                                                                    formatted_text( std::to_string( scent_value ),
                                                                            8 + catacurses::yellow, direction::NORTH ) );
                            }
                        }

                        // Add scent type to the overlay_strings list for every visible tile when
                        // displaying scent
                        if( g->display_overlay_state( ACTION_DISPLAY_SCENT_TYPE ) && !invisible[0] ) {
                            const scenttype_id scent_type = get_scent().get_type( pos );
                            if( !scent_type.is_empty() ) {
                                here.overlay_strings_cache.emplace( player_to_screen( point_bub_ms( x, y ) ) + half_tile,
                                                                    formatted_text( scent_type.c_str(),
                                                                            8 + catacurses::yellow, direction::NORTH ) );
                            }
                        }

                        if( g->display_overlay_state( ACTION_DISPLAY_RADIATION ) ) {
                            const auto rad_override = radiation_override.find( pos );
                            const bool rad_overridden = rad_override != radiation_override.end();
                            if( rad_overridden || !invisible[0] ) {
                                const int rad_value = rad_overridden ? rad_override->second :
                                                      here.get_radiation( pos );
                                catacurses::base_color col;
                                if( rad_value > 0 ) {
                                    col = catacurses::green;
                                } else {
                                    col = catacurses::cyan;
                                }
                                here.overlay_strings_cache.emplace( player_to_screen( point_bub_ms( x, y ) ) + half_tile,
                                                                    formatted_text( std::to_string( rad_value ),
                                                                            8 + col, direction::NORTH ) );
                            }
                        }

                        if( g->display_overlay_state( ACTION_DISPLAY_NPC_ATTACK_POTENTIAL ) ) {
                            if( npc_attack_rating_map.count( pos ) ) {
                                const int val = npc_attack_rating_map.at( pos );
                                short color;
                                if( val <= 0 ) {
                                    color = catacurses::red;
                                } else if( val == max_npc_effectiveness ) {
                                    color = catacurses::cyan;
                                } else {
                                    color = catacurses::white;
                                }
                                here.overlay_strings_cache.emplace( player_to_screen( point_bub_ms( x, y ) ) + half_tile,
                                                                    formatted_text( std::to_string( val ), color,
                                                                            direction::NORTH ) );
                            }
                        }

                        // Add temperature value to the overlay_strings list for every visible tile when
                        // displaying temperature
                        if( g->display_overlay_state( ACTION_DISPLAY_TEMPERATURE ) && !invisible[0] ) {
                            const units::temperature temp_value = get_weather().get_temperature( pos );
                            const float celsius_temp_value = units::to_celsius( temp_value );
                            short color;
                            const short bold = 8;
                            if( celsius_temp_value > 40 ) {
                                color = catacurses::red;
                            } else if( celsius_temp_value > 25 ) {
                                color = catacurses::yellow + bold;
                            } else if( celsius_temp_value > 10 ) {
                                color = catacurses::green + bold;
                            } else if( celsius_temp_value > 0 ) {
                                color = catacurses::white + bold;
                            } else if( celsius_temp_value > -10 ) {
                                color = catacurses::cyan + bold;
                            } else {
                                color = catacurses::blue + bold;
                            }

                            std::string temp_str;
                            if( get_option<std::string>( "USE_CELSIUS" ) == "celsius" ) {
                                temp_str = string_format( "%.0f", celsius_temp_value );
                            } else if( get_option<std::string>( "USE_CELSIUS" ) == "kelvin" ) {
                                temp_str = string_format( "%.0f", units::to_kelvin( temp_value ) );
                            } else {
                                temp_str = string_format( "%.0f", units::to_fahrenheit( temp_value ) );
                            }
                            here.overlay_strings_cache.emplace( player_to_screen( point_bub_ms( x, y ) ),
                                                                formatted_text( temp_str, color,
                                                                        text_alignment::left ) );
                        }

                        if( g->display_overlay_state( ACTION_DISPLAY_SNOW_DEPTH ) && !invisible[0] ) {
                            const double snow_mm = get_weather().get_snow_depth_mm(
                                                       project_to<coords::omt>( here.get_abs( pos ) ) );
                            short color;
                            const short bold = 8;
                            if( snow_mm >= 500 ) {
                                color = catacurses::white + bold;
                            } else if( snow_mm >= 250 ) {
                                color = catacurses::cyan + bold;
                            } else if( snow_mm >= 100 ) {
                                color = catacurses::blue + bold;
                            } else if( snow_mm >= 1 ) {
                                color = catacurses::green + bold;
                            } else {
                                color = catacurses::dark_gray;
                            }

                            std::string snow_str = string_format( "%.0f", snow_mm );
                            here.overlay_strings_cache.emplace( player_to_screen( point_bub_ms( x, y ) ),
                                                                formatted_text( snow_str, color,
                                                                        text_alignment::left ) );
                        }

                        if( g->display_overlay_state( ACTION_DISPLAY_VISIBILITY ) &&
                            g->displaying_visibility_creature && !invisible[0] ) {
                            const bool visibility = g->displaying_visibility_creature->sees( here, pos );

                            // color overlay.
                            SDL_Color block_color = visibility ? windowsPalette[catacurses::green] :
                                                    SDL_Color{ 192, 192, 192, 255 };
                            block_color.a = 100;
                            here.color_blocks_cache.first = SDL_BLENDMODE_BLEND;
                            here.color_blocks_cache.second.emplace( player_to_screen( point_bub_ms( x, y ) ), block_color );

                            // overlay string
                            std::string visibility_str = visibility ? "+" : "-";
                            here.overlay_strings_cache.emplace( player_to_screen( point_bub_ms( x, y ) ) + quarter_tile,
                                                                formatted_text( visibility_str, catacurses::black,
                                                                        direction::NORTH ) );
                        }

                        static std::vector<SDL_Color> lighting_colors;
                        // color hue in the range of [0..10], 0 being white,  10 being blue
                        auto draw_debug_tile = [&]( const int color_hue, const std::string & text ) {
                            if( lighting_colors.empty() ) {
                                SDL_Color white = { 255, 255, 255, 255 };
                                SDL_Color blue = { 0, 0, 255, 255 };
                                lighting_colors = color_linear_interpolate( white, blue, 9 );
                            }
                            point tile_pos = player_to_screen( point_bub_ms( x, y ) );

                            // color overlay
                            SDL_Color color = lighting_colors[std::min( std::max( 0, color_hue ), 10 )];
                            color.a = 100;
                            here.color_blocks_cache.first = SDL_BLENDMODE_BLEND;
                            here.color_blocks_cache.second.emplace( tile_pos, color );

                            // string overlay
                            here.overlay_strings_cache.emplace(
                                tile_pos + quarter_tile,
                                formatted_text( text, catacurses::black, direction::NORTH ) );
                        };

                        if( g->display_overlay_state( ACTION_DISPLAY_LIGHTING ) ) {
                            if( g->displaying_lighting_condition == 0 ) {
                                const float light = here.ambient_light_at( {x, y, center.z()} );
                                // note: lighting will be constrained in the [1.0, 11.0] range.
                                int intensity =
                                    static_cast<int>( std::max( 1.0, LIGHT_AMBIENT_LIT - light + 1.0 ) ) - 1;
                                draw_debug_tile( intensity, string_format( "%.1f", light ) );
                            }
                        }

                        if( g->display_overlay_state( ACTION_DISPLAY_TRANSPARENCY ) ) {
                            const float tr = here.light_transparency( tripoint_bub_ms{x, y, center.z()} );
                            int intensity =  tr <= LIGHT_TRANSPARENCY_SOLID ? 10 :  static_cast<int>
                                             ( ( tr - LIGHT_TRANSPARENCY_OPEN_AIR ) * 8 );
                            draw_debug_tile( intensity, string_format( "%.2f", tr ) );
                        }
                    }

                    if( !invisible[0] ) {
                        const visibility_type vis_type = here.get_visibility( ll, cache );
                        if( would_apply_vision_effects( vis_type ) ) {
                            const Creature *critter = creatures.creature_at( pos, true );
                            if( has_draw_override( pos ) || you.has_memory_at( pos_global ) ||
                                ( critter &&
                                  ( critter->has_flag( mon_flag_ALWAYS_VISIBLE )
                                    || you.sees_with_specials( *critter ) ) ) ) {
                                invisible[0] = true;
                            } else {
                                here.draw_points_cache[zlevel][row].emplace_back( tile_render_info::common{ pos, 0},
                                        tile_render_info::vision_effect{ vis_type } );
                                break;
                            }
                        }
                    }
                    for( int i = 0; i < 4; i++ ) {
                        const tripoint_bub_ms np = pos + neighborhood[i];
                        invisible[1 + i] = apply_visible( np, ch2, here );
                    }

                    here.draw_points_cache[zlevel][row].emplace_back( tile_render_info::common{ pos, 0},
                            tile_render_info::sprite{ ll, invisible } );
                    // Stop building draw points below when floor reached
                    if( here.dont_draw_lower_floor( pos ) ) {
                        break;
                    }
                }
            }
        }
    }
    overlay_strings = here.overlay_strings_cache;
    color_blocks = here.color_blocks_cache;

    // List all layers for a single z-level
    const std::array<decltype( &cata_tiles::draw_furniture ), 12> drawing_layers = {{
            &cata_tiles::draw_terrain, &cata_tiles::draw_furniture, &cata_tiles::draw_graffiti, &cata_tiles::draw_trap, &cata_tiles::draw_part_con,
            &cata_tiles::draw_field_or_item,
            &cata_tiles::draw_vpart_no_roof, &cata_tiles::draw_vpart_roof,
            &cata_tiles::draw_vpart_secondary,
            &cata_tiles::draw_critter_at, &cata_tiles::draw_zone_mark,
            &cata_tiles::draw_zombie_revival_indicators
        }
    };

    // Skip drawing shadow of critters above if there is no shadow sprite
    bool do_draw_shadow = false;
    if( find_tile_looks_like( "shadow", TILE_CATEGORY::NONE, "" ) ) {
        do_draw_shadow = true;
    }

    const half_open_rectangle<point> light_fill_area = smooth_lighting::lightmap_fill_area(
                min_visible, max_visible, screen_min, screen_max );
    const bool lit_this_frame = begin_smooth_lighting( cache, light_fill_area, draw_min_z,
                                center.z() );
    // lit states must not reach the overmap or UI sprites drawn after the map
    on_out_of_scope end_smooth_lighting( [this, lit_this_frame]() {
        smooth_lighting_active = false;
        lit_ground_dy = 0;
        lit_level_height_3d = 0;
        if( lit_this_frame ) {
            if( cata_shader::variant_pass *vp = get_shared_variant_pass() ) {
                vp->end_lit();
            }
        }
    } );

    // Multi z-level draw mode
    // Start drawing from the lowest visible z-level (some off-screen tiles
    // are considered visible here to simplify the logic.)
    int cur_zlevel = std::max( center.z() - fov_3d_z_range, -OVERMAP_DEPTH );
    bool draw_aborted = false;
    const cata_shader::variant_pass *const tint_vp = get_shared_variant_pass();
    const bool shader_tint = tint_vp && tint_vp->tint_available();
    std::optional<int> invalid_silhouette_sprite;
    on_out_of_scope clear_tint_state( [this]() {
        m_cur_tint = nullptr;
        m_zlev_tint_bound = false;
    } );
    while( cur_zlevel <= center.z() && !draw_aborted ) {
        const half_open_rectangle<point> &cur_any_tile_range = is_isometric()
                ? z_any_tile_range[center.z() - cur_zlevel] : top_any_tile_range;
        // For each row
        const bool iso = is_isometric();
        const level_cache &zlev_cache = here.access_cache( cur_zlevel );
        // Iso has no silhouette mask path, so only the sprite shader tints it
        // lit sprites take tint from the light map; sprites a lit frame draws
        // classic are overlays and take none
        const bool zlev_has_color = zlev_cache.has_colored_lights && ( shader_tint || !iso ) &&
                                    !tint_overlay_disabled() && !smooth_lighting_active;
        m_zlev_tint_bound = shader_tint && zlev_has_color;
        // lower levels draw shifted by their height, as draw_sprite_at shifts by height_3d
        lit_ground_dy = divide_round_down( -( cur_zlevel - center.z() ) * zlevel_height * tile_width,
                                           tileset_ptr->get_tile_width() );
        lit_level_height_3d = ( cur_zlevel - center.z() ) * zlevel_height;
        for( int row = cur_any_tile_range.p_min.y; row < cur_any_tile_range.p_max.y; row ++ ) {
            if( renderer_should_abort_frame() ) {
                // Abort emitting tiles mid-draw. Post-loop bookkeeping still runs
                // so map memory and overrides stay consistent; invalidation kept
                // for the next frame.
                draw_aborted = true;
                break;
            }
            // --- Per-tile prepass ---
            // Initialize base height and decide which tiles need a colored light
            // tint overlay. We do this before the layer loop so that:
            //   (a) we can skip bounds/sprite tracking for tiles that won't be tinted,
            //   (b) the overlay pass later can iterate only tinted tiles.
            std::vector<tile_render_info *> row_tinted;
            for( tile_render_info &p : here.draw_points_cache[cur_zlevel][row] ) {
                p.com.height_3d = ( cur_zlevel - center.z() ) * zlevel_height;
                p.com.needs_tint = false;
                if( !zlev_has_color ) {
                    continue;
                }
                // Only visible sprite tiles can receive a tint.
                const tile_render_info::sprite *const
                var = std::get_if<tile_render_info::sprite>( &p.var );
                if( !var || var->ll == lit_level::DARK || var->ll == lit_level::BLANK ||
                    var->ll == lit_level::MEMORIZED ) {
                    continue;
                }
                const light_color_rgb &lc =
                    zlev_cache.light_color_cache[p.com.pos.x()][p.com.pos.y()];
                if( !lc.is_colored() ) {
                    continue;
                }
                const std::optional<tile_tint> tint =
                    compute_tile_tint( lc, zlev_cache.lm[p.com.pos.x()][p.com.pos.y()].max() );
                if( !tint ) {
                    continue;
                }
                p.com.tint_color = *tint;
                p.com.needs_tint = true;
                if( shader_tint ) {
                    continue;
                }
                row_tinted.push_back( &p );
                // Ortho tiles need bounds tracking and sprite recording for the
                // silhouette mask path. Reset per-frame state here.
                if( !iso ) {
                    p.com.bounds = {};
                    p.com.tint_sprites.clear();
                }
            }
            // --- Layer loop ---
            // Draw all layers (terrain, furniture, items, creatures, etc.).
            // on the shader path, m_cur_tint hands each tinted tile's tint to
            // draw_sprite_at. on the mask path, m_cur_bounds and m_cur_tint_sprites
            // let draw_sprite_at accumulate the screen extent and record each
            // sprite for later silhouette replay. zone marks and revival indicators
            // are UI overlays and take no tint
            for( auto f : drawing_layers ) {
                const bool overlay_layer = f == &cata_tiles::draw_zone_mark ||
                                           f == &cata_tiles::draw_zombie_revival_indicators;
                for( tile_render_info &p : here.draw_points_cache[cur_zlevel][row] ) {
                    const bool tint_tile = !overlay_layer && p.com.needs_tint;
                    const bool mask_tint = tint_tile && !shader_tint && !iso;
                    m_cur_tint = tint_tile && shader_tint ? &p.com.tint_color : nullptr;
                    m_cur_bounds = mask_tint ? &p.com.bounds : nullptr;
                    m_cur_tint_sprites = mask_tint ? &p.com.tint_sprites : nullptr;
                    if( const tile_render_info::vision_effect * const
                        var = std::get_if<tile_render_info::vision_effect>( &p.var ) ) {
                        if( f == &cata_tiles::draw_terrain ) {
                            apply_vision_effects( p.com.pos, var->vis, p.com.height_3d );
                        }
                    } else if( const tile_render_info::sprite * const
                               var = std::get_if<tile_render_info::sprite>( &p.var ) ) {

                        // Get visibility variables
                        lit_level ll = var->ll;
                        std::array<bool, 5> invisible = var->invisible;

                        if( f == &cata_tiles::draw_vpart_no_roof || f == &cata_tiles::draw_vpart_secondary ||
                            f == &cata_tiles::draw_vpart_roof ) {
                            int temp_height_3d = p.com.height_3d;
                            // Reset height_3d to base when drawing vehicles
                            p.com.height_3d = ( cur_zlevel - center.z() ) * zlevel_height;
                            // Draw
                            if( !( this->*f )( p.com.pos, ll, p.com.height_3d, invisible, false ) ) {
                                // If no vpart drawn, revert height_3d changes
                                p.com.height_3d = temp_height_3d;
                            }
                        } else if( f == &cata_tiles::draw_critter_at ) {
                            // Draw
                            if( !( this->*f )( p.com.pos, ll, p.com.height_3d, invisible, false ) && do_draw_shadow &&
                                here.dont_draw_lower_floor( p.com.pos ) ) {
                                // Draw shadow of flying critters on bottom-most tile if no other critter drawn
                                draw_critter_above( p.com.pos, ll, p.com.height_3d, invisible );
                            }
                        } else {
                            // Draw
                            ( this->*f )( p.com.pos, ll, p.com.height_3d, invisible, false );
                        }
                    }
                }
            }
            m_cur_bounds = nullptr;
            m_cur_tint_sprites = nullptr;
            m_cur_tint = nullptr;

            // --- Colored light tint overlay ---
            // After all content layers are drawn, overlay a color tint on tiles
            // that have colored light (emergency beacons, colored fields,
            // dawn/dusk light, etc). Tint eligibility and color were precomputed
            // in the per-tile prepass above; row_tinted holds only eligible tiles
            // and stays empty on the shader path
            if( !row_tinted.empty() ) {
                // Sprite rendering can leave a variant shader bound across same-variant
                // runs. The tint overlay is plain renderer geometry/copy work, so it must
                // start from null GPU render state or SDL may apply the sprite shader to
                // only part of a row depending on which sprite path was hit first.
                if( cata_shader::variant_pass *vp = get_shared_variant_pass() ) {
                    if( !vp->flush() ) {
                        display_buffer_scope_signal_recovery_required();
                        throw std::runtime_error(
                            "cata_tiles::draw: variant_pass flush failed before tint overlay; renderer in undefined state" );
                    }
                }
                const int zlev_base = ( cur_zlevel - center.z() ) * zlevel_height;
                if( iso ) {
                    // Iso: flat tint rect over the tile footprint (unchanged
                    // from the original tint overlay code).
                    SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_BLEND );
                    for( const tile_render_info *tp : row_tinted ) {
                        const point screen = player_to_screen( tp->com.pos.xy() );
                        const SDL_Rect draw_rect = {
                            screen.x, screen.y - zlev_base, tile_width, tile_height
                        };
                        const SDL_Color tc = { tp->com.tint_color.r, tp->com.tint_color.g,
                                               tp->com.tint_color.b, tp->com.tint_color.a
                                             };
                        geometry->rect( renderer, draw_rect, tc );
                    }
                    SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_NONE );
                } else {
                    // Ortho: hybrid tint overlay with two paths.
                    //
                    // "Simple" tiles whose sprites fit inside the tile footprint
                    // get a cheap colored rect (same as iso). "Complex" tiles
                    // with oversized sprites (tall 32x64 characters, multi-layer
                    // gear, etc) would show a color seam at the tile boundary or
                    // a rectangular halo around transparent padding. These use a
                    // per-pixel silhouette mask instead:
                    //
                    //   1. Switch render target to a scratch texture (tint_mask_tex).
                    //   2. Replay recorded sprites using their white silhouette
                    //      variants (RGB=255, original alpha). This builds a
                    //      combined alpha mask of the tile's visible pixels.
                    //   3. Switch back to the display buffer and composite the
                    //      mask with the tile's tint color/alpha.
                    //
                    // Complex tiles are batched: contiguous tiles with the same
                    // tint color share a single target switch + composite. A union
                    // area growth cap (2x sum of member areas) prevents degenerate
                    // batches when tiles are far apart in screen space.

                    std::vector<const tile_render_info *> batch_tiles;
                    SDL_Color batch_color = { 0, 0, 0, 0 };
                    SDL_Rect batch_union = { 0, 0, 0, 0 };
                    int64_t batch_sum_area = 0;
                    SDL_Rect saved_clip;
                    bool clip_saved = false;

                    // Flush the current complex-tile batch: render all accumulated
                    // silhouettes into the mask texture, then composite to screen.
                    auto flush_tint_batch = [&]() {
                        if( batch_tiles.empty() ) {
                            return;
                        }
                        ensure_tint_mask_texture( batch_union.w, batch_union.h );
                        if( !tint_mask_tex ) {
                            batch_tiles.clear();
                            batch_sum_area = 0;
                            return;
                        }

                        // Save display-buffer clip so Phase 2 can restore it.
                        if( !clip_saved ) {
                            RenderGetClipRect( renderer, &saved_clip );
                            clip_saved = true;
                        }

                        // Phase 1: build the silhouette mask.
                        {
                            scoped_render_target mask_scope( renderer, tint_mask_tex.get(),
                                                             get_shared_variant_pass() );
                            if( !mask_scope.is_valid() ) {
                                // variant_pass may have failed to unbind; later
                                // target switches would cross with shader bound.
                                batch_tiles.clear();
                                batch_sum_area = 0;
                                if( !mask_scope.boundary_intact() ) {
                                    // Boundary lost: latch so the enclosing dtor skips detach.
                                    display_buffer_scope_signal_recovery_required();
                                }
                                throw std::runtime_error( mask_scope.boundary_intact()
                                                          ? "cata_tiles::flush_tint_batch: variant_pass refused boundary"
                                                          : "cata_tiles::flush_tint_batch: scoped_render_target boundary lost" );
                            }
                            // Clip is per-target; clear defensively for reused mask.
                            RenderSetClipRect( renderer, nullptr );
                            SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_NONE );
                            SetRenderDrawColor( renderer, 0, 0, 0, 0 );
                            const SDL_Rect clear_rect = { 0, 0, batch_union.w, batch_union.h };
                            RenderFillRect( renderer, &clear_rect );

                            for( const tile_render_info *bp : batch_tiles ) {
                                for( const tint_sprite_record &rec : bp->com.tint_sprites ) {
                                    const texture *sil = tileset_ptr->get_silhouette_tile( rec.sprite_index );
                                    if( !sil ) {
                                        if( !invalid_silhouette_sprite &&
                                            classify_silhouette_miss( tileset_ptr->get_bake_plan_at_upload(),
                                                                      tileset_ptr->get_default_item_highlight_index(),
                                                                      rec.sprite_index ) == silhouette_miss::invalid ) {
                                            invalid_silhouette_sprite = rec.sprite_index;
                                        }
                                        continue;
                                    }
                                    // Translate to mask-local coordinates.
                                    SDL_Rect mask_dest = {
                                        rec.destination.x - batch_union.x,
                                        rec.destination.y - batch_union.y,
                                        rec.destination.w,
                                        rec.destination.h
                                    };
                                    sil->render_copy_ex( renderer, &mask_dest, rec.angle, nullptr,
                                                         static_cast<CataFlipMode>( rec.flip ) );
                                }
                            }
                            // Explicit restore before phase 2 so a failure
                            // aborts compositing instead of leaving the draw
                            // landing in the mask.
                            if( !mask_scope.restore() ) {
                                batch_tiles.clear();
                                batch_sum_area = 0;
                                if( !mask_scope.boundary_intact() ) {
                                    display_buffer_scope_signal_recovery_required();
                                }
                                throw std::runtime_error( mask_scope.boundary_intact()
                                                          ? "cata_tiles::flush_tint_batch: variant_pass refused boundary on restore"
                                                          : "cata_tiles::flush_tint_batch: failed to restore display_buffer render target" );
                            }
                        }

                        // Phase 2: composite the mask to the display buffer.
                        RenderSetClipRect( renderer, &saved_clip );

                        const SDL_Rect comp_src = { 0, 0, batch_union.w, batch_union.h };
                        SetTextureColorMod( tint_mask_tex, batch_color.r,
                                            batch_color.g, batch_color.b );
                        SetTextureAlphaMod( tint_mask_tex, batch_color.a );
                        RenderCopy( renderer, tint_mask_tex, &comp_src, &batch_union );
                        SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_BLEND );

                        batch_tiles.clear();
                        batch_sum_area = 0;
                    };

                    SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_BLEND );
                    for( const tile_render_info *tp : row_tinted ) {
                        const point screen = player_to_screen( tp->com.pos.xy() );
                        const SDL_Rect tile_rect = {
                            screen.x, screen.y - zlev_base, tile_width, tile_height
                        };

                        // Simple: all recorded sprites fit inside the tile rect,
                        // so a flat colored rect matches the sprite extent exactly.
                        const bool simple = !tp->com.bounds.valid ||
                                            tp->com.tint_sprites.empty() ||
                                            ( tp->com.bounds.x >= tile_rect.x &&
                                              tp->com.bounds.y >= tile_rect.y &&
                                              tp->com.bounds.x + tp->com.bounds.w <= tile_rect.x + tile_rect.w &&
                                              tp->com.bounds.y + tp->com.bounds.h <= tile_rect.y + tile_rect.h );
                        if( simple ) {
                            // Must flush any pending complex batch before drawing
                            // a simple tile to preserve correct draw order.
                            flush_tint_batch();
                            const SDL_Color tc = { tp->com.tint_color.r, tp->com.tint_color.g,
                                                   tp->com.tint_color.b, tp->com.tint_color.a
                                                 };
                            // Straight-alpha draw-color modulation renders the fill dimmer
                            // than the expected additive look for the same alpha. Composite
                            // as a premultiplied source instead: out = tint*a + dst*(1-a).
                            const Uint8 a = tc.a;
                            SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_BLEND_PREMULTIPLIED );
                            SetRenderDrawColor( renderer,
                                                static_cast<Uint8>( tc.r * a / 255 ),
                                                static_cast<Uint8>( tc.g * a / 255 ),
                                                static_cast<Uint8>( tc.b * a / 255 ),
                                                a );
                            RenderFillRect( renderer, &tile_rect );
                            continue;
                        }

                        // Complex: sprites extend beyond the tile footprint.
                        // Accumulate into the current batch or start a new one.

                        // Color change forces a new batch.
                        const SDL_Color tile_tc = { tp->com.tint_color.r, tp->com.tint_color.g,
                                                    tp->com.tint_color.b, tp->com.tint_color.a
                                                  };
                        if( batch_tiles.empty() ||
                            std::memcmp( &batch_color, &tile_tc, sizeof( SDL_Color ) ) != 0 ) {
                            flush_tint_batch();
                            batch_color = tile_tc;
                        }
                        // Area growth cap: if the union bounding box would exceed
                        // 2x the summed area of its members, the batch has too
                        // much empty space and the mask texture is wastefully large.
                        if( !batch_tiles.empty() ) {
                            // NOLINTNEXTLINE(cata-combine-locals-into-point)
                            const int new_x = std::min( batch_union.x,
                                                        tp->com.bounds.x );
                            const int new_y = std::min( batch_union.y, tp->com.bounds.y );
                            const int new_r = std::max( batch_union.x + batch_union.w,
                                                        tp->com.bounds.x + tp->com.bounds.w );
                            const int new_b = std::max( batch_union.y + batch_union.h,
                                                        tp->com.bounds.y + tp->com.bounds.h );
                            const int64_t union_area = static_cast<int64_t>( new_r - new_x ) *
                                                       ( new_b - new_y );
                            const int64_t sum_area = batch_sum_area +
                                                     static_cast<int64_t>( tp->com.bounds.w ) * tp->com.bounds.h;
                            if( union_area > sum_area * 2 ) {
                                flush_tint_batch();
                                batch_color = tile_tc;
                            }
                        }
                        // Grow the batch union rect to include this tile.
                        if( batch_tiles.empty() ) {
                            batch_union = {
                                tp->com.bounds.x, tp->com.bounds.y,
                                tp->com.bounds.w, tp->com.bounds.h
                            };
                            batch_sum_area = static_cast<int64_t>( tp->com.bounds.w ) * tp->com.bounds.h;
                        } else {
                            const int nx = std::min( batch_union.x, tp->com.bounds.x );
                            const int ny = std::min( batch_union.y, tp->com.bounds.y );
                            const int nr = std::max( batch_union.x + batch_union.w,
                                                     tp->com.bounds.x + tp->com.bounds.w );
                            const int nb = std::max( batch_union.y + batch_union.h,
                                                     tp->com.bounds.y + tp->com.bounds.h );
                            batch_union = { nx, ny, nr - nx, nb - ny };
                            batch_sum_area += static_cast<int64_t>( tp->com.bounds.w ) * tp->com.bounds.h;
                        }
                        batch_tiles.push_back( tp );
                    }
                    flush_tint_batch();
                    SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_NONE );
                }
            }
        }
        cur_zlevel += 1;
    }
    m_zlev_tint_bound = false;
    // The prompt redraws the UI, so it must run outside every render target scope
    if( invalid_silhouette_sprite ) {
        debugmsg( "tileset %s has no silhouette for sprite %d", tileset_ptr->get_tileset_id(),
                  *invalid_silhouette_sprite );
    }

    // display number of monsters to spawn in mapgen preview
    for( int row = top_any_tile_range.p_min.y; row < top_any_tile_range.p_max.y; row ++ ) {
        for( const tile_render_info &p : here.draw_points_cache[center.z()][row] ) {
            const tile_render_info::sprite *const
            var = std::get_if<tile_render_info::sprite>( &p.var );
            if( !var ) {
                continue;
            }
            const auto mon_override = monster_override.find( p.com.pos );
            if( mon_override != monster_override.end() ) {
                const int count = std::get<1>( mon_override->second );
                const bool more = std::get<2>( mon_override->second );
                if( count > 1 || more ) {
                    std::string text = "x" + std::to_string( count );
                    if( more ) {
                        text += "+";
                    }
                    overlay_strings.emplace( player_to_screen( p.com.pos.xy() ) + half_tile,
                                             formatted_text( text, catacurses::red,
                                                     direction::NORTH ) );
                }
            }
            if( !var->invisible[0] ) {
                here.memory_cache_ter_set_dirty( p.com.pos, false );
            }
        }
    }
    // tile overrides are already drawn in the previous code
    void_radiation_override();
    void_terrain_override();
    void_furniture_override();
    void_graffiti_override();
    void_trap_override();
    void_field_override();
    void_item_override();
    void_vpart_override();
    void_monster_override();

    // memorize everything the character just saw, even if not displayed. the
    // sweep reads the visibility cache (a change rebuilds the draw points), the
    // map (its writers dirty the memory cache) and its own region; if none of
    // those changed it memorizes nothing new. get_player_input marks draw
    // points dirty every turn, covering changes that write no memory bit
    const tripoint_abs_ms sweep_origin =
        here.get_abs( tripoint_bub_ms( min_visible.x, min_visible.y, center.z() ) );
    const bool sweep_due = draw_points_rebuilt || memory_writes_pending ||
                           sweep_origin != here.prev_memory_sweep_origin;
    for( int mem_y = min_visible.y; sweep_due && mem_y <= max_visible.y; mem_y++ ) {
        for( int mem_x = min_visible.x; mem_x <= max_visible.x; mem_x++ ) {
            const point colrow = player_to_tile( { mem_x, mem_y } );
            if( is_isometric() && top_any_tile_range.contains( colrow ) ) {
                continue;
            }
            const tripoint_bub_ms p( mem_x, mem_y, center.z() );
            lit_level lighting = ch.visibility_cache[p.x()][p.y()];
            // `apply_vision_effects` does not memorize anything so we only need
            // to call `would_apply_vision_effects` here.
            if( would_apply_vision_effects( here.get_visibility( lighting, cache ) ) ) {
                continue;
            }
            int height_3d = 0;
            std::array<bool, 5> invisible;
            invisible[0] = false;
            for( int i = 0; i < 4; i++ ) {
                const tripoint_bub_ms np = p + neighborhood[i];
                invisible[1 + i] = apply_visible( np, ch, here );
            }
            //calling draw to memorize (and only memorize) everything.
            //bypass cache check in case we learn something new about the terrain's connections
            draw_terrain( p, lighting, height_3d, invisible, true );
            if( here.memory_cache_dec_is_dirty( p ) ) {
                you.memorize_clear_decoration( here.get_abs( p ), "" );
                draw_furniture( p, lighting, height_3d, invisible, true );
                draw_trap( p, lighting, height_3d, invisible, true );
                draw_part_con( p, lighting, height_3d, invisible, true );
                draw_vpart_no_roof( p, lighting, height_3d, invisible, true );
                draw_vpart_roof( p, lighting, height_3d, invisible, true );
                draw_vpart_secondary( p, lighting, height_3d, invisible, true );
                here.memory_cache_dec_set_dirty( p, false );
            }
        }
    }
    here.prev_memory_sweep_origin = sweep_origin;
    here.access_cache( center.z() ).map_memory_sweep_pending = false;

    // cursors, targeting, hit effects, weather and scrolling text draw over
    // the map whatever its light
    if( smooth_lighting_active ) {
        smooth_lighting_active = false;
        if( cata_shader::variant_pass *vp = get_shared_variant_pass() ) {
            vp->end_lit();
        }
    }

    in_animation = do_draw_explosion || do_draw_custom_explosion ||
                   do_draw_bullet || do_draw_hit || do_draw_line ||
                   do_draw_cursor || do_draw_highlight || do_draw_weather ||
                   do_draw_sct || do_draw_zones || do_draw_async_anim;

    draw_footsteps_frame( center );
    if( in_animation ) {
        if( do_draw_explosion ) {
            draw_explosion_frame();
        }
        if( do_draw_custom_explosion ) {
            draw_custom_explosion_frame();
        }
        if( do_draw_bullet ) {
            draw_bullet_frame();
        }
        if( do_draw_hit ) {
            void_hit();
            if( do_draw_hit ) {
                draw_hit_frame();
            }
        }
        if( do_draw_line ) {
            draw_line();
            void_line();
        }
        if( do_draw_weather ) {
            draw_weather_frame();
            void_weather();
        }
        if( do_draw_sct ) {
            draw_sct_frame( overlay_strings );
            void_sct();
        }
        if( do_draw_zones ) {
            draw_zones_frame();
            void_zones();
        }
        if( do_draw_cursor ) {
            draw_cursor();
            void_cursor();
        }
        if( do_draw_highlight ) {
            draw_highlight();
            void_highlight();
        }
        if( do_draw_async_anim ) {
            draw_async_anim();
        }
    } else if( you.view_offset != tripoint_rel_ms::zero && !you.in_vehicle ) {
        // check to see if player is located at ter
        draw_from_id_string( "cursor", TILE_CATEGORY::NONE, empty_string,
                             tripoint_bub_ms( g->ter_view_p.xy(), center.z() ), 0, 0, lit_level::LIT,
                             false );
    }
    if( you.controlling_vehicle ) {
        std::optional<tripoint_rel_ms> indicator_offset = g->get_veh_dir_indicator_location( true );
        if( indicator_offset ) {
            draw_from_id_string( "cursor", TILE_CATEGORY::NONE, empty_string,
                                 tripoint_bub_ms( you.pos_bub().xy(), center.z() ) + indicator_offset->xy(),
                                 0, 0, lit_level::LIT, false );
        }
    }

    // Draw gamepad direction indicator
    if( gamepad::is_active() ) {
        gamepad::direction dir = gamepad::get_left_stick_direction();
        if( dir != gamepad::direction::NONE ) {
            tripoint offset = gamepad::direction_to_offset( dir );
            tripoint_bub_ms indicator_pos = you.pos_bub() + tripoint_rel_ms( offset.x, offset.y, 0 );
            draw_from_id_string( "cursor", TILE_CATEGORY::NONE, empty_string,
                                 tripoint_bub_ms( indicator_pos.xy(), center.z() ),
                                 0, 0, lit_level::LIT, false );
        }
    }

    RenderSetClipRect( renderer, nullptr );
    // Unbind any GPU render state held across sprite batches so ImGui or the
    // next-frame draws see clean state. On flush failure the bind boundary
    // forbids a target switch: abort the unbind, latch recovery, and throw.
    if( cata_shader::variant_pass *vp = get_shared_variant_pass() ) {
        if( !vp->flush() ) {
            draw_scope.abort_unbind();
            display_buffer_scope_signal_recovery_required();
            throw std::runtime_error(
                "cata_tiles::draw: variant_pass flush failed at end of frame; renderer in undefined state" );
        }
    }
}

void cata_tiles::set_draw_cache_dirty()
{
    get_map().draw_points_cache_dirty = true;
}

void cata_tiles::draw_minimap( const point &dest, const tripoint_bub_ms &center, int width,
                               int height )
{
    minimap->set_type( is_isometric() ? pixel_minimap_type::iso : pixel_minimap_type::ortho );
    minimap->draw( SDL_Rect{ dest.x, dest.y, width, height }, center );
}

bool cata_tiles::has_blinking_minimap() const
{
    return minimap->has_blinking_beacons();
}

void cata_tiles::reset_minimap()
{
    minimap->reset();
}

void cata_tiles::reset_tint_mask()
{
    tint_mask_tex.reset();
    tint_mask_w = 0;
    tint_mask_h = 0;
}

std::optional<smooth_lighting::lit_failure> smooth_lightmap::ensure_texture(
    const SDL_Renderer_Ptr &renderer )
{
    if( !texture_ ) {
        texture_ = CreateTexture( renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING,
                                  smooth_lighting::lightmap_width, smooth_lighting::lightmap_height );
        keys_.forget_all();
        uploaded_ = {};
        seen_boxes_ = {};
        ++upload_generation_;
    }
    if( !texture_ ) {
        return smooth_lighting::lit_failure::texture_create;
    }
    return std::nullopt;
}

prefilter_texture_result smooth_lightmap::ensure_prefilter_texture(
    const SDL_Renderer_Ptr &renderer, const point &size, const int max_texture_size,
    const std::function<bool()> &release_readers )
{
    if( prefilter_texture_ && size.x <= prefilter_size_.x && size.y <= prefilter_size_.y ) {
        return prefilter_texture_result::ok;
    }
    if( !release_readers() ) {
        return prefilter_texture_result::unsafe;
    }
    prefilter_texture_.reset();
    prefilter_.begin_write();
    // headroom, so a seen area that grows a little does not drop the lit
    // states every turn
    const point grown = smooth_lighting::prefilter_texture_size( size, prefilter_size_,
                        max_texture_size );
    prefilter_texture_.reset( cata_shader::create_prefilter_target( renderer.get(), grown ) );
    if( !prefilter_texture_ ) {
        DebugLog( D_ERROR, DC_ALL ) << "smooth lighting: prefilter texture failed: " << SDL_GetError();
        prefilter_size_ = point::zero;
        return prefilter_texture_result::failed;
    }
    prefilter_size_ = grown;
    return prefilter_texture_result::ok;
}

void smooth_lightmap::reset()
{
    texture_.reset();
    prefilter_texture_.reset();
    prefilter_size_ = point::zero;
    prefilter_.begin_write();
    keys_.forget_all();
    uploaded_ = {};
    seen_boxes_ = {};
    ++upload_generation_;
    extent_ = {};
    failures_.reset();
    filtered_failures_.reset();
}

std::optional<smooth_lighting::lit_failure> smooth_lightmap::fill( const map &here,
        const smooth_lighting::lightmap_fill_settings &settings, const int min_z, const int max_z )
{
    keys_.begin_frame( settings );
    extent_ = { settings.area, min_z, max_z };
    const avatar &u = get_avatar();
    for( int z = min_z; z <= max_z; ++z ) {
        const level_cache &ch = here.access_cache( z );
        const smooth_lighting::layer_inputs inputs{ ch.lightmap_generation, ch.visibility_generation,
                here.seen_generation(), u.aim_generation(),
                ( u.recoil < MAX_RECOIL ) &&u.last_target_pos.has_value() };
        if( !keys_.needs_fill( z, inputs ) ) {
            continue;
        }
        smooth_lighting::encode_lightmap_layer( here, z, settings, scratch_ );
        const int layer = z + OVERMAP_DEPTH;
        seen_boxes_[layer] = smooth_lighting::seen_box( scratch_.data(), smooth_lighting::lightmap_width,
                             settings.area );
        std::vector<smooth_lighting::lightmap_texel> &uploaded = uploaded_[layer];
        if( scratch_ != uploaded ) {
            // per tile sampling never reads the reach masks, so only the light
            // columns go up
            const SDL_Rect rect = { 0, layer * MAPSIZE_Y,
                                    settings.masks ? smooth_lighting::lightmap_width : smooth_lighting::reach_column,
                                    MAPSIZE_Y
                                  };
            // the prefiltered light is stale from here, even if the upload fails
            ++upload_generation_;
            if( !UpdateTexture( texture_, &rect, scratch_.data(), smooth_lighting::lightmap_width * 4 ) ) {
                // texture might contain some of the new texels
                uploaded.clear();
                keys_.forget( z );
                return smooth_lighting::lit_failure::upload;
            }
            uploaded.swap( scratch_ );
        }
        keys_.mark_filled( z, inputs );
    }
    return std::nullopt;
}

smooth_lighting::prefilter_layout smooth_lightmap::prefilter_layout(
    const half_open_rectangle<point> &fill_area, const int min_z, const int max_z ) const
{
    std::optional<half_open_rectangle<point>> seen;
    int first = 0;
    int last = -1;
    for( int z = min_z; z <= max_z; ++z ) {
        const std::optional<half_open_rectangle<point>> &box = seen_boxes_[z + OVERMAP_DEPTH];
        if( !box ) {
            continue;
        }
        if( !seen ) {
            seen = box;
            first = z;
        } else {
            seen->p_min = point( std::min( seen->p_min.x, box->p_min.x ), std::min( seen->p_min.y,
                                 box->p_min.y ) );
            seen->p_max = point( std::max( seen->p_max.x, box->p_max.x ), std::max( seen->p_max.y,
                                 box->p_max.y ) );
        }
        last = z;
    }
    return smooth_lighting::prefilter_layout_for( seen, fill_area, first + OVERMAP_DEPTH,
            last - first + 1 );
}

std::optional<smooth_lighting::light_anchor> cata_tiles::default_light_anchor(
    const TILE_CATEGORY category, const std::string &id )
{
    if( category == TILE_CATEGORY::TERRAIN ) {
        const ter_str_id ter( id );
        if( ter.is_valid() ) {
            return smooth_lighting::terrain_light_anchor( ter.obj() );
        }
        return std::nullopt;
    }
    if( category == TILE_CATEGORY::FURNITURE || category == TILE_CATEGORY::MONSTER ||
        category == TILE_CATEGORY::VEHICLE_PART ) {
        return smooth_lighting::light_anchor::base;
    }
    return std::nullopt;
}

cata_shader::memory_look cata_tiles::memory_look_from_options(
    const std::optional<cata_shader::memory_preset> active )
{
    cata_shader::memory_look look;
    look.preset = active;
    if( !active ) {
        look.custom_dark = { get_option<int>( "MEMORY_RGB_DARK_RED" ) / 255.0f,
                             get_option<int>( "MEMORY_RGB_DARK_GREEN" ) / 255.0f,
                             get_option<int>( "MEMORY_RGB_DARK_BLUE" ) / 255.0f
                           };
        look.custom_light = { get_option<int>( "MEMORY_RGB_BRIGHT_RED" ) / 255.0f,
                              get_option<int>( "MEMORY_RGB_BRIGHT_GREEN" ) / 255.0f,
                              get_option<int>( "MEMORY_RGB_BRIGHT_BLUE" ) / 255.0f
                            };
        look.custom_gamma = get_option<float>( "MEMORY_GAMMA" );
    }
    return look;
}

// the shader boundary is unsafe: latch recovery and leave the frame, as
// draw_sprite_at does on begin_result::abort_frame
[[noreturn]] static void abort_lit_frame()
{
    display_buffer_scope_signal_recovery_required();
    throw std::runtime_error(
        "cata_tiles::begin_smooth_lighting: variant_pass left renderer in undefined shader-state bind" );
}

void cata_tiles::note_lighting_status( const smooth_lighting::lighting_status s )
{
    if( s != lighting_status_ ) {
        DebugLog( D_INFO, DC_ALL ) << "smooth lighting: " << smooth_lighting::to_string( s );
        lighting_status_ = s;
    }
}

bool cata_tiles::begin_smooth_lighting( const visibility_variables &cache,
                                        const half_open_rectangle<point> &fill_area, const int min_z, const int max_z )
{
    using smooth_lighting::lighting_status;
    smooth_lighting_active = false;
    const std::string &mode = get_option<std::string>( "LIGHTING_MODE" );
    if( mode == "classic" ) {
        note_lighting_status( lighting_status::classic_by_option );
        return false;
    }
    cata_shader::variant_pass *vp = get_shared_variant_pass();
    smooth_lightmap *lightmap = get_shared_lightmap();
    if( !vp || !vp->available() || !lightmap ) {
        note_lighting_status( lighting_status::classic_no_shader_path );
        return false;
    }
    smooth_lighting::failure_policy &failures = lightmap->failures();
    smooth_lighting::failure_policy &filtered_failures = lightmap->filtered_failures();
    failures.rebuilt( vp->resource_generation() );
    filtered_failures.rebuilt( vp->resource_generation() );
    if( failures.latched() ) {
        note_lighting_status( lighting_status::classic_failed );
        return false;
    }
    const auto fail_frame = [&]( const smooth_lighting::lit_failure f ) {
        if( failures.fail( f ) ) {
            DebugLog( D_ERROR, DC_ALL ) << "smooth lighting off until the renderer is rebuilt: "
                                        << smooth_lighting::to_string( f );
            note_lighting_status( lighting_status::classic_failed );
        } else {
            note_lighting_status( lighting_status::classic_this_frame );
        }
        return false;
    };
    const auto fail_filtered = [&]( const smooth_lighting::lit_failure f ) {
        if( filtered_failures.fail( f ) ) {
            DebugLog( D_ERROR, DC_ALL ) << "smooth filtered lighting off until the renderer is rebuilt: "
                                        << smooth_lighting::to_string( f );
        }
    };
    const auto begin = [&]( const cata_shader::lit_begin_result & begun ) {
        switch( cata_shader::action_for( begun.outcome ) ) {
            case smooth_lighting::lit_frame_action::abort_frame:
                abort_lit_frame();
            case smooth_lighting::lit_frame_action::draw_classic:
                if( begun.failure ) {
                    return fail_frame( *begun.failure );
                }
                note_lighting_status( lighting_status::classic_no_shader_path );
                return false;
            case smooth_lighting::lit_frame_action::draw_lit:
                break;
        }
        return true;
    };
    if( const std::optional<smooth_lighting::lit_failure> f = lightmap->ensure_texture( renderer ) ) {
        return fail_frame( *f );
    }
    const cata_shader::lit_prepare_result prepared = vp->prepare_lit();
    if( !begin( { prepared.outcome, prepared.failure } ) ) {
        return false;
    }
    const int fill_min_z = std::max( min_z, -OVERMAP_DEPTH );
    const int fill_max_z = std::min( max_z, OVERMAP_HEIGHT );
    const bool want_filtered = mode == "smooth_filtered";
    smooth_lighting::lightmap_fill_settings settings;
    settings.area = fill_area;
    settings.vision_threshold = cache.vision_threshold;
    settings.tint = !tint_overlay_disabled();
    // reach masks only matter if this frame can filter
    settings.masks = want_filtered && prepared.capability.filtered && !filtered_failures.latched();
    if( const std::optional<smooth_lighting::lit_failure> f = lightmap->fill( get_map(), settings,
            fill_min_z, fill_max_z ) ) {
        // stale texels would shade wrong, so this frame draws classic
        return fail_frame( *f );
    }
    // only the seen cells and their neighbours take filtered light
    const smooth_lighting::prefilter_layout layout = lightmap->prefilter_layout( fill_area,
            fill_min_z, fill_max_z );
    int max_texture_size = 0;
    GetRendererMaxTextureSize( renderer, &max_texture_size, nullptr );
    smooth_lighting::lit_mode lit = smooth_lighting::choose_lit_mode( want_filtered,
                                    prepared.capability, filtered_failures.latched(),
                                    smooth_lighting::prefilter_fits( layout, max_texture_size,
                                            prepared.capability.filtered.has_value() ) );
    if( !lit.per_tile ) {
        switch( lightmap->ensure_prefilter_texture( renderer, layout.size(), max_texture_size, [vp]() {
            return vp->drop_lit_states();
        } ) ) {
        case prefilter_texture_result::ok:
            break;
        case prefilter_texture_result::failed:
            fail_filtered( smooth_lighting::lit_failure::texture_create );
            lit = { true, lighting_status::smooth_filtered_unavailable };
            break;
        case prefilter_texture_result::unsafe:
            abort_lit_frame();
        }
    }
    cata_shader::lit_frame frame;
    frame.lightmap = lightmap->texture();
    frame.prefiltered = lightmap->prefilter_texture();
    frame.layout = layout;
    frame.lookup = prepared.capability.filtered.value_or( smooth_lighting::lookup::hardware );
    frame.memory = memory_look_from_options( vp->active_memory_preset() );
    frame.blend_memory = get_option<bool>( "LIGHTING_MEMORY_BLEND" );
    frame.per_tile = lit.per_tile;
    frame.iso = is_isometric();
    frame.night_vision = nv_goggles_activated && get_option<bool>( "NV_GREEN_TOGGLE" );
    cata_shader::lit_begin_result begun = vp->begin_lit( frame );
    if( !frame.per_tile && begun.outcome == cata_shader::lit_begin_outcome::failed && begun.failure &&
        smooth_lighting::scope_of( *begun.failure, true ) == smooth_lighting::failure_scope::filtered ) {
        // filtered binding failed safely: this frame reads each tile's own
        // light instead
        fail_filtered( *begun.failure );
        frame.per_tile = true;
        lit = { true, lighting_status::smooth_filtered_unavailable };
        begun = vp->begin_lit( frame );
    }
    if( !begin( begun ) ) {
        return false;
    }
    if( !frame.per_tile ) {
        const smooth_lighting::prefilter_inputs inputs{ lightmap->upload_generation(), layout,
                frame.lookup, vp->resource_generation() };
        smooth_lighting::prefilter_cache &prefilter = lightmap->prefilter();
        if( prefilter.needs_run( inputs ) ) {
            prefilter.begin_write();
            switch( vp->prefilter_lit( frame ) ) {
                case cata_shader::prefilter_outcome::ok:
                    prefilter.publish( inputs );
                    filtered_failures.succeed();
                    break;
                case cata_shader::prefilter_outcome::failed:
                    fail_filtered( smooth_lighting::lit_failure::prefilter );
                    // this frame reads each tile's own light instead
                    frame.per_tile = true;
                    lit = { true, lighting_status::smooth_filtered_unavailable };
                    if( !begin( vp->begin_lit( frame ) ) ) {
                        return false;
                    }
                    break;
                case cata_shader::prefilter_outcome::unsafe:
                    abort_lit_frame();
            }
        }
    }
    failures.succeed();
    lit_extent = lightmap->extent();
    smooth_lighting_active = true;
    lit_per_tile = frame.per_tile;
    note_lighting_status( lit.status );
    return true;
}

void cata_tiles::render_lit_sprite( const texture &tex, const SDL_Rect &dst,
                                    const smooth_lighting::quarter_turn turn,
                                    const CataFlipMode flip, const tripoint_bub_ms &pos, const point &anchor,
                                    const bool standing )
{
    SDL_Texture *const atlas = tex.get_texture_ptr().get();
    const SDL_Rect &src = tex.get_srcrect();
    // vertex colors address the light map by this cell
    cata_assert( lit_extent.covers( pos ) );
    smooth_lighting::lit_quad_params q;
    q.screen = { static_cast<float>( dst.x ), static_cast<float>( dst.y ),
                 static_cast<float>( dst.x + dst.w ), static_cast<float>( dst.y + dst.h )
               };
    q.uv = { static_cast<float>( src.x ) / atlas->w, static_cast<float>( src.y ) / atlas->h,
             static_cast<float>( src.x + src.w ) / atlas->w, static_cast<float>( src.y + src.h ) / atlas->h
           };
    q.flip_horizontal = ( flip & SDL_FLIP_HORIZONTAL ) != 0;
    q.flip_vertical = ( flip & SDL_FLIP_VERTICAL ) != 0;
    q.turn = turn;
    q.iso = is_isometric();
    q.tile_width = static_cast<float>( tile_width );
    q.tile_height = static_cast<float>( tile_height );
    q.ground_x = static_cast<float>( anchor.x );
    q.ground_y = static_cast<float>( anchor.y + lit_ground_dy );
    q.pos = pos;
    q.standing = standing;
    std::array<SDL_Vertex, 4> v;
    const std::array<smooth_lighting::lit_vertex, 4> corners = smooth_lighting::lit_quad( q );
    for( size_t k = 0; k < v.size(); ++k ) {
        const smooth_lighting::lit_vertex &c = corners[k];
        v[k] = { { c.x, c.y }, { c.light.x, c.light.y, c.light.column, c.light.row }, { c.u, c.v } };
    }
    static constexpr std::array<int, 6> idx = { 0, 1, 2, 0, 2, 3 };
    RenderGeometry( renderer, atlas, v.data(), v.size(), idx.data(), idx.size() );
}

point cata_tiles::get_window_base_tile_counts(
    const point &size, const point &tile_size, const bool iso )
{
    if( iso ) {
        //  |---sx---|
        //  w        |
        //  ~
        //         1\  }h
        //  /\/\/\/\2\ --
        //  \/\/\/\3\/  |
        //  /\/\/\/\4\  sy
        //  \/\/\/\5\/  |
        //  /\/\/\/\6\ --
        //
        // The rhombuses above represent the basic tiles excluding any extra
        // pixel that represents things in the z direction. `w = tile_width / 2`
        // is half basic tile width and `h = tile_width / 4` is half basic tile
        // height. `tile_height` is unrelated to and can be large than the basic
        // tile height `tile_width / 2`.
        //
        // There is no strict requirement about the exact position of pixels
        // in a sprite, except that the basic tiles should be able to densely
        // tile the screen area, and any extra pixels should only be used to
        // represent the z direction because they will be occluded by sprites in
        // the next row and occlude sprites in the previous row.
        //
        // Only the area from (0, 0) to (tile_width, tile_width / 2) is
        // considered when checking which tiles are on-screen, and the exact
        // position of pixels is disregarded. The numbers in the figure above
        // denote the first to the last drawn cells in the vertical direction.
        // Therefore, we can see that,
        //
        // cols = 1 + divide_round_up(sx, w)
        // rows = 1 + divide_round_up(sy, h)
        // ||
        // \/
        const int columns = divide_round_up( size.x * 2, tile_size.x ) + 1;
        const int rows = divide_round_up( size.y * 4, tile_size.x ) + 1;
        return point( columns, rows );
    } else {
        // Only the area from (0, 0) to (tile_width, tile_height) is considered
        // when checking which tiles are on-screen.
        const int columns = divide_round_up( size.x, tile_size.x );
        const int rows = divide_round_up( size.y, tile_size.y );
        return point( columns, rows );
    }
}

point cata_tiles::get_window_base_tile_counts( const point &size ) const
{
    return get_window_base_tile_counts(
               size, point( tile_width, tile_height ), is_isometric() );
}

half_open_rectangle<point> cata_tiles::get_window_any_tile_range(
    const point &size, const int z ) const
{
    // (following comments in get_window_base_tile_counts)
    //
    // Based on the maximum tile extent, these ensure that any tile that can be
    // possibly on screen is included in the range.
    if( is_isometric() ) {
        // z-level below => negative z_height => smaller row_beg and row_end
        const int z_height = zlevel_height * z;
        const int col_beg = divide_round_down( ( tile_width - max_tile_extent.p_max.x ) * 2,
                                               tile_width );
        const int col_end = divide_round_up( ( size.x - max_tile_extent.p_min.x ) * 2,
                                             tile_width ) + 1;
        const int row_beg = divide_round_down( ( z_height + tile_height
                                               - max_tile_extent.p_max.y ) * 4,
                                               tile_width );
        // The difference between the default sprite height `tile_height` and
        // base tile height `tile_width / 2` should be added to the tile extent
        // here. Because `player_to_screen` shifts the sprite up by this extra
        // height, it means this extra height should be subtracted from the
        // minimum extent.
        // (sy + zh - miny + th - tw / 2) / (tw / 4) + 1 =>
        const int row_end = divide_round_up( ( size.y + z_height
                                               - max_tile_extent.p_min.y + tile_height ) * 4,
                                             tile_width ) - 1;
        return { { col_beg, row_beg }, { col_end, row_end } };
    } else {
        const int col_beg = divide_round_down( tile_width - max_tile_extent.p_max.x, tile_width );
        const int col_end = divide_round_up( size.x - max_tile_extent.p_min.x, tile_width );
        const int row_beg = divide_round_down( tile_height - max_tile_extent.p_max.y, tile_height );
        const int row_end = divide_round_up( size.y - max_tile_extent.p_min.y, tile_height );
        return { { col_beg, row_beg }, { col_end, row_end } };
    }
}

half_open_rectangle<point> cata_tiles::get_window_full_base_tile_range( const point &size ) const
{
    if( is_isometric() ) {
        // (following comments in get_window_base_tile_counts)
        //
        // Only the area from (0, 0) to (tile_width, tile_width / 2) is
        // considered when checking which tiles are fully on-screen, and the
        // exact position of pixels is disregarded. In the figure above, as
        // opposed to 1-6, only 2-5 are fully shown on-screen. Therefore, we can
        // see that,
        //
        // cols = divide_round_down(sx, w) - 1
        // rows = divide_round_down(sy, h) - 1
        // ||
        // \/
        const int columns = divide_round_down( size.x * 2, tile_width ) - 1;
        const int rows = divide_round_down( size.y * 4, tile_width ) - 1;
        //NOLINTNEXTLINE(cata-use-named-point-constants): the name would be confusing here (screen 'NSWE' are not map NSWE)
        return { { 1, 1 }, { columns + 1, rows + 1 } };
    } else {
        // Only the area from (0, 0) to (tile_width, tile_height) is considered
        // when checking which tiles are fully on-screen.
        const int columns = divide_round_down( size.x, tile_width );
        const int rows = divide_round_down( size.y, tile_height );
        return { point::zero, { columns, rows } };
    }
}

std::optional<point_bub_ms> cata_tiles::tile_to_player(
    const point &colrow, const point_bub_ms &o, const point &base_tile_cnt,
    const bool iso )
{
    if( iso ) {
        // (following comments in get_window_base_tile_counts)
        //
        // Based on the screen tile pattern, the player position can be calculated
        // from the column and row numbers as follows
        if( modulo( colrow.y - base_tile_cnt.y / 2, 2 )
            != modulo( colrow.x - base_tile_cnt.x / 2, 2 ) ) {
            return std::nullopt;
        }
        return o + point_rel_ms {
            divide_round_down( colrow.x - colrow.y - base_tile_cnt.x / 2
                               + base_tile_cnt.y / 2, 2 ),
            divide_round_down( colrow.y + colrow.x - base_tile_cnt.y / 2
                               - base_tile_cnt.x / 2, 2 ),
        };
    } else {
        return point_rel_ms( colrow ) + o;
    }
}

std::optional<point> cata_tiles::tile_to_player( const point &colrow ) const
{
    std::optional<point_bub_ms> ret = tile_to_player(
                                          colrow, point_bub_ms( o ),
                                          point( screentile_width, screentile_height ), is_isometric() );
    if( ret.has_value() ) {
        return ret.value().raw();
    } else {
        return std::nullopt;
    }
}

point cata_tiles::player_to_tile( const point_bub_ms &pos ) const
{
    // (calculate the screen position according to cata_tiles::tile_to_player)
    if( is_isometric() ) {
        // (division rounded down):
        //
        // pos.x = ( col - row - sx / 2 + sy / 2 ) / 2 + o.x;
        // pos.y = ( row + col - sy / 2 - sx / 2 ) / 2 + o.y;
        // ( col - sx / 2 ) % 2 = ( row - sy / 2 ) % 2
        // ||
        // \/
        const int col = pos.y() + pos.x() + screentile_width / 2 - o.y - o.x;
        const int row = pos.y() - pos.x() + screentile_height / 2 - o.y + o.x;
        return { col, row };
    } else {
        return pos.raw() - o;
    }
}

point cata_tiles::player_to_screen( const point_bub_ms &pos ) const
{
    const point colrow = player_to_tile( pos );
    if( is_isometric() ) {
        // To ensure the first fully drawn basic tile (col or row = 1, according
        // to the definition in get_window_full_base_tile_range) starts at 0,
        return op + point{
            // left = ( col - 1 ) * ( tw / 2.0 ) =>
            divide_round_down( ( colrow.x - 1 ) * tile_width, 2 ),
            // top = ( row - 1 ) * ( tw / 4.0 ) - th + tw / 2.0 =>
            // (shifted so that sprites with default height end at the basic height
            // of `tile_width / 4`)
            divide_round_down( ( colrow.y + 1 ) * tile_width, 4 ) - tile_height,
        };
    } else {
        return op + point{ colrow.x * tile_width, colrow.y * tile_height };
    }
}

void cata_tiles::ensure_tint_mask_texture( const int w, const int h )
{
    // Reuse the existing texture if it's large enough; only reallocate when
    // the requested size exceeds the current allocation.
    if( tint_mask_tex && tint_mask_w >= w && tint_mask_h >= h ) {
        return;
    }
    // Grow to at least the requested size, rounding up to avoid frequent
    // reallocation for slightly varying sprite sizes.
    const int alloc_w = std::max( w, tint_mask_w );
    const int alloc_h = std::max( h, tint_mask_h );
    DebugLog( D_INFO, DC_ALL ) << "tint mask reallocation: " << tint_mask_w << "x" << tint_mask_h
                               << " -> " << alloc_w << "x" << alloc_h;
    tint_mask_tex = CreateTexture( renderer, SDL_PIXELFORMAT_ARGB8888,
                                   SDL_TEXTUREACCESS_TARGET, alloc_w, alloc_h );
    SetTextureBlendMode( tint_mask_tex, SDL_BLENDMODE_BLEND );
    tint_mask_w = alloc_w;
    tint_mask_h = alloc_h;
}

point_bub_ms cata_tiles::screen_to_player(
    const point &scr_pos, const point &tile_size,
    const point &win_size, const point_bub_ms &center,
    const bool iso )
{
    // `scr_pos` is the offset from the window origin
    const point base_tile = get_window_base_tile_counts( win_size, tile_size, iso );
    if( iso ) {
        // Unlike `player_to_screen`, not shifting vertically here because only
        // the base tile is considered.
        //
        // col = round_down( x / ( tw / 2.0 ) ) + 1 =>
        // row = round_down( y / ( tw / 4.0 ) ) + 1 =>
        const point colrow( divide_round_down( scr_pos.x * 2, tile_size.x ) + 1,
                            divide_round_down( scr_pos.y * 4, tile_size.x ) + 1 );
        const std::optional<point_bub_ms> player_1 = tile_to_player(
                    colrow, center, base_tile, iso );
        const std::optional<point_bub_ms> player_2 = tile_to_player(
                    //NOLINTNEXTLINE(cata-use-named-point-constants): the name would be confusing here (screen 'NSWE' are not map NSWE)
                    colrow + point( 1, 0 ), center, base_tile, iso );
        // We do not know the precise shape of the base tile, assuming rhombuses.
        // TODO: maybe let tilesets provide the exact shape of the base tile.
        if( player_1.has_value() ) {
            // cell at `colrow` => |/|
            const point pos_in_cell = scr_pos - point(
                                          // relative to top-right of the cell:
                                          // dx = x - col * ( tw / 2.0 ) =>
                                          divide_round_down( colrow.x * tile_size.x, 2 ),
                                          // dy = y - ( row - 1 ) * ( tw / 4.0 ) =>
                                          divide_round_down( ( colrow.y - 1 ) * tile_size.x, 4 ) );
            if( pos_in_cell.y * 2 <= -pos_in_cell.x ) {
                // top-left of the cell, which is one tile north of player_1
                return player_1.value() + point_rel_ms( 0, -1 );
            } else {
                // lower-right of the cell, which is player_1
                return player_1.value();
            }
        } else {
            // cell at `colrow` => |\|
            const point pos_in_cell = scr_pos - point(
                                          // relative to top-left of the cell:
                                          // dx = x - ( col - 1 ) * ( tw / 2.0 ) =>
                                          divide_round_down( ( colrow.x - 1 ) * tile_size.x, 2 ),
                                          // dy = y - ( row - 1 ) * ( tw / 4.0 ) =>
                                          divide_round_down( ( colrow.y - 1 ) * tile_size.x, 4 ) );
            if( pos_in_cell.y * 2 <= pos_in_cell.x ) {
                // top-right of the cell, which is one tile north of player_2
                return player_2.value() + point_rel_ms( 0, -1 );
            } else {
                // lower-left of the cell, which is one tile northwest of player_2
                return player_2.value() + point_rel_ms( -1, -1 );
            }
        }
    } else {
        return tile_to_player( point( divide_round_down( scr_pos.x, tile_size.x ),
                                      divide_round_down( scr_pos.y, tile_size.y ) ),
                               // similar to the subtraction by `POSX`/`POSY` in cata_tiles::draw
                               center - point_rel_ms( win_size.x / tile_size.x / 2,
                                       win_size.y / tile_size.y / 2 ),
                               base_tile, iso ).value();
    }
}

bool cata_tiles::draw_from_id_string( const std::string &id, const tripoint_bub_ms &pos,
                                      int subtile,
                                      int rota,
                                      lit_level ll, bool apply_night_vision_goggles )
{
    int nullint = 0;
    return cata_tiles::draw_from_id_string( id, TILE_CATEGORY::NONE, empty_string, pos, subtile,
                                            rota, ll, apply_night_vision_goggles, nullint, 0 );
}

bool cata_tiles::draw_from_id_string( const std::string &id, TILE_CATEGORY category,
                                      const std::string &subcategory, const tripoint_bub_ms &pos,
                                      int subtile, int rota, lit_level ll,
                                      bool apply_night_vision_goggles )
{
    int nullint = 0;
    return cata_tiles::draw_from_id_string( id, category, subcategory, pos, subtile, rota,
                                            ll, apply_night_vision_goggles, nullint, 0 );
}

bool cata_tiles::draw_from_id_string( const std::string &id, TILE_CATEGORY category,
                                      const std::string &subcategory, const tripoint_bub_ms &pos,
                                      int subtile, int rota, lit_level ll,
                                      bool apply_night_vision_goggles, int &height_3d, int intensity )
{
    return cata_tiles::draw_from_id_string_internal( id, category, subcategory, pos, subtile, rota,
            ll, -1, apply_night_vision_goggles, height_3d, intensity, "", point() );
}

bool cata_tiles::draw_from_id_string( const std::string &id, TILE_CATEGORY category,
                                      const std::string &subcategory, const tripoint_bub_ms &pos,
                                      int subtile, int rota, lit_level ll,
                                      bool apply_night_vision_goggles, int &height_3d )
{
    return cata_tiles::draw_from_id_string_internal( id, category, subcategory, pos, subtile, rota,
            ll, -1, apply_night_vision_goggles, height_3d, 0, "", point() );
}

bool cata_tiles::draw_from_id_string( const std::string &id, TILE_CATEGORY category,
                                      const std::string &subcategory, const tripoint_bub_ms &pos,
                                      int subtile, int rota, lit_level ll,
                                      bool apply_night_vision_goggles, int &height_3d,
                                      int intensity_level, const std::string &variant )
{
    return cata_tiles::draw_from_id_string_internal( id, category, subcategory, pos, subtile, rota,
            ll, -1, apply_night_vision_goggles, height_3d, intensity_level,
            variant, point() );
}

bool cata_tiles::draw_from_id_string( const std::string &id, TILE_CATEGORY category,
                                      const std::string &subcategory, const tripoint_bub_ms &pos,
                                      int subtile, int rota, lit_level ll,
                                      bool apply_night_vision_goggles, int &height_3d,
                                      int intensity_level, const std::string &variant,
                                      const point &offset )
{
    return cata_tiles::draw_from_id_string_internal( id, category, subcategory, pos, subtile, rota,
            ll, -1, apply_night_vision_goggles, height_3d, intensity_level,
            variant, offset );
}
bool cata_tiles::draw_from_id_string_internal( const std::string &id, const tripoint_bub_ms &pos,
        int subtile,
        int rota,
        lit_level ll, int retract, bool apply_night_vision_goggles, int &height_3d )
{
    return cata_tiles::draw_from_id_string_internal( id, TILE_CATEGORY::NONE, empty_string, pos,
            subtile,
            rota, ll, retract, apply_night_vision_goggles, height_3d, 0, "", point() );
}

std::optional<tile_lookup_res>
cata_tiles::find_tile_with_season( const std::string &id ) const
{
    const season_type season = season_of_year( calendar::turn );
    return tileset_ptr->find_tile_type_by_season( id, season );
}

template<typename T>
std::optional<tile_lookup_res>
cata_tiles::find_tile_looks_like_by_string_id( std::string_view id, TILE_CATEGORY category,
        const int looks_like_jumps_limit ) const
{
    const string_id<T> s_id( id );
    if( !s_id.is_valid() ) {
        return std::nullopt;
    }
    const T &obj = s_id.obj();
    return find_tile_looks_like( obj.looks_like, category, "", looks_like_jumps_limit - 1 );
}

std::optional<tile_lookup_res>
cata_tiles::find_tile_looks_like( const std::string &id, TILE_CATEGORY category,
                                  const std::string &variant,
                                  const int looks_like_jumps_limit ) const
{
    if( id.empty() || looks_like_jumps_limit <= 0 ) {
        return std::nullopt;
    }

    /*
    *  Note on memory management:
    *  This method must returns pointers to the objects (std::string *id  and tile_type * tile)
    *  that are valid when this method returns. Ideally they should have the lifetime
    *  that is equal or exceeds lifetime of `this` or `this::tileset_ptr`.
    *  For example, `id` argument may have shorter lifetime and thus should not be returned!
    *  The result of `find_tile_with_season` is OK to be returned, because it's guaranteed to
    *  return pointers to the keys and values that are stored inside the `tileset_ptr`.
    */
    // Try the variant first
    if( !variant.empty() ) {
        if( category != TILE_CATEGORY::VEHICLE_PART ) {
            //indicates a sprite suffix
            if( variant[0] == '_' ) {
                if( auto ret = find_tile_with_season( id + variant ) ) {
                    return ret; // with variant
                }
            } else if( auto ret = find_tile_with_season( id + "_var_" + variant ) ) {
                return ret; // with variant
            }
        } else {
            std::string_view variant_chunk = variant;
            while( !variant_chunk.empty() ) {
                if( auto ret = find_tile_with_season( id + "_" + std::string( variant_chunk ) ) ) {
                    return ret; // with variant, but vehicle parts have weird variant suffixes
                }
                const size_t next_start = variant_chunk.rfind( '_' );
                if( next_start != std::string::npos ) {
                    variant_chunk = variant_chunk.substr( 0, next_start );
                } else {
                    variant_chunk = variant_chunk.substr( 0, 0 );
                }
            }
        }
    }

    // We have an ID --> just return its tile information
    // Despite name, finds all sorts of tiles(items, monsters, what the hell ever), not just seasonal (e.g. terrain)
    if( auto ret = find_tile_with_season( id ) ) {
        return ret; // no variant
    }

    // Oops we found nothing for it --> looks_like or bust.
    switch( category ) {
        case TILE_CATEGORY::FURNITURE:
            return find_tile_looks_like_by_string_id<furn_t>( id, category,
                    looks_like_jumps_limit );
        case TILE_CATEGORY::TERRAIN:
            return find_tile_looks_like_by_string_id<ter_t>( id, category, looks_like_jumps_limit );
        case TILE_CATEGORY::FIELD:
            return find_tile_looks_like_by_string_id<field_type>( id, category,
                    looks_like_jumps_limit );
        case TILE_CATEGORY::MONSTER:
            return find_tile_looks_like_by_string_id<mtype>( id, category, looks_like_jumps_limit );
        case TILE_CATEGORY::OVERMAP_VISION_LEVEL: {
            size_t id_end = id.find( '$' );
            om_vision_level level = io::string_to_enum<om_vision_level>( id.substr( id_end + 1 ) );
            oter_vision_id vision_id( id.substr( 0, id_end ) );
            // This shouldn't fail, but better safe than sorry
            const oter_vision::level *viewed = vision_id->viewed( level );
            if( viewed != nullptr && !viewed->looks_like.empty() ) {
                return find_tile_looks_like( viewed->looks_like, TILE_CATEGORY::OVERMAP_TERRAIN, variant,
                                             looks_like_jumps_limit - 1 );
            }
            return std::nullopt;
        }
        case TILE_CATEGORY::OVERMAP_TERRAIN: {
            std::optional<tile_lookup_res> ret;
            const oter_type_str_id type_tmp( id );
            if( !type_tmp.is_valid() ) {
                return ret;
            }

            int jump_limit = looks_like_jumps_limit;
            for( const std::string &looks_like : type_tmp.obj().looks_like ) {

                ret = find_tile_looks_like( looks_like, category, "", jump_limit - 1 );
                if( ret.has_value() ) {
                    return ret;
                }

                jump_limit--;
                if( jump_limit <= 0 ) {
                    return ret;
                }
            }

            return ret;
        }

        case TILE_CATEGORY::VEHICLE_PART: {
            const int lljl = looks_like_jumps_limit - 1;
            // vehicle parts start with vp_ for their tiles, but not their IDs
            const vpart_id vpid( id.substr( 3 ) );
            if( !vpid.is_valid() ) {
                return std::nullopt;
            }
            const std::string &looks_like = vpid->looks_like;
            if( looks_like.empty() ) {
                return std::nullopt;
            }
            if( auto ret = find_tile_looks_like( "vp_" + looks_like, category, variant, lljl ) ) {
                return ret;
            }
            if( auto ret = find_tile_looks_like( looks_like, category, variant, lljl ) ) {
                return ret;
            }
            if( auto ret = find_tile_looks_like( looks_like, TILE_CATEGORY::FURNITURE, variant, lljl ) ) {
                return ret;
            }
            return std::nullopt;
        }

        case TILE_CATEGORY::ITEM: {
            if( !item::type_is_defined( itype_id( id ) ) ) {
                if( string_starts_with( id, "corpse_" ) ) {
                    return find_tile_looks_like(
                               "corpse", category, "", looks_like_jumps_limit - 1
                           );
                }
                return std::nullopt;
            }
            const itype *new_it = item::find_type( itype_id( id ) );
            return find_tile_looks_like( new_it->looks_like.str(), category, "",
                                         looks_like_jumps_limit - 1 );
        }

        default:
            return std::nullopt;
    }
}

bool cata_tiles::find_overlay_looks_like( const bool male, const std::string &overlay,
        const std::string &variant, std::string &draw_id )
{
    bool exists = false;

    std::string looks_like;
    std::string over_type;

    if( string_starts_with( overlay, "worn_" ) ) {
        looks_like = overlay.substr( 5 );
        over_type = "worn_";
    } else if( string_starts_with( overlay, "wielded_" ) ) {
        looks_like = overlay.substr( 8 );
        over_type = "wielded_";
    } else {
        looks_like = overlay;
    }

    // Try to draw variants, then fall back to drawing the base
    // We can potentially do this twice for a variant of an active mutation
    for( int i = 0; i < 2; ++i ) {
        draw_id.clear();
        str_append( draw_id,
                    ( male ? "overlay_male_" : "overlay_female_" ), over_type, looks_like, "_var_",
                    variant );
        if( tileset_ptr->find_tile_type( draw_id ) ) {
            return true;
        }
        draw_id.clear();
        str_append( draw_id, "overlay_", over_type, looks_like, "_var_", variant );
        if( tileset_ptr->find_tile_type( draw_id ) ) {
            return true;
        }
        if( string_starts_with( looks_like, "mutation_active_" ) ) {
            looks_like = "mutation_" + looks_like.substr( 16 );
            continue;
        }
        break;
    }
    for( int cnt = 0; cnt < 10 && !looks_like.empty(); cnt++ ) {
        draw_id.clear();
        str_append( draw_id,
                    ( male ? "overlay_male_" : "overlay_female_" ), over_type, looks_like );
        if( tileset_ptr->find_tile_type( draw_id ) ) {
            exists = true;
            break;
        }
        draw_id.clear();
        str_append( draw_id, "overlay_", over_type, looks_like );
        if( tileset_ptr->find_tile_type( draw_id ) ) {
            exists = true;
            break;
        }
        if( string_starts_with( looks_like, "mutation_active_" ) ) {
            looks_like = "mutation_" + looks_like.substr( 16 );
            continue;
        }
        if( !item::type_is_defined( itype_id( looks_like ) ) ) {
            break;
        }
        const itype *new_it = item::find_type( itype_id( looks_like ) );
        looks_like = new_it->looks_like.str();
    }
    return exists;
}

void cata_tiles::set_disable_occlusion( const bool val )
{
    disable_occlusion = val;
}

unsigned int cata_tiles::get_variant_seed( const tile_type &display_tile, TILE_CATEGORY category,
        const tripoint_bub_ms &pos, const std::string &found_id )
{
    map &here = get_map();

    // seed the PRNG to get a reproducible random int
    // TODO: faster solution here
    unsigned int seed = 0;
    creature_tracker &creatures = get_creature_tracker();
    // TODO: determine ways other than category to differentiate more types of sprites
    switch( category ) {
        case TILE_CATEGORY::TERRAIN:
        case TILE_CATEGORY::FIELD:
        case TILE_CATEGORY::LIGHTING:
            // stationary map tiles, seed based on map coordinates
            seed = simple_point_hash( here.get_abs( pos ).raw().xy() );
            break;
        case TILE_CATEGORY::VEHICLE_PART:
            // vehicle parts, seed based on coordinates within the vehicle
            // TODO: also use some vehicle id, for less predictability
        {
            // new scope for variable declarations
            const auto vp_override = vpart_override.find( tripoint_bub_ms( pos ) );
            const bool vp_overridden = vp_override != vpart_override.end();
            if( vp_overridden ) {
                const vpart_id &vp_id = std::get<0>( vp_override->second );
                if( vp_id ) {
                    const point_rel_ms &mount = std::get<4>( vp_override->second );
                    seed = simple_point_hash( mount.raw() );
                }
            } else {
                const optional_vpart_position vp = here.veh_at( pos );
                if( vp ) {
                    seed = simple_point_hash( vp->mount_pos().raw() );
                }
            }
        }
        break;
        case TILE_CATEGORY::FURNITURE: {
            // If the furniture is not movable, we'll allow seeding by the position
            // since we won't get the behavior that occurs where the tile constantly
            // changes when the player grabs the furniture and drags it, causing the
            // seed to change.
            const furn_str_id fid( found_id );
            if( fid.is_valid() ) {
                const furn_t &f = fid.obj();
                if( !f.is_movable() ) {
                    seed = simple_point_hash( here.get_abs( pos ).raw().xy() );
                }
            }
        }
        break;
        case TILE_CATEGORY::OVERMAP_WEATHER:
        case TILE_CATEGORY::OVERMAP_TERRAIN:
        case TILE_CATEGORY::OVERMAP_VISION_LEVEL:
        case TILE_CATEGORY::MAP_EXTRA:
            seed = simple_point_hash( pos.raw().xy() );
            break;
        case TILE_CATEGORY::NONE:
            // graffiti
            if( found_id == "graffiti" ) {
                seed = std::hash<std::string> {}( here.graffiti_at( pos ) );
            } else if( string_starts_with( found_id, "graffiti" ) ) {
                seed = simple_point_hash( here.get_abs( pos ).raw().xy() );
            }
            break;
        case TILE_CATEGORY::ITEM:
        case TILE_CATEGORY::TRAP:
        case TILE_CATEGORY::BULLET:
        case TILE_CATEGORY::HIT_ENTITY:
            // TODO: come up with ways to make random sprites consistent for these types
            break;
        case TILE_CATEGORY::PORTRAIT:
        case TILE_CATEGORY::WEATHER:
            seed = rng_bits(); // Doesn't need to be deterministic
            break;
        case TILE_CATEGORY::MONSTER:
            // FIXME: add persistent id to Creature type, instead of using monster pointer address
            if( monster_override.find( tripoint_bub_ms( pos ) ) == monster_override.end() ) {
                seed = reinterpret_cast<uintptr_t>( creatures.creature_at<monster>( pos ) );
            }
            break;
        default:
            // player
            if( string_starts_with( found_id, "player_" ) ) {
                seed = std::hash<std::string> {}( get_player_character().name );
                break;
            }
            // NPC
            if( string_starts_with( found_id, "npc_" ) ) {
                if( npc *const guy = creatures.creature_at<npc>( pos ) ) {
                    seed = guy->getID().get_value();
                    break;
                }
            }
    }

    unsigned int loc_rand = 0;
    static const auto rot32 = []( const unsigned int x, const int k ) {
        return ( x << k ) | ( x >> ( 32 - k ) );
    };
    // use a fair mix function to turn the "random" seed into a random int
    // taken from public domain code at http://burtleburtle.net/bob/c/lookup3.c 2015/12/11
    unsigned int a = seed;
    unsigned int b = -seed;
    unsigned int c = seed * seed;
    c ^= b;
    c -= rot32( b, 14 );
    a ^= c;
    a -= rot32( c, 11 );
    b ^= a;
    b -= rot32( a, 25 );
    c ^= b;
    c -= rot32( b, 16 );
    a ^= c;
    a -= rot32( c, 4 );
    b ^= a;
    b -= rot32( a, 14 );
    c ^= b;
    c -= rot32( b, 24 );
    loc_rand = c;

    // idle tile animations:
    if( display_tile.animated ) {
        has_animated_tiles_ = true;
        // idle animations run during the user's turn, and the animation speed
        // needs to be defined by the tileset to look good, so we use system clock:
        std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>( now );
        std::chrono::milliseconds value = now_ms.time_since_epoch();
        // aiming roughly at the standard 60 frames per second:
        int animation_frame = value.count() / 17;
        // offset by log_rand so that everything does not blink at the same time:
        animation_frame += loc_rand;
        int frames_in_loop = display_tile.fg.get_weight();
        if( frames_in_loop == 1 ) {
            frames_in_loop = display_tile.bg.get_weight();
        }
        // loc_rand is actually the weighed index of the selected tile, and
        // for animations the "weight" is the number of frames to show the tile for:
        loc_rand = animation_frame % frames_in_loop;

    }

    return loc_rand;
}

std::optional<texture_draw_data> cata_tiles::get_texture_draw_data( const std::string &id,
        TILE_CATEGORY category, const tripoint_bub_ms &p )
{
    std::optional<tile_lookup_res> lookup_res = find_tile_looks_like( id, category, "" );

    if( !lookup_res ) {
        return std::nullopt;
    }

    const tile_type &ttype = lookup_res->tile();
    unsigned int seed = get_variant_seed( ttype, category, p, lookup_res->id() );
    const std::vector<int> *indices = ttype.fg.pick( seed );
    if( !indices ) {
        return std::nullopt;
    }
    const texture *tile = tileset_ptr->get_tile( indices->front() );
    if( !tile ) {
        return std::nullopt;
    }

    std::shared_ptr<SDL_Texture> texture_ptr = tile->get_texture_ptr();
    SDL_Rect rect = tile->get_srcrect();

    int buf_w = 0;
    int buf_h = 0;
    SDL_PropertiesID props = SDL_GetTextureProperties( texture_ptr.get() );
    if( props ) {
        buf_w = static_cast<int>( SDL_GetNumberProperty( props, SDL_PROP_TEXTURE_WIDTH_NUMBER, 0 ) );
        buf_h = static_cast<int>( SDL_GetNumberProperty( props, SDL_PROP_TEXTURE_HEIGHT_NUMBER, 0 ) );
    }

    std::pair<float, float> uv0{ rect.x / static_cast<float>( buf_w ), rect.y / static_cast<float>( buf_h ) };
    std::pair<float, float> uv1{ ( rect.x + rect.w ) / static_cast<float>( buf_w ), ( rect.y + rect.h ) / static_cast<float>( buf_h ) };

    return texture_draw_data{ texture_ptr.get(), rect, uv0, uv1 };
}

std::unordered_set<std::string> cata_tiles::get_all_portrait_tile_ids( bool male ) const
{
    return tileset_ptr->get_all_portrait_tile_ids( male );
}

bool cata_tiles::draw_from_id_string_internal( const std::string &id, TILE_CATEGORY category,
        const std::string &subcategory, const tripoint_bub_ms &pos,
        int subtile, int rota, lit_level ll, int retract,
        bool apply_night_vision_goggles, int &height_3d,
        int intensity_level, const std::string &variant,
        const point &offset )
{
    restore_on_out_of_scope<bool> restore_decided( m_anchor_decided );
    restore_on_out_of_scope<std::optional<smooth_lighting::light_anchor>> restore_anchor(
                m_shown_anchor );
    if( !m_anchor_decided ) {
        m_anchor_decided = true;
        // filtered lighting needs it, and the test seam records it
        const bool filtered = smooth_lighting_active && !lit_per_tile;
        m_shown_anchor = filtered || test_draw_light_log != nullptr ? default_light_anchor( category, id ) :
                         std::nullopt;
    }
    bool nv_color_active = apply_night_vision_goggles && get_option<bool>( "NV_GREEN_TOGGLE" );
    // If the ID string does not produce a drawable tile
    // it will revert to the "unknown" tile.
    // The "unknown" tile is one that is highly visible so you kinda can't miss it :D

    const tile_type *tt = nullptr;
    std::optional<tile_lookup_res> res;

    // translate from player-relative to screen relative tile position
    const point screen_pos = player_to_screen( pos.xy() );

    if( retract < 0 && ( prevent_occlusion_transp || prevent_occlusion_retract ) ) {
        if( prevent_occlusion == 0 || disable_occlusion ) {
            retract = 0;
        } else if( prevent_occlusion == 1 ) {
            retract = 100;
        } else {
            const float distance = is_isometric() ? o.distance( pos.raw().xy() ) :
                                   point( static_cast<int>( o.x + ( screentile_width / 2.0f ) ),
                                          static_cast<int>( o.y - 1 + ( screentile_height / 2.0f ) ) ).distance( pos.raw().xy() );
            const float d_min = prevent_occlusion_min_dist > 0.0 ? prevent_occlusion_min_dist :
                                tileset_ptr->get_prevent_occlusion_min_dist();
            const float d_max = prevent_occlusion_max_dist > 0.0 ? prevent_occlusion_max_dist :
                                tileset_ptr->get_prevent_occlusion_max_dist();

            const float d_range = d_max - d_min;
            const float d_slope = d_range <= 0.0f ? 100.0 : 1.0 / d_range;

            retract = static_cast<int>( 100.0 * ( 1.0 - std::clamp( ( distance - d_min ) * d_slope, 0.0f,
                                                  1.0f ) ) );
        }

        // Adding to the id like this breaks the fragile string handling that vision level uses for looks_like.
        if( prevent_occlusion_transp && retract > 0 && category != TILE_CATEGORY::OVERMAP_VISION_LEVEL ) {
            res = find_tile_looks_like( id + "_transparent", category, variant );
            if( res ) {
                tt = &res -> tile();
            }
        }
    }

    // check if there is an available intensity tile and if there is use that instead of the basic tile
    // this is only relevant for fields
    if( intensity_level > 0 ) {
        res = find_tile_looks_like( id + "_int" + std::to_string( intensity_level ), category, variant );
        if( res ) {
            tt = &res -> tile();
        }
    }
    // if a tile with intensity hasn't already been found then fall back to a base tile
    if( !res ) {
        res = find_tile_looks_like( id, category, variant );
        if( res ) {
            tt = &res -> tile();
        }
    }

    map &here = get_map();
    const std::string &found_id = res ? res->id() : id;

    if( !tt ) {
        // Use fog overlay as fallback for transparent terrain
        if( category == TILE_CATEGORY::TERRAIN && !here.dont_draw_lower_floor( tripoint_bub_ms( pos ) ) ) {
            draw_zlevel_overlay( tripoint_bub_ms( pos ), ll, height_3d );

            // t_open_air is plentiful at high z-levels
            // Skipping the rest of the fallback code will significantly improve performance
            if( id == "t_open_air" ) {
                return true;
            }
        }

        bool is_linear = false;
        uint32_t sym = UNKNOWN_UNICODE;
        nc_color col = c_white;
        if( category == TILE_CATEGORY::FURNITURE ) {
            const furn_str_id fid( found_id );
            if( fid.is_valid() ) {
                const furn_t &f = fid.obj();
                sym = f.symbol();
                col = f.color();
            }
        } else if( category == TILE_CATEGORY::TERRAIN ) {
            const ter_str_id tid( found_id );
            if( tid.is_valid() ) {
                const ter_t &t = tid.obj();
                sym = t.symbol();
                col = t.color();
            }
        } else if( category == TILE_CATEGORY::MONSTER ) {
            const mtype_id mid( found_id );
            if( mid.is_valid() ) {
                const mtype &mt = mid.obj();
                sym = UTF8_getch( mt.sym );
                col = mt.color;
            }
        } else if( category == TILE_CATEGORY::VEHICLE_PART ) {
            const vpart_id vpid( string_starts_with( found_id, "vp_" ) ? found_id.substr( 3 ) : found_id );
            if( vpid.is_valid() ) {
                const vpart_info &vpi = *vpid;
                if( vpi.variants.count( variant ) ) {
                    const vpart_variant &vv = vpi.variants.at( variant );
                    if( subtile == open_ ) {
                        sym = '\'';
                    } else {
                        sym = vv.get_symbol_curses( 90_degrees * rota, subtile == broken );
                    }
                    col = vpi.color;
                    subtile = -1;
                    rota = 0;
                } else if( ll != lit_level::MEMORIZED ) {
                    debugmsg( "invalid variant '%s' on vpart_id '%s'", variant, vpid.str() );
                }
            } else if( ll != lit_level::MEMORIZED ) {
                debugmsg( "invalid vpart_id '%s'", vpid.str() );
            }
        } else if( category == TILE_CATEGORY::FIELD ) {
            const field_type_id fid = field_type_id( found_id );
            sym = fid->get_intensity_level().symbol;
            col = fid->get_intensity_level().color;
        } else if( category == TILE_CATEGORY::TRAP ) {
            const trap_str_id tmp( found_id );
            if( tmp.is_valid() ) {
                const trap &t = tmp.obj();
                sym = t.sym;
                col = t.color;
            }
        } else if( category == TILE_CATEGORY::ITEM ) {
            item tmp;
            if( string_starts_with( found_id, "corpse_" ) ) {
                tmp = item( itype_corpse, calendar::turn_zero );
            } else {
                tmp = item( itype_id( found_id ), calendar::turn_zero );
            }
            if( !variant.empty() ) {
                tmp.set_itype_variant( variant );
            } else {
                tmp.clear_itype_variant();
            }
            sym = static_cast<uint8_t>( tmp.symbol().empty() ? ' ' : tmp.symbol().front() );
            col = tmp.color();
        } else if( category == TILE_CATEGORY::OVERMAP_WEATHER ) {
            const weather_type_id weather_def( id );
            if( weather_def.is_valid() ) {
                sym = weather_def->symbol;
                col = weather_def->map_color;
            }
        } else if( category == TILE_CATEGORY::OVERMAP_VISION_LEVEL ) {
            size_t id_end = id.find( '$' );
            om_vision_level level = io::string_to_enum<om_vision_level>( id.substr( id_end + 1 ) );
            oter_vision_id vision_id( id.substr( 0, id_end ) );
            // if we have gotten this far, this call can't fail, because the id never would have
            // been generated to get it. Nonetheless, better safe than sorry
            if( const oter_vision::level *viewed = vision_id->viewed( level ) ) {
                sym = viewed->symbol;
                col = viewed->color;
            }
        } else if( category == TILE_CATEGORY::OVERMAP_TERRAIN ) {
            const oter_type_str_id tmp( id );
            if( tmp.is_valid() ) {
                is_linear = tmp->is_linear();
                if( !is_linear ) {
                    // if rota is for a omt with connections, it can be outside the bounds of
                    // om_direction::type. We can't do anything about that now, so just stay inbounds
                    rota %= om_direction::size;
                    sym = tmp->get_rotated( static_cast<om_direction::type>( rota ) )->get_uint32_symbol();
                } else {
                    sym = tmp->get_uint32_symbol();
                }
                col = tmp->get_color();
            }
        } else if( category == TILE_CATEGORY::OVERMAP_NOTE ) {
            sym = static_cast<uint8_t>( id[5] );
            col = color_from_string( id.substr( 7, id.length() - 1 ) );
        }
        // Special cases for walls
        switch( sym ) {
            case LINE_XOXO:
            case LINE_XOXO_UNICODE:
                sym = LINE_XOXO_C;
                break;
            case LINE_OXOX:
            case LINE_OXOX_UNICODE:
                sym = LINE_OXOX_C;
                break;
            case LINE_XXOO:
            case LINE_XXOO_UNICODE:
                sym = LINE_XXOO_C;
                break;
            case LINE_OXXO:
            case LINE_OXXO_UNICODE:
                sym = LINE_OXXO_C;
                break;
            case LINE_OOXX:
            case LINE_OOXX_UNICODE:
                sym = LINE_OOXX_C;
                break;
            case LINE_XOOX:
            case LINE_XOOX_UNICODE:
                sym = LINE_XOOX_C;
                break;
            case LINE_XXXO:
            case LINE_XXXO_UNICODE:
                sym = LINE_XXXO_C;
                break;
            case LINE_XXOX:
            case LINE_XXOX_UNICODE:
                sym = LINE_XXOX_C;
                break;
            case LINE_XOXX:
            case LINE_XOXX_UNICODE:
                sym = LINE_XOXX_C;
                break;
            case LINE_OXXX:
            case LINE_OXXX_UNICODE:
                sym = LINE_OXXX_C;
                break;
            case LINE_XXXX:
            case LINE_XXXX_UNICODE:
                sym = LINE_XXXX_C;
                break;
            default:
                // sym goes unchanged
                break;
        }

        if( sym != 0 && sym < 256 ) {
            // see cursesport.cpp, function wattron
            const int pairNumber = col.to_color_pair_index();
            const cata_cursesport::pairs &colorpair = cata_cursesport::colorpairs[pairNumber];
            // What about isBlink?
            const bool isBold = col.is_bold();
            const int FG = colorpair.FG + ( isBold ? 8 : 0 );
            std::string generic_id = get_ascii_tile_id( sym, FG, -1 );

            // do not rotate fallback tiles for non line drawings (roads and such)
            if( !is_linear ) {
                rota = 0;
            }
            if( tileset_ptr->find_tile_type( generic_id ) ) {
                return draw_from_id_string_internal( generic_id, pos, subtile, rota,
                                                     ll, retract, nv_color_active, height_3d );
            }
            // Try again without color this time (using default color).
            generic_id = get_ascii_tile_id( sym, -1, -1 );
            if( tileset_ptr->find_tile_type( generic_id ) ) {
                return draw_from_id_string_internal( generic_id, pos, subtile, rota,
                                                     ll, retract, nv_color_active, height_3d );
            }
        }
    }

    // if id is not found, try to find a tile for the category+subcategory combination
    const std::string &category_id = TILE_CATEGORY_IDS[static_cast<size_t>( category )];
    if( !tt ) {
        if( !category_id.empty() && !subcategory.empty() ) {
            tt = tileset_ptr->find_tile_type( "unknown_" + category_id + "_" + subcategory );
        }
    }

    // if at this point we have no tile, try just the category
    if( !tt ) {
        if( !category_id.empty() ) {
            tt = tileset_ptr->find_tile_type( "unknown_" + category_id );
        }
    }

    // if we still have no tile, we're out of luck, fall back to unknown
    if( !tt ) {
        tt = tileset_ptr->find_tile_type( "unknown" );
    }

    //  this really shouldn't happen, but the tileset creator might have forgotten to define
    // an unknown tile
    if( !tt ) {
        return false;
    }

    const tile_type &display_tile = *tt;
    // check to see if the display_tile is multitile, and if so if it has the key related to
    // subtile
    if( subtile != -1 && display_tile.multitile ) {
        const auto &display_subtiles = display_tile.available_subtiles;
        const auto end = std::end( display_subtiles );
        if( std::find( begin( display_subtiles ), end, multitile_keys[subtile] ) != end ) {
            // append subtile name to tile and re-find display_tile
            return draw_from_id_string_internal(
                       found_id + "_" + multitile_keys[subtile], category, subcategory, pos, -1, rota, ll,
                       retract, nv_color_active, height_3d, 0, "", point() );
        }
    }

    // make sure we aren't going to rotate the tile if it shouldn't be rotated
    if( !display_tile.rotates && !( category == TILE_CATEGORY::NONE )
        && !( category == TILE_CATEGORY::MONSTER ) ) {
        rota = 0;
    }

    unsigned int loc_rand = 0;
    // only bother mixing up a hash/random value if the tile has some sprites to randomly pick
    // between
    if( display_tile.fg.size() > 1 || display_tile.bg.size() > 1 ) {
        loc_rand = get_variant_seed( display_tile, category, pos, found_id );
    }

    if( ! prevent_occlusion_retract ) {
        retract = 0;
    }

    //draw it!
    const tile_render_params rp{ ll, nv_color_active, pos, m_draw_light, m_shown_anchor };
    // test seam: draw_sprite_at logs under this id
    test_draw_id = test_draw_light_log ? &id : nullptr;
    draw_tile_at( display_tile, screen_pos, loc_rand, rota, rp,
                  retract, height_3d, offset );

    return true;
}

bool cata_tiles::draw_sprite_at(
    const tile_type &tile, const weighted_int_list<std::vector<int>> &svlist,
    const point &p, unsigned int loc_rand, bool rota_fg, int rota,
    const tile_render_params &rp, int retract, int &height_3d, const point &offset )
{
    const std::vector<int> *picked = svlist.pick( loc_rand );
    if( !picked ) {
        return true;
    }
    const std::vector<int> &spritelist = *picked;
    if( spritelist.empty() ) {
        return true;
    }

    int ret = 0;
    // blit foreground based on rotation
    bool rotate_sprite = false;
    int sprite_num = 0;
    if( !rota_fg && spritelist.size() == 1 ) {
        // don't rotate, a background tile without manual rotations
        rotate_sprite = false;
        sprite_num = 0;
    } else if( spritelist.size() == 1 ) {
        // just one tile, apply SDL sprite rotation if not in isometric mode
        rotate_sprite = true;
        sprite_num = 0;
    } else {
        // multiple rotated tiles defined, don't apply sprite rotation after picking one
        rotate_sprite = false;
        // two tiles, tile 0 is N/S, tile 1 is E/W
        // four tiles, 0=N, 1=E, 2=S, 3=W
        // extending this to more than 4 rotated tiles will require changing rota to degrees
        sprite_num = rota % spritelist.size();
    }

    const int sprite_index = spritelist[sprite_num];
    const texture *sprite_tex = tileset_ptr->get_tile( sprite_index );

    const cata_shader::variant_kind variant =
        compute_variant_kind( rp.ll, rp.use_night_vision_tiles );
    bool shader_bound = false;
    // Try the GPU shader variant first. On success the main atlas drives
    // the render and the variant transform happens per-pixel in the
    // fragment shader. On unsupported variant (untinted NORMAL, custom MEMORY
    // preset, clean session-disable) try_begin reports use_atlas; abort_frame
    // means undefined shader state -- latch recovery and throw.
    const bool scene_lit = smooth_lighting::lit_path_for( smooth_lighting_active,
                           rp.light == draw_light::scene, lit_extent.covers( rp.pos ) );
    // sprites that keep their lit_level's look draw classic while lighting is on
    const bool shown_unlit = smooth_lighting_active && !scene_lit;
    if( test_draw_light_log && test_draw_id ) {
        test_draw_light_log->push_back( { *test_draw_id, rp.light,
                                          smooth_lighting::chosen_light_anchor( tile.light_anchor, rp.anchor ) } );
    }
    on_out_of_scope end_unlit( [shown_unlit]() {
        if( shown_unlit ) {
            if( cata_shader::variant_pass *vp = get_shared_variant_pass() ) {
                vp->set_lit_suspended( false );
            }
        }
    } );
    if( cata_shader::variant_pass *vp = get_shared_variant_pass() ) {
        vp->set_lit_suspended( shown_unlit );
        const cata_shader::variant_pass::begin_result br = vp->try_begin( variant, m_zlev_tint_bound );
        if( br == cata_shader::variant_pass::begin_result::abort_frame ) {
            display_buffer_scope_signal_recovery_required();
            throw std::runtime_error(
                "cata_tiles::draw_sprite_at: variant_pass left renderer in undefined shader-state bind" );
        }
        shader_bound = ( br == cata_shader::variant_pass::begin_result::bound );
    }

    //use night vision colors when in use
    //then use low light tile if available
    if( !shader_bound ) {
        if( rp.ll == lit_level::MEMORIZED ) {
            if( const texture *ptr = tileset_ptr->get_memory_tile( sprite_index ) ) {
                sprite_tex = ptr;
            }
        } else if( rp.use_night_vision_tiles ) {
            if( rp.ll != lit_level::LOW ) {
                if( const texture *ptr = tileset_ptr->get_overexposed_tile( sprite_index ) ) {
                    sprite_tex = ptr;
                }
            } else {
                if( const texture *ptr = tileset_ptr->get_night_tile( sprite_index ) ) {
                    sprite_tex = ptr;
                }
            }
        } else if( rp.ll == lit_level::LOW ) {
            if( const texture *ptr = tileset_ptr->get_shadow_tile( sprite_index ) ) {
                sprite_tex = ptr;
            }
        }
    }

    int width = 0;
    int height = 0;
    std::tie( width, height ) = sprite_tex->dimension();

    const point &tile_offset = retract <= 0
                               ? tile.offset
                               : ( retract >= 100
                                   ? tile.offset_retracted
                                   : tile.offset
                                   + ( ( tile.offset_retracted - tile.offset ) * retract ) / 100
                                 );
    SDL_Rect destination;
    // Using divide_round_down because the offset might be negative.
    destination.x = p.x + divide_round_down( ( tile_offset.x + offset.x ) * tile_width,
                    tileset_ptr->get_tile_width() );
    destination.y = p.y + divide_round_down( ( tile_offset.y + offset.y - height_3d ) * tile_width,
                    tileset_ptr->get_tile_width() );
    destination.w = width * tile_width * tile.pixelscale / tileset_ptr->get_tile_width();
    destination.h = height * tile_height * tile.pixelscale / tileset_ptr->get_tile_height();

    const bool iso = is_isometric();

    // --- Tint bounds tracking (ortho only) ---
    // Accumulate the screen-space extent of opaque pixels for this tile so the
    // tint overlay knows the actual sprite footprint. We use the pre-computed
    // opaque_rect (tightest non-transparent bounding box, computed at tileset
    // load) rather than the full destination rect to avoid tinting transparent
    // padding around sprites. When the sprite is flipped, mirror the opaque
    // rect to match.
    if( m_cur_bounds ) {
        SDL_Rect opq = sprite_tex->get_opaque_rect();
        if( opq.w > 0 && opq.h > 0 ) {
            if( rotate_sprite ) {
                // rota == -1 is horizontal flip only.
                // rota % 4 == 2 is 180 degrees, implemented as H+V flip.
                if( rota == -1 || ( !iso && rota % 4 == 2 ) ) {
                    opq.x = width - opq.x - opq.w;
                }
                if( !iso && rota % 4 == 2 ) {
                    opq.y = height - opq.y - opq.h;
                }
            }
            // Scale from source pixel coords to destination screen coords.
            m_cur_bounds->expand(
                destination.x + opq.x * destination.w / width,
                destination.y + opq.y * destination.h / height,
                opq.w * destination.w / width,
                opq.h * destination.h / height );
        }
    }

    // --- Pre-compute rotation for tint recording ---
    // We need the final angle/flip values both for the actual render call below
    // and for recording into tint_sprites (which replays the sprite as a white
    // silhouette during the tint overlay pass). Compute them once here.
    double render_angle = 0;
    smooth_lighting::quarter_turn render_turn = smooth_lighting::quarter_turn::none;
    CataFlipMode render_flip = SDL_FLIP_NONE;
    if( rotate_sprite ) {
        if( rota == -1 ) {
            render_flip = SDL_FLIP_HORIZONTAL;
        } else if( !iso ) {
            switch( rota % 4 ) {
                case 1:
                    render_angle = 90;
                    render_turn = smooth_lighting::quarter_turn::clockwise;
                    break;
                case 2:
                    render_flip = static_cast<CataFlipMode>( SDL_FLIP_HORIZONTAL | SDL_FLIP_VERTICAL );
                    break;
                case 3:
                    render_angle = -90;
                    render_turn = smooth_lighting::quarter_turn::counterclockwise;
                    break;
                default:
                    break;
            }
        }
    }

    // Record this sprite for silhouette mask replay. Must happen before the
    // actual render because the render path may modify destination (d3d offset
    // workaround). Only active for ortho tiles that need tinting.
    if( m_cur_tint_sprites ) {
        m_cur_tint_sprites->push_back( { sprite_index,
            { destination.x, destination.y, destination.w, destination.h },
            render_angle, static_cast<int>( render_flip ) } );
    }

    // only a bound sprite shader decodes the tint from the vertex color; with
    // no shader SDL would multiply the sprite by it
    const cata_shader::variant_pass *const lit_vp = get_shared_variant_pass();
    const bool lit_sprite = shader_bound && smooth_lighting_active && lit_vp &&
                            lit_vp->lit_takes( variant );
    // lit sprites carry the tint in the light map
    const bool apply_tint = m_cur_tint != nullptr && shader_bound && !lit_sprite &&
                            cata_shader::variant_takes_tint( variant );
    if( apply_tint ) {
        const tint_texture_mod mod = tint_texture_mod_for( *m_cur_tint );
        SetTextureColorMod( sprite_tex->get_texture_ptr(), mod.r, mod.g, mod.b );
        SetTextureAlphaMod( sprite_tex->get_texture_ptr(), mod.a );
    }

    if( lit_sprite ) {
        bool standing = false;
        if( !lit_per_tile ) {
            const std::optional<smooth_lighting::light_anchor> anchor =
                smooth_lighting::chosen_light_anchor( tile.light_anchor, rp.anchor );
            const SDL_Rect &opq = sprite_tex->get_opaque_rect();
            smooth_lighting::sprite_footprint footprint;
            footprint.size = point( width, height );
            footprint.opaque = half_open_rectangle<point>( point( opq.x, opq.y ),
                               point( opq.x + opq.w, opq.y + opq.h ) );
            footprint.flip_horizontal = ( render_flip & SDL_FLIP_HORIZONTAL ) != 0;
            footprint.flip_vertical = ( render_flip & SDL_FLIP_VERTICAL ) != 0;
            footprint.turn = render_turn;
            footprint.pixelscale = tile.pixelscale;
            footprint.top = tile_offset.y + offset.y - ( height_3d - lit_level_height_3d );
            const smooth_lighting::tile_geometry geometry{ tileset_ptr->get_tile_width(),
                    tileset_ptr->get_tile_height(), iso };
            standing = anchor ? *anchor == smooth_lighting::light_anchor::base :
                       smooth_lighting::sprite_stands( footprint, geometry );
        }
        render_lit_sprite( *sprite_tex, destination, render_turn, render_flip, rp.pos, p, standing );
    } else if( rotate_sprite ) {
        if( rota == -1 ) {
            // flip horizontally
            ret = sprite_tex->render_copy_ex(
                      renderer, &destination, 0, nullptr,
                      static_cast<CataFlipMode>( SDL_FLIP_HORIZONTAL ) );
        } else {
            switch( rota % 4 ) {
                default:
                case 0:
                    // unrotated (and 180, with just two sprites)
                    ret = sprite_tex->render_copy_ex( renderer, &destination, 0, nullptr,
                                                      SDL_FLIP_NONE );
                    break;
                case 1:
                    // 90 degrees (and 270, with just two sprites)
#if defined(_WIN32) && defined(CROSS_LINUX)
                    // For an unknown reason, additional offset is required in direct3d mode
                    // for cross-compilation from Linux to Windows
                    if( direct3d_mode ) {
                        destination.y -= 1;
                    }
#endif
                    if( !iso ) {
                        // never rotate isometric tiles
                        ret = sprite_tex->render_copy_ex( renderer, &destination, 90, nullptr,
                                                          SDL_FLIP_NONE );
                    } else {
                        ret = sprite_tex->render_copy_ex( renderer, &destination, 0, nullptr,
                                                          SDL_FLIP_NONE );
                    }
                    break;
                case 2:
                    // 180 degrees, implemented with flips instead of rotation
                    if( !iso ) {
                        // never flip isometric tiles vertically
                        ret = sprite_tex->render_copy_ex(
                                  renderer, &destination, 0, nullptr,
                                  static_cast<CataFlipMode>( SDL_FLIP_HORIZONTAL | SDL_FLIP_VERTICAL ) );
                    } else {
                        ret = sprite_tex->render_copy_ex( renderer, &destination, 0, nullptr,
                                                          SDL_FLIP_NONE );
                    }
                    break;
                case 3:
                    // 270 degrees
#if defined(_WIN32) && defined(CROSS_LINUX)
                    // For an unknown reason, additional offset is required in direct3d mode
                    // for cross-compilation from Linux to Windows
                    if( direct3d_mode ) {
                        destination.x -= 1;
                    }
#endif
                    if( !iso ) {
                        // never rotate isometric tiles
                        ret = sprite_tex->render_copy_ex( renderer, &destination, -90, nullptr,
                                                          SDL_FLIP_NONE );
                    } else {
                        ret = sprite_tex->render_copy_ex( renderer, &destination, 0, nullptr,
                                                          SDL_FLIP_NONE );
                    }
                    break;
            }
        }
    } else {
        // don't rotate, same as case 0 above
        ret = sprite_tex->render_copy_ex( renderer, &destination, 0, nullptr, SDL_FLIP_NONE );
    }

    printErrorIf( ret != 0, "SDL_RenderCopyEx() failed" );
    if( apply_tint ) {
        // every sprite on this atlas texture shares the mod; restore the identity
        const tint_texture_mod none = tint_texture_mod_none();
        SetTextureColorMod( sprite_tex->get_texture_ptr(), none.r, none.g, none.b );
        SetTextureAlphaMod( sprite_tex->get_texture_ptr(), none.a );
    }
    // this reference passes all the way back up the call chain back to
    // cata_tiles::draw() here.draw_points_cache[z][row][col].com.height_3d
    // where we are accumulating the height of every sprite stacked up in a tile
    height_3d += tile.height_3d;
    return true;
}

bool cata_tiles::draw_tile_at(
    const tile_type &tile, const point &p, unsigned int loc_rand, int rota,
    const tile_render_params &rp, int retract, int &height_3d,
    const point &offset )
{
    int fake_int = height_3d;
    draw_sprite_at( tile, tile.bg, p, loc_rand, /*fg:*/ false, rota, rp,
                    retract, fake_int, offset );
    draw_sprite_at( tile, tile.fg, p, loc_rand, /*fg:*/ true, rota, rp,
                    retract, height_3d, offset );
    return true;
}

bool cata_tiles::would_apply_vision_effects( const visibility_type visibility ) const
{
    return visibility != visibility_type::CLEAR;
}

bool cata_tiles::apply_vision_effects( const tripoint_bub_ms &pos,
                                       const visibility_type visibility,
                                       int &height_3d )
{
    if( !would_apply_vision_effects( visibility ) ) {
        return false;
    }
    std::string light_name;
    switch( visibility ) {
        case visibility_type::HIDDEN:
            light_name = "lighting_hidden";
            break;
        case visibility_type::LIT:
            light_name = "lighting_lowlight_light";
            break;
        case visibility_type::BOOMER:
            light_name = "lighting_boomered_light";
            break;
        case visibility_type::BOOMER_DARK:
            light_name = "lighting_boomered_dark";
            break;
        case visibility_type::DARK:
            light_name = "lighting_lowlight_dark";
            break;
        case visibility_type::CLEAR:
            // should never happen
            break;
    }

    // lighting is never rotated, though, could possibly add in random rotation?
    restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
    m_draw_light = draw_light::fixed;
    draw_from_id_string( light_name, TILE_CATEGORY::LIGHTING, empty_string, pos, 0, 0,
                         lit_level::LIT, false, height_3d );

    return true;
}

const memorized_tile &cata_tiles::get_terrain_memory_at( const tripoint_abs_ms &p ) const
{
    const memorized_tile &mt = get_avatar().get_memorized_tile( p );
    if( !mt.get_ter_id().empty() ) {
        return mt;
    }
    return mm_submap::default_tile;
}

const memorized_tile &cata_tiles::get_furniture_memory_at( const tripoint_abs_ms &p ) const
{
    const memorized_tile &mt = get_avatar().get_memorized_tile( p );
    if( string_starts_with( mt.get_dec_id(), "f_" ) ) {
        return mt;
    }
    return mm_submap::default_tile;
}

const memorized_tile &cata_tiles::get_trap_memory_at( const tripoint_abs_ms &p ) const
{
    const memorized_tile &mt = get_avatar().get_memorized_tile( p );
    if( string_starts_with( mt.get_dec_id(), "tr_" ) ) {
        return mt;
    }
    return mm_submap::default_tile;
}

const memorized_tile &cata_tiles::get_vpart_memory_at( const tripoint_abs_ms &p ) const
{
    const memorized_tile &mt = get_avatar().get_memorized_tile( p );
    if( string_starts_with( mt.get_dec_id(), "vp_" ) ) {
        return mt;
    }
    return mm_submap::default_tile;
}

void cata_tiles::draw_square_below( const point_bub_ms &p, const nc_color &col,
                                    const int sizefactor )
{
    flush_sprite_shader_for_untextured_draw();
    const SDL_Color sdlcol = curses_color_to_SDL( col );
    SDL_Rect sdlrect;
    const point screen = player_to_screen( p );
    if( is_isometric() ) {
        // See comments in get_window_base_tile_counts for an explanation of tile width and height
        // tw / sizefactor * 3.0 / 4.0
        sdlrect.w = ( tile_width * 3 ) / ( sizefactor * 4 );
        if( tile_width % 2 != sdlrect.w % 2 ) {
            sdlrect.w++;
        }
        // (tw / 2.0) / sizefactor * 3.0 / 4.0
        sdlrect.h = ( tile_width * 3 ) / ( sizefactor * 8 );
        if( tile_width / 2 % 2 != sdlrect.h % 2 ) {
            sdlrect.h++;
        }
        // scrx + (tw - rectw) / 2.0
        sdlrect.x = screen.x + divide_round_down( tile_width - sdlrect.w, 2 );
        // scry + th - tw / 2.0 + (tw / 2.0 - recth) / 2.0
        // Adding th and subtracting tw/2 here to cancel out the shifting in player_to_screen.
        sdlrect.y = screen.y + tile_height + divide_round_down( -tile_width - sdlrect.h * 2, 4 );
    } else {
        sdlrect.w = tile_width / sizefactor;
        if( tile_width % 2 != sdlrect.w % 2 ) {
            sdlrect.w++;
        }
        sdlrect.h = tile_height / sizefactor;
        if( tile_height % 2 != sdlrect.h % 2 ) {
            sdlrect.h++;
        }
        sdlrect.x = screen.x + divide_round_down( tile_width - sdlrect.w, 2 );
        sdlrect.y = screen.y + divide_round_down( tile_height - sdlrect.h, 2 );
    }
    geometry->rect( renderer, sdlrect, sdlcol );
}

bool cata_tiles::draw_terrain( const tripoint_bub_ms &p, const lit_level ll, int &height_3d,
                               const std::array<bool, 5> &invisible, const bool memorize_only )
{
    map &here = get_map();
    const auto override = terrain_override.find( p );
    const bool overridden = override != terrain_override.end();
    bool neighborhood_overridden = overridden;
    if( !neighborhood_overridden ) {
        for( const point &dir : neighborhood ) {
            if( terrain_override.find( p + dir ) != terrain_override.end() ) {
                neighborhood_overridden = true;
                break;
            }
        }
    }
    // first memorize the actual terrain
    const ter_id &t = here.ter( p );
    const std::string &tname = t.id().str();
    // Legacy mode does not draw fog sprites
    if( fov_3d_z_range == 0 && tname == "t_open_air" ) {
        return false;
    }
    if( t && !invisible[0] ) {
        int subtile = 0;
        int rotation = 0;
        const std::bitset<NUM_TERCONN> &connect_group = t.obj().connect_to_groups;
        const std::bitset<NUM_TERCONN> &rotate_group = t.obj().rotate_to_groups;

        if( connect_group.any() ) {
            get_connect_values( p, subtile, rotation, connect_group, rotate_group, {} );
            // re-memorize previously seen terrain in case new connections have been seen
            here.memory_cache_ter_set_dirty( p, true );
        } else {
            get_terrain_orientation( p, rotation, subtile, {}, invisible, rotate_group );
            // do something to get other terrain orientation values
        }
        if( here.memory_cache_ter_is_dirty( p ) ) {
            get_avatar().memorize_terrain( here.get_abs( p ), tname, subtile, rotation );
        }
        // draw the actual terrain if there's no override
        if( !neighborhood_overridden ) {
            return memorize_only
                   ? false
                   : draw_from_id_string( tname, TILE_CATEGORY::TERRAIN, empty_string, p, subtile,
                                          rotation, ll, nv_goggles_activated, height_3d );
        }
    }
    if( invisible[0] ? overridden : neighborhood_overridden ) {
        // and then draw the override terrain
        const ter_id &t2 = overridden ? override->second : t;
        if( t2 ) {
            // both the current and neighboring overrides may change the appearance
            // of the tile, so always re-calculate it.
            int subtile = 0;
            int rotation = 0;
            const std::bitset<NUM_TERCONN> &connect_group = t2.obj().connect_to_groups;
            const std::bitset<NUM_TERCONN> &rotate_group = t2.obj().rotate_to_groups;

            if( connect_group.any() ) {
                get_connect_values( p, subtile, rotation, connect_group, rotate_group,
                                    terrain_override );
            } else {
                get_terrain_orientation( p, rotation, subtile, terrain_override, invisible,
                                         rotate_group );
            }
            const std::string &tname = t2.id().str();
            // tile overrides are never memorized
            // tile overrides are always shown with full visibility
            const lit_level lit = overridden ? lit_level::LIT : ll;
            const bool nv = overridden ? false : nv_goggles_activated;
            restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
            if( overridden ) {
                m_draw_light = draw_light::fixed;
            }
            return memorize_only
                   ? false
                   : draw_from_id_string( tname, TILE_CATEGORY::TERRAIN, empty_string, p, subtile,
                                          rotation, lit, nv, height_3d );
        }
    } else if( invisible[0] ) {
        // try drawing memory if invisible and not overridden
        const memorized_tile &mt = get_terrain_memory_at( here.get_abs( p ) );
        if( !mt.get_ter_id().empty() ) {
            return memorize_only
                   ? false
                   : draw_from_id_string(
                       mt.get_ter_id(), TILE_CATEGORY::TERRAIN, empty_string, p, mt.get_ter_subtile(),
                       mt.get_ter_rotation(), lit_level::MEMORIZED, nv_goggles_activated, height_3d );
        }
    }
    return false;
}

bool cata_tiles::draw_furniture( const tripoint_bub_ms &p, const lit_level ll, int &height_3d,
                                 const std::array<bool, 5> &invisible, const bool memorize_only )
{
    avatar &you = get_avatar();
    const auto override = furniture_override.find( p );
    const bool overridden = override != furniture_override.end();
    bool neighborhood_overridden = overridden;
    if( !neighborhood_overridden ) {
        for( const point &dir : neighborhood ) {
            if( furniture_override.find( p + dir ) != furniture_override.end() ) {
                neighborhood_overridden = true;
                break;
            }
        }
    }
    map &here = get_map();
    // first memorize the actual furniture
    const furn_id &f = here.furn( p );
    if( f && !invisible[0] ) {
        const std::array<int, 4> neighborhood = {
            static_cast<int>( here.furn( p + point::south ) ),
            static_cast<int>( here.furn( p + point::east ) ),
            static_cast<int>( here.furn( p + point::west ) ),
            static_cast<int>( here.furn( p + point::north ) )
        };
        int subtile = 0;
        int rotation = 0;
        const std::bitset<NUM_TERCONN> &connect_group = f.obj().connect_to_groups;
        const std::bitset<NUM_TERCONN> &rotate_group = f.obj().rotate_to_groups;

        if( connect_group.any() ) {
            get_furn_connect_values( p, subtile, rotation, connect_group, rotate_group, {} );
        } else {
            get_tile_values_with_ter( p, f.to_i(), neighborhood, subtile, rotation, rotate_group );
        }
        const std::string &fname = f.id().str();
        if( !( you.get_grab_type() == object_type::FURNITURE
               && p == you.pos_bub() + you.grab_point )
            && here.memory_cache_dec_is_dirty( p ) ) {
            you.memorize_decoration( here.get_abs( p ), fname, subtile, rotation );
        }
        // draw the actual furniture if there's no override
        if( !neighborhood_overridden ) {
            return memorize_only
                   ? false
                   : draw_from_id_string( fname, TILE_CATEGORY::FURNITURE, empty_string, p, subtile,
                                          rotation, ll, nv_goggles_activated, height_3d );
        }
    }
    if( invisible[0] ? overridden : neighborhood_overridden ) {
        // and then draw the override furniture
        const furn_id &f2 = overridden ? override->second : f;
        if( f2 ) {
            // both the current and neighboring overrides may change the appearance
            // of the tile, so always re-calculate it.
            const auto furn = [&]( const tripoint_bub_ms & q, const bool invis ) -> furn_id {
                const auto it = furniture_override.find( q );
                return it != furniture_override.end() ? it->second :
                ( !overridden || !invis ) ? here.furn( q ) : furn_str_id::NULL_ID().id();
            };
            const std::array<int, 4> neighborhood = {
                static_cast<int>( furn( p + point::south, invisible[1] ) ),
                static_cast<int>( furn( p + point::east, invisible[2] ) ),
                static_cast<int>( furn( p + point::west, invisible[3] ) ),
                static_cast<int>( furn( p + point::north, invisible[4] ) )
            };
            int subtile = 0;
            int rotation = 0;
            const std::bitset<NUM_TERCONN> &connect_group = f.obj().connect_to_groups;
            const std::bitset<NUM_TERCONN> &rotate_group = f.obj().rotate_to_groups;

            if( connect_group.any() ) {
                get_furn_connect_values( p, subtile, rotation, connect_group, rotate_group, {} );
            } else {
                get_tile_values_with_ter( p, f.to_i(), neighborhood, subtile, rotation, rotate_group );
            }
            get_tile_values_with_ter( p, f2.to_i(), neighborhood, subtile, rotation, 0 );
            const std::string &fname = f2.id().str();
            // tile overrides are never memorized
            // tile overrides are always shown with full visibility
            const lit_level lit = overridden ? lit_level::LIT : ll;
            const bool nv = overridden ? false : nv_goggles_activated;
            restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
            if( overridden ) {
                m_draw_light = draw_light::fixed;
            }
            return memorize_only
                   ? false
                   : draw_from_id_string( fname, TILE_CATEGORY::FURNITURE, empty_string, p, subtile,
                                          rotation, lit, nv, height_3d );
        }
    } else if( invisible[0] ) {
        // try drawing memory if invisible and not overridden
        const memorized_tile &mt = get_furniture_memory_at( here.get_abs( p ) );
        if( !mt.get_dec_id().empty() ) {
            return memorize_only
                   ? false
                   : draw_from_id_string(
                       mt.get_dec_id(), TILE_CATEGORY::FURNITURE, empty_string, p, mt.get_dec_subtile(),
                       mt.get_dec_rotation(), lit_level::MEMORIZED, nv_goggles_activated, height_3d );
        }
    }
    return false;
}

bool cata_tiles::draw_trap( const tripoint_bub_ms &p, const lit_level ll, int &height_3d,
                            const std::array<bool, 5> &invisible, const bool memorize_only )
{
    const auto override = trap_override.find( p );
    const bool overridden = override != trap_override.end();
    bool neighborhood_overridden = overridden;
    if( !neighborhood_overridden ) {
        for( const point &dir : neighborhood ) {
            if( trap_override.find( p + dir ) != trap_override.end() ) {
                neighborhood_overridden = true;
                break;
            }
        }
    }

    avatar &you = get_avatar();
    map &here = get_map();
    // first memorize the actual trap
    const trap &tr = here.tr_at( p );
    if( !tr.is_null() && !invisible[0] && tr.can_see( p, you ) ) {
        const std::array<int, 4> neighborhood = {
            static_cast<int>( here.tr_at( p + point::south ).loadid ),
            static_cast<int>( here.tr_at( p + point::east ).loadid ),
            static_cast<int>( here.tr_at( p + point::west ).loadid ),
            static_cast<int>( here.tr_at( p + point::north ).loadid )
        };
        int subtile = 0;
        int rotation = 0;
        get_tile_values( tr.loadid.to_i(), neighborhood, subtile, rotation, 0 );
        const std::string trname = tr.loadid.id().str();
        if( here.memory_cache_dec_is_dirty( p ) ) {
            you.memorize_decoration( here.get_abs( p ), trname, subtile, rotation );
        }
        // draw the actual trap if there's no override
        if( !neighborhood_overridden ) {
            return memorize_only
                   ? false
                   : draw_from_id_string( trname, TILE_CATEGORY::TRAP, empty_string, p, subtile,
                                          rotation, ll, nv_goggles_activated, height_3d );
        }
    }
    if( overridden || ( !invisible[0] && neighborhood_overridden &&
                        tr.can_see( p, you ) ) ) {
        // and then draw the override trap
        const trap_id &tr2 = overridden ? override->second : tr.loadid;
        if( tr2 ) {
            // both the current and neighboring overrides may change the appearance
            // of the tile, so always re-calculate it.
            const auto tr_at = [&]( const tripoint_bub_ms & q, const bool invis ) -> trap_id {
                const auto it = trap_override.find( q );
                return it != trap_override.end() ? it->second :
                ( !overridden || !invis ) ? here.tr_at( q ).loadid : tr_null;
            };
            const std::array<int, 4> neighborhood = {
                static_cast<int>( tr_at( p + point::south, invisible[1] ) ),
                static_cast<int>( tr_at( p + point::east, invisible[2] ) ),
                static_cast<int>( tr_at( p + point::west, invisible[3] ) ),
                static_cast<int>( tr_at( p + point::north, invisible[4] ) )
            };
            int subtile = 0;
            int rotation = 0;
            get_tile_values( tr2.to_i(), neighborhood, subtile, rotation, 0 );
            const std::string &trname = tr2.id().str();
            // tile overrides are never memorized
            // tile overrides are always shown with full visibility
            const lit_level lit = overridden ? lit_level::LIT : ll;
            const bool nv = overridden ? false : nv_goggles_activated;
            restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
            if( overridden ) {
                m_draw_light = draw_light::fixed;
            }
            return memorize_only
                   ? false
                   : draw_from_id_string( trname, TILE_CATEGORY::TRAP, empty_string, p, subtile,
                                          rotation, lit, nv, height_3d );
        }
    } else if( invisible[0] ) {
        // try drawing memory if invisible and not overridden
        const memorized_tile &mt = get_trap_memory_at( here.get_abs( p ) );
        if( !mt.get_dec_id().empty() ) {
            return memorize_only
                   ? false
                   : draw_from_id_string(
                       mt.get_dec_id(), TILE_CATEGORY::TRAP, empty_string, p, mt.get_dec_subtile(),
                       mt.get_dec_rotation(),
                       lit_level::MEMORIZED, nv_goggles_activated, height_3d );
        }
    }
    return false;
}

bool cata_tiles::draw_part_con( const tripoint_bub_ms &p, const lit_level ll, int &height_3d,
                                const std::array<bool, 5> &invisible, const bool memorize_only )
{
    map &here = get_map();
    if( here.partial_con_at( p ) != nullptr && !invisible[0] ) {
        avatar &you = get_avatar();
        std::string const &trname = tr_unfinished_construction.str();
        if( here.memory_cache_dec_is_dirty( p ) ) {
            you.memorize_decoration( here.get_abs( p ), trname, 0, 0 );
        }
        return memorize_only
               ? false
               : draw_from_id_string( trname, TILE_CATEGORY::TRAP, empty_string, p, 0,
                                      0, ll, nv_goggles_activated, height_3d );
    }
    return false;
}

bool cata_tiles::draw_graffiti( const tripoint_bub_ms &p, const lit_level ll, int &height_3d,
                                const std::array<bool, 5> &invisible, const bool memorize_only )
{
    if( memorize_only ) {
        return false;
    }

    map &here = get_map();
    const auto override = graffiti_override.find( p );
    const bool overridden = override != graffiti_override.end();
    if( overridden ? !override->second : ( invisible[0] || !here.has_graffiti_at( p ) ) ) {
        return false;
    }
    const lit_level lit = overridden ? lit_level::LIT : ll;
    const int rotation = here.passable( p ) ? 1 : 0;
    restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
    if( overridden ) {
        m_draw_light = draw_light::fixed;
    }
    const std::string tile = "graffiti_" +
                             to_upper_case( string_replace( remove_punctuations( here.graffiti_at( p ) ), " ",
                                            "_" ) ).substr( 0, 32 );
    return draw_from_id_string( tileset_ptr->find_tile_type( tile ) ? tile : "graffiti",
                                TILE_CATEGORY::NONE, empty_string, p, 0, rotation, lit, false, height_3d );
}

bool cata_tiles::draw_field_or_item( const tripoint_bub_ms &p, const lit_level ll, int &height_3d,
                                     const std::array<bool, 5> &invisible, const bool memorize_only )
{
    if( memorize_only ) {
        return false;
    }

    const auto fld_override = field_override.find( p );
    const bool fld_overridden = fld_override != field_override.end();
    map &here = get_map();
    const field &f = here.field_at( p );
    const field_type_id &fld = fld_overridden ?
                               fld_override->second : f.displayed_field_type();
    bool ret_draw_field = false;
    bool ret_draw_items = false;

    auto draw_layer_field = [&]( const std::string & terfurn_key,
    const lit_level & ll, const field_entry & fe, const std::array<int, 4> &neighborhood ) {
        auto itt = tileset_ptr->field_layer_data.find( terfurn_key );
        if( itt != tileset_ptr->field_layer_data.end() ) {
            const bool nv = nv_goggles_activated;
            int subtile = 0;
            int rotation = 0;
            get_tile_values( fld.to_i(), neighborhood, subtile, rotation, 0 );

            // go through all the layer variants
            for( const layer_context_sprites &layer_var : itt->second ) {
                if( fld.id().str() == layer_var.id ) {

                    // get the sprite to draw
                    // roll is based on the maptile seed to keep visuals consistent
                    int roll = simple_point_hash( p.xy().raw() ) % layer_var.total_weight;
                    std::string sprite_to_draw;
                    for( const auto &sprite_list : layer_var.sprite ) {
                        roll = roll - sprite_list.second;
                        if( roll < 0 ) {
                            sprite_to_draw = sprite_list.first;
                            break;
                        }
                    }

                    // if we have found info on the item go through and draw its stuff
                    ret_draw_field = draw_from_id_string( sprite_to_draw, TILE_CATEGORY::FIELD, empty_string, p,
                                                          subtile, rotation, ll, nv, height_3d, fe.get_field_intensity(), "", layer_var.offset );
                    break;
                }
            }
            return true;
        }
        return false;
    };

    auto draw_layer_item = [&]( const std::string & terfurn_key, const maptile & tile,
                                std::string & variant,
    bool & drawtop ) {
        // go through all the layer variants
        auto itt = tileset_ptr->item_layer_data.find( terfurn_key );
        if( itt != tileset_ptr->item_layer_data.end() ) {
            for( const layer_context_sprites &layer_var : itt->second ) {
                for( const item &i : tile.get_items() ) {
                    if( i.typeId().str() == layer_var.id ) {
                        // if an item matches draw it and break
                        const std::string layer_it_category = i.typeId()->get_item_type_string();
                        const lit_level layer_lit = ll;
                        const bool layer_nv = nv_goggles_activated;

                        // get the sprite to draw
                        // roll is based on the item seed to keep visuals consistent
                        int roll = i.seed % layer_var.total_weight;
                        std::string sprite_to_draw;
                        for( const auto &sprite_list : layer_var.sprite ) {
                            roll = roll - sprite_list.second;
                            if( roll < 0 ) {
                                sprite_to_draw = sprite_list.first;
                                break;
                            }
                        }

                        if( i.has_itype_variant() ) {
                            variant = i.itype_variant().id;
                        }
                        if( !layer_var.append_suffix.empty() ) {
                            variant += layer_var.append_suffix;
                        }
                        // if we have found info on the item go through and draw its stuff
                        draw_from_id_string( sprite_to_draw, TILE_CATEGORY::ITEM, layer_it_category, p, 0,
                                             0, layer_lit, layer_nv, height_3d, 0, variant, layer_var.offset );

                        // if the top item is already being layered don't draw it later
                        if( i.typeId() == tile.get_uppermost_item().typeId() ) {
                            drawtop = false;
                        }

                        break;
                    }
                }
            }
            return true;
        }
        return false;
    };

    // go through each field and draw it
    if( !fld_overridden ) {
        const maptile &tile = here.maptile_at( p );

        for( const std::pair<const field_type_id, field_entry> &fd_pr : f ) {
            const field_type_id &fld = fd_pr.first;
            if( !invisible[0] && fld.obj().display_field ) {
                const lit_level lit = ll;

                auto has_field = [&]( field_type_id fld, const tripoint_bub_ms & q,
                const bool invis ) -> field_type_id {
                    // go through the fields and see if they are equal
                    field_type_id found = fd_null;
                    for( std::pair<const field_type_id, field_entry> &this_fld : here.field_at( q ) )
                    {
                        if( this_fld.first == fld ) {
                            found = fld;
                        }
                    }
                    const auto it = field_override.find( q );
                    return it != field_override.end() ? it->second :
                           ( !fld_overridden || !invis ) ?  found : fd_null;
                };
                // for rotation information
                const std::array<int, 4> neighborhood = { {
                        static_cast<int>( has_field( fld, p + point::south, invisible[1] ) ),
                        static_cast<int>( has_field( fld, p + point::east, invisible[2] ) ),
                        static_cast<int>( has_field( fld, p + point::west, invisible[3] ) ),
                        static_cast<int>( has_field( fld, p + point::north, invisible[4] ) )
                    }
                };

                int subtile = 0;
                int rotation = 0;
                get_tile_values( fld.to_i(), neighborhood, subtile, rotation, 0 );

                //get field intensity
                int intensity = fd_pr.second.get_field_intensity();

                // start by drawing the layering data if available
                bool has_drawn_field = draw_layer_field( tile.get_furn_t().id.str(), lit, fd_pr.second,
                                       neighborhood );
                if( !has_drawn_field ) {
                    has_drawn_field = draw_layer_field( tile.get_ter_t().id.str(), lit, fd_pr.second,
                                                        neighborhood );
                }
                if( !has_drawn_field ) {
                    draw_from_id_string( fld.id().str(), TILE_CATEGORY::FIELD, empty_string,
                                         p, subtile, rotation, ll, nv_goggles_activated, height_3d, intensity );
                }
            }
        }
    } else {
        // draw the override
        const field_type_id &fld = fld_override->second;
        if( fld.obj().display_field ) {
            const lit_level lit = lit_level::LIT;
            restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
            m_draw_light = draw_light::fixed;

            auto field_at = [&]( const tripoint_bub_ms & q, const bool invis ) -> field_type_id {
                const auto it = field_override.find( q );
                return it != field_override.end() ? it->second :
                ( !fld_overridden || !invis ) ? here.field_at( q ).displayed_field_type() : fd_null;
            };
            // for rotation information
            const std::array<int, 4> neighborhood = {
                static_cast<int>( field_at( p + point::south, invisible[1] ) ),
                static_cast<int>( field_at( p + point::east, invisible[2] ) ),
                static_cast<int>( field_at( p + point::west, invisible[3] ) ),
                static_cast<int>( field_at( p + point::north, invisible[4] ) )
            };

            int subtile = 0;
            int rotation = 0;
            get_tile_values( fld.to_i(), neighborhood, subtile, rotation, 0 );

            //get field intensity
            int intensity = fld_overridden ? 0 : here.field_at( p ).displayed_intensity();
            ret_draw_field = draw_from_id_string( fld.id().str(), TILE_CATEGORY::FIELD, empty_string,
                                                  p, subtile, rotation, lit, false, height_3d, intensity );
        }
    }

    if( fld.obj().display_items ) {
        const auto it_override = item_override.find( p );
        const bool it_overridden = it_override != item_override.end();

        itype_id it_id;
        mtype_id mon_id;
        std::string variant;
        bool hilite = false;
        bool drawtop = true;
        const itype *it_type;
        const maptile &tile = here.maptile_at( p );

        if( !invisible[0] ) {
            bool has_drawn_item = draw_layer_item( tile.get_furn_t().id.str(), tile, variant, drawtop );
            // start by drawing the layering data if available
            // attempt furniture ids, then flags, then terrain ids, then flags
            if( !has_drawn_item ) {
                for( const std::string &f : tile.get_furn_t().get_flags() ) {
                    has_drawn_item |= draw_layer_item( f, tile, variant, drawtop );
                }
                if( !has_drawn_item ) {
                    has_drawn_item = draw_layer_item( tile.get_ter_t().id.str(), tile, variant, drawtop );
                    if( !has_drawn_item ) {
                        for( const std::string &f : tile.get_ter_t().get_flags() ) {
                            draw_layer_item( f, tile, variant, drawtop );
                        }
                    }
                }
            }
        }

        variant.clear();
        if( drawtop || it_overridden ) {
            if( it_overridden ) {
                it_id = std::get<0>( it_override->second );
                mon_id = std::get<1>( it_override->second );
                hilite = std::get<2>( it_override->second );
                it_type = item::find_type( it_id );
            } else if( !invisible[0] && here.sees_some_items( p, get_player_character() ) ) {
                const item &itm = tile.get_uppermost_item();
                if( itm.has_itype_variant() ) {
                    variant = itm.itype_variant().id;
                }
                const mtype *const mon = itm.get_mtype();
                it_id = itm.typeId();
                mon_id = mon ? mon->id : mtype_id::NULL_ID();
                hilite = tile.get_item_count() > 1;
                it_type = itm.type;
            } else {
                it_type = nullptr;
            }
            if( it_type && !it_id.is_null() ) {

                const std::string disp_id = it_id == itype_corpse && mon_id ?
                                            "corpse_" + mon_id.str() : it_id.str();
                const std::string it_category = it_type->get_item_type_string();
                const lit_level lit = it_overridden ? lit_level::LIT : ll;
                const bool nv = it_overridden ? false : nv_goggles_activated;
                restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
                if( it_overridden ) {
                    m_draw_light = draw_light::fixed;
                }

                ret_draw_items = draw_from_id_string( disp_id, TILE_CATEGORY::ITEM, it_category, p, 0,
                                                      0, lit, nv, height_3d, 0, variant );
                if( ret_draw_items && hilite ) {
                    draw_item_highlight( p, height_3d );
                }
            }
        }
        // we may still need to draw the highlight
        else if( tile.get_item_count() > 1 && here.sees_some_items( p, get_player_character() ) ) {
            draw_item_highlight( p, height_3d );
        }
    }
    return ret_draw_field && ret_draw_items;
}

bool cata_tiles::draw_vpart_no_roof( const tripoint_bub_ms &p, lit_level ll, int &height_3d,
                                     const std::array<bool, 5> &invisible, const bool memorize_only )
{
    return draw_vpart( p, ll, height_3d, invisible, false, false, memorize_only );
}

bool cata_tiles::draw_vpart_secondary( const tripoint_bub_ms &p, lit_level ll, int &height_3d,
                                       const std::array<bool, 5> &invisible, const bool memorize_only )
{
    return draw_vpart( p, ll, height_3d, invisible, false, true, memorize_only );
}

bool cata_tiles::draw_vpart_roof( const tripoint_bub_ms &p, lit_level ll, int &height_3d,
                                  const std::array<bool, 5> &invisible, const bool memorize_only )
{
    return draw_vpart( p, ll, height_3d, invisible, true, false, memorize_only );
}

bool cata_tiles::draw_vpart( const tripoint_bub_ms &p, lit_level ll, int &height_3d,
                             const std::array<bool, 5> &invisible, bool roof, bool secondary, const bool memorize_only )
{
    const auto override = vpart_override.find( p );
    const bool overridden = override != vpart_override.end();
    map &here = get_map();
    // first memorize the actual vpart
    const optional_vpart_position ovp = here.veh_at( p );
    if( ovp && !invisible[0] ) {
        const vehicle &veh = ovp->vehicle();
        std::optional<vpart_display> opt_display = !secondary ? veh.get_display_of_tile(
                    ovp->mount_pos() ) : veh.get_secondary_display_of_tile( ovp->mount_pos() );
        if( opt_display == std::nullopt ) {
            return false;
        }
        const vpart_display vd = *opt_display;
        if( !vd.id.is_null() ) {
            const int subtile = vd.is_open ? open_ : vd.is_broken ? broken : 0;
            const int rotation = angle_to_dir4( veh.face.dir() - 270_degrees );
            avatar &you = get_avatar();
            if( !veh.forward_velocity() && !veh.player_in_control( here, you )
                && !( you.get_grab_type() == object_type::VEHICLE
                      && veh.get_points().count( ( you.pos_abs() + you.grab_point ) ) )
                && here.memory_cache_dec_is_dirty( p ) ) {
                you.memorize_decoration( here.get_abs( p ), vd.get_tileset_id(), subtile, rotation );
            }
            if( !overridden ) {
                int height_3d_temp = height_3d;
                const bool ret = memorize_only
                                 ? false
                                 : draw_from_id_string( "vp_" + vd.id.str(), TILE_CATEGORY::VEHICLE_PART,
                                                        empty_string, p, subtile, rotation, ll,
                                                        nv_goggles_activated, height_3d_temp, 0, vd.variant.id );
                if( ret && vd.has_cargo ) {
                    draw_item_highlight( p, height_3d_temp );
                }
                // Do not increment height_3d for roof vparts
                if( !roof ) {
                    height_3d = height_3d_temp;
                }
                if( ret && !vd.carried_furn.empty() ) {
                    draw_from_id_string( vd.carried_furn,
                                         TILE_CATEGORY::FURNITURE, empty_string, p, 0, angle_to_dir4( 0_degrees ), ll, nv_goggles_activated,
                                         height_3d );
                }
                return ret;
            }
        }
    }
    if( overridden ) {
        // and then draw the override vpart
        const vpart_id &vp2 = std::get<0>( override->second );
        if( vp2 ) {
            const char part_mod = std::get<1>( override->second );
            const int subtile = part_mod == 1 ? open_ : part_mod == 2 ? broken : 0;
            const int rotation = angle_to_dir4( std::get<2>( override->second ) - 270_degrees );
            const int draw_highlight = std::get<3>( override->second );
            const std::string vpname = "vp_" + vp2.str();
            // tile overrides are never memorized
            // tile overrides are always shown with full visibility
            int height_3d_temp = height_3d;
            restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
            m_draw_light = draw_light::fixed;
            const bool ret = memorize_only
                             ? false
                             : draw_from_id_string( vpname, TILE_CATEGORY::VEHICLE_PART, empty_string, p, subtile,
                                                    rotation, lit_level::LIT, false, height_3d_temp );
            if( ret && draw_highlight ) {
                draw_item_highlight( p, height_3d_temp );
            }
            if( !roof ) {
                height_3d = height_3d_temp;
            }
            return ret;
        }
    } else if( !roof && invisible[0] ) {
        // try drawing memory if invisible and not overridden
        const memorized_tile &t = get_vpart_memory_at( here.get_abs( p ) );
        std::string_view tid = t.get_dec_id();
        if( !tid.empty() ) {
            int height_3d_temp = height_3d;
            std::string_view tvar;
            const size_t variant_separator = tid.find( vehicles::variant_separator );
            if( variant_separator != std::string::npos ) {
                tvar = tid.substr( variant_separator + 1 );
                tid = tid.substr( 0, variant_separator );
            }
            return memorize_only
                   ? false
                   : draw_from_id_string(
                       std::string( tid ), TILE_CATEGORY::VEHICLE_PART, empty_string, p, t.get_dec_subtile(),
                       t.get_dec_rotation(), lit_level::MEMORIZED, nv_goggles_activated, height_3d_temp, 0,
                       std::string( tvar ) );
        }
    }
    return false;
}

bool cata_tiles::draw_critter_at( const tripoint_bub_ms &p, lit_level ll, int &height_3d,
                                  const std::array<bool, 5> &invisible, const bool memorize_only )
{
    const map &here = get_map();

    if( memorize_only ) {
        return false;
    }

    bool result;
    bool is_player;
    bool sees_player;
    Creature::Attitude attitude;
    Character &you = get_player_character();
    const Creature *pcritter = get_creature_tracker().creature_at( p, true );
    // creature_at returns monsters first. If the monster is underwater beneath a
    // solid surface (invisible), fall back to the player/NPC sharing the tile.
    if( pcritter != nullptr && pcritter->is_underwater() &&
        here.has_flag( ter_furn_flag::TFLAG_SWIM_UNDER, p ) &&
        !you.is_underwater() ) {
        if( you.pos_bub() == p ) {
            pcritter = &you;
        } else {
            pcritter = get_creature_tracker().creature_at<npc>( p );
        }
    }
    const bool always_visible = pcritter && pcritter->has_flag( mon_flag_ALWAYS_VISIBLE );
    const auto override = monster_override.find( p );
    if( override != monster_override.end() ) {
        const mtype_id id = std::get<0>( override->second );
        if( !id ) {
            return false;
        }
        is_player = false;
        sees_player = false;
        attitude = std::get<3>( override->second );
        const std::string &chosen_id = id.str();
        const std::string &ent_subcategory = id.obj().species.empty() ?
                                             empty_string : id.obj().species.begin()->str();
        restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
        m_draw_light = draw_light::fixed;
        result = draw_from_id_string( chosen_id, TILE_CATEGORY::MONSTER, ent_subcategory, p,
                                      corner, 0, lit_level::LIT, false, height_3d );
    } else if( !invisible[0] || always_visible ) {
        // always visible creature on a tile out of sight
        restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
        if( invisible[0] ) {
            m_draw_light = draw_light::fixed;
        }
        if( pcritter == nullptr ) {
            return false;
        }
        const Creature &critter = *pcritter;

        if( !you.sees( here, critter ) ) {
            const_dialogue d( get_const_talker_for( you ), get_const_talker_for( critter ) );
            enchant_cache::special_vision sees_with_special = you.enchantment_cache->get_vision( d );
            if( !sees_with_special.is_empty() ) {
                const enchant_cache::special_vision_descriptions special_vis_desc =
                    you.enchantment_cache->get_vision_description_struct( sees_with_special, d );
                restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
                m_draw_light = draw_light::fixed;
                return draw_from_id_string( special_vis_desc.id, TILE_CATEGORY::NONE, empty_string, p, 0, 0,
                                            lit_level::LIT, false, height_3d );
            }
            return false;
        }
        result = false;
        sees_player = false;
        is_player = false;
        attitude = Creature::Attitude::ANY;
        const monster *m = dynamic_cast<const monster *>( &critter );
        if( m != nullptr ) {
            const TILE_CATEGORY ent_category = TILE_CATEGORY::MONSTER;
            std::string ent_subcategory = empty_string;
            if( !m->type->species.empty() ) {
                ent_subcategory = m->type->species.begin()->str();
            }
            const int subtile = corner;
            // depending on the toggle flip sprite left or right
            int rot_facing = -2;
            if( m->facing == FacingDirection::RIGHT ) {
                rot_facing = 0;
            } else if( m->facing == FacingDirection::LEFT ) {
                rot_facing = -1;
            }
            if( rot_facing >= -1 ) {
                std::string chosen_id = m->type->id.str();
                if( m->has_effect( effect_ridden ) ) {
                    int pl_under_height = 6;
                    if( m->mounted_player ) {
                        draw_entity_with_overlays( *m->mounted_player, p, ll, pl_under_height );
                    }
                    const std::string prefix = "rid_";
                    std::string copy_id = chosen_id;
                    const std::string ridden_id = copy_id.insert( 0, prefix );
                    const tile_type *tt = tileset_ptr->find_tile_type( ridden_id );
                    if( tt ) {
                        chosen_id = ridden_id;
                    }
                }

                if( m->has_flag( mon_flag_COPY_SUMMONER_LOOK ) && m->get_summoner() != nullptr ) {
                    const Character *caster_char = m->get_summoner()->as_character();
                    if( caster_char != nullptr ) {
                        // caster is character
                        draw_entity_with_overlays( *caster_char, p, ll, height_3d, m->facing );
                        result = true;
                    }
                    const monster *caster_mon = m->get_summoner()->as_monster();
                    if( caster_mon != nullptr ) {
                        // caster is another monster
                        result = draw_from_id_string( caster_mon->type->id.str(), ent_category, ent_subcategory, p,
                                                      subtile, rot_facing, ll, false, height_3d );
                    }
                } else if( m->has_flag( mon_flag_COPY_AVATAR_LOOK ) ) {
                    draw_entity_with_overlays( *get_avatar().as_character(), p, ll, height_3d, m->facing );
                } else {
                    result = draw_from_id_string( chosen_id, ent_category, ent_subcategory, p,
                                                  subtile, rot_facing, ll, false, height_3d );
                }

                draw_entity_with_overlays( *m, p, ll, height_3d );
                sees_player = m->sees( here, you );
                attitude = m->attitude_to( you );
            }
        }
        const Character *pl = dynamic_cast<const Character *>( &critter );
        if( pl != nullptr ) {
            draw_entity_with_overlays( *pl, p, ll, height_3d );
            result = true;
            if( pl->is_avatar() ) {
                is_player = true;
            } else {
                sees_player = pl->sees( here, you );
                attitude = pl->attitude_to( you );
            }
        }
    } else {
        // invisible
        if( pcritter == nullptr ) {
            return false;
        }
        const_dialogue d( get_const_talker_for( you ), get_const_talker_for( *pcritter ) );
        const enchant_cache::special_vision sees_with_special = you.enchantment_cache->get_vision( d );
        if( !sees_with_special.is_empty() ) {

            const bool scope_is_blocking = you.is_avatar() && ( you.as_avatar()->cant_see( p ) ||
                                           sees_with_special.ignores_aiming_cone );
            if( !scope_is_blocking ) {
                const enchant_cache::special_vision_descriptions special_vis_desc =
                    you.enchantment_cache->get_vision_description_struct( sees_with_special, d );
                restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
                m_draw_light = draw_light::fixed;
                return draw_from_id_string( special_vis_desc.id, TILE_CATEGORY::NONE, empty_string, p,
                                            0, 0, lit_level::LIT, false, height_3d );
            } else {
                return false;
            }
        } else {
            return false;
        }
    }

    if( result && !is_player && show_creature_overlay_icons ) {
        // Attitude/sees-player icons are UI overlays, not body sprites.
        // exclude from tint tracking and shader tint
        sprite_screen_bounds *saved_bounds = m_cur_bounds;
        auto *saved_tint = m_cur_tint_sprites;
        const tile_tint *saved_tile_tint = m_cur_tint;
        m_cur_bounds = nullptr;
        m_cur_tint_sprites = nullptr;
        m_cur_tint = nullptr;
        std::string draw_id = "overlay_" + Creature::attitude_raw_string( attitude );
        if( sees_player && !you.has_trait( trait_INATTENTIVE ) ) {
            draw_id += "_sees_player";
        }
        if( tileset_ptr->find_tile_type( draw_id ) ) {
            restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
            m_draw_light = draw_light::fixed;
            draw_from_id_string( draw_id, TILE_CATEGORY::NONE, empty_string, p, 0, 0,
                                 lit_level::LIT, false, height_3d );
        }
        m_cur_bounds = saved_bounds;
        m_cur_tint_sprites = saved_tint;
        m_cur_tint = saved_tile_tint;
    }
    return result;
}

bool cata_tiles::draw_critter_above( const tripoint_bub_ms &p, lit_level ll, int &height_3d,
                                     const std::array<bool, 5> &invisible )
{
    if( invisible[0] ) {
        return false;
    }

    tripoint_bub_ms scan_p( p + tripoint::above );
    map &here = get_map();
    Character &you = get_player_character();
    const Creature *pcritter = nullptr;
    // Search for a creature above
    while( pcritter == nullptr && scan_p.z() <= OVERMAP_HEIGHT &&
           !here.dont_draw_lower_floor( scan_p ) &&
           scan_p.z() - you.posz() <= fov_3d_z_range ) {
        pcritter = get_creature_tracker().creature_at( scan_p, true );
        scan_p.z()++;
    }

    // Abort if no creature found
    if( pcritter == nullptr ) {
        return false;
    }
    const Creature &critter = *pcritter;

    // Shadow and attitude icons are UI overlays, not body sprites.
    // exclude from tint tracking and shader tint
    sprite_screen_bounds *saved_bounds = m_cur_bounds;
    auto *saved_tint = m_cur_tint_sprites;
    const tile_tint *saved_tile_tint = m_cur_tint;
    m_cur_bounds = nullptr;
    m_cur_tint_sprites = nullptr;
    m_cur_tint = nullptr;
    restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
    m_draw_light = draw_light::fixed;

    // Draw shadow
    if( draw_from_id_string( "shadow", TILE_CATEGORY::NONE, empty_string, p,
                             0, 0, ll, false, height_3d ) && scan_p.z() - 1 > you.posz() && you.sees( here, critter ) ) {

        bool is_player = false;
        bool sees_player = false;
        Creature::Attitude attitude = Creature::Attitude::ANY;

        // Get critter status disposition if monster
        const monster *m = dynamic_cast<const monster *>( &critter );
        if( m != nullptr ) {
            sees_player = m->sees( here, you );
            attitude = m->attitude_to( you );
        }

        // Get critter status disposition if character
        const Character *pl = dynamic_cast<const Character *>( &critter );
        if( pl != nullptr ) {
            if( pl->is_avatar() ) {
                is_player = true;
            } else {
                sees_player = pl->sees( here, you );
                attitude = pl->attitude_to( you );
            }
        }

        // Draw overlay for shadow owner
        if( !is_player ) {
            std::string draw_id = "overlay_" + Creature::attitude_raw_string( attitude );
            if( sees_player && !you.has_trait( trait_INATTENTIVE ) ) {
                draw_id += "_sees_player";
            }
            if( tileset_ptr->find_tile_type( draw_id ) ) {
                draw_from_id_string( draw_id, TILE_CATEGORY::NONE, empty_string, p, 0, 0,
                                     lit_level::LIT, false, height_3d );
            }
        }
        m_cur_bounds = saved_bounds;
        m_cur_tint_sprites = saved_tint;
        m_cur_tint = saved_tile_tint;
        return true;
    } else {
        m_cur_bounds = saved_bounds;
        m_cur_tint_sprites = saved_tint;
        m_cur_tint = saved_tile_tint;
        return false;
    }
}

bool cata_tiles::draw_zone_mark( const tripoint_bub_ms &p, lit_level ll, int &height_3d,
                                 const std::array<bool, 5> &invisible, const bool memorize_only )
{
    if( memorize_only ) {
        return false;
    }

    if( invisible[0] ) {
        return false;
    }

    if( !g->is_zones_manager_open() ) {
        return false;
    }

    const zone_manager &mgr = zone_manager::get_manager();
    const tripoint_abs_ms abs = get_map().get_abs( p );
    const zone_data *zone = mgr.get_bottom_zone( abs );

    if( zone && zone->has_options() ) {
        const mark_option *option = dynamic_cast<const mark_option *>( &zone->get_options() );

        if( option && !option->get_mark().empty() ) {
            restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
            m_draw_light = draw_light::fixed;
            return draw_from_id_string( option->get_mark(), TILE_CATEGORY::NONE, empty_string, p,
                                        0, 0, ll, nv_goggles_activated, height_3d );
        }
    }

    return false;
}

bool cata_tiles::draw_zombie_revival_indicators( const tripoint_bub_ms &pos, const lit_level /*ll*/,
        int &height_3d, const std::array<bool, 5> &invisible, const bool memorize_only )
{
    if( memorize_only ) {
        return false;
    }

    map &here = get_map();
    if( tileset_ptr->find_tile_type( ZOMBIE_REVIVAL_INDICATOR ) && !invisible[0] &&
        item_override.find( pos ) == item_override.end() &&
        here.could_see_items( pos, get_player_character() ) ) {
        for( item &i : here.i_at( pos ) ) {
            if( i.can_revive() ) {
                restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
                m_draw_light = draw_light::fixed;
                return draw_from_id_string( ZOMBIE_REVIVAL_INDICATOR, TILE_CATEGORY::NONE,
                                            empty_string, pos, 0, 0, lit_level::LIT, false, height_3d );
            }
        }
    }
    return false;
}

// SDL3 gpu renderer applies the bound custom fragment shader to every draw
// command, textured or not, so untextured geometry must not run under a sprite
// shader. next sprite's try_begin rebinds
void cata_tiles::flush_sprite_shader_for_untextured_draw()
{
    if( !unbind_sprite_shader() ) {
        throw std::runtime_error(
            "cata_tiles::flush_sprite_shader_for_untextured_draw: variant_pass flush failed; renderer in undefined state" );
    }
}

void cata_tiles::draw_zlevel_overlay( const tripoint_bub_ms &p, const lit_level ll, int &height_3d )
{
    flush_sprite_shader_for_untextured_draw();
    // Draws zlevel fog using geometry renderer
    // Slower than sprites so only use as fallback when sprite missing
    const point screen = player_to_screen( p.xy() );
    SDL_Rect draw_rect;
    if( is_isometric() ) {
        // See comments in get_window_base_tile_counts for an explanation of tile width
        // and height.
        //
        // Because different tilesets may have different tile shapes, we cannot
        // draw a tile that fits every tileset, so this only acts as a placeholder
        // and the tilesets should make a tile that matches the shape of other
        // sprites.
        draw_rect.x = screen.x;
        // scry
        // + th - tw / 2.0   /* cancel out the shifting in player_to_screen */
        // - height_3d
        // + tw / 8.0        /* shift 1/4 of normal height to avoid overlap among overlays */
        draw_rect.y = screen.y + tile_height - tile_width * 3 / 8 - height_3d;
        draw_rect.w = tile_width;
        // Make the tile half the normal height to avoid overlap among overlays
        draw_rect.h = tile_width / 4;
    } else {
        draw_rect.x = screen.x;
        draw_rect.y = screen.y - height_3d;
        draw_rect.w = tile_width;
        draw_rect.h = tile_height;
    }

    // Overlay color is based on light level
    SDL_Color fog_color = curses_color_to_SDL( c_black );
    if( ll == lit_level::BRIGHT_ONLY || ll == lit_level::BRIGHT || ll == lit_level::LIT ) {
        fog_color = curses_color_to_SDL( c_light_gray );
    } else if( ll == lit_level::LOW ) {
        fog_color = curses_color_to_SDL( c_dark_gray );
    }
    // Setting for fog transparency
    // On isometric tilesets, fog intensity scales with zlevel_height in tile_config.json
    fog_color.a = fog_alpha;

    // Change blend mode for transparency to work
    // Disable after to avoid visual bugs
    SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_BLEND );
    geometry->rect( renderer, draw_rect, fog_color );
    SetRenderDrawBlendMode( renderer, SDL_BLENDMODE_NONE );
}

void cata_tiles::draw_entity_with_overlays( const Character &ch, const tripoint_bub_ms &p,
        lit_level ll, int &height_3d, const FacingDirection facing_override )
{
    std::vector<trait_id> override_look_muts = ch.get_functioning_mutations( true,
    false, []( const mutation_branch & mut ) {
        return mut.override_look.has_value();
    } );

    // TODO: make monster show proper effects instead of inheriting the one of a character
    const FacingDirection facing = facing_override == FacingDirection::NONE ? ch.facing :
                                   facing_override;

    // first draw the character itself(i guess this means a tileset that
    // takes this seriously needs a naked sprite)
    int prev_height_3d = height_3d;
    if( override_look_muts.empty() ) {
        std::string ent_name;

        if( ch.is_npc() ) {
            ent_name = ch.male ? "npc_male" : "npc_female";
        } else {
            ent_name = ch.male ? "player_male" : "player_female";
        }
        // depending on the toggle flip sprite left or right
        if( facing == FacingDirection::RIGHT ) {
            draw_from_id_string( ent_name, TILE_CATEGORY::NONE, "", p, corner, 0, ll, false,
                                 height_3d );
        } else if( facing == FacingDirection::LEFT ) {
            draw_from_id_string( ent_name, TILE_CATEGORY::NONE, "", p, corner, -1, ll, false,
                                 height_3d );
        }
    } else {
        mutation_branch::OverrideLook override_look = override_look_muts.at(
                    0 ).obj().override_look.value();
        TILE_CATEGORY category;
        if( to_TILE_CATEGORY.find( override_look.tile_category ) != to_TILE_CATEGORY.end() ) {
            category = to_TILE_CATEGORY.at( override_look.tile_category );
        } else {
            debugmsg( "invalid tile category %s", override_look.tile_category );
            category = TILE_CATEGORY::NONE;
        }
        if( facing == FacingDirection::RIGHT ) {
            draw_from_id_string( override_look.id, category, "", p, corner, 0, ll, false,
                                 height_3d );
        } else if( facing == FacingDirection::LEFT ) {
            draw_from_id_string( override_look.id, category, "", p, corner, -1, ll, false,
                                 height_3d );
        }
    }

    // next up, draw all the overlays
    std::vector<std::pair<std::string, std::string>> overlays = override_look_muts.empty() ?
            ch.get_overlay_ids() : ch.get_overlay_ids_when_override_look();
    for( const std::pair<std::string, std::string> &overlay : overlays ) {
        std::string draw_id = overlay.first;
        if( find_overlay_looks_like( ch.male, overlay.first, overlay.second, draw_id ) ) {
            int overlay_height_3d = prev_height_3d;
            if( facing == FacingDirection::RIGHT ) {
                draw_from_id_string( draw_id, TILE_CATEGORY::NONE, "", p, corner, /*rota:*/ 0, ll,
                                     false, overlay_height_3d );
            } else if( facing == FacingDirection::LEFT ) {
                draw_from_id_string( draw_id, TILE_CATEGORY::NONE, "", p, corner, /*rota:*/ -1, ll,
                                     false, overlay_height_3d );
            }
            // the tallest height-having overlay is the one that counts
            height_3d = std::max( height_3d, overlay_height_3d );
        }
    }
}

void cata_tiles::draw_entity_with_overlays( const monster &mon, const tripoint_bub_ms &p,
        lit_level ll, int &height_3d )
{
    // TODO: move drawing the monster from draw_critter_at() here

    std::vector<std::pair<std::string, std::string>> overlays = mon.get_overlay_ids();
    for( const std::pair<std::string, std::string> &overlay : overlays ) {
        std::string draw_id = overlay.first;
        if( find_overlay_looks_like( true, overlay.first, overlay.second, draw_id ) ) {
            int overlay_height_3d = height_3d;
            if( mon.facing == FacingDirection::RIGHT ) {
                draw_from_id_string( draw_id, TILE_CATEGORY::NONE, "", p, corner, /*rota:*/ 0, ll,
                                     false, overlay_height_3d );
            } else if( mon.facing == FacingDirection::LEFT ) {
                draw_from_id_string( draw_id, TILE_CATEGORY::NONE, "", p, corner, /*rota:*/ -1, ll,
                                     false, overlay_height_3d );
            }

            height_3d = std::max( height_3d, overlay_height_3d );
        }
    }
}

bool cata_tiles::draw_item_highlight( const tripoint_bub_ms &pos, int &height_3d )
{
    restore_on_out_of_scope<draw_light> restore_light( m_draw_light );
    m_draw_light = draw_light::fixed;
    return draw_from_id_string( ITEM_HIGHLIGHT, TILE_CATEGORY::NONE, empty_string, pos, 0, 0,
                                lit_level::LIT, false, height_3d );
}

std::shared_ptr<tileset> tileset_cache::find_fresh_cached( const tileset_cache_key &key,
        const uint64_t current_renderer_instance_gen, const uint64_t current_gpu_textures_gen ) const
{
    // Note: superseded entry is still skipped even if replacement expired
    for( auto it = live_.rbegin(); it != live_.rend(); ++it ) {
        if( it->superseded || !( it->key == key ) ) {
            continue;
        }
        std::shared_ptr<tileset> cached = it->bundle.lock();
        if( !cached ) {
            continue;
        }
        if( cached->get_renderer_instance_generation_at_upload() == current_renderer_instance_gen
            && cached->get_gpu_textures_generation_at_upload() == current_gpu_textures_gen ) {
            return cached;
        }
        return nullptr;
    }
    return nullptr;
}

void tileset_cache::track_bundle( const tileset_cache_key &key,
                                  const std::shared_ptr<tileset> &bundle )
{
    prune_expired();
    for( live_entry &entry : live_ ) {
        if( entry.key == key ) {
            entry.superseded = true;
        }
    }
    live_.push_back( live_entry{ key, bundle, false } );
}

void tileset_cache::prune_expired()
{
    live_.erase( std::remove_if( live_.begin(), live_.end(), []( const live_entry & e ) {
        return e.bundle.expired();
    } ), live_.end() );
}

std::shared_ptr<const tileset> tileset_cache::load_tileset( const std::string &tileset_id,
        const SDL_Renderer_Ptr &renderer, const bool precheck, const bool force, const bool pump_events,
        const bool terrain, const std::string &memory_map_mode,
        const uint64_t current_renderer_instance_gen, const uint64_t current_gpu_textures_gen,
        const atlas_upload_poll &poll, atlas_replay_quarantine *const quarantine,
        atlas_upload_interrupt *const out_interrupt )
{
    if( out_interrupt ) {
        *out_interrupt = atlas_upload_interrupt::none;
    }
    const tileset_cache_key key {
        tileset_id, memory_map_mode, compute_tileset_filter_fingerprint( memory_map_mode )
    };

    // Reuse a bundle uploaded against the current generations unless a reload
    // is forced. A metadata-only precheck bundle (empty id) is rebuilt when a
    // real load arrives.
    if( !force ) {
        if( std::shared_ptr<tileset> fresh = find_fresh_cached( key, current_renderer_instance_gen,
                                             current_gpu_textures_gen ) ) {
            if( precheck || !fresh->get_tileset_id().empty() ) {
                return fresh;
            }
        }
    }

    // Build the candidate in isolation and publish only on a fully successful
    // upload, so an interrupted load never replaces the live bundle in the
    // cache or in any consumer.
    std::shared_ptr<tileset> candidate = std::make_shared<tileset>();
    loader loader( *candidate, renderer, memory_map_mode, key.filter_fingerprint );
    const atlas_upload_interrupt interrupt =
        loader.load( tileset_id, precheck, pump_events, terrain,
                     current_renderer_instance_gen, current_gpu_textures_gen, poll, quarantine );
    if( interrupt != atlas_upload_interrupt::none ) {
        if( out_interrupt ) {
            *out_interrupt = interrupt;
        }
        // Candidate dropped; its textures are already in the quarantine. The
        // cache entry and every live tileset_ptr stay on the previous bundle.
        return nullptr;
    }
    // load() recorded the generations on the bundle during upload.
    track_bundle( key, candidate );
    return candidate;
}

void tileset_cache::release_live_atlases()
{
    prune_expired();
    for( const live_entry &entry : live_ ) {
        if( std::shared_ptr<tileset> ts = entry.bundle.lock() ) {
            ts->release_gpu_atlases();
        }
    }
}

atlas_upload_interrupt tileset_cache::replay_live_atlases( const SDL_Renderer_Ptr &renderer,
        const uint64_t renderer_instance_gen, const uint64_t gpu_textures_gen,
        const atlas_upload_poll &poll, atlas_replay_quarantine &quarantine )
{
    // upload with applied config, not the one each bundle last saw, so recovery
    // never restores stale memory atlas or scale filter
    const tile_atlas_config &applied = applied_tile_atlas_config();
    prune_expired();
    for( live_entry &entry : live_ ) {
        if( poll ) {
            const atlas_upload_interrupt interrupt = poll();
            if( interrupt != atlas_upload_interrupt::none ) {
                return interrupt;
            }
        }
        std::shared_ptr<tileset> ts = entry.bundle.lock();
        if( !ts ) {
            continue;
        }
        const std::optional<atlas_bake_plan> plan = resolve_atlas_bake_plan( applied.mode );
        if( !plan ) {
            // probe lost the renderer boundary, so this entry keeps its old key
            return atlas_upload_interrupt::shader_boundary_lost;
        }
        const atlas_upload_interrupt interrupt =
            loader::upload_atlases( *ts, renderer, applied.mode, applied.fingerprint,
                                    *plan, ts->get_atlas_descriptors(),
                                    renderer_instance_gen, gpu_textures_gen, false, poll,
                                    &quarantine );
        if( interrupt != atlas_upload_interrupt::none ) {
            // this entry keeps its old key and stays tracked for retry
            return interrupt;
        }
        // two entries may now share a key; neither becomes superseded
        entry.key.memory_preset = applied.mode;
        entry.key.filter_fingerprint = applied.fingerprint;
    }
    return atlas_upload_interrupt::none;
}

bool tileset_cache::any_live_bundle_needs_repair( const std::string &applied_mode,
        const uint64_t applied_fingerprint, const bool shader_variants_available ) const
{
    for( const live_entry &entry : live_ ) {
        const std::shared_ptr<tileset> ts = entry.bundle.lock();
        if( classify_bundle( ts.get() ) != bundle_state::uploaded ) {
            continue;
        }
        if( bundle_needs_repair( ts->get_bake_plan_at_upload(),
                                 ts->get_memory_map_mode_at_upload(),
                                 ts->get_filter_fingerprint_at_upload(), applied_mode,
                                 applied_fingerprint, shader_variants_available ) ) {
            return true;
        }
    }
    return false;
}


/* Animation Functions */
/* -- Inits */
void cata_tiles::init_explosion( const tripoint_bub_ms &p, int radius )
{
    do_draw_explosion = true;
    exp_pos = p;
    exp_rad = radius;
}
void cata_tiles::init_custom_explosion_layer( const std::map<tripoint_bub_ms, explosion_tile>
        &layer )
{
    do_draw_custom_explosion = true;
    custom_explosion_layer = layer;
}
void cata_tiles::init_draw_bullet( const tripoint_bub_ms &p, std::string name )
{
    do_draw_bullet = true;
    bul_pos = p;
    bul_id = std::move( name );
}
void cata_tiles::init_draw_hit( const Creature &critter )
{
    hit_animation hit;
    hit.timestamp = std::chrono::steady_clock::now();
    hit.creature_ptr = g->shared_from( critter );
    do_draw_hit = true;
    hit_animations.push_front( hit );
}

void cata_tiles::init_draw_line( const tripoint_bub_ms &p, std::vector<tripoint_bub_ms> trajectory,
                                 std::string name, bool target_line )
{
    do_draw_line = true;
    is_target_line = target_line;
    line_pos = p;
    line_endpoint_id = std::move( name );
    line_trajectory = std::move( trajectory );
}
void cata_tiles::init_draw_cursor( const tripoint_bub_ms &p )
{
    do_draw_cursor = true;
    cursors.emplace_back( p );
}
void cata_tiles::init_draw_highlight( const tripoint_bub_ms &p )
{
    do_draw_highlight = true;
    highlights.emplace_back( p );
}
void cata_tiles::init_draw_weather( weather_printable weather, std::string name )
{
    do_draw_weather = true;
    weather_name = std::move( name );
    anim_weather = std::move( weather );
}
void cata_tiles::init_draw_sct()
{
    do_draw_sct = true;
}
void cata_tiles::init_draw_zones( const tripoint_bub_ms &_start, const tripoint_bub_ms &_end,
                                  const tripoint_rel_ms &_offset )
{
    do_draw_zones = true;
    zone_start = _start;
    zone_end = _end;
    zone_offset = _offset;
}
void cata_tiles::init_draw_async_anim( const tripoint_bub_ms &p, const std::string &tile_id )
{
    do_draw_async_anim = true;
    async_anim_layer[ p ] = tile_id;
}
void cata_tiles::init_draw_radiation_override( const tripoint_bub_ms &p, const int rad )
{
    radiation_override.emplace( p, rad );
}
void cata_tiles::init_draw_terrain_override( const tripoint_bub_ms &p, const ter_id &id )
{
    terrain_override.emplace( p, id );
}
void cata_tiles::init_draw_furniture_override( const tripoint_bub_ms &p, const furn_id &id )
{
    furniture_override.emplace( p, id );
}
void cata_tiles::init_draw_graffiti_override( const tripoint_bub_ms &p, const bool has )
{
    graffiti_override.emplace( p, has );
}
void cata_tiles::init_draw_trap_override( const tripoint_bub_ms &p, const trap_id &id )
{
    trap_override.emplace( p, id );
}
void cata_tiles::init_draw_field_override( const tripoint_bub_ms &p, const field_type_id &id )
{
    field_override.emplace( p, id );
}
void cata_tiles::init_draw_item_override( const tripoint_bub_ms &p, const itype_id &id,
        const mtype_id &mid, const bool hilite )
{
    item_override.emplace( p, std::make_tuple( id, mid, hilite ) );
}
void cata_tiles::init_draw_vpart_override( const tripoint_bub_ms &p, const vpart_id &id,
        const int part_mod, const units::angle &veh_dir, const bool hilite, const point_rel_ms &mount )
{
    vpart_override.emplace( p, std::make_tuple( id, part_mod, veh_dir, hilite, mount ) );
}
void cata_tiles::init_draw_monster_override( const tripoint_bub_ms &p, const mtype_id &id,
        const int count,
        const bool more, const Creature::Attitude att )
{
    monster_override.emplace( p, std::make_tuple( id, count, more, att ) );
}

/* -- Void Animators */
void cata_tiles::void_explosion()
{
    do_draw_explosion = false;
    exp_pos = {-1, -1, -1};
    exp_rad = -1;
}
void cata_tiles::void_custom_explosion()
{
    do_draw_custom_explosion = false;
    custom_explosion_layer.clear();
}
void cata_tiles::void_bullet()
{
    do_draw_bullet = false;
    bul_pos = { -1, -1, -1 };
    bul_id.clear();
}
void cata_tiles::void_hit()
{
    const std::chrono::milliseconds max_age = std::chrono::milliseconds( 50 );
    const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
    while( !hit_animations.empty() && now - hit_animations.back().timestamp > max_age ) {
        hit_animations.pop_back();
    }

    if( hit_animations.empty() ) {
        do_draw_hit = false;
    }
}
bool cata_tiles::expire_hit_animations()
{
    if( !do_draw_hit ) {
        return false;
    }
    const size_t before = hit_animations.size();
    void_hit();
    return hit_animations.size() != before;
}
void cata_tiles::void_line()
{
    do_draw_line = false;
    is_target_line = false;
    line_pos = { -1, -1, -1 };
    line_endpoint_id.clear();
    line_trajectory.clear();
}
void cata_tiles::void_cursor()
{
    do_draw_cursor = false;
    cursors.clear();
}
void cata_tiles::void_highlight()
{
    do_draw_highlight = false;
    highlights.clear();
}
void cata_tiles::void_weather()
{
    do_draw_weather = false;
    weather_name.clear();
    anim_weather.vdrops.clear();
}
void cata_tiles::void_sct()
{
    do_draw_sct = false;
}
void cata_tiles::void_zones()
{
    do_draw_zones = false;
}
bool cata_tiles::void_async_anim()
{
    if( !do_draw_async_anim ) {
        return false;
    }
    do_draw_async_anim = false;
    async_anim_layer.clear();
    return true;
}
void cata_tiles::void_radiation_override()
{
    radiation_override.clear();
}
void cata_tiles::void_terrain_override()
{
    terrain_override.clear();
}
void cata_tiles::void_furniture_override()
{
    furniture_override.clear();
}
void cata_tiles::void_graffiti_override()
{
    graffiti_override.clear();
}
void cata_tiles::void_trap_override()
{
    trap_override.clear();
}
void cata_tiles::void_field_override()
{
    field_override.clear();
}
void cata_tiles::void_item_override()
{
    item_override.clear();
}
void cata_tiles::void_vpart_override()
{
    vpart_override.clear();
}
void cata_tiles::void_monster_override()
{
    monster_override.clear();
}

bool cata_tiles::has_draw_override( const tripoint_bub_ms &p ) const
{
    return radiation_override.find( p ) != radiation_override.end() ||
           terrain_override.find( p ) != terrain_override.end() ||
           furniture_override.find( p ) != furniture_override.end() ||
           graffiti_override.find( p ) != graffiti_override.end() ||
           trap_override.find( p ) != trap_override.end() ||
           field_override.find( p ) != field_override.end() ||
           item_override.find( p ) != item_override.end() ||
           vpart_override.find( p ) != vpart_override.end() ||
           monster_override.find( p ) != monster_override.end();
}

/* -- Animation Renders */
void cata_tiles::draw_explosion_frame()
{
    std::string exp_name = "explosion";
    int subtile = 0;
    int rotation = 0;

    for( int i = 1; i < exp_rad; ++i ) {
        subtile = corner;
        rotation = 0;

        draw_from_id_string( exp_name, exp_pos + point( -i, -i ),
                             subtile, rotation++, lit_level::LIT, nv_goggles_activated );
        draw_from_id_string( exp_name, exp_pos + point( -i, i ),
                             subtile, rotation++, lit_level::LIT, nv_goggles_activated );
        draw_from_id_string( exp_name, exp_pos + point( i, i ),
                             subtile, rotation++, lit_level::LIT, nv_goggles_activated );
        draw_from_id_string( exp_name, exp_pos + point( i, -i ),
                             subtile, rotation, lit_level::LIT, nv_goggles_activated );

        subtile = edge;
        for( int j = 1 - i; j < 0 + i; j++ ) {
            rotation = 0;
            draw_from_id_string( exp_name, exp_pos + point( j, -i ),
                                 subtile, rotation, lit_level::LIT, nv_goggles_activated );
            draw_from_id_string( exp_name, exp_pos + point( j, i ),
                                 subtile, rotation, lit_level::LIT, nv_goggles_activated );

            rotation = 1;
            draw_from_id_string( exp_name, exp_pos + point( -i, j ),
                                 subtile, rotation, lit_level::LIT, nv_goggles_activated );
            draw_from_id_string( exp_name, exp_pos + point( i, j ),
                                 subtile, rotation, lit_level::LIT, nv_goggles_activated );
        }
    }
}

void cata_tiles::draw_custom_explosion_frame()
{
    // TODO: Make the drawing code handle all the missing tiles: <^>v and *
    // TODO: Add more explosion tiles, like "strong explosion", so that it displays more info
    static const std::string exp_strong = "explosion";
    static const std::string exp_medium = "explosion_medium";
    static const std::string exp_weak = "explosion_weak";
    int subtile = 0;
    int rotation = 0;

    for( const auto &pr : custom_explosion_layer ) {
        const explosion_neighbors ngh = pr.second.neighborhood;
        const nc_color col = pr.second.color;

        switch( ngh ) {
            case N_NORTH:
            case N_SOUTH:
                subtile = edge;
                rotation = 1;
                break;
            case N_WEST:
            case N_EAST:
                subtile = edge;
                rotation = 0;
                break;
            case N_NORTH | N_SOUTH:
            case N_NORTH | N_SOUTH | N_WEST:
            case N_NORTH | N_SOUTH | N_EAST:
                subtile = edge;
                rotation = 1;
                break;
            case N_WEST | N_EAST:
            case N_WEST | N_EAST | N_NORTH:
            case N_WEST | N_EAST | N_SOUTH:
                subtile = edge;
                rotation = 0;
                break;
            case N_SOUTH | N_EAST:
                subtile = corner;
                rotation = 0;
                break;
            case N_NORTH | N_EAST:
                subtile = corner;
                rotation = 1;
                break;
            case N_NORTH | N_WEST:
                subtile = corner;
                rotation = 2;
                break;
            case N_SOUTH | N_WEST:
                subtile = corner;
                rotation = 3;
                break;
            case N_NO_NEIGHBORS:
            case N_WEST | N_EAST | N_NORTH | N_SOUTH:
                // Needs some special tile
                subtile = edge;
                break;
        }

        const tripoint_bub_ms &p = pr.first;
        std::string explosion_tile_id;
        // Use target sprite if exist, otherwise col will determine fallback sprite
        if( pr.second.tile_name &&
            find_tile_looks_like( *pr.second.tile_name, TILE_CATEGORY::NONE, "" ) ) {
            explosion_tile_id = *pr.second.tile_name;
        } else if( col == c_red ) {
            explosion_tile_id = exp_strong;
        } else if( col == c_yellow ) {
            explosion_tile_id = exp_medium;
        } else if( col == c_black ) {
            // c_black results in no fallback sprite
            return;
        } else {
            explosion_tile_id = exp_weak;
        }

        draw_from_id_string( explosion_tile_id, p, subtile, rotation, lit_level::LIT,
                             nv_goggles_activated );
    }
}
void cata_tiles::draw_bullet_frame()
{
    draw_from_id_string( bul_id, TILE_CATEGORY::BULLET, empty_string, bul_pos, 0, 0,
                         lit_level::LIT, false );
}
void cata_tiles::draw_hit_frame()
{
    const std::string hit_overlay = "animation_hit";

    for( const hit_animation &hit : hit_animations ) {
        const shared_ptr_fast<Creature> creature = hit.creature_ptr.lock();
        if( !creature ) {
            continue; // creature gone, skip this hit
        }
        const tripoint_bub_ms draw_pos = creature->pos_bub();

        draw_from_id_string( hit_overlay, draw_pos, 0, 0, lit_level::LIT, false );
    }
}
void cata_tiles::draw_line()
{
    map &here = get_map();

    if( line_trajectory.empty() ) {
        return;
    }
    static std::string line_overlay = "animation_line";
    if( !is_target_line || get_player_view().sees( here, line_pos ) ) {
        for( auto it = line_trajectory.begin(); it != line_trajectory.end() - 1; ++it ) {
            draw_from_id_string( line_overlay, *it, 0, 0, lit_level::LIT, false );
        }
    }

    draw_from_id_string( line_endpoint_id, line_trajectory.back(), 0, 0, lit_level::LIT, false );
}
void cata_tiles::draw_cursor()
{
    for( const tripoint_bub_ms &p : cursors ) {
        draw_from_id_string( "cursor", p, 0, 0, lit_level::LIT, false );
    }
}
void cata_tiles::draw_highlight()
{
    for( const tripoint_bub_ms &p : highlights ) {
        draw_from_id_string( "highlight", p, 0, 0, lit_level::LIT, false );
    }
}
void cata_tiles::draw_weather_frame()
{

    for( auto &vdrop : anim_weather.vdrops ) {
        // TODO: Z-level awareness if weather ever happens on anything but z-level 0.
        point p( vdrop.first, vdrop.second );
        if( !is_isometric() ) {
            // currently in ASCII screen coordinates
            const std::optional temp = tile_to_player( p );
            if( !temp.has_value() ) {
                continue;
            }
            p = temp.value();
        }
        const tripoint_bub_ms pos( point_bub_ms( p ), 0 );
        draw_from_id_string( weather_name, TILE_CATEGORY::WEATHER, empty_string, pos, 0, 0,
                             lit_level::LIT, nv_goggles_activated );
    }
}

void cata_tiles::draw_sct_frame( std::multimap<point, formatted_text> &overlay_strings )
{
    const bool use_font = get_option<bool>( "ANIMATION_SCT_USE_FONT" );
    tripoint_bub_ms player_pos = get_player_character().pos_bub();

    for( const scrollingcombattext::cSCT &sct : SCT.vSCT ) {
        const point iD( sct.getPosX(), sct.getPosY() );
        const int full_text_length = utf8_width( sct.getText() );

        point iOffset;

        for( int j = 0; j < 2; ++j ) {
            std::string sText = sct.getText( ( j == 0 ) ? "first" : "second" );
            int FG = msgtype_to_tilecolor( sct.getMsgType( ( j == 0 ) ? "first" : "second" ),
                                           sct.getStep() >= scrollingcombattext::iMaxSteps / 2 );

            if( use_font ) {
                const direction direction = sct.getDirection();
                // Compensate for string length offset added at SCT creation
                // (it will be readded using font size and proper encoding later).
                const int direction_offset = ( -displace_XY( direction ).x + 1 ) *
                                             full_text_length / 2;

                overlay_strings.emplace(
                    player_to_screen( iD + point_bub_ms( direction_offset, 0 ) ),
                    formatted_text( sText, FG, direction ) );
            } else {
                for( char &it : sText ) {
                    const std::string generic_id = get_ascii_tile_id( it, FG, -1 );

                    if( tileset_ptr->find_tile_type( generic_id ) ) {
                        draw_from_id_string( generic_id, TILE_CATEGORY::NONE, empty_string,
                                             iD + tripoint_bub_ms( point_bub_ms( iOffset ), player_pos.z() ),
                                             0, 0, lit_level::LIT, false );
                    }

                    if( is_isometric() ) {
                        iOffset.y++;
                    }
                    iOffset.x++;
                }
            }
        }
    }
}

void cata_tiles::draw_zones_frame()
{
    tripoint_bub_ms player_pos = get_player_character().pos_bub();
    for( int iY = zone_start.y(); iY <= zone_end.y(); ++ iY ) {
        for( int iX = zone_start.x(); iX <= zone_end.x(); ++iX ) {
            draw_from_id_string( "highlight", TILE_CATEGORY::NONE, empty_string,
                                 tripoint_bub_ms( iX, iY, player_pos.z() ) + zone_offset.xy(),
                                 0, 0, lit_level::LIT, false );
        }
    }

}

void cata_tiles::draw_async_anim()
{
    // game::draw_async_anim can be called multiple times, storing each animation to be played in async_anim_layer
    // Iterate through every tripoint-tileid pair in async_anim_layer
    for( const auto &anim : async_anim_layer ) {
        const tripoint_bub_ms p = anim.first;
        const std::string tile_id = anim.second;
        // Only draw if sprite found
        if( find_tile_looks_like( tile_id, TILE_CATEGORY::NONE, "" ) ) {
            draw_from_id_string( tile_id, p, 0, 0, lit_level::LIT, nv_goggles_activated );
        }
    }
}

void cata_tiles::draw_footsteps_frame( const tripoint_bub_ms &center )
{
    static const std::string id_footstep = "footstep";
    static const std::string id_footstep_above = "footstep_above";
    static const std::string id_footstep_below = "footstep_below";

    const tile_type *tl_above = tileset_ptr->find_tile_type( id_footstep_above );
    const tile_type *tl_below = tileset_ptr->find_tile_type( id_footstep_below );

    for( const tripoint_bub_ms &pos : sounds::get_footstep_markers() ) {
        if( pos.z() > center.z() && tl_above ) {
            draw_from_id_string( id_footstep_above, pos, 0, 0, lit_level::LIT, false );
        } else if( pos.z() < center.z() && tl_below ) {
            draw_from_id_string( id_footstep_below, pos, 0, 0, lit_level::LIT, false );
        } else {
            draw_from_id_string( id_footstep, pos, 0, 0, lit_level::LIT, false );
        }
    }
}
/* END OF ANIMATION FUNCTIONS */

void cata_tiles::tile_loading_report_dups()
{

    std::vector<std::string> dups_list;
    const std::unordered_set<std::string> &dups_set = tileset_ptr->get_duplicate_ids();
    std::copy( dups_set.begin(), dups_set.end(), std::back_inserter( dups_list ) );
    // NOLINTNEXTLINE(cata-use-localized-sorting)
    std::sort( dups_list.begin(), dups_list.end() );

    std::string res;
    for( const std::string &s : dups_list ) {
        res += s;
        res += " ";
    }
    DebugLog( D_INFO, DC_ALL ) << "Have duplicates: " << res;
}

void cata_tiles::init_light()
{
    g->reset_light_level();
}

void cata_tiles::get_terrain_orientation( const tripoint_bub_ms &p, int &rota, int &subtile,
        const std::map<tripoint_bub_ms, ter_id> &ter_override, const std::array<bool, 5> &invisible,
        const std::bitset<NUM_TERCONN> &rotate_group )
{
    map &here = get_map();
    const bool overridden = ter_override.find( p ) != ter_override.end();
    const auto ter = [&]( const tripoint_bub_ms & q, const bool invis ) -> ter_str_id {
        const auto override_it = ter_override.find( q );
        return override_it != ter_override.end() ? override_it->second.id() :
        ( !overridden || !invis ) ? here.ter( q ).id() : ter_str_id::NULL_ID();
    };

    // get terrain at x,y
    const ter_id &tid = ter( p, invisible[0] );
    if( tid == ter_str_id::NULL_ID() ) {
        subtile = 0;
        rota = 0;
        return;
    }

    // get terrain neighborhood
    const std::array<ter_id, 4> neighborhood = {
        ter( p + point::south, invisible[1] ),
        ter( p + point::east, invisible[2] ),
        ter( p + point::west, invisible[3] ),
        ter( p + point::north, invisible[4] )
    };

    char val = 0;

    // populate connection information
    for( int i = 0; i < 4; ++i ) {
        if( neighborhood[i] == tid ) {
            val += 1 << i;
        }
    }

    uint8_t rotation_targets = here.get_known_rotates_to( p, rotate_group, {} );
    get_rotation_and_subtile( val, rotation_targets, rota, subtile );
}

void cata_tiles::get_rotation_and_subtile( const char val, const char rot_to, int &rotation,
        int &subtile )
{
    const bool no_rotation = rot_to == CHAR_MAX;
    switch( val ) {
        // no connections
        case 0:
            subtile = unconnected;
            if( no_rotation ) {
                rotation = 0;
                break;
            }
            rotation = get_rotation_unconnected( rot_to );
            break;
        // all connections
        case 15:
            subtile = center;
            rotation = 0;
            break;
        // end pieces
        // rotations:
        //
        // --> edge index
        // Nw, Ws, Sw, Es,
        // Ne, Wn, Se, En,  |
        // N+, W+, S+, E+,  V  get_rotation_... return index
        // N-, W-, S-, E-
        //
        // (Nw = north end piece, rotated to west)
        case 8:
            // vertical end piece S
            subtile = end_piece;
            if( no_rotation ) {
                rotation = 2;
                break;
            }
            rotation = 2 + 4 * get_rotation_edge_ns( rot_to );
            break;
        case 4:
            // horizontal end piece E
            subtile = end_piece;
            if( no_rotation ) {
                rotation = 1;
                break;
            }
            rotation = 1 + 4 * get_rotation_edge_ew( rot_to );
            break;
        case 2:
            // horizontal end piece W
            subtile = end_piece;
            if( no_rotation ) {
                rotation = 3;
                break;
            }
            rotation = 3 + 4 * get_rotation_edge_ew( rot_to );
            break;
        case 1:
            // vertical end piece N
            subtile = end_piece;
            if( no_rotation ) {
                rotation = 0;
                break;
            }
            rotation = 4 * get_rotation_edge_ns( rot_to );
            break;
        // edges
        // rotations:
        //
        // --> edge index
        // NSw, EWs,
        // NSe, EWn,  |
        // NS+, EW+,  V  get_rotation_... return index
        // NS-, EW-,
        //
        // (NSw = north-south edge, rotated to west)
        case 9:
            // vertical edge
            subtile = edge;
            if( no_rotation ) {
                rotation = 0;
                break;
            }
            rotation = 2 * get_rotation_edge_ns( rot_to );
            break;
        case 6:
            // horizontal edge
            subtile = edge;
            if( no_rotation ) {
                rotation = 1;
                break;
            }
            rotation = 1 + 2 * get_rotation_edge_ew( rot_to );
            break;
        // corners
        case 12:
            subtile = corner;
            rotation = 2;
            break;
        case 10:
            subtile = corner;
            rotation = 3;
            break;
        case 3:
            subtile = corner;
            rotation = 0;
            break;
        case 5:
            subtile = corner;
            rotation = 1;
            break;
        // all t_connections
        case 14:
            subtile = t_connection;
            rotation = 2;
            break;
        case 11:
            subtile = t_connection;
            rotation = 3;
            break;
        case 7:
            subtile = t_connection;
            rotation = 0;
            break;
        case 13:
            subtile = t_connection;
            rotation = 1;
            break;
    }
}

int cata_tiles::get_rotation_edge_ns( const char rot_to )
{
    if( ( rot_to & static_cast<int>( NEIGHBOUR::EAST ) ) == static_cast<int>( NEIGHBOUR::EAST ) ) {
        if( ( rot_to & static_cast<int>( NEIGHBOUR::WEST ) ) == static_cast<int>( NEIGHBOUR::WEST ) ) {
            // EW
            return 2;
        } else {
            // Ew
            return 1;
        }
    } else { // east -
        if( ( rot_to & static_cast<int>( NEIGHBOUR::WEST ) ) == static_cast<int>( NEIGHBOUR::WEST ) ) {
            // eW
            return 0;
        } else {
            // ew
            return 3;
        }
    }
}

int cata_tiles::get_rotation_edge_ew( const char rot_to )
{
    if( ( rot_to & static_cast<int>( NEIGHBOUR::NORTH ) ) == static_cast<int>( NEIGHBOUR::NORTH ) ) {
        if( ( rot_to & static_cast<int>( NEIGHBOUR::SOUTH ) ) == static_cast<int>( NEIGHBOUR::SOUTH ) ) {
            // NS
            return 2;
        } else {
            // Ns
            return 1;
        }
    } else { // north -
        if( ( rot_to & static_cast<int>( NEIGHBOUR::SOUTH ) ) == static_cast<int>( NEIGHBOUR::SOUTH ) ) {
            // nS
            return 0;
        } else {
            // ns
            return 3;
        }
    }
}

int cata_tiles::get_rotation_unconnected( const char rot_to )
{
    int rotation = 0;
    switch( rot_to ) {
        // Catch no and all first for performance; these are the last sprites!
        case 0: // NONE
            rotation = 15;
            break;
        case 15: // ALL
            rotation = 12;
            break;

        // Cases for single tile to rotate to -> easy
        case static_cast<int>( NEIGHBOUR::NORTH ):
            rotation = 2;
            break;
        case static_cast<int>( NEIGHBOUR::EAST ):
            rotation = 1;
            break;
        case static_cast<int>( NEIGHBOUR::SOUTH ):
            rotation = 0;
            break;
        case static_cast<int>( NEIGHBOUR::WEST ):
            rotation = 3;
            break;
        // Two tiles, resulting in diagonal
        case 10: // NE
            rotation = 6;
            break;
        case 3: // SE
            rotation = 5;
            break;
        case 5: // SW
            rotation = 4;
            break;
        case 12: // NW
            rotation = 7;
            break;
        // Cases for three tiles to rotate to -> easy
        // Arranged to fallback / modulo to fitting index 0-4
        case 14: // 3 but south --> modulo = north
            rotation = 10;
            break;
        case 11: // 3 but west --> modulo = east
            rotation = 9;
            break;
        case 7: // 3 but north --> modulo = south
            rotation = 8;
            break;
        case 13: // 3 but east --> modulo = west
            rotation = 11;
            break;
        // Two opposing tiles, (No tiles, all tiles; see first cases)
        case 9: // N-S
            rotation = 14;
            break;
        case 6: // E-W
            rotation = 13;
            break;
    }

    return rotation;
}

void cata_tiles::get_connect_values( const tripoint_bub_ms &p, int &subtile, int &rotation,
                                     const std::bitset<NUM_TERCONN> &connect_group,
                                     const std::bitset<NUM_TERCONN> &rotate_to_group,
                                     const std::map<tripoint_bub_ms, ter_id> &ter_override )
{
    map &here = get_map();

    uint8_t connections = here.get_known_connections( p, connect_group, ter_override );
    uint8_t rotation_targets = here.get_known_rotates_to( p, rotate_to_group, ter_override );
    get_rotation_and_subtile( connections, rotation_targets, rotation, subtile );
}

void cata_tiles::get_furn_connect_values( const tripoint_bub_ms &p, int &subtile, int &rotation,
        const std::bitset<NUM_TERCONN> &connect_group, const std::bitset<NUM_TERCONN> &rotate_to_group,
        const std::map<tripoint_bub_ms, furn_id> &furn_override )
{
    map &here = get_map();

    uint8_t connections = here.get_known_connections_f( p, connect_group, furn_override );
    uint8_t rotation_targets = here.get_known_rotates_to_f( p, rotate_to_group, {}, {} );
    get_rotation_and_subtile( connections, rotation_targets, rotation, subtile );
}

void cata_tiles::get_tile_values( const int t, const std::array<int, 4> &tn, int &subtile,
                                  int &rotation, const char rotation_targets )
{
    std::array<bool, 4> connects;
    char val = 0;
    for( int i = 0; i < 4; ++i ) {
        connects[i] = ( tn[i] == t );
        if( connects[i] ) {
            val += 1 << i;
        }
    }
    get_rotation_and_subtile( val, rotation_targets, rotation, subtile );
}

void cata_tiles::get_tile_values_with_ter(
    const tripoint_bub_ms &p, const int t, const std::array<int, 4> &tn, int &subtile, int &rotation,
    const std::bitset<NUM_TERCONN> &rotate_to_group )
{
    map &here = get_map();
    uint8_t rotation_targets = here.get_known_rotates_to_f( p, rotate_to_group, {} );
    //check if furniture should connect to itself
    if( here.has_flag( ter_furn_flag::TFLAG_NO_SELF_CONNECT, p ) ||
        here.has_flag( ter_furn_flag::TFLAG_ALIGN_WORKBENCH, p ) ) {
        //if we don't ever connect to ourself just return unconnected to be used further
        get_rotation_and_subtile( 0, rotation_targets, rotation, subtile );
    } else {
        //if we do connect to ourself (tables, counters etc.) calculate based on neighbours
        get_tile_values( t, tn, subtile, rotation, rotation_targets );
    }
    // calculate rotation for unconnected tiles based on surrounding walls
    // if not any rotates_to neighbours
    if( subtile == unconnected && ( rotation_targets == 0 || rotation_targets == CHAR_MAX ) ) {
        int val = 0;
        bool use_furniture = false;

        if( here.has_flag( ter_furn_flag::TFLAG_ALIGN_WORKBENCH, p ) ) {
            for( int i = 0; i < 4; ++i ) {
                // align to furniture that has the workbench quality
                const tripoint_bub_ms &pt = p + four_adjacent_offsets[i];
                if( here.has_furn( pt ) && here.furn( pt ).obj().workbench ) {
                    val += 1 << i;
                    use_furniture = true;
                }
            }
        }
        // if still unaligned, try aligning to walls
        if( val == 0 ) {
            for( int i = 0; i < 4; ++i ) {
                const tripoint_bub_ms &pt = p + four_adjacent_offsets[i];
                if( here.has_flag( ter_furn_flag::TFLAG_WALL, pt ) ||
                    here.has_flag( ter_furn_flag::TFLAG_WINDOW, pt ) ||
                    here.has_flag( ter_furn_flag::TFLAG_DOOR, pt ) ) {
                    val += 1 << i;
                }
            }
        }

        switch( val ) {
            case 4:    // south wall
            case 14:   // north opening T
                rotation = 2;
                break;
            case 2:    // east wall
            case 6:    // southeast corner
            case 5:    // E/W corridor
            case 7:    // east opening T
                rotation = 1;
                break;
            case 8:    // west wall
            case 12:   // southwest corner
            case 13:   // west opening T
                rotation = 3;
                break;
            case 0:    // no walls
            case 1:    // north wall
            case 3:    // northeast corner
            case 9:    // northwest corner
            case 10:   // N/S corridor
            case 11:   // south opening T
            case 15:   // surrounded
            default:   // just in case
                rotation = rotate_to_group.none() ? 0 : 15;
                break;
        }

        //
        if( use_furniture ) {
            rotation = ( rotation + 2 ) % 4;
        }
    }
}

void cata_tiles::do_tile_loading_report()
{
    DebugLog( D_INFO, DC_ALL ) << "Loaded tileset: " << tileset_ptr->get_tileset_id();

    if( !g->is_core_data_loaded() ) {
        // There's nothing to do anymore without the core data.
        return;
    }

    tile_loading_report_seq_types( vehicles::parts::get_all(), TILE_CATEGORY::VEHICLE_PART, "vp_" );
    tile_loading_report_count<ter_t>( ter_t::count(), TILE_CATEGORY::TERRAIN );

    std::map<itype_id, const itype *> items;
    for( const itype *e : item_controller->all() ) {
        items.emplace( e->get_id(), e );
    }
    tile_loading_report_map( items, TILE_CATEGORY::ITEM );

    tile_loading_report_count<furn_t>( furn_t::count(), TILE_CATEGORY::FURNITURE );
    tile_loading_report_count<trap>( trap::count(), TILE_CATEGORY::TRAP );
    tile_loading_report_count<field_type>( field_type::count(), TILE_CATEGORY::FIELD );

    // TODO: LIGHTING

    tile_loading_report_seq_types( MonsterGenerator::generator().get_all_mtypes(),
                                   TILE_CATEGORY::MONSTER );

    // TODO: BULLET
    // TODO: HIT_ENTITY
    std::vector<std::string> weather_overlays;
    for( const weather_type &weather : weather_types::get_all() ) {
        weather_overlays.emplace_back( weather.tiles_animation );
    }
    std::sort( weather_overlays.begin(), weather_overlays.end() );
    weather_overlays.erase( std::unique( weather_overlays.begin(), weather_overlays.end() ),
                            weather_overlays.end() );
    tile_loading_report_seq_ids( weather_overlays, TILE_CATEGORY::WEATHER );
    tile_loading_report_seq_types( weather_types::get_all(), TILE_CATEGORY::OVERMAP_WEATHER );

    std::vector<oter_type_str_id> oter_types;
    for( const oter_t &oter : overmap_terrains::get_all() ) {
        oter_types.push_back( oter.get_type_id() );
    }
    std::sort( oter_types.begin(), oter_types.end() );
    oter_types.erase( std::unique( oter_types.begin(), oter_types.end() ), oter_types.end() );
    tile_loading_report_seq_ids( oter_types, TILE_CATEGORY::OVERMAP_TERRAIN );

    std::vector<std::string> oter_vision_levels;
    for( const oter_vision &level : oter_vision::get_all() ) {
        oter_vision_levels.push_back( level.get_id().str() + "$" +
                                      io::enum_to_string( om_vision_level::details ) );
        oter_vision_levels.push_back( level.get_id().str() + "$" +
                                      io::enum_to_string( om_vision_level::outlines ) );
        oter_vision_levels.push_back( level.get_id().str() + "$" +
                                      io::enum_to_string( om_vision_level::vague ) );
    }
    tile_loading_report_seq_ids( oter_vision_levels, TILE_CATEGORY::OVERMAP_VISION_LEVEL );

    std::vector<map_extra_id> map_extra_ids = MapExtras::get_all_function_names();
    map_extra_ids.erase(
        std::remove_if( map_extra_ids.begin(), map_extra_ids.end(),
    []( const map_extra_id & id ) {
        return id->visibility == map_extra_visibility::none;
    } ), map_extra_ids.end() );
    tile_loading_report_seq_ids( map_extra_ids, TILE_CATEGORY::MAP_EXTRA );

    // TODO: OVERMAP_NOTE

    static_assert( static_cast<int>( TILE_CATEGORY::last ) == 18,
                   "If you add more tile categories then update this tile loading report and then "
                   "increment the value in this static_assert accordingly" );

    tile_loading_report_dups();

    // needed until DebugLog ostream::flush bugfix lands
    DebugLog( D_INFO, DC_ALL );
}

template<typename Iter, typename Func>
void cata_tiles::lr_generic( Iter begin, Iter end, Func id_func, TILE_CATEGORY category,
                             const std::string &prefix )
{
    std::string missing_list;
    std::string missing_with_looks_like_list;
    for( ; begin != end; ++begin ) {
        const std::string id_string = id_func( begin );

        if( !tileset_ptr->find_tile_type( prefix + id_string ) &&
            !find_tile_looks_like( id_string, category, "" ) ) {
            missing_list.append( id_string + " " );
        } else if( !tileset_ptr->find_tile_type( prefix + id_string ) ) {
            missing_with_looks_like_list.append( id_string + " " );
        }
    }
    const std::string &category_name = TILE_CATEGORY_IDS[static_cast<size_t>( category )];
    DebugLog( D_INFO, DC_ALL ) << "Missing " << category_name << ": " << missing_list;
    DebugLog( D_INFO, DC_ALL ) << "Missing " << category_name <<
                               " (but looks_like tile exists): " << missing_with_looks_like_list;
}

template <typename maptype>
void cata_tiles::tile_loading_report_map( const maptype &tiletypemap, TILE_CATEGORY category,
        const std::string &prefix )
{
    lr_generic( tiletypemap.begin(), tiletypemap.end(),
    []( const decltype( tiletypemap.begin() ) & v ) {
        // c_str works for std::string and for string_id!
        return v->first.c_str();
    }, category, prefix );
}

template <typename Sequence>
void cata_tiles::tile_loading_report_seq_types( const Sequence &tiletypes, TILE_CATEGORY category,
        const std::string &prefix )
{
    lr_generic( tiletypes.begin(), tiletypes.end(),
    []( const decltype( tiletypes.begin() ) & v ) {
        return v->id.c_str();
    }, category, prefix );
}

template <typename Sequence>
void cata_tiles::tile_loading_report_seq_ids( const Sequence &tiletypes, TILE_CATEGORY category,
        const std::string &prefix )
{
    lr_generic( tiletypes.begin(), tiletypes.end(),
    []( const decltype( tiletypes.begin() ) & v ) {
        // c_str works for std::string and for string_id!
        return v->c_str();
    }, category, prefix );
}

template <typename base_type>
void cata_tiles::tile_loading_report_count( const size_t count, TILE_CATEGORY category,
        const std::string &prefix )
{
    lr_generic( static_cast<size_t>( 0 ), count,
    []( const size_t i ) {
        return int_id<base_type>( i ).id().str();
    }, category, prefix );
}

std::vector<options_manager::id_and_option> cata_tiles::build_renderer_list()
{
    std::vector<options_manager::id_and_option> renderer_names;
    std::vector<options_manager::id_and_option> default_renderer_names = {
#   if defined(_WIN32)
        { "direct3d", to_translation( "direct3d" ) },
#   endif
        { "software", to_translation( "software" ) },
        { "opengl", to_translation( "opengl" ) },
        { "opengles2", to_translation( "opengles2" ) },
    };
    const int numRenderDrivers = GetNumRenderDrivers();
    for( int ii = 0; ii < numRenderDrivers; ii++ ) {
        const char *name = GetRenderDriverName( ii );
        // First default renderer name we will put first on the list. We can use it later as
        // default value.
        if( name == default_renderer_names.front().first ) {
            renderer_names.emplace( renderer_names.begin(), default_renderer_names.front() );
        } else {
            renderer_names.emplace_back( name, no_translation( name ) );
        }
    }
    DebugLog( D_INFO, DC_ALL ) << "SDL render devices: " << enumerate_as_string( renderer_names,
    []( const options_manager::id_and_option & iao ) {
        return iao.first;
    }, enumeration_conjunction::none );

    return renderer_names.empty() ? default_renderer_names : renderer_names;
}

std::vector<options_manager::id_and_option> cata_tiles::build_gpu_backend_list()
{
    static const std::map<std::string, translation> known_names = {
        { "direct3d12", to_translation( "GPU backend", "Direct3D 12" ) },
        { "metal", to_translation( "GPU backend", "Metal" ) },
        { "vulkan", to_translation( "GPU backend", "Vulkan" ) },
    };
    std::vector<options_manager::id_and_option> backends = {
        { "auto", to_translation( "GPU backend", "Automatic" ) }
    };
    const int num_drivers = GetNumGPUDrivers();
    for( int i = 0; i < num_drivers; i++ ) {
        const std::string name = GetGPUDriverName( i );
        if( name.empty() ) {
            continue;
        }
        const auto known = known_names.find( name );
        backends.emplace_back( name, known != known_names.end() ? known->second : no_translation( name ) );
    }
    return backends;
}

std::vector<options_manager::id_and_option> cata_tiles::build_display_list()
{
    std::vector<options_manager::id_and_option> display_names;
    std::vector<options_manager::id_and_option> default_display_names = {
        { "0", to_translation( "Display 0" ) }
    };

    const int numdisplays = GetNumVideoDisplays();
    display_names.reserve( numdisplays );
    for( int i = 0 ; i < numdisplays ; i++ ) {
        display_names.emplace_back( std::to_string( i ),
                                    no_translation( GetDisplayName( i ) ) );
    }

    return display_names.empty() ? default_display_names : display_names;
}

#endif // SDL_TILES
