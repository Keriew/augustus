#include "monument.h"

#include "assets/assets.h"
#include "building/image.h"
#include "building/properties.h"
#include "city/finance.h"
#include "city/message.h"
#include "city/resource.h"
#include "core/array.h"
#include "core/calc.h"
#include "core/log.h"
#include "empire/city.h"
#include "figure/action.h"
#include "figure/figure.h"
#include "map/building_tiles.h"
#include "map/grid.h"
#include "map/orientation.h"
#include "map/road_access.h"
#include "map/terrain.h"
#include "scenario/property.h"

#define DELIVERY_ARRAY_SIZE_STEP 200
#define ORIGINAL_DELIVERY_BUFFER_SIZE 16
#define MODULES_PER_TEMPLE 2
#define ARCHITECTS RESOURCE_NONE

#define MAX_PHASES 6

#define BUILDING_MONUMENT_FIRST_ID BUILDING_HIPPODROME

#define NOTHING 0
#define INFINITE 10000

typedef struct {
    int phases;
    int resources[MAX_PHASES][RESOURCE_MAX];
} monument_type;

typedef enum {
    MONUMENT_GRAND_TEMPLE_CERES = 0,
    MONUMENT_GRAND_TEMPLE_NEPTUNE,
    MONUMENT_GRAND_TEMPLE_MERCURY,
    MONUMENT_GRAND_TEMPLE_MARS,
    MONUMENT_GRAND_TEMPLE_VENUS,
    MONUMENT_PANTHEON,
    MONUMENT_ORACLE,
    MONUMENT_LARGE_TEMPLE_CERES,
    MONUMENT_LARGE_TEMPLE_NEPTUNE,
    MONUMENT_LARGE_TEMPLE_MERCURY,
    MONUMENT_LARGE_TEMPLE_MARS,
    MONUMENT_LARGE_TEMPLE_VENUS,
    MONUMENT_LIGHTHOUSE,
    MONUMENT_COLOSSEUM,
    MONUMENT_HIPPODROME,
    MONUMENT_NYMPHAEUM,
    MONUMENT_LARGE_MAUSOLEUM,
    MONUMENT_SMALL_MAUSOLEUM,
    MONUMENT_CARAVANSERAI,
    MONUMENT_CITY_MINT,
    MONUMENT_TRIUMPHAL_ARCH,
    TOTAL_MONUMENTS,
    NOT_A_MONUMENT = -1
} monument_building_type;

static const monument_type grand_temple = {
    .phases    = 6,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 20 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 8, [RESOURCE_CONCRETE] = 20 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 8, [RESOURCE_MARBLE] = 16 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 16, [RESOURCE_BRICKS] = 28, [RESOURCE_MARBLE] = 12 },
        { [ARCHITECTS] = 4 },
        { NOTHING }
    }
};

static const monument_type pantheon = {
    .phases    = 6,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 20 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 8,  [RESOURCE_STONE] = 20 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 16, [RESOURCE_CONCRETE] = 40 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 16, [RESOURCE_MARBLE] = 32, [RESOURCE_GOLD] = 16 },
        { [ARCHITECTS] = 4 },
        { NOTHING }
    }
};

static const monument_type lighthouse = {
    .phases    = 5,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 16 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 8,  [RESOURCE_STONE] = 16 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 16, [RESOURCE_STONE] = 12 },
        { [ARCHITECTS] = 4, [RESOURCE_TIMBER] = 8,  [RESOURCE_BRICKS] = 20, [RESOURCE_STONE] = 12 },
        { NOTHING }
    }
};

static const monument_type colosseum = {
    .phases    = 5,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 12 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 8,  [RESOURCE_CONCRETE] = 16 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 12, [RESOURCE_STONE] = 16 },
        { [ARCHITECTS] = 4, [RESOURCE_TIMBER] = 12, [RESOURCE_BRICKS] = 16, [RESOURCE_MARBLE] = 20 },
        { NOTHING }
    }
};

static const monument_type hippodrome = {
    .phases    = 5,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 32 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 16, [RESOURCE_CONCRETE] = 32 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 16, [RESOURCE_STONE] = 32 },
        { [ARCHITECTS] = 4, [RESOURCE_TIMBER] = 32, [RESOURCE_BRICKS] = 32, [RESOURCE_MARBLE] = 48 },
        { NOTHING }
    }
};

static const monument_type oracle = {
    .phases    = 3,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_CONCRETE] = 2, [RESOURCE_MARBLE] = 2 },
        { [ARCHITECTS] = 1 },
        { NOTHING }
    }
};

static const monument_type small_mausoleum = {
    .phases    = 3,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 2, [RESOURCE_CONCRETE] = 4 },
        { [ARCHITECTS] = 1, [RESOURCE_MARBLE] = 2 },
        { NOTHING }
    }
};

static const monument_type large_temple = {
    .phases    = 3,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 4, [RESOURCE_CONCRETE] = 4 },
        { [ARCHITECTS] = 1, [RESOURCE_MARBLE] = 2 },
        { NOTHING }
    }
};

static const monument_type nymphaeum = {
    .phases    = 3,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 12, [RESOURCE_CONCRETE] = 4 },
        { [ARCHITECTS] = 1, [RESOURCE_MARBLE] = 2 },
        { NOTHING }
    }
};

static const monument_type large_mausoleum = {
    .phases    = 3,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 8, [RESOURCE_CONCRETE] = 4 },
        { [ARCHITECTS] = 1, [RESOURCE_MARBLE] = 4 },
        { NOTHING }
    }
};

static const monument_type caravanserai = {
    .phases    = 3,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 12 },
        { [ARCHITECTS] = 1, [RESOURCE_TIMBER] = 8, [RESOURCE_BRICKS] = 12, [RESOURCE_STONE] = 12 },
        { NOTHING }
    }
};

static const monument_type city_mint = {
    .phases    = 3,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 8 },
        { [ARCHITECTS] = 1, [RESOURCE_BRICKS] = 4, [RESOURCE_IRON] = 4, [RESOURCE_TIMBER] = 4 },
        { NOTHING }
    }
};

static const monument_type triumphal_arch = {
    .phases    = 3,
    .resources = {
        { [ARCHITECTS] = 1, [RESOURCE_STONE] = 12,  [RESOURCE_TIMBER] = 8},
        { [ARCHITECTS] = 3, [RESOURCE_MARBLE] = 32, [RESOURCE_BRICKS] = 12 },
        { NOTHING }
    }
};

static monument_type MONUMENT_TYPES[TOTAL_MONUMENTS];

typedef struct {
    int walker_id;
    unsigned int destination_id;
    int resource;
    int cartloads;
} monument_delivery;

array(monument_delivery) monument_deliveries;

static int delivery_walker_is_valid(int figure_id)
{
    if (figure_id <= 0 || (unsigned int) figure_id >= figure_count()) {
        return 0;
    }

    figure *walker = figure_get(figure_id);
    if (figure_is_dead(walker)) {
        return 0;
    }

    switch (walker->type) {
        case FIGURE_CART_PUSHER:
        case FIGURE_WORK_CAMP_ARCHITECT:
        case FIGURE_WORK_CAMP_WORKER:
            return 1;
        case FIGURE_WORK_CAMP_SLAVE: {
            if (walker->action_state == FIGURE_ACTION_210_WORK_CAMP_SLAVE_GOING_TO_MONUMENT ||
                walker->action_state == FIGURE_ACTION_211_WORK_CAMP_SLAVE_DELIVERING_RESOURCES) {
                return 1;
            }
            if (walker->action_state != FIGURE_ACTION_209_WORK_CAMP_SLAVE_FOLLOWING) {
                return 0;
            }

            int leader_id = walker->leading_figure_id;
            for (unsigned int depth = 0; depth < figure_count(); depth++) {
                if (leader_id <= 0 || (unsigned int) leader_id >= figure_count()) {
                    return 0;
                }

                figure *leader = figure_get(leader_id);
                if (figure_is_dead(leader)) {
                    if ((leader->type == FIGURE_WORK_CAMP_WORKER &&
                            leader->action_state == FIGURE_ACTION_216_WORK_CAMP_WORKER_ENTERING_MONUMENT) ||
                        (leader->type == FIGURE_WORK_CAMP_SLAVE &&
                            (leader->action_state == FIGURE_ACTION_210_WORK_CAMP_SLAVE_GOING_TO_MONUMENT ||
                                leader->action_state == FIGURE_ACTION_211_WORK_CAMP_SLAVE_DELIVERING_RESOURCES))) {
                        return 1;
                    }
                    return 0;
                }
                if (leader->type == FIGURE_WORK_CAMP_WORKER) {
                    return 1;
                }
                if (leader->type != FIGURE_WORK_CAMP_SLAVE) {
                    return 0;
                }
                if (leader->action_state == FIGURE_ACTION_210_WORK_CAMP_SLAVE_GOING_TO_MONUMENT ||
                    leader->action_state == FIGURE_ACTION_211_WORK_CAMP_SLAVE_DELIVERING_RESOURCES) {
                    return 1;
                }
                if (leader->action_state != FIGURE_ACTION_209_WORK_CAMP_SLAVE_FOLLOWING) {
                    return 0;
                }
                leader_id = leader->leading_figure_id;
            }
            return 0;
        }
        default:
            return 0;
    }
}

static void remove_invalid_deliveries(void)
{
    monument_delivery *delivery;
    array_foreach(monument_deliveries, delivery) {
        if (delivery->destination_id && !delivery_walker_is_valid(delivery->walker_id)) {
            delivery->destination_id = 0;
        }
    }
    array_trim(monument_deliveries);
}

static monument_building_type get_monument_building_type(building_type type)
{
    if (type >= BUILDING_GRAND_TEMPLE_CERES && type <= BUILDING_GRAND_TEMPLE_VENUS) {
        return MONUMENT_GRAND_TEMPLE_CERES + (type - BUILDING_GRAND_TEMPLE_CERES);
    } else if (type == BUILDING_PANTHEON) {
        return MONUMENT_PANTHEON;
    } else if (type == BUILDING_ORACLE) {
        return MONUMENT_ORACLE;
    } else if (type >= BUILDING_LARGE_TEMPLE_CERES && type <= BUILDING_LARGE_TEMPLE_VENUS) {
        return MONUMENT_LARGE_TEMPLE_CERES + (type - BUILDING_LARGE_TEMPLE_CERES);
    } else if (type == BUILDING_LIGHTHOUSE) {
        return MONUMENT_LIGHTHOUSE;
    } else if (type == BUILDING_COLOSSEUM) {
        return MONUMENT_COLOSSEUM;
    } else if (type == BUILDING_HIPPODROME) {
        return MONUMENT_HIPPODROME;
    } else if (type == BUILDING_NYMPHAEUM) {
        return MONUMENT_NYMPHAEUM;
    } else if (type == BUILDING_LARGE_MAUSOLEUM) {
        return MONUMENT_LARGE_MAUSOLEUM;
    } else if (type == BUILDING_SMALL_MAUSOLEUM) {
        return MONUMENT_SMALL_MAUSOLEUM;
    } else if (type == BUILDING_CARAVANSERAI) {
        return MONUMENT_CARAVANSERAI;
    } else if (type == BUILDING_CITY_MINT) {
        return MONUMENT_CITY_MINT;
    } else if (type == BUILDING_TRIUMPHAL_ARCH) {
        return MONUMENT_TRIUMPHAL_ARCH;
    }
    return NOT_A_MONUMENT;
}

void building_monument_reset_stages(void)
{
    MONUMENT_TYPES[MONUMENT_GRAND_TEMPLE_CERES] = grand_temple;
    MONUMENT_TYPES[MONUMENT_GRAND_TEMPLE_NEPTUNE] = grand_temple;
    MONUMENT_TYPES[MONUMENT_GRAND_TEMPLE_MERCURY] = grand_temple;
    MONUMENT_TYPES[MONUMENT_GRAND_TEMPLE_MARS] = grand_temple;
    MONUMENT_TYPES[MONUMENT_GRAND_TEMPLE_VENUS] = grand_temple;
    MONUMENT_TYPES[MONUMENT_PANTHEON] = pantheon;
    MONUMENT_TYPES[MONUMENT_ORACLE] = oracle;
    MONUMENT_TYPES[MONUMENT_LARGE_TEMPLE_CERES] = large_temple;
    MONUMENT_TYPES[MONUMENT_LARGE_TEMPLE_NEPTUNE] = large_temple;
    MONUMENT_TYPES[MONUMENT_LARGE_TEMPLE_MERCURY] = large_temple;
    MONUMENT_TYPES[MONUMENT_LARGE_TEMPLE_MARS] = large_temple;
    MONUMENT_TYPES[MONUMENT_LARGE_TEMPLE_VENUS] = large_temple;
    MONUMENT_TYPES[MONUMENT_LIGHTHOUSE] = lighthouse;
    MONUMENT_TYPES[MONUMENT_COLOSSEUM] = colosseum;
    MONUMENT_TYPES[MONUMENT_HIPPODROME] = hippodrome;
    MONUMENT_TYPES[MONUMENT_NYMPHAEUM] = nymphaeum;
    MONUMENT_TYPES[MONUMENT_LARGE_MAUSOLEUM] = large_mausoleum;
    MONUMENT_TYPES[MONUMENT_SMALL_MAUSOLEUM] = small_mausoleum;
    MONUMENT_TYPES[MONUMENT_CARAVANSERAI] = caravanserai;
    MONUMENT_TYPES[MONUMENT_CITY_MINT] = city_mint;
    MONUMENT_TYPES[MONUMENT_TRIUMPHAL_ARCH] = triumphal_arch;
}

void building_monument_save_stages(buffer *buf)
{
    int buf_size = sizeof(monument_type) * TOTAL_MONUMENTS;
    uint8_t *buf_data = malloc(buf_size);
    buffer_init(buf, buf_data, buf_size);
    buffer_write_raw(buf, MONUMENT_TYPES, buf_size);
}

void building_monument_load_stages(buffer *buf)
{
    int buf_size = sizeof(monument_type) * TOTAL_MONUMENTS;
    buffer_read_raw(buf, MONUMENT_TYPES, buf_size);
}

void building_monument_stage_resource_set(building_type b_type, int stage, resource_type r, int amount)
{
    monument_building_type m_type = get_monument_building_type(b_type);
    if (m_type < 0) {
        return;
    }
    monument_type *monument = &MONUMENT_TYPES[m_type];
    if (stage > monument->phases - 2) {
        return;
    }
    monument->resources[stage][r] = amount;
    for (building *b = building_first_of_type(b_type); b; b = b->next_of_type) {
        if (b->monument.phase != stage + 1) {
            continue;
        }
        b->resources[r] = amount;
    }
}

int building_monument_deliver_resource(building *b, int resource)
{
    if (b->id <= 0 || !building_monument_is_monument(b) ||
        b->resources[resource] <= 0) {
        return 0;
    }

    while (b->prev_part_building_id) {
        b = building_get(b->prev_part_building_id);
    }

    b->resources[resource]--;

    while (b->next_part_building_id) {
        b = building_get(b->next_part_building_id);
        b->resources[resource]--;
    }
    return 1;
}

int building_monument_access_point(building *b, map_point *dst)
{
    if (b->type == BUILDING_TRIUMPHAL_ARCH) {
        dst->x = b->x + 1;
        dst->y = b->y + 1;
        return 1;
    }
    if (b->size < 3 || b->type == BUILDING_HIPPODROME) {
        dst->x = b->x;
        dst->y = b->y;
        return 1;
    }
    int dx = b->x - b->road_access_x;
    int dy = b->y - b->road_access_y;
    int half_size = b->size / 2;
    int even_size = b->size % 2 == 0;

    if (dx == -half_size && dy == -b->size) {
        dst->x = b->x + half_size;
        dst->y = b->y + b->size - 1;
        return 1;
    } if (dx == 1 && dy == -half_size) {
        dst->x = b->x;
        dst->y = b->y + half_size;
        return 1;
    }
    if (dx == -half_size && dy == 1) {
        dst->x = b->x + half_size;
        dst->y = b->y;
        return 1;
    }
    if (dx == -b->size && dy == -half_size) {
        dst->x = b->x + b->size - 1;
        dst->y = b->y + half_size;
        return 1;
    }
    if (!even_size) {
        return 0;
    }
    if (dx == -1 && dy == -b->size) {
        dst->x = b->x + 1;
        dst->y = b->y + b->size - 1;
        return 1;
    }
    if (dx == 1 && dy == -1) {
        dst->x = b->x;
        dst->y = b->y + 1;
        return 1;
    }
    if (dx == -1 && dy == 1) {
        dst->x = b->x + 1;
        dst->y = b->y;
        return 1;
    }
    if (dx == -b->size && dy == -1) {
        dst->x = b->x + b->size - 1;
        dst->y = b->y + 1;
        return 1;
    }
    return 0;
}

int building_monument_add_module(building *b, int module)
{
    if (!building_monument_is_monument(b) ||
        b->monument.phase != MONUMENT_FINISHED ||
        (b->monument.upgrades && b->type != BUILDING_CARAVANSERAI && b->type != BUILDING_LIGHTHOUSE)) {
        return 0;
    }
    b->monument.upgrades = module;
    map_building_tiles_add(b->id, b->x, b->y, b->size, building_image_get(b), TERRAIN_BUILDING);
    return 1;
}

int building_monument_is_limited(building_type type)
{
    switch (type) {
        case BUILDING_GRAND_TEMPLE_CERES:
        case BUILDING_GRAND_TEMPLE_NEPTUNE:
        case BUILDING_GRAND_TEMPLE_MERCURY:
        case BUILDING_GRAND_TEMPLE_MARS:
        case BUILDING_GRAND_TEMPLE_VENUS:
        case BUILDING_PANTHEON:
        case BUILDING_LIGHTHOUSE:
        case BUILDING_CARAVANSERAI:
        case BUILDING_COLOSSEUM:
        case BUILDING_HIPPODROME:
        case BUILDING_CITY_MINT:
            return 1;
        default:
            return 0;
    }
}

int building_monument_get_monument(int x, int y, int resource, int road_network_id, map_point *dst)
{
    if (city_resource_is_stockpiled(resource)) {
        return 0;
    }
    int min_dist = INFINITE;
    building *min_building = 0;
    for (building_type type = BUILDING_MONUMENT_FIRST_ID; type < BUILDING_TYPE_MAX; type++) {
        if (get_monument_building_type(type) < 0 || type == BUILDING_TRIUMPHAL_ARCH) { // triumphal arch should not be a destination for work camps
            continue;
        }
        for (building *b = building_first_of_type(type); b; b = b->next_of_type) {
            if (b->monument.phase == MONUMENT_FINISHED ||
                b->monument.phase < MONUMENT_START ||
                building_monument_is_construction_halted(b) ||
                (!resource && building_monument_needs_resources(b))) {
                continue;
            }
            short needed = b->resources[resource];
            if ((needed - building_monument_resource_in_delivery(b, resource)) <= 0) {
                continue;
            }
            if (!map_has_road_access_monument_construction(b->x, b->y, b->size) ||
                b->distance_from_entry <= 0 || b->road_network_id != road_network_id) {
                continue;
            }
            int dist = calc_maximum_distance(b->x, b->y, x, y);
            if (dist < min_dist) {
                min_dist = dist;
                min_building = b;
            }
        }
    }
    if (min_building && min_dist < INFINITE) {
        if (dst) {
            map_point_store_result(min_building->road_access_x, min_building->road_access_y, dst);
        }
        return min_building->id;
    }
    return 0;
}

int building_monument_has_unfinished_monuments(void)
{
    for (building_type type = BUILDING_MONUMENT_FIRST_ID; type < BUILDING_TYPE_MAX; type++) {
        if (get_monument_building_type(type) < 0) {
            continue;
        }
        for (building *b = building_first_of_type(type); b; b = b->next_of_type) {
            if (b->monument.phase != MONUMENT_FINISHED) {
                return 1;
            }
        }
    }
    return 0;
}

int building_monument_resources_needed_for_monument_type(building_type type, int resource, int phase)
{
    monument_building_type m_type = get_monument_building_type(type);
    return m_type >= 0 ? MONUMENT_TYPES[m_type].resources[phase - 1][resource] : 0;
}

void building_monument_set_phase(building *b, int phase)
{
    if (phase == building_monument_phases(b->type)) {
        phase = MONUMENT_FINISHED;
        // reset buildings resources since some monuments use these in there finished form (e.g. city mint)
        for (int resource = 0; resource < RESOURCE_MAX; resource++) {
            b->resources[resource] = 0;
        }
    }
    if (phase == b->monument.phase) {
        return;
    }
    b->monument.phase = phase;
    map_building_tiles_add(b->id, b->x, b->y, b->size, building_image_get(b), TERRAIN_BUILDING);
    if (b->type == BUILDING_TRIUMPHAL_ARCH) {
        map_terrain_add_triumphal_arch_roads(b->x, b->y, b->subtype.orientation);
    }
    if (b->monument.phase != MONUMENT_FINISHED) {
        for (int resource = 0; resource < RESOURCE_MAX; resource++) {
            b->resources[resource] =
                building_monument_resources_needed_for_monument_type(b->type, resource, b->monument.phase);
        }
    }
}

int building_monument_is_monument(const building *b)
{
    return building_monument_type_is_monument(b->type);
}

int building_monument_type_is_monument(building_type type)
{
    return get_monument_building_type(type) >= 0;
}

int building_monument_type_is_mini_monument(building_type type)
{
    return building_monument_type_is_monument(type) && building_properties_for_type(type)->size < 5;
}

int building_monument_is_grand_temple(building_type type)
{
    switch (type) {
        case BUILDING_GRAND_TEMPLE_CERES:
        case BUILDING_GRAND_TEMPLE_NEPTUNE:
        case BUILDING_GRAND_TEMPLE_MERCURY:
        case BUILDING_GRAND_TEMPLE_MARS:
        case BUILDING_GRAND_TEMPLE_VENUS:
            return 1;
        default:
            return 0;
    }
}

int building_monument_needs_resource(building *b, int resource)
{
    if (b->monument.phase == MONUMENT_FINISHED) {
        return 0;
    }
    return (b->resources[resource]);
}

void building_monuments_set_construction_phase(int phase)
{
    for (building_type type = BUILDING_MONUMENT_FIRST_ID; type < BUILDING_TYPE_MAX; type++) {
        if (get_monument_building_type(type) < 0) {
            continue;
        }
        for (building *b = building_first_of_type(type); b; b = b->next_of_type) {
            building_monument_set_phase(b, phase);
        }
    }
}

int building_monument_get_venus_gt(void)
{
    building *monument = building_first_of_type(BUILDING_GRAND_TEMPLE_VENUS);
    return monument ? monument->id : 0;
}

int building_monument_get_neptune_gt(void)
{
    building *monument = building_first_of_type(BUILDING_GRAND_TEMPLE_NEPTUNE);
    return monument ? monument->id : 0;
}

int building_monument_phases(building_type type)
{
    monument_building_type m_type = get_monument_building_type(type);
    return m_type >= 0 ? MONUMENT_TYPES[m_type].phases : 0;
}

void building_monument_finish_monuments(void)
{
    for (building_type type = BUILDING_MONUMENT_FIRST_ID; type < BUILDING_TYPE_MAX; type++) {
        if (get_monument_building_type(type) < 0) {
            continue;
        }
        for (building *b = building_first_of_type(type); b; b = b->next_of_type) {
            if (b->monument.phase == MONUMENT_FINISHED) {
                continue;
            }
            building_monument_set_phase(b, MONUMENT_FINISHED);
            for (int resource = 0; resource < RESOURCE_MAX; resource++) {
                b->resources[resource] = 0;
            }
        }
    }
}

int building_monument_needs_resources(building *b)
{
    if (b->monument.phase == MONUMENT_FINISHED) {
        return 0;
    }
    for (int resource = RESOURCE_MIN; resource < RESOURCE_MAX; resource++) {
        if (b->resources[resource] > 0) {
            return 1;
        }
    }
    return 0;
}

int building_monument_progress(building *b)
{
    if (building_monument_needs_resources(b)) {
        return 0;
    }
    if (b->monument.phase == MONUMENT_FINISHED) {
        return 0;
    }
    while (b->prev_part_building_id) {
        b = building_get(b->prev_part_building_id);
    }
    building_monument_set_phase(b, b->monument.phase + 1);

    while (b->next_part_building_id) {
        b = building_get(b->next_part_building_id);
        building_monument_set_phase(b, b->monument.phase + 1);
    }
    if (b->monument.phase == MONUMENT_FINISHED) {
        if (building_monument_is_grand_temple(b->type)) {
            city_message_post(1, MESSAGE_GRAND_TEMPLE_COMPLETE, 0, b->grid_offset);
        } else if (b->type == BUILDING_PANTHEON) {
            city_message_post(1, MESSAGE_PANTHEON_COMPLETE, 0, b->grid_offset);
        } else if (b->type == BUILDING_LIGHTHOUSE) {
            city_message_post(1, MESSAGE_LIGHTHOUSE_COMPLETE, 0, b->grid_offset);
        } else if (b->type == BUILDING_COLOSSEUM) {
            city_message_post(1, MESSAGE_COLOSSEUM_COMPLETE, 0, b->grid_offset);
        } else if (b->type == BUILDING_HIPPODROME) {
            city_message_post(1, MESSAGE_HIPPODROME_COMPLETE, 0, b->grid_offset);
        } else if (b->type == BUILDING_CARAVANSERAI) {
            city_message_post(1, MESSAGE_CARAVANSERAI_COMPLETE, 0, b->grid_offset);
        } else if (b->type == BUILDING_TRIUMPHAL_ARCH) {
            city_message_post(1, MESSAGE_TRIUMPHAL_ARCH_COMPLETE, 0, b->grid_offset);
        }
    }
    return 1;
}

static int delivery_in_use(const monument_delivery *delivery)
{
    return delivery->destination_id != 0;
}

void building_monument_initialize_deliveries(void)
{
    if (!array_init(monument_deliveries, DELIVERY_ARRAY_SIZE_STEP, 0, delivery_in_use)) {
        log_error("Failed to create monument array. The game will likely crash.", 0, 0);
    }
}

void building_monument_add_delivery(unsigned int monument_id, int figure_id, int resource_id, int num_loads)
{
    monument_delivery *delivery;
    array_new_item(monument_deliveries, delivery);
    if (!delivery) {
        log_error("Failed to create a new monument delivery. The game may be running out of memory", 0, 0);
        return;
    }
    delivery->destination_id = monument_id;
    delivery->walker_id = figure_id;
    delivery->resource = resource_id;
    delivery->cartloads = num_loads;
}

int building_monument_has_delivery_for_worker(int figure_id)
{
    monument_delivery *delivery;
    array_foreach(monument_deliveries, delivery) {
        if (delivery->walker_id == figure_id && delivery->destination_id > 0) {
            return 1;
        }
    }
    return 0;
}

int building_monument_has_delivery_for_building(int monument_id)
{
    monument_delivery *delivery;
    array_foreach(monument_deliveries, delivery) {
        if (delivery->destination_id == monument_id) {
            return 1;
        }
    }
    return 0;
}

void building_monument_remove_delivery(int figure_id)
{
    monument_delivery *delivery;
    array_foreach(monument_deliveries, delivery) {
        if (delivery->walker_id == figure_id) {
            delivery->destination_id = 0;
        }
    }
    array_trim(monument_deliveries);
}

void building_monument_remove_all_deliveries(unsigned int monument_id)
{
    monument_delivery *delivery;
    array_foreach(monument_deliveries, delivery) {
        if (delivery->destination_id == monument_id) {
            delivery->destination_id = 0;
        }
    }
    array_trim(monument_deliveries);
}

static int resource_in_delivery(unsigned int monument_id, int resource_id)
{
    int resources = 0;
    monument_delivery *delivery;
    array_foreach(monument_deliveries, delivery) {
        if (delivery->destination_id == monument_id &&
            delivery->resource == resource_id) {
            resources += delivery->cartloads;
        }
    }
    return resources;
}

static int resource_in_delivery_multipart(building *b, int resource_id)
{
    int resources = 0;

    while (b->prev_part_building_id) {
        b = building_get(b->prev_part_building_id);
    }

    while (b->id) {
        monument_delivery *delivery;
        array_foreach(monument_deliveries, delivery) {
            if (delivery->destination_id == b->id &&
                delivery->resource == resource_id) {
                resources += delivery->cartloads;
            }
        }
        b = building_get(b->next_part_building_id);
    }

    return resources;
}

int building_monument_resource_in_delivery(building *b, int resource_id)
{
    if (b->next_part_building_id || b->prev_part_building_id) {
        return resource_in_delivery_multipart(b, resource_id);
    } else {
        return resource_in_delivery(b->id, resource_id);
    }
}

int building_monument_get_id(building_type type)
{
    building *b = building_first_of_type(type);
    if (!building_monument_type_is_monument(type) || !b) {
        return 0;
    }
    return b->id;
}

int building_monument_count_grand_temples(void)
{
    int count = 0;
    static const building_type grand_temples[] = {
        BUILDING_GRAND_TEMPLE_CERES,
        BUILDING_GRAND_TEMPLE_NEPTUNE,
        BUILDING_GRAND_TEMPLE_MERCURY,
        BUILDING_GRAND_TEMPLE_MARS,
        BUILDING_GRAND_TEMPLE_VENUS
    };
    for (int i = 0; i < 5; i++) {
        building_type type = grand_temples[i];
        for (building *b = building_first_of_type(type); b; b = b->next_of_type) {
            count++;
        }
    }
    return count;
}

int building_monument_has_labour_problems(building *b)
{
    const model_building *model = model_get_building(b->type);

    if (b->num_workers < model->laborers) {
        return 1;
    } else {
        return 0;
    }
}

int building_monument_working(building_type type)
{
    unsigned int monument_id = building_monument_get_id(type);
    building *b = building_get(monument_id);
    if (!monument_id) {
        return 0;
    }
    if (b->monument.phase != MONUMENT_FINISHED || b->state != BUILDING_STATE_IN_USE) {
        return 0;
    }

    if (building_monument_has_labour_problems(b)) {
        return 0;
    }

    return monument_id;
}

int building_monument_requires_resource(building_type type, int resource)
{
    int phases = building_monument_phases(type);
    for (int phase = 1; phase < phases; phase++) {
        if (building_monument_resources_needed_for_monument_type(type, resource, phase) > 0) {
            return 1;
        }
    }
    return 0;
}

int building_monument_has_required_resources_to_build(building_type type)
{
    int phases = building_monument_phases(type);
    for (resource_type r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
        int amount_needed = 0;
        for (int phase = 1; phase < phases; phase++) {
            amount_needed += building_monument_resources_needed_for_monument_type(type, r, phase);
        }
        if (amount_needed > 0 && !city_resource_is_potential(r) &&
            city_resource_get_total_amount(r, 0) < amount_needed) {
            return 0;
        }
    }
    return 1;
}

int building_monument_upgraded(building_type type)
{
    unsigned int monument_id = building_monument_working(type);
    building *b = building_get(monument_id);
    if (!monument_id) {
        return 0;
    }
    if (!b->monument.upgrades) {
        return 0;
    }
    return monument_id;
}

int building_monument_module_type(building_type type)
{
    unsigned int monument_id = building_monument_working(type);

    if (!monument_id) {
        return 0;
    }

    building *b = building_get(monument_id);
    return b->monument.upgrades;
}

int building_monument_gt_module_is_active(int module)
{
    int module_num = module % MODULES_PER_TEMPLE + 1;
    int temple_type = module / MODULES_PER_TEMPLE + BUILDING_GRAND_TEMPLE_CERES;

    return building_monument_module_type(temple_type) == module_num;
}

int building_monument_pantheon_module_is_active(int module)
{
    return building_monument_module_type(BUILDING_PANTHEON) == (module - (PANTHEON_MODULE_1_DESTINATION_PRIESTS - 1));
}

static void delivery_save(buffer *buf, monument_delivery *delivery)
{
    buffer_write_i32(buf, delivery->walker_id);
    buffer_write_i32(buf, delivery->destination_id);
    buffer_write_i32(buf, delivery->resource);
    buffer_write_i32(buf, delivery->cartloads);
}

static void delivery_load(buffer *buf, monument_delivery *delivery, int size)
{
    delivery->walker_id = buffer_read_i32(buf);
    delivery->destination_id = buffer_read_i32(buf);
    delivery->resource = resource_remap(buffer_read_i32(buf));
    delivery->cartloads = buffer_read_i32(buf);

    if (size > ORIGINAL_DELIVERY_BUFFER_SIZE) {
        buffer_skip(buf, size - ORIGINAL_DELIVERY_BUFFER_SIZE);
    }
}

void building_monument_delivery_save_state(buffer *buf)
{
    int buf_size = 4 + monument_deliveries.size * ORIGINAL_DELIVERY_BUFFER_SIZE;
    uint8_t *buf_data = malloc(buf_size);
    buffer_init(buf, buf_data, buf_size);
    buffer_write_i32(buf, ORIGINAL_DELIVERY_BUFFER_SIZE);

    monument_delivery *delivery;
    array_foreach(monument_deliveries, delivery) {
        delivery_save(buf, delivery);
    }
}

void building_monument_delivery_load_state(buffer *buf, int includes_delivery_buffer_size)
{
    int delivery_buf_size = ORIGINAL_DELIVERY_BUFFER_SIZE;
    size_t buf_size = buf->size;

    if (includes_delivery_buffer_size) {
        delivery_buf_size = buffer_read_i32(buf);
        buf_size -= 4;
    }

    int deliveries_to_load = (int) buf_size / delivery_buf_size;

    if (!array_init(monument_deliveries, DELIVERY_ARRAY_SIZE_STEP, 0, delivery_in_use) ||
        !array_expand(monument_deliveries, deliveries_to_load)) {
        log_error("Failed to create the monument deliveries array. The game may crash.", 0, 0);
    }

    for (int i = 0; i < deliveries_to_load; i++) {
        delivery_load(buf, array_next(monument_deliveries), delivery_buf_size);
    }
    // Validate restored entries once; live slaves can outlast their leader.
    remove_invalid_deliveries();
}

int building_monument_is_construction_halted(building *b)
{
    return building_main(b)->state == BUILDING_STATE_MOTHBALLED;
}

int building_monument_toggle_construction_halted(building *b)
{
    if (b->state == BUILDING_STATE_MOTHBALLED) {
        b->state = BUILDING_STATE_IN_USE;
        return 0;
    } else {
        b->state = BUILDING_STATE_MOTHBALLED;
        return 1;
    }
}

int building_monument_is_unfinished_monument(const building *b)
{
    return building_monument_is_monument(b) && b->monument.phase != MONUMENT_FINISHED;
}


static int building_monument_architect_guild_busy(building *b)
{
    if (b->figure_id <= 0) {
        return 0;
    }
    figure *f = figure_get(b->figure_id);
    if (!f->state || f->building_id != b->id) {
        b->figure_id = 0;
        return 0;
    }
    return f->type == FIGURE_WORK_CAMP_ARCHITECT;
}


building *building_monument_get_nearest_architect_guild(building *monument)
{
    int min_dist = INFINITE;
    building *min_building = 0;
    for (building *b = building_first_of_type(BUILDING_ARCHITECT_GUILD); b; b = b->next_of_type) {
        if (!map_has_road_access(b->x, b->y, b->size, 0)) {
            continue;
        }
        if (b->road_network_id != monument->road_network_id) {
            continue;
        }
        if (building_monument_has_labour_problems(b)) {
            continue;
        }
        // Guild is already maintaining another monument
        if (building_monument_architect_guild_busy(b)) {
            continue;
        }
        int dist = calc_maximum_distance(b->road_access_x, b->road_access_y, monument->road_access_x, monument->road_access_y);
        if (dist < min_dist) {
            min_dist = dist;
            min_building = b;
        }
    }
    return min_building;
}

// What monument should this guild maintain?
int building_monument_get_monument_for_architect_guild(building *guild)
{
    int min_dist = INFINITE;
    building *min_building = 0;
    for (building_type type = BUILDING_MONUMENT_FIRST_ID; type < BUILDING_TYPE_MAX; type++) {
        if (get_monument_building_type(type) < 0 || type == BUILDING_TRIUMPHAL_ARCH) {
            continue;
        }
        for (building *b = building_first_of_type(type); b; b = b->next_of_type) {
            if (b->monument.phase == MONUMENT_FINISHED ||
                b->monument.phase < MONUMENT_START ||
                building_monument_is_construction_halted(b) ||
                building_monument_needs_resources(b)) {
                continue;
            }
            if (!map_has_road_access(b->x, b->y, b->size, 0)) {
                continue;
            }
            if (b->road_network_id != guild->road_network_id) {
                continue;
            }
            // This monument should be maintained by this guild
            if (building_monument_get_nearest_architect_guild(b) != guild) {
                continue;
            }
            int dist = calc_maximum_distance(guild->road_access_x, guild->road_access_y,
                b->road_access_x, b->road_access_y);
            if (dist < min_dist) {
                min_dist = dist;
                min_building = b;
            }
        }
    }
    return min_building ? min_building->id : 0;
}
