#include "bridge.h"

#include "building/building.h"
#include "building/type.h"
#include "city/view.h"
#include "core/config.h"
#include "core/direction.h"
#include "figure/figure.h"
#include "game/undo.h"
#include "map/building.h"
#include "map/building_tiles.h"
#include "map/data.h"
#include "map/figure.h"
#include "map/grid.h"
#include "map/property.h"
#include "map/routing_terrain.h"
#include "map/sprite.h"
#include "map/terrain.h"
#include "map/tiles.h"

#define MAX_DISTANCE_BETWEEN_PILLARS 12
#define MINIMUM_DISTANCE_FOR_PILLARS 9

static struct {
    int length;
    int direction_grid_delta;
} bridge;

int map_bridge_building_length(void)
{
    return bridge.length;
}

int building_type_is_bridge(building_type type)
//technically should be elsewhere, but this is the best place for now, to centralise bridge logic since it's an exemption.
{
    return type == BUILDING_LOW_BRIDGE || type == BUILDING_SHIP_BRIDGE;
}

void map_bridge_reset_building_length(void)
{
    bridge.length = 0;
}

#define BRIDGE_BLOCKING_TERRAIN (TERRAIN_TREE | TERRAIN_ROCK | TERRAIN_SHRUB | TERRAIN_BUILDING |\
    TERRAIN_MARSHLAND | TERRAIN_BEACH | TERRAIN_HILL)
// marshland and beaches can also lie over water, so they block the bridge span itself, not only its banks
#define BRIDGE_BLOCKING_TERRAIN_ON_WATER (TERRAIN_MARSHLAND | TERRAIN_BEACH)

static void add_blocking_tile(grid_slice *blocking_tiles, int grid_offset, int *blocked)
{
    if (blocking_tiles) {
        blocking_tiles->grid_offsets[blocking_tiles->size++] = grid_offset;
    }
    *blocked = 1;
}

int map_bridge_calculate_length_direction(int x, int y, int *length, int *direction, grid_slice *blocking_tiles)
{
    int grid_offset = map_grid_offset(x, y);
    bridge.direction_grid_delta = 0;
    bridge.length = *length = 0;
    *direction = 0;

    if (!map_terrain_is(grid_offset, TERRAIN_WATER)) {
        return 0;
    }
    if (map_terrain_is(grid_offset, TERRAIN_ROAD | TERRAIN_BUILDING)) {
        return 0;
    }
    if (map_terrain_count_directly_adjacent_with_type(grid_offset, TERRAIN_WATER) != 3) {
        return 0;
    }
    if (!map_terrain_is(grid_offset + map_grid_delta(0, -1), TERRAIN_WATER)) {
        bridge.direction_grid_delta = map_grid_delta(0, 1);
        *direction = DIR_4_BOTTOM;
    } else if (!map_terrain_is(grid_offset + map_grid_delta(1, 0), TERRAIN_WATER)) {
        bridge.direction_grid_delta = map_grid_delta(-1, 0);
        *direction = DIR_6_LEFT;
    } else if (!map_terrain_is(grid_offset + map_grid_delta(0, 1), TERRAIN_WATER)) {
        bridge.direction_grid_delta = map_grid_delta(0, -1);
        *direction = DIR_0_TOP;
    } else if (!map_terrain_is(grid_offset + map_grid_delta(-1, 0), TERRAIN_WATER)) {
        bridge.direction_grid_delta = map_grid_delta(1, 0);
        *direction = DIR_2_RIGHT;
    } else {
        return 0;
    }
    bridge.length = 1;
    // a blocked bridge is still measured to the end, so the ghost can be drawn in full
    int blocked = 0;
    if (map_terrain_is(grid_offset, BRIDGE_BLOCKING_TERRAIN_ON_WATER)) {
        add_blocking_tile(blocking_tiles, grid_offset, &blocked);
    }
    for (int i = 0; i < 64; i++) { //longer bridges
        grid_offset += bridge.direction_grid_delta;
        bridge.length++;
        if (i == 0) {
            //check for an inaccessible tile before the bridge starts
            int previous_offset = grid_offset - 2 * bridge.direction_grid_delta;
            if (map_terrain_is(previous_offset, BRIDGE_BLOCKING_TERRAIN)) {
                add_blocking_tile(blocking_tiles, previous_offset, &blocked);
            }
            // the following tiles are checked as next_offset, but this one never is
            if (map_terrain_is(grid_offset, BRIDGE_BLOCKING_TERRAIN_ON_WATER | TERRAIN_BUILDING)) {
                add_blocking_tile(blocking_tiles, grid_offset, &blocked);
            }
        }
        int next_offset = grid_offset + bridge.direction_grid_delta;
        if (map_terrain_is(next_offset, BRIDGE_BLOCKING_TERRAIN)) {
            add_blocking_tile(blocking_tiles, next_offset, &blocked);
            break;
        }
        if (!map_terrain_is(next_offset, TERRAIN_WATER)) {
            if (map_terrain_count_directly_adjacent_with_type(grid_offset, TERRAIN_WATER) != 3) {
                add_blocking_tile(blocking_tiles, grid_offset, &blocked);
            }
            *length = bridge.length;
            return blocked ? 0 : grid_offset;
        }
        if (map_is_bridge(grid_offset)) {
            add_blocking_tile(blocking_tiles, grid_offset, &blocked);
            break;
        }
        if (map_terrain_count_diagonally_adjacent_with_type(grid_offset, TERRAIN_WATER) != 4) {
            add_blocking_tile(blocking_tiles, grid_offset, &blocked);
            break;
        }
    }
    // invalid bridge
    *length = bridge.length;
    return 0;
}

static int get_number_of_bridge_sections(void)
{
    if (bridge.length < MINIMUM_DISTANCE_FOR_PILLARS) {
        return 1;
    }
    // Number of pillars is equal to length/max_distance, rounded up
    int number_of_pillars = (bridge.length + MAX_DISTANCE_BETWEEN_PILLARS - 1) / MAX_DISTANCE_BETWEEN_PILLARS;
    return number_of_pillars + 1;
}

static int get_pillar_distance(void)
{
    if (bridge.length < MINIMUM_DISTANCE_FOR_PILLARS) {
        return bridge.length;
    }

    int number_of_sections = get_number_of_bridge_sections();
    int pillar_distance = bridge.length / (number_of_sections);

    return pillar_distance;
}

static int get_pillar_shift(void)
{
    if (bridge.length < MINIMUM_DISTANCE_FOR_PILLARS) {
        return 0;
    }

    int pillar_distance = get_pillar_distance();
    int pillar_shift = (bridge.length % pillar_distance) / 2;

    return pillar_shift;
}


int map_bridge_get_sprite_id(int index, int length, int direction, int is_ship_bridge)
{
    if (is_ship_bridge) {
        int pillar_distance = get_pillar_distance();
        int pillar_shift = get_pillar_shift();
        if (index == 1 || index == length - 2) {
            // platform after ramp
            return 13;
        } else if (index == 0) {
            // ramp at start
            switch (direction) {
                case DIR_0_TOP:
                    return 7;
                case DIR_2_RIGHT:
                    return 8;
                case DIR_4_BOTTOM:
                    return 9;
                case DIR_6_LEFT:
                    return 10;
            }
        } else if (index == length - 1) {
            // ramp at end
            switch (direction) {
                case DIR_0_TOP:
                    return 9;
                case DIR_2_RIGHT:
                    return 10;
                case DIR_4_BOTTOM:
                    return 7;
                case DIR_6_LEFT:
                    return 8;
            }
        } else if ((index - pillar_shift) % pillar_distance == 0) {
            if (direction == DIR_0_TOP || direction == DIR_4_BOTTOM) {
                return 14;
            } else {
                return 15;
            }
        } else {
            // middle of the bridge
            if (direction == DIR_0_TOP || direction == DIR_4_BOTTOM) {
                return 11;
            } else {
                return 12;
            }
        }
    } else {
        if (index == 0) {
            // ramp at start
            switch (direction) {
                case DIR_0_TOP:
                    return 1;
                case DIR_2_RIGHT:
                    return 2;
                case DIR_4_BOTTOM:
                    return 3;
                case DIR_6_LEFT:
                    return 4;
            }
        } else if (index == length - 1) {
            // ramp at end
            switch (direction) {
                case DIR_0_TOP:
                    return 3;
                case DIR_2_RIGHT:
                    return 4;
                case DIR_4_BOTTOM:
                    return 1;
                case DIR_6_LEFT:
                    return 2;
            }
        } else {
            // middle part
            if (direction == DIR_0_TOP || direction == DIR_4_BOTTOM) {
                return 5;
            } else {
                return 6;
            }
        }
    }
    return 0;
}

int map_bridge_add(int x, int y, int is_ship_bridge)
{
    // The cursor may have moved since the last preview was drawn.
    int length, direction;
    int min_length = is_ship_bridge ? 5 : 2;
    if (!map_bridge_calculate_length_direction(x, y, &length, &direction, 0) || length < min_length) {
        bridge.length = 0;
        return 0;
    }

    direction -= city_view_orientation();
    if (direction < 0) {
        direction += 8;
    }

    int grid_offset = map_grid_offset(x, y);
    int bridge_type = !is_ship_bridge ? BUILDING_LOW_BRIDGE : BUILDING_SHIP_BRIDGE;

    building *b = building_create(bridge_type, x, y);
    if (!b->id) {
        return 0;
    }
    for (int i = 0; i < length; i++) {
        map_terrain_add(grid_offset, TERRAIN_ROAD);
        map_terrain_add(grid_offset, TERRAIN_BUILDING);
        map_building_set(grid_offset, b->id);
        int value = map_bridge_get_sprite_id(i, length, direction, is_ship_bridge);
        map_sprite_bridge_set(grid_offset, value);

        grid_offset += bridge.direction_grid_delta;
    }

    map_routing_update_land();
    map_routing_update_water();
    map_tiles_update_region_water(x, y, map_grid_offset_to_x(grid_offset), map_grid_offset_to_y(grid_offset));
    return length;
}

void map_bridge_repair_tiles(void)
{
    unsigned int count = building_count();
    int offset = map_data.start_offset;
    for (int y = 0; y < map_data.height; y++, offset += map_data.border_size) {
        for (int x = 0; x < map_data.width; x++, offset++) {
            if (!map_terrain_is_roadblock(offset)) {
                continue;
            }
            unsigned int id = map_building_at(offset);
            if (!id) {
                continue;
            }
            int water = map_terrain_is(offset, TERRAIN_WATER);
            const building *b = id < count ? building_get(id) : 0;
            if (b && b->state != BUILDING_STATE_UNUSED) {
                // A dry road can refer to a real bridge elsewhere. Keep the bridge and the road.
                if (water || !building_type_is_bridge(b->type)) {
                    continue;
                }
            }
            // If the bridge was already deleted, discard its orphaned sections on water too.
            map_building_set(offset, 0);
            map_terrain_remove(offset, water ? TERRAIN_BUILDING | TERRAIN_ROAD : TERRAIN_BUILDING);
            map_sprite_clear_tile(offset);
        }
    }
}

int map_is_bridge(int grid_offset)
{
    return map_terrain_is(grid_offset, TERRAIN_WATER) && map_terrain_is(grid_offset, TERRAIN_ROAD) && map_terrain_is(grid_offset, TERRAIN_BUILDING);
}

int map_bridge_is_ramp_sprite(int sprite)
{
    return (sprite >= 1 && sprite <= 4) || (sprite >= 7 && sprite <= 10);
}

/***
 *  old way for checking for bridges - check if it's sprite, and check if it's on water
 *  checking just for sprites is misleading, as on land buildings also have sprites - it's their animation frame
 *  this function is not currently used in this module, but leaving it here as a precaution, as a comment to prevent
 *  a compiler warning about unused function.
 *

static int legacy_map_is_bridge(int grid_offset)
{
    return (map_sprite_bridge_at(grid_offset)) && map_terrain_is(grid_offset, TERRAIN_WATER);
}

***/

int map_bridge_find_start_and_direction(int grid_offset, int *axis, int *axis_direction)
{
    if (!map_is_bridge(grid_offset)) {
        return -1;
    }

    building *b = building_get(map_building_at(grid_offset));
    if (!b) return -1;

    int start = map_grid_offset(b->x, b->y);
    unsigned int building_id = b->id;

    static const int dirs[4][2] = {
        {  0, -1 }, // north
        { +1,  0 }, // east
        {  0, +1 }, // south
        { -1,  0 }  // west
    };

    for (int i = 0; i < 4; i++) {
        int dx = dirs[i][0];
        int dy = dirs[i][1];
        int neighbor = start + map_grid_delta(dx, dy);
        if (map_building_at(neighbor) == building_id) {
            *axis = (dx != 0) ? 0 : 1;
            *axis_direction = (dx + dy > 0) ? +1 : -1;
            return start;
        }
    }

    // If no direction found, default to +1 vertical (shouldn't happen)
    *axis = 1;
    *axis_direction = 1;
    return start;
}

void map_bridge_remove(int grid_offset, int mark_deleted)
{
    if (!map_is_bridge(grid_offset)) {
        return;
    }

    int axis, dir;
    int start = map_bridge_find_start_and_direction(grid_offset, &axis, &dir);
    if (start < 0) {
        return;
    }

    int delta = (axis == 0)
        ? map_grid_delta(dir, 0)  // horizontal
        : map_grid_delta(0, dir); // vertical

    unsigned int building_id = map_building_at(start);
    int current = start;

    int bridge_x_start = map_grid_offset_to_x(start);
    int bridge_y_start = map_grid_offset_to_y(start);

    while (map_is_bridge(current) && map_building_at(current) == building_id) {
        if (mark_deleted) {
            map_property_mark_deleted(current);
        } else {
            if (config_get(CONFIG_GP_CH_ALWAYS_DESTROY_BRIDGES)) {
                map_kill_figures_category_at(current, FIGURE_CATEGORY_ALL ^ FIGURE_CATEGORY_INACTIVE);
            }
            map_sprite_clear_tile(current);
            map_terrain_remove(current, TERRAIN_ROAD);
            map_terrain_remove(current, TERRAIN_BUILDING);
            map_building_set(current, 0);
        }
        current += delta;
    }

    int bridge_x_end = map_grid_offset_to_x(current - delta);
    int bridge_y_end = map_grid_offset_to_y(current - delta);

    game_undo_disable();
    map_tiles_update_region_water(bridge_x_start, bridge_y_start, bridge_x_end, bridge_y_end);
    map_tiles_update_region_empty_land(bridge_x_start, bridge_y_start, bridge_x_end, bridge_y_end);
}


int map_bridge_has_figures(int grid_offset)
{
    if (!map_is_bridge(grid_offset)) {
        return 0;
    }

    int axis, dir;
    int start = map_bridge_find_start_and_direction(grid_offset, &axis, &dir);
    if (start < 0) {
        return 0;
    }

    int delta = (axis == 0)
        ? map_grid_delta(dir, 0)  // horizontal
        : map_grid_delta(0, dir); // vertical

    unsigned int building_id = map_building_at(start);
    int current = start;
    // find lower end of the bridge
    while (map_is_bridge(current) && map_building_at(current) == building_id) {
        if (map_has_figure_category_at(current, FIGURE_CATEGORY_HOSTILE | FIGURE_CATEGORY_AGGRESSIVE_ANIMAL)) {
            return 2;
        }
        if (map_has_figure_category_at(current, FIGURE_CATEGORY_ALL ^ FIGURE_CATEGORY_INACTIVE)) {
            return 1;
        }
        current += delta;
    }
    return 0;
}

// Reconstruct a single bridge starting at `seed`. Walks the contiguous chain
// in both axial directions to find the endpoints, then creates the bridge
// building and registers it across the chain.
static void reconstruct_bridge_chain(int seed)
{
    // Find axis by checking which neighbour is also a bridge tile.
    static const int dx[4] = { 0, +1, 0, -1 };
    static const int dy[4] = { -1, 0, +1, 0 };
    int axis = -1;
    int forward_delta = 0;
    for (int i = 0; i < 4; i++) {
        int neighbor = seed + map_grid_delta(dx[i], dy[i]);
        if (map_is_bridge(neighbor)) {
            axis = (dx[i] != 0) ? 0 : 1;
            forward_delta = map_grid_delta(dx[i], dy[i]);
            break;
        }
    }
    // Single-tile "bridge" — shouldn't happen with the placement rules, but
    // skip it rather than crash.
    if (axis < 0) {
        return;
    }

    // Walk backward to the start of the chain.
    int back_delta = -forward_delta;
    int start = seed;
    while (map_is_bridge(start + back_delta)) {
        start += back_delta;
    }

    // Walk forward from start to count length.
    int length = 0;
    int current = start;
    while (map_is_bridge(current)) {
        length++;
        current += forward_delta;
    }

    // Determine bridge type from the sprite at the start (1-6 low, 7+ ship).
    int start_sprite = map_sprite_bridge_at(start);
    int is_ship = (start_sprite >= 7);
    building_type type = is_ship ? BUILDING_SHIP_BRIDGE : BUILDING_LOW_BRIDGE;

    int start_x = map_grid_offset_to_x(start);
    int start_y = map_grid_offset_to_y(start);

    building *b = building_create(type, start_x, start_y);
    b->state = BUILDING_STATE_IN_USE;
    current = start;
    for (int i = 0; i < length; i++) {
        map_building_set(current, b->id);
        current += forward_delta;
    }
}

void map_bridge_recalculate_buildings_from_sprites(void)
{
    // For scenarios, buildings aren't persisted but sprite_grid + terrain are.
    // Walk the map and reconstruct each bridge as a building so routing,
    // deletion, and building counts treat it correctly.
    int grid_offset = map_data.start_offset;
    for (int y = 0; y < map_data.height; y++, grid_offset += map_data.border_size) {
        for (int x = 0; x < map_data.width; x++, grid_offset++) {
            if (!map_is_bridge(grid_offset)) {
                continue;
            }
            if (map_building_at(grid_offset)) {
                continue;
            }
            if (!map_sprite_bridge_at(grid_offset)) {
                continue;
            }
            reconstruct_bridge_chain(grid_offset);
        }
    }
}

void map_bridge_update_after_rotate(int counter_clockwise)
{
    int grid_offset = map_data.start_offset;
    for (int y = 0; y < map_data.height; y++, grid_offset += map_data.border_size) {
        for (int x = 0; x < map_data.width; x++, grid_offset++) {
            if (map_is_bridge(grid_offset)) {
                int new_value;
                switch (map_sprite_bridge_at(grid_offset)) {
                    case 1: new_value = counter_clockwise ? 2 : 4; break;
                    case 2: new_value = counter_clockwise ? 3 : 1; break;
                    case 3: new_value = counter_clockwise ? 4 : 2; break;
                    case 4: new_value = counter_clockwise ? 1 : 3; break;
                    case 5: new_value = 6; break;
                    case 6: new_value = 5; break;
                    case 7: new_value = counter_clockwise ? 8 : 10; break;
                    case 8: new_value = counter_clockwise ? 9 : 7; break;
                    case 9: new_value = counter_clockwise ? 10 : 8; break;
                    case 10: new_value = counter_clockwise ? 7 : 9; break;
                    case 11: new_value = 12; break;
                    case 12: new_value = 11; break;
                    case 13: new_value = 13; break;
                    case 14: new_value = 15; break;
                    case 15: new_value = 14; break;
                    default: new_value = map_sprite_bridge_at(grid_offset);
                }
                map_sprite_bridge_set(grid_offset, new_value);
            }
        }
    }
}

int map_bridge_height(int grid_offset)
{
    int sprite = map_sprite_bridge_at(grid_offset);
    if (sprite <= 6) {
        // low bridge
        switch (sprite) {
            case 1:
            case 4:
                return 10;
            case 2:
            case 3:
                return 16;
            default:
                return 20;
        }
    } else {
        // ship bridge
        switch (sprite) {
            case 7:
            case 8:
            case 9:
            case 10:
                return 14;
            case 13:
                return 30;
            default:
                return 36;
        }
    }
}
