#ifndef MAP_BUILDING_H
#define MAP_BUILDING_H

#include "building/building.h"
#include "building/type.h"
#include "core/buffer.h"
#include "game/save_version.h"

/**
 * Returns the building at the given offset
 * @param grid_offset Map offset
 * @return Building ID of building at offset, 0 means no building
 */
unsigned int map_building_at(int grid_offset);

/**
 * Returns the building type at the given offset
 * @param grid_offset Map offset
 * @return Building type of building at offset, BUILDING_NONE means no building or unknown building type
 */
building_type map_building_type_at(int grid_offset);

unsigned int map_building_from_buffer_16(buffer *buildings, int grid_offset);
unsigned int map_building_from_buffer_32(buffer *buildings, int grid_offset);

void map_building_set(int grid_offset, unsigned int building_id);

/**
 * Increases building damage by 1
 * @param grid_offset Map offset
 * @return New damage amount
 */
int map_building_damage_increase(int grid_offset);

int map_building_damage_get(int grid_offset);

void map_building_get_health(const building *b, int grid_offset, int *current, int *max);

void map_building_damage_clear(int grid_offset);

unsigned int map_building_rubble_building_id(int grid_offset);

void map_building_set_rubble_grid_building_id(int grid_offset, unsigned int building_id, int size);

/**
 * Remembers the road/highway terrain that crossed a destroyed aqueduct.
 * Must be called after the rubble building id has been set for the tile.
 */
void map_building_set_rubble_crossing(int grid_offset, int terrain);

/**
 * @return TERRAIN_ROAD and/or TERRAIN_HIGHWAY_* flags stored for a rubble tile
 */
int map_building_rubble_crossing(int grid_offset);

int map_building_ruins_left(unsigned int building_id);

void map_building_backup(void);

/**
 * Clears the maps related to buildings
 */
void map_building_clear(void);

void map_building_restore(void);

void map_building_clear_backup(void);

void map_building_save_state(buffer *buildings, buffer *damage, buffer *rubble);

void map_building_load_state(buffer *buildings, buffer *damage, buffer *rubble, savegame_version_t version);

int map_building_is_reservoir(int x, int y);

#endif // MAP_BUILDING_H
