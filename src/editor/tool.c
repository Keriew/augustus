#include "tool.h"

#include "assets/assets.h"
#include "building/building.h"
#include "building/connectable.h"
#include "building/image.h"
#include "building/construction_routed.h"
#include "core/image.h"
#include "core/image_group.h"
#include "core/image_group_editor.h"
#include "core/random.h"
#include "editor/tool_restriction.h"
#include "game/undo.h"
#include "map/bridge.h"
#include "map/building.h"
#include "map/building_tiles.h"
#include "map/elevation.h"
#include "map/grid.h"
#include "map/image_context.h"
#include "map/property.h"
#include "map/routing.h"
#include "map/routing_terrain.h"
#include "map/tiles.h"
#include "map/terrain.h"
#include "scenario/editor.h"
#include "scenario/editor_events.h"
#include "scenario/editor_map.h"
#include "scenario/property.h"
#include "city/warning.h"
#include "widget/map_editor.h"
#include "widget/minimap.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TERRAIN_PAINT_MASK ~(TERRAIN_TREE | TERRAIN_ROCK | TERRAIN_WATER | TERRAIN_BUILDING |\
                            TERRAIN_SHRUB | TERRAIN_GARDEN | TERRAIN_ROAD | TERRAIN_MEADOW |\
                            TERRAIN_SHALLOW_WATER | TERRAIN_MARSHLAND | TERRAIN_BEACH | TERRAIN_HILL)

static struct {
    int active;
    tool_type type;
    int id;
    int brush_size;
    int build_in_progress;
    int start_elevation;
    map_tile start_tile;
    grid_slice *land_selection; // selection being edited right now
    void (*selection_callback)(grid_slice *selection);
    void (*single_selection_callback)(int grid_offset);
    int found_custom_earthquake;
} data = { 0, TOOL_GRASS, 0, 3, 0, 0, {0}, NULL, 0, 0, 0 };

tool_type editor_tool_type(void)
{
    return data.type;
}

int editor_tool_id(void)
{
    return data.id;
}

int editor_tool_is_active(void)
{
    return data.active;
}

void editor_tool_deactivate(void)
{
    if (data.selection_callback && data.type == TOOL_SELECT_LAND) {
        data.active = 0;
        data.selection_callback(data.land_selection);
    } else
        if (editor_tool_is_updatable() && data.build_in_progress) {
            game_undo_restore_map(1);
            data.build_in_progress = 0;
        } else {
            data.active = 0;
        }
}

void editor_tool_set_type(tool_type type)
{
    editor_tool_set_with_id(type, 0);
    if (type == TOOL_SELECT_LAND) {
        data.land_selection = map_grid_get_grid_slice(0, 0); // empty selection
    }
}

void editor_tool_clear_selection_callback(void)
{
    data.selection_callback = 0;
    data.single_selection_callback = 0;
}

void editor_tool_set_with_id(tool_type type, int id)
{
    data.active = 1;
    data.type = type;
    data.id = id;
}

int editor_tool_brush_size(void)
{
    return data.brush_size;
}

void editor_tool_set_brush_size(int size)
{
    data.brush_size = size;
}

void editor_tool_foreach_brush_tile(void (*callback)(const void *user_data, int dx, int dy), const void *user_data)
{
    if (data.type == TOOL_RAISE_LAND || data.type == TOOL_LOWER_LAND) {
        for (int dy = -data.brush_size + 1; dy < data.brush_size; dy++) {
            for (int dx = -data.brush_size + 1; dx < data.brush_size; dx++) {
                callback(user_data, dx, dy);
            }
        }
    } else {
        for (int dy = -data.brush_size + 1; dy < data.brush_size; dy++) {
            for (int dx = -data.brush_size + 1; dx < data.brush_size; dx++) {
                int steps = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
                if (steps < data.brush_size) {
                    callback(user_data, dx, dy);
                }
            }
        }
    }
}

int editor_tool_is_updatable(void)
{
    return data.type == TOOL_ROAD || data.type == TOOL_SELECT_LAND ||
           data.type == TOOL_NATIVE_PALISADE ||
           data.type == TOOL_LOW_BRIDGE || data.type == TOOL_SHIP_BRIDGE;
}

int editor_tool_is_in_use(void)
{
    return data.build_in_progress;
}

void editor_tool_start_use(const map_tile *tile)
{
    if (!data.active) {
        return;
    }
    data.build_in_progress = 1;
    data.start_elevation = map_elevation_at(tile->grid_offset);
    data.start_tile = *tile;
    if (editor_tool_is_updatable()) {
        game_undo_start_build(BUILDING_ROAD);
        map_routing_update_land();
    }
}

int editor_tool_is_brush(void)
{
    switch (data.type) {
        case TOOL_GRASS:
        case TOOL_TREES:
        case TOOL_WATER:
        case TOOL_SHALLOW:
        case TOOL_SHRUB:
        case TOOL_ROCKS:
        case TOOL_MEADOW:
        case TOOL_MARSHLAND:
        case TOOL_BEACH:
        case TOOL_HILLS:
        case TOOL_NATIVE_RUINS:
        case TOOL_RAISE_LAND:
        case TOOL_LOWER_LAND:
        case TOOL_EARTHQUAKE_CUSTOM:
        case TOOL_EARTHQUAKE_CUSTOM_REMOVE:
        case TOOL_OUTSKIRTS:
        case TOOL_OUTSKIRTS_REMOVE:
            return 1;
        default:
            return 0;
    }
}

static int raise_land_tile(int x, int y, int grid_offset, int terrain)
{
    int elevation = map_elevation_at(grid_offset);
    if (elevation < 5 && elevation == data.start_elevation) {
        if (!(terrain & (TERRAIN_ACCESS_RAMP | TERRAIN_ELEVATION))) {
            map_property_set_multi_tile_size(grid_offset, 1);
            map_elevation_set(grid_offset, elevation + 1);
            terrain &= ~(TERRAIN_WATER | TERRAIN_BUILDING | TERRAIN_GARDEN | TERRAIN_ROAD | TERRAIN_MARSHLAND |
                TERRAIN_HILL);
        }
    }
    return terrain;
}

static int lower_land_tile(int x, int y, int grid_offset, int terrain)
{
    if (terrain & TERRAIN_ACCESS_RAMP) {
        terrain |= TERRAIN_ELEVATION;
        terrain &= ~(TERRAIN_ACCESS_RAMP);
        map_property_set_multi_tile_size(grid_offset, 1);
        map_property_set_multi_tile_xy(grid_offset, 0, 0, 1);
    }
    int elevation = map_elevation_at(grid_offset);
    if (elevation <= 0) {
        terrain &= ~(TERRAIN_ELEVATION);
    } else if (elevation == data.start_elevation) {
        terrain &= ~(TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP);
        map_elevation_set(grid_offset, elevation - 1);
    }
    return terrain;
}

static void add_terrain(const void *tile_data, int dx, int dy)
{
    const map_tile *tile = (const map_tile *) tile_data;
    int x = tile->x + dx;
    int y = tile->y + dy;
    if (!map_grid_is_inside(x, y, 1)) {
        return;
    }
    int grid_offset = tile->grid_offset + map_grid_delta(dx, dy);
    int terrain = map_terrain_get(grid_offset);
    if (data.type != TOOL_EARTHQUAKE_CUSTOM && data.type != TOOL_EARTHQUAKE_CUSTOM_REMOVE &&
        data.type != TOOL_OUTSKIRTS && data.type != TOOL_OUTSKIRTS_REMOVE) {
        if (terrain & TERRAIN_BUILDING) {
            // Fetch id before the tiles get cleared
            unsigned int building_id = map_building_at(grid_offset);
            building *b = building_get(building_id);
            if (building_id && building_type_is_bridge(b->type)) {
                // Remove the whole bridge, not only this tile
                map_bridge_remove(grid_offset, 0);
            } else {
                map_building_tiles_remove(0, x, y);
            }
            if (building_id) {
                // Delete the building too, otherwise palisades get their image back on connection updates
                // and bridges stay in memory (no game tick in the editor to clean them up)
                building_delete(b);
            }
            terrain = map_terrain_get(grid_offset);
        }
        if (!(terrain & (TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP | TERRAIN_ROAD))) {
            map_property_clear_multi_tile_xy(grid_offset);
        }
    }
    if (terrain & TERRAIN_RUBBLE) {
        map_terrain_remove(grid_offset, TERRAIN_RUBBLE);
        terrain = map_terrain_get(grid_offset);
    }

    if (map_property_is_future_earthquake(grid_offset)) {
        data.found_custom_earthquake += 1;
    }

    switch (data.type) {
        case TOOL_GRASS:
            terrain &= TERRAIN_PAINT_MASK;
            break;
        case TOOL_TREES:
            if (!(terrain & TERRAIN_TREE)) {
                terrain &= TERRAIN_PAINT_MASK;
                terrain |= TERRAIN_TREE;
            }
            break;
        case TOOL_ROCKS:
            if (!(terrain & TERRAIN_ROCK)) {
                terrain &= TERRAIN_PAINT_MASK;
                terrain |= TERRAIN_ROCK;
                map_property_clear_future_earthquake(grid_offset);
            }
            break;
        case TOOL_WATER:
            if (!(terrain & TERRAIN_ELEVATION_ROCK) &&
                (!(terrain & TERRAIN_WATER) ||
                (terrain & (TERRAIN_SHALLOW_WATER | TERRAIN_MARSHLAND | TERRAIN_BEACH)))) {
                terrain &= TERRAIN_PAINT_MASK;
                terrain |= TERRAIN_WATER;
                map_property_clear_future_earthquake(grid_offset);
            }
            break;
        case TOOL_SHALLOW:
            if (!(terrain & TERRAIN_ELEVATION_ROCK)) {
                terrain &= TERRAIN_PAINT_MASK;
                terrain |= TERRAIN_WATER | TERRAIN_SHALLOW_WATER;
                map_property_clear_future_earthquake(grid_offset);
            }
            break;
        case TOOL_SHRUB:
            if (!(terrain & TERRAIN_SHRUB)) {
                terrain &= TERRAIN_PAINT_MASK;
                terrain |= TERRAIN_SHRUB;
            }
            break;
        case TOOL_MEADOW:
            if (!(terrain & TERRAIN_MEADOW)) {
                terrain &= TERRAIN_PAINT_MASK;
                terrain |= TERRAIN_MEADOW;
            }
            break;
        case TOOL_MARSHLAND:
            // Marsh is an OVERLAY: it adds the TERRAIN_MARSHLAND flag and is drawn on top of the
            // native terrain tile (land / water / coast), which keeps its own image and autotiling.
            // Marsh and beach are mutually exclusive overlays, so placing marsh removes any beach.
            if (!(terrain & TERRAIN_MARSHLAND) && !(terrain & TERRAIN_ELEVATION_ROCK)) {
                terrain &= ~(TERRAIN_TREE | TERRAIN_ROCK | TERRAIN_SHRUB | TERRAIN_GARDEN | TERRAIN_BEACH | TERRAIN_HILL);
                terrain |= TERRAIN_MARSHLAND;
            }
            break;
        case TOOL_BEACH:
            if (!(terrain & TERRAIN_BEACH) && !(terrain & TERRAIN_ELEVATION_ROCK)) {
                terrain &= ~(TERRAIN_TREE | TERRAIN_ROCK | TERRAIN_SHRUB | TERRAIN_GARDEN | TERRAIN_MARSHLAND | TERRAIN_HILL);
                terrain |= TERRAIN_BEACH;
            }
            break;
        case TOOL_HILLS:
            if (!(terrain & (TERRAIN_HILL | TERRAIN_ELEVATION | TERRAIN_ACCESS_RAMP))) {
                terrain &= TERRAIN_PAINT_MASK;
                terrain |= TERRAIN_HILL;
                map_property_clear_future_earthquake(grid_offset);
            }
            break;
        case TOOL_NATIVE_RUINS:
            if (!(terrain & TERRAIN_RUBBLE)) {
                terrain &= TERRAIN_PAINT_MASK;
                terrain |= TERRAIN_RUBBLE;
            }
            break;
        case TOOL_RAISE_LAND:
            terrain = raise_land_tile(x, y, grid_offset, terrain);
            break;
        case TOOL_LOWER_LAND:
            terrain = lower_land_tile(x, y, grid_offset, terrain);
            break;
        case TOOL_EARTHQUAKE_CUSTOM:
            if (editor_tool_can_place_custom_earthquake(tile)) {
                map_property_mark_future_earthquake(grid_offset);
            }
            break;
        case TOOL_EARTHQUAKE_CUSTOM_REMOVE:
            map_property_clear_future_earthquake(grid_offset);
            break;
        case TOOL_OUTSKIRTS:
            map_property_mark_outskirts(grid_offset);
            break;
        case TOOL_OUTSKIRTS_REMOVE:
            map_property_clear_outskirts(grid_offset);
        default:
            break;
    }
    map_terrain_set(grid_offset, terrain);
}

void editor_tool_update_use(const map_tile *tile)
{
    if (!data.build_in_progress) {
        return;
    }
    if (data.type == TOOL_ROAD) {
        building_construction_place_road(1, data.start_tile.x, data.start_tile.y, tile->x, tile->y);
        return;
    }
    if (!editor_tool_is_brush()) {
        return;
    }

    data.found_custom_earthquake = 0;

    editor_tool_foreach_brush_tile(add_terrain, tile);

    int x_min = tile->x - data.brush_size;
    int x_max = tile->x + data.brush_size;
    int y_min = tile->y - data.brush_size;
    int y_max = tile->y + data.brush_size;
    switch (data.type) {
        case TOOL_GRASS:
            map_image_context_reset_water();
            map_tiles_update_region_water(x_min, y_min, x_max, y_max);
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_empty_land(x_min, y_min, x_max, y_max);
            map_tiles_update_region_meadow(x_min, y_min, x_max, y_max);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_TREES:
            map_image_context_reset_water();
            map_tiles_update_region_water(x_min, y_min, x_max, y_max);
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_trees(x_min, y_min, x_max, y_max);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_WATER:
        case TOOL_SHALLOW:
        case TOOL_ROCKS:
            map_image_context_reset_water();
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_water(x_min, y_min, x_max, y_max);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_SHRUB:
            map_image_context_reset_water();
            map_tiles_update_region_water(x_min, y_min, x_max, y_max);
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_shrub(x_min, y_min, x_max, y_max);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_MEADOW:
            map_image_context_reset_water();
            map_tiles_update_region_water(x_min, y_min, x_max, y_max);
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_meadow(x_min, y_min, x_max, y_max);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_MARSHLAND:
            map_image_context_reset_water();
            map_tiles_update_region_water(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_empty_land(x_min, y_min, x_max, y_max);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_BEACH:
            map_image_context_reset_water();
            map_tiles_update_region_water(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_empty_land(x_min, y_min, x_max, y_max);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_HILLS:
            map_image_context_reset_water();
            map_tiles_update_region_water(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_empty_land(x_min, y_min, x_max, y_max);
            map_tiles_update_region_meadow(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_NATIVE_RUINS:
            // Rubble doesn't need terrain updates, just refresh the rubble graphics
            map_tiles_update_region_rubble(x_min, y_min, x_max, y_max);
            break;
        case TOOL_RAISE_LAND:
        case TOOL_LOWER_LAND:
            map_image_context_reset_water();
            map_image_context_reset_elevation();
            map_tiles_update_all_elevation_editor();
            map_tiles_update_region_water(x_min, y_min, x_max, y_max);
            map_tiles_update_region_trees(x_min, y_min, x_max, y_max);
            map_tiles_update_region_shrub(x_min, y_min, x_max, y_max);
            map_tiles_update_all_rocks();
            map_tiles_update_all_hills();
            map_tiles_update_region_empty_land(x_min, y_min, x_max, y_max);
            map_tiles_update_region_meadow(x_min, y_min, x_max, y_max);
            map_tiles_update_region_marshland(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            map_tiles_update_region_beach(x_min - 1, y_min - 1, x_max + 1, y_max + 1);
            break;
        case TOOL_EARTHQUAKE_CUSTOM:
        {
            int max_tiles_covered_by_brush = 2 * data.brush_size * data.brush_size - 2 * data.brush_size + 1;
            if (data.found_custom_earthquake < max_tiles_covered_by_brush) {
                widget_map_editor_custom_earthquake_request_refresh();
            }
            break;
        }
        case TOOL_EARTHQUAKE_CUSTOM_REMOVE:
            if (data.found_custom_earthquake) {
                widget_map_editor_custom_earthquake_request_refresh();
            }
            break;
        default:
            break;
    }
    // Brushes may have removed palisades: refresh the images of the remaining ones
    building_connectable_update_connections();

    scenario_editor_set_as_unsaved();
    widget_minimap_invalidate();
}

static void place_earthquake_flag(const map_tile *tile)
{
    int warning = 0;
    if (editor_tool_can_place_flag(data.type, tile, &warning)) {
        if (scenario_editor_earthquake_severity()) {
            scenario_editor_set_earthquake_point(tile->x, tile->y);
        } else {
            city_warning_show(WARNING_EDITOR_NO_EARTHQUAKE_SCHEDULED, NEW_WARNING_SLOT);
        }
    } else {
        city_warning_show(warning, NEW_WARNING_SLOT);
    }
}

static void place_flag(const map_tile *tile, void (*update)(int x, int y))
{
    int warning = 0;
    if (editor_tool_can_place_flag(data.type, tile, &warning)) {
        update(tile->x, tile->y);
    } else {
        city_warning_show(warning, NEW_WARNING_SLOT);
    }
}

static void place_flag_with_id(const map_tile *tile, void (*update)(int id, int x, int y))
{
    int warning = 0;
    if (editor_tool_can_place_flag(data.type, tile, &warning)) {
        update(data.id, tile->x, tile->y);
    } else {
        city_warning_show(warning, NEW_WARNING_SLOT);
    }
}

static void place_building(const map_tile *tile)
{
    int image_id;
    int size;
    building_type type;
    switch (data.type) {
        case TOOL_NATIVE_HUT:
            type = BUILDING_NATIVE_HUT;
            image_id = image_group(GROUP_EDITOR_BUILDING_NATIVE) + (random_byte() & 1);
            size = 1;
            break;
        case TOOL_NATIVE_HUT_ALT:
            type = BUILDING_NATIVE_HUT_ALT;
            switch (scenario_property_climate()) {
                case CLIMATE_NORTHERN:
                    image_id = assets_get_image_id("Terrain_Maps", "Native_Hut_Northern_01") + (random_byte() & 1);
                    break;
                case CLIMATE_DESERT:
                    image_id = assets_get_image_id("Terrain_Maps", "Native_Hut_Southern_01") + (random_byte() & 1);
                    break;
                default:
                    image_id = assets_get_image_id("Terrain_Maps", "Native_Hut_Central_01") + (random_byte() & 1);
            }
            size = 1;
            break;
        case TOOL_NATIVE_CENTER:
            type = BUILDING_NATIVE_MEETING;
            image_id = image_group(GROUP_EDITOR_BUILDING_NATIVE) + 2;
            size = 2;
            break;
        case TOOL_NATIVE_FIELD:
            type = BUILDING_NATIVE_CROPS;
            {
                int variant = (data.id >= 0 && data.id < 6) ? data.id : 0;
                if (image_aux_is_loaded()) {
                    // Use game's GROUP_BUILDING_FARM_CROPS (loaded as aux in editor mode)
                    // so each variant displays its proper sprite.
                    image_id = image_group_aux(GROUP_BUILDING_FARM_CROPS) +
                        building_image_get_native_crop_offset(variant);
                } else {
                    image_id = image_group(GROUP_EDITOR_BUILDING_CROPS);
                }
            }
            size = 1;
            break;
        case TOOL_NATIVE_WELL:
            type = BUILDING_NATIVE_WELL;
            size = 1;
            image_id = building_image_get_for_type(type);
            break;
        case TOOL_NATIVE_LARGE_HUT_ALT:
            type = BUILDING_NATIVE_LARGE_HUT_ALT;
            size = 2;
            image_id = building_image_get_for_type(type);
            break;
        case TOOL_NATIVE_HUT_ALT_2:
            type = BUILDING_NATIVE_HUT_ALT_2;
            image_id = building_image_get_native_hut_alt_2_base(scenario_property_climate()) + (random_byte() % 3);
            size = 1;
            break;
        case TOOL_NATIVE_LARGE_HUT_ALT_2:
            type = BUILDING_NATIVE_LARGE_HUT_ALT_2;
            size = 2;
            image_id = building_image_get_for_type(type);
            break;
        case TOOL_NATIVE_DECORATION:
            type = BUILDING_NATIVE_DECORATION;
            size = 1;
            image_id = building_image_get_for_type(type);
            break;
        case TOOL_NATIVE_MONUMENT:
            type = BUILDING_NATIVE_MONUMENT;
            size = 4;
            image_id = building_image_get_for_type(type);
            break;
        case TOOL_NATIVE_WATCHTOWER:
            type = BUILDING_NATIVE_WATCHTOWER;
            size = 1;
            image_id = building_image_get_for_type(type);
            break;
        default:
            return;
    }

    if (editor_tool_can_place_building(tile, size * size, 0)) {
        building *b = building_create(type, tile->x, tile->y);
        if (type == BUILDING_NATIVE_CROPS) {
            // Stash variant index (0..5 → wheat/vegetables/fruit/olive/vines/pig)
            // in an otherwise-unused subtype slot. Encoded onto the tile at save time.
            b->subtype.orientation = (data.id >= 0 && data.id < 6) ? data.id : 0;
        }
        map_building_tiles_add(b->id, tile->x, tile->y, size, image_id, TERRAIN_BUILDING);
        scenario_editor_set_as_unsaved();
        widget_minimap_invalidate();
    } else {
        city_warning_show(WARNING_EDITOR_CANNOT_PLACE, NEW_WARNING_SLOT);
    }
}

static void update_terrain_after_elevation_changes(void)
{
    map_elevation_remove_cliffs();
    map_image_context_reset_water();
    map_image_context_reset_elevation();
    map_tiles_update_all_elevation_editor();
    map_tiles_update_all_rocks();
    map_tiles_update_all_hills();
    map_tiles_update_all_empty_land();
    map_tiles_update_all_meadow();
    map_tiles_update_all_water();
    map_tiles_update_all_marshland();
    map_tiles_update_all_beach();

    scenario_editor_set_as_unsaved();
}

static void place_access_ramp(const map_tile *tile)
{
    int orientation = 0;
    if (editor_tool_can_place_access_ramp(tile, &orientation)) {
        int terrain_mask = ~(TERRAIN_ROCK | TERRAIN_WATER | TERRAIN_BUILDING | TERRAIN_GARDEN | TERRAIN_AQUEDUCT |
            TERRAIN_HILL);
        for (int dy = 0; dy < 2; dy++) {
            for (int dx = 0; dx < 2; dx++) {
                int grid_offset = tile->grid_offset + map_grid_delta(dx, dy);
                map_terrain_set(grid_offset, map_terrain_get(grid_offset) & terrain_mask);
                map_property_clear_future_earthquake(grid_offset);
            }
        }
        map_building_tiles_add(0, tile->x, tile->y, 2,
            image_group(GROUP_TERRAIN_ACCESS_RAMP) + orientation, TERRAIN_ACCESS_RAMP);

        update_terrain_after_elevation_changes();
        scenario_editor_set_as_unsaved();
    } else {
        city_warning_show(WARNING_EDITOR_CANNOT_PLACE, NEW_WARNING_SLOT);
    }
}

static void place_road(const map_tile *start_tile, const map_tile *end_tile)
{
    if (building_construction_place_road(0, start_tile->x, start_tile->y, end_tile->x, end_tile->y)) {
        scenario_editor_set_as_unsaved();
    }
}

static void place_native_palisade(const map_tile *start_tile, const map_tile *end_tile)
{
    int x_min, y_min, x_max, y_max;
    map_grid_start_end_to_area(start_tile->x, start_tile->y, end_tile->x, end_tile->y,
        &x_min, &y_min, &x_max, &y_max);
    int items_placed = 0;
    for (int y = y_min; y <= y_max; y++) {
        for (int x = x_min; x <= x_max; x++) {
            int grid_offset = map_grid_offset(x, y);
            if (map_terrain_is(grid_offset, TERRAIN_NOT_CLEAR)) {
                continue;
            }
            building *b = building_create(BUILDING_NATIVE_PALISADE, x, y);
            map_building_tiles_add(b->id, b->x, b->y, b->size,
                building_image_get(b), TERRAIN_BUILDING);
            items_placed++;
        }
    }
    if (items_placed > 0) {
        building_connectable_update_connections();
        scenario_editor_set_as_unsaved();
        widget_minimap_invalidate();
    } else {
        city_warning_show(WARNING_EDITOR_CANNOT_PLACE, NEW_WARNING_SLOT);
    }
}

static void place_bridge(const map_tile *tile, int is_ship_bridge)
{
    int length, direction;
    grid_slice blocked = { .size = 0 };
    int min_length = is_ship_bridge ? 5 : 2;
    if (!map_bridge_calculate_length_direction(tile->x, tile->y, &length, &direction, &blocked) ||
        length < min_length) {
        city_warning_show(WARNING_SHORE_NEEDED, NEW_WARNING_SLOT);
        return;
    }
    int placed = map_bridge_add(tile->x, tile->y, is_ship_bridge);
    if (placed > 0) {
        scenario_editor_set_as_unsaved();
    } else {
        city_warning_show(WARNING_EDITOR_CANNOT_PLACE, NEW_WARNING_SLOT);
    }
}

void editor_tool_end_use(const map_tile *tile)
{
    if (!data.build_in_progress) {
        return;
    }
    data.build_in_progress = 0;
    if (!tile->grid_offset) {
        return;
    }
    switch (data.type) {
        case TOOL_EARTHQUAKE_POINT:
            place_earthquake_flag(tile);
            break;
        case TOOL_ENTRY_POINT:
            place_flag(tile, scenario_editor_set_entry_point);
            break;
        case TOOL_EXIT_POINT:
            place_flag(tile, scenario_editor_set_exit_point);
            break;
        case TOOL_RIVER_ENTRY_POINT:
            place_flag(tile, scenario_editor_set_river_entry_point);
            break;
        case TOOL_RIVER_EXIT_POINT:
            place_flag(tile, scenario_editor_set_river_exit_point);
            break;
        case TOOL_INVASION_POINT:
            place_flag_with_id(tile, scenario_editor_set_invasion_point);
            break;
        case TOOL_FISHING_POINT:
            place_flag_with_id(tile, scenario_editor_set_fishing_point);
            break;
        case TOOL_HERD_POINT:
            place_flag_with_id(tile, scenario_editor_set_herd_point);
            break;
        case TOOL_NATIVE_CENTER:
        case TOOL_NATIVE_FIELD:
        case TOOL_NATIVE_HUT:
        case TOOL_NATIVE_HUT_ALT:
        case TOOL_NATIVE_HUT_ALT_2:
        case TOOL_NATIVE_LARGE_HUT_ALT:
        case TOOL_NATIVE_LARGE_HUT_ALT_2:
        case TOOL_NATIVE_WELL:
        case TOOL_NATIVE_MONUMENT:
        case TOOL_NATIVE_WATCHTOWER:
        case TOOL_NATIVE_DECORATION:
            place_building(tile);
            break;
        case TOOL_NATIVE_PALISADE:
            place_native_palisade(&data.start_tile, tile);
            break;
        case TOOL_LOW_BRIDGE:
            place_bridge(tile, 0);
            break;
        case TOOL_SHIP_BRIDGE:
            place_bridge(tile, 1);
            break;
        case TOOL_RAISE_LAND:
        case TOOL_LOWER_LAND:
            update_terrain_after_elevation_changes();
            break;
        case TOOL_ACCESS_RAMP:
            place_access_ramp(tile);
            break;
        case TOOL_ROAD:
            place_road(&data.start_tile, tile);
            break;
        case TOOL_SELECT_LAND:
            // Create grid_slice from start and end tiles
            if (data.land_selection) {
                data.land_selection = 0;
            }
            data.land_selection = map_grid_get_grid_slice_from_corners(
                data.start_tile.x, data.start_tile.y, tile->x, tile->y);

            // Trigger callback if set
            if (data.selection_callback && data.land_selection) {
                data.selection_callback(data.land_selection);
            }
            data.active = 0;
            break;
        case TOOL_SELECT_OFFSET:
            data.single_selection_callback(tile->grid_offset);
            data.active = 0;
            break;
        default:
            break;
    }
}

void editor_tool_set_selection_callback(void (*callback)(grid_slice *selection))
{
    data.selection_callback = callback;
}

void editor_tool_set_single_selection_callback(void (*callback)(int grid_offset))
{
    data.single_selection_callback = callback;
}

grid_slice *editor_tool_get_land_selection(void)
{
    return data.land_selection;
}

void editor_tool_set_land_selection(grid_slice *selection)
{
    data.land_selection = selection;
}

void editor_tool_clear_land_selection(void)
{
    memset(data.land_selection, 0, sizeof(grid_slice));
}

const map_tile *editor_tool_get_start_tile(void)
{
    if (data.build_in_progress && editor_tool_is_updatable()) {
        return &data.start_tile;
    }
    return 0;
}

void editor_tool_get_selection_offsets(int *start_offset, int *end_offset)
{
    if (!data.land_selection || data.land_selection->size == 0) {
        if (start_offset) *start_offset = 0;
        if (end_offset) *end_offset = 0;
        return;
    }

    // Return the first and last offsets which represent the rectangle corners
    if (start_offset) {
        *start_offset = data.land_selection->grid_offsets[0];
    }
    if (end_offset) {
        *end_offset = data.land_selection->grid_offsets[data.land_selection->size - 1];
    }
}
