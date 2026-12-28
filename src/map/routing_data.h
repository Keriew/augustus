#ifndef MAP_ROUTING_DATA_H
#define MAP_ROUTING_DATA_H

#include "map/grid.h"
// if a tile is passable, it gets value > 0
// if a tile is blocked, it gets value < 0
// the exact value is used to determine what type of passable/blocked tile it is
enum {
    CITIZEN_0_ROAD = 0,
    CITIZEN_1_HIGHWAY = 1,
    CITIZEN_2_PASSABLE_TERRAIN = 2, //applies only to rubble, garden, access ramp etc.
    CITIZEN_3_SLOW_TERRAIN = 3, // beach, hill: walkable like clear terrain, but nothing can be built on it
    CITIZEN_4_CLEAR_TERRAIN = 4,
    CITIZEN_N1_BLOCKED = -1,
    CITIZEN_N3_AQUEDUCT = -3,
    CITIZEN_N4_RESERVOIR_CONNECTOR = -4,

    NONCITIZEN_0_PASSABLE = 0,
    NONCITIZEN_1_BUILDING = 1,
    NONCITIZEN_2_CLEARABLE = 2,
    NONCITIZEN_3_WALL = 3,
    NONCITIZEN_4_GATEHOUSE = 4,
    NONCITIZEN_5_FORT = 5,
    NONCITIZEN_N1_BLOCKED = -1,

    WATER_0_PASSABLE = 0,
    WATER_N1_BLOCKED = -1,
    WATER_N2_MAP_EDGE = -2,
    WATER_N3_LOW_BRIDGE = -3,

    WALL_0_PASSABLE = 0,
    WALL_N1_BLOCKED = -1,

    GATE_0_TRANSFORMABLE = -5 // For parks that have a gate variant - currently not passable but can be changed to gate
};

extern grid_i8 terrain_land_citizen;
extern grid_i8 terrain_land_noncitizen;
extern grid_i8 terrain_water;
extern grid_i8 terrain_walls;

#endif // MAP_ROUTING_DATA_H
