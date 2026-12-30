#include "object.h"

#include "assets/assets.h"
#include "core/array.h"
#include "core/calc.h"
#include "core/image.h"
#include "core/log.h"
#include "core/random.h"
#include "core/string.h"
#include "empire/city.h"
#include "empire/trade_route.h"
#include "empire/type.h"
#include "game/animation.h"
#include "game/save_version.h"
#include "scenario/data.h"
#include "scenario/empire.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>

#define EMPIRE_OBJECT_SIZE_STEP 200
#define LEGACY_EMPIRE_OBJECTS 200

static array(full_empire_object) objects;
empire_city_icon_type empire_object_get_random_icon_for_empire_object(full_empire_object *full_obj);
static void fix_image_ids(void)
{
    int image_id = 0;
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use && obj->obj.type == EMPIRE_OBJECT_CITY && obj->city_type == EMPIRE_CITY_OURS) {
            image_id = obj->obj.image_id;
            break;
        }
    }
    if (image_id > 0 && image_id != image_group(GROUP_EMPIRE_CITY)) {
        // empire map uses old version of graphics: increase every graphic id
        int offset = image_group(GROUP_EMPIRE_CITY) - image_id;
        array_foreach(objects, obj) {
            if (obj->obj.image_id > 0 && obj->obj.image_id < IMAGE_MAIN_ENTRIES) {
                obj->obj.image_id += offset;
                if (obj->obj.expanded.image_id) {
                    obj->obj.expanded.image_id += offset;
                }
            }
        }
    }
}

static void new_empire_object(full_empire_object *obj, unsigned int position)
{
    obj->obj.id = position;
}

static int empire_object_in_use(const full_empire_object *obj)
{
    return obj->in_use;
}

void empire_object_clear(void)
{
    if (!array_init(objects, EMPIRE_OBJECT_SIZE_STEP, new_empire_object, empire_object_in_use) ||
        !array_next(objects)) { // Discard object 0
        log_error("Unable to allocate enough memory for the empire object array. The game will now crash.", 0, 0);
    }
}

int empire_object_count(void)
{
    return objects.size;
}

static int find_parent(empire_object *obj) {
    for (int i = obj->id; i >= 0; i--) {
        const empire_object *current_obj = empire_object_get(i);
        int condition = 0;
        if (obj->type == EMPIRE_OBJECT_TRADE_WAYPOINT) {
            condition = current_obj->type == EMPIRE_OBJECT_LAND_TRADE_ROUTE || current_obj->type == EMPIRE_OBJECT_SEA_TRADE_ROUTE;
        } else if (obj->type == EMPIRE_OBJECT_BORDER_EDGE) {
            condition = current_obj->type == EMPIRE_OBJECT_BORDER;
        } else {
            return 0;
        }
        if (condition) {
            return i;
        }

        if (current_obj->type != obj->type) {
            return 0;
        }
    }
    return 0;
}

static void migrate_orders(empire_object *obj)
{
    if (obj->type != EMPIRE_OBJECT_TRADE_WAYPOINT && obj->type != EMPIRE_OBJECT_BORDER_EDGE) {
        return;
    }

    unsigned int parent_id = find_parent(obj);
    if (!parent_id) {
        return;
    }

    obj->parent_object_id = parent_id;
    obj->order_index = obj->id - parent_id;
}

void empire_object_load(buffer *buf, int version)
{
    // we're loading a scenario that does not have a custom empire
    if (buf->size == sizeof(int32_t) && buffer_read_i32(buf) == 0) {
        empire_object_clear();
        return;
    }

    resource_version_t resource_version = resource_mapping_get_version();

    if (version <= SCENARIO_LAST_UNVERSIONED) {
        resource_set_mapping(RESOURCE_ORIGINAL_VERSION);
    }

    int objects_to_load = version <= SCENARIO_LAST_NO_DYNAMIC_OBJECTS ? LEGACY_EMPIRE_OBJECTS : buffer_read_u32(buf);

    if (!array_init(objects, EMPIRE_OBJECT_SIZE_STEP, new_empire_object, empire_object_in_use) ||
        !array_expand(objects, objects_to_load)) {
        log_error("Unable to allocate enough memory for the empire objects array. The game will now crash.", 0, 0);
    }

    int highest_id_in_use = 0;

    for (int i = 0; i < objects_to_load; i++) {
        full_empire_object *full = array_next(objects);
        empire_object *obj = &full->obj;
        obj->type = buffer_read_u8(buf);
        full->in_use = buffer_read_u8(buf);

        if (full->in_use) {
            highest_id_in_use = i;
        }

        if (version > SCENARIO_LAST_UNVERSIONED && !full->in_use) {
            continue;
        }

        obj->animation_index = buffer_read_u8(buf);
        if (version <= SCENARIO_LAST_EMPIRE_OBJECT_BUFFERS) {
            buffer_skip(buf, 1);
        }
        obj->x = buffer_read_i16(buf);
        obj->y = buffer_read_i16(buf);
        obj->width = buffer_read_i16(buf);
        obj->height = buffer_read_i16(buf);
        obj->image_id = buffer_read_i16(buf);
        obj->expanded.image_id = buffer_read_i16(buf);
        if (version <= SCENARIO_LAST_EMPIRE_OBJECT_BUFFERS) {
            buffer_skip(buf, 1);
        }
        obj->distant_battle_travel_months = buffer_read_u8(buf);
        if (version <= SCENARIO_LAST_EMPIRE_OBJECT_BUFFERS) {
            buffer_skip(buf, 2);
        }
        obj->expanded.x = buffer_read_i16(buf);
        obj->expanded.y = buffer_read_i16(buf);
        full->city_type = buffer_read_u8(buf);
        full->city_name_id = buffer_read_u8(buf);
        obj->trade_route_id = buffer_read_u8(buf);
        full->trade_route_open = buffer_read_u8(buf);
        if (version > SCENARIO_LAST_LIMITED_ROUTE_COST) {
            full->trade_route_cost = buffer_read_u32(buf);
        } else {
            full->trade_route_cost = buffer_read_u16(buf);
        }
        int old_sells_resource[10];
        int old_buys_resource[8];
        if (version <= SCENARIO_LAST_UNVERSIONED) {
            for (int r = 0; r < 10; r++) {
                old_sells_resource[r] = buffer_read_u8(buf);
            }
            buffer_skip(buf, 2);
            for (int r = 0; r < 8; r++) {
                old_buys_resource[r] = buffer_read_u8(buf);
            }
        } else if (version <= SCENARIO_LAST_EMPIRE_RESOURCES_U8) {
            for (int r = RESOURCE_MIN; r < RESOURCE_MAX_LEGACY; r++) {
                full->city_sells_resource[resource_remap(r)] = buffer_read_u8(buf);
            }
            for (int r = RESOURCE_MIN; r < RESOURCE_MAX_LEGACY; r++) {
                full->city_buys_resource[resource_remap(r)] = buffer_read_u8(buf);
            }
        } else if (version <= SCENARIO_LAST_EMPIRE_RESOURCES_ALWAYS_WRITE) {
            for (int r = RESOURCE_MIN; r < RESOURCE_MAX_LEGACY; r++) {
                full->city_sells_resource[resource_remap(r)] = buffer_read_i32(buf);
            }
            for (int r = RESOURCE_MIN; r < RESOURCE_MAX_LEGACY; r++) {
                full->city_buys_resource[resource_remap(r)] = buffer_read_i32(buf);
            }
        } else if (obj->type == EMPIRE_OBJECT_CITY) {
            for (int r = RESOURCE_MIN; r < resource_total_mapped(); r++) {
                full->city_sells_resource[resource_remap(r)] = (version > SCENARIO_LAST_NO_HOUSE_MODELS) ?
                    buffer_read_u32(buf) : buffer_read_i16(buf);
            }
            for (int r = RESOURCE_MIN; r < resource_total_mapped(); r++) {
                full->city_buys_resource[resource_remap(r)] = (version > SCENARIO_LAST_NO_HOUSE_MODELS) ?
                    buffer_read_u32(buf) : buffer_read_i16(buf);
            }
            if (version > SCENARIO_LAST_NO_HOUSE_MODELS) {
                for (int r = RESOURCE_MIN; r < resource_total_mapped(); r++) {
                    full->route_resource_cost[resource_remap(r)] = buffer_read_u32(buf);
                }
            }
        }
        obj->invasion_path_id = buffer_read_u8(buf);
        obj->invasion_years = buffer_read_u8(buf);
        if (version <= SCENARIO_LAST_UNVERSIONED) {
            int trade40 = buffer_read_u16(buf);
            int trade25 = buffer_read_u16(buf);
            int trade15 = buffer_read_u16(buf);
            for (int r = RESOURCE_MIN; r < RESOURCE_MAX_LEGACY; r++) {
                int resource_flag = 1 << r;
                int amount = 0;
                if (trade40 & resource_flag) {
                    amount = 40;
                } else if (trade25 & resource_flag) {
                    amount = 25;
                } else if (trade15 & resource_flag) {
                    amount = 15;
                } else if (full->city_type == EMPIRE_CITY_OURS) {
                    // our city is special and won't actually have an amount for goods it sells, so we set it to 1
                    amount = 1;
                }
                for (int j = 0; j < 10; j++) {
                    if (old_sells_resource[j] == r) {
                        full->city_sells_resource[resource_remap(r)] = amount;
                        break;
                    }
                }
                for (int j = 0; j < 8; j++) {
                    if (old_buys_resource[j] == r) {
                        full->city_buys_resource[resource_remap(r)] = amount;
                        break;
                    }
                }
            }
        }
        if (version <= SCENARIO_LAST_EMPIRE_OBJECT_BUFFERS) {
            buffer_skip(buf, 6);
        }

        if (version > SCENARIO_LAST_UNVERSIONED) {
            buffer_read_raw(buf, full->city_custom_name, sizeof(full->city_custom_name));
        }
        if (version > SCENARIO_LAST_NO_FORMULAS_AND_MODEL_DATA) {
            obj->empire_city_icon = buffer_read_u8(buf);
            full->empire_city_icon = buffer_read_u8(buf);
            if (version <= SCENARIO_LAST_NO_EMPIRE_EDITOR && obj->empire_city_icon > EMPIRE_CITY_ICON_RESOURCE_GOODS) {
                obj->empire_city_icon++;
                full->empire_city_icon++;
            }
        } else {
            obj->empire_city_icon = empire_object_get_random_icon_for_empire_object(full);
            full->empire_city_icon = empire_object_get_random_icon_for_empire_object(full);
        }
        if (version > SCENARIO_LAST_NO_EMPIRE_EDITOR) {
            obj->future_trade_after_icon = buffer_read_u8(buf);
            obj->order_index = buffer_read_i16(buf);
            obj->parent_object_id = buffer_read_i16(buf);
            if (version <= SCENARIO_LAST_NO_EMPIRE_EDITOR && obj->future_trade_after_icon > EMPIRE_CITY_ICON_RESOURCE_GOODS) {
                obj->future_trade_after_icon++;
            }
        } else {
            obj->future_trade_after_icon = EMPIRE_CITY_ICON_DEFAULT;
            migrate_orders(obj);
        }
        if (version > SCENARIO_LAST_NO_HOUSE_MODELS) {
            full->route_hidden = buffer_read_u8(buf);
        }
    }
    objects.size = highest_id_in_use + 1;
    fix_image_ids();
    resource_set_mapping(resource_version);
}

void empire_object_save(buffer *buf)
{
    char *buf_data;
    if (scenario.empire.id != SCENARIO_CUSTOM_EMPIRE) {
        buf_data = malloc(sizeof(int32_t));
        buffer_init(buf, buf_data, sizeof(int32_t));
        buffer_write_i32(buf, 0);
        return;
    }
    int size_per_obj = 88;
    int size_per_city = size_per_obj + 3 * sizeof(int32_t) * (RESOURCE_MAX - RESOURCE_MIN);
    int total_size = 0;

    full_empire_object *full;
    array_foreach(objects, full) {
        if (full->in_use && full->obj.type == EMPIRE_OBJECT_CITY) {
            total_size += size_per_city;
        } else if (full->in_use) {
            total_size += size_per_obj;
        } else {
            total_size += 2;
            // add space for two bytes which are always written even though it's not in_use
        }
    }
    buf_data = malloc(total_size + sizeof(uint32_t));
    buffer_init(buf, buf_data, total_size + sizeof(uint32_t));
    buffer_write_i32(buf, objects.size);

    array_foreach(objects, full) {
        empire_object *obj = &full->obj;
        buffer_write_u8(buf, obj->type);
        buffer_write_u8(buf, full->in_use); // always write these two bytes
        if (!full->in_use) {
            continue;
        }

        buffer_write_u8(buf, obj->animation_index);
        buffer_write_i16(buf, obj->x);
        buffer_write_i16(buf, obj->y);
        buffer_write_i16(buf, obj->width);
        buffer_write_i16(buf, obj->height);
        buffer_write_i16(buf, obj->image_id);
        buffer_write_i16(buf, obj->expanded.image_id);
        buffer_write_u8(buf, obj->distant_battle_travel_months);
        buffer_write_i16(buf, obj->expanded.x);
        buffer_write_i16(buf, obj->expanded.y);
        buffer_write_u8(buf, full->city_type);
        buffer_write_u8(buf, full->city_name_id);
        buffer_write_u8(buf, obj->trade_route_id);
        buffer_write_u8(buf, full->trade_route_open);
        buffer_write_u32(buf, full->trade_route_cost);
        if (obj->type == EMPIRE_OBJECT_CITY) {
            for (int r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
                buffer_write_u32(buf, full->city_sells_resource[r]);
            }
            for (int r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
                buffer_write_u32(buf, full->city_buys_resource[r]);
            }
            for (int r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
                buffer_write_u32(buf, full->route_resource_cost[r]);
            }
        }
        buffer_write_u8(buf, obj->invasion_path_id);
        buffer_write_u8(buf, obj->invasion_years);
        buffer_write_raw(buf, full->city_custom_name, sizeof(full->city_custom_name));
        buffer_write_u8(buf, obj->empire_city_icon);
        buffer_write_u8(buf, full->empire_city_icon);
        buffer_write_u8(buf, obj->future_trade_after_icon);
        buffer_write_i16(buf, obj->order_index);
        buffer_write_i16(buf, obj->parent_object_id);
        buffer_write_u8(buf, full->route_hidden);
    }
}

void empire_object_add_to_cities(full_empire_object *full)
{
    if (!full->in_use || full->obj.type != EMPIRE_OBJECT_CITY) {
        return;
    }
    empire_city *city = empire_city_get_new();
    if (!city) {
        log_error("Unable to allocate enough memory for the empire cities array. The game will now crash.", 0, 0);
        return;
    }

    city->in_use = 1;
    city->type = full->city_type;
    city->name_id = full->city_name_id;
    if (city->type == EMPIRE_CITY_TRADE || city->type == EMPIRE_CITY_FUTURE_TRADE) {
        // create trade route
        full->obj.trade_route_id = trade_route_new();
        array_item(objects, full->obj.id + 1)->obj.trade_route_id = full->obj.trade_route_id;

        for (int point_index = 0; point_index < objects.size; ) {
            unsigned int point_id = empire_object_get_next_in_order(full->obj.id + 1, &point_index);
            if (!point_id) {
                break;
            }
            full_empire_object *trade_point = array_item(objects, point_id);
            if (trade_point->obj.type != EMPIRE_OBJECT_TRADE_WAYPOINT) {
                break;
            }
            trade_point->obj.trade_route_id = full->obj.trade_route_id;
        }

        city->route_id = full->obj.trade_route_id;
        city->is_open = full->trade_route_open;
        city->cost_to_open = full->trade_route_cost;
        city->is_sea_trade = empire_object_is_sea_trade_route(full->obj.trade_route_id);

        // set sell/buy resources and set trade route accordingly
        for (resource_type resource = RESOURCE_MIN; resource < RESOURCE_MAX; resource++) {
            city->sells_resource[resource] = 0;
            city->buys_resource[resource] = 0;
            if (empire_object_city_sells_resource(full->obj.id, resource)) {
                city->sells_resource[resource] = 1;
            }
            int buys = empire_object_city_buys_resource(full->obj.id, resource);
            if (buys) {
                city->buys_resource[resource] = 1;
            }
            int amount = 0;
            if (full->city_buys_resource[resource]) {
                amount = full->city_buys_resource[resource];
            } else if (full->city_sells_resource[resource]) {
                amount = full->city_sells_resource[resource];
            }
            trade_route_set(city->route_id, resource, amount, buys);
        }
    }
    if (city->type == EMPIRE_CITY_OURS) {
        // When it's our city set the sell resources but don't create route
        for (int resource = RESOURCE_MIN; resource < RESOURCE_MAX; resource++) {
            city->sells_resource[resource] = 0;
            city->buys_resource[resource] = 0;
            if (empire_object_city_sells_resource(full->obj.id, resource)) {
                city->sells_resource[resource] = 1;
            }
        }
    }
    city->trader_entry_delay = 4;
    city->trader_figure_ids[0] = 0;
    city->trader_figure_ids[1] = 0;
    city->trader_figure_ids[2] = 0;
    city->empire_object_id = full->obj.id;
}

void empire_object_init_cities(int empire_id)
{
    empire_city_clear_all();
    if (!trade_route_init()) {
        return;
    }
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (!obj->in_use || obj->obj.type != EMPIRE_OBJECT_CITY) {
            continue;
        }
        empire_city *city = empire_city_get_new();
        if (!city) {
            log_error("Unable to allocate enough memory for the empire cities array. The game will now crash.", 0, 0);
            return;
        }
        city->in_use = 1;
        city->type = obj->city_type;
        city->name_id = obj->city_name_id;
        if (obj->obj.trade_route_id < 0) {
            obj->obj.trade_route_id = 0;
        }
        if (obj->obj.trade_route_id >= LEGACY_MAX_ROUTES && empire_id != SCENARIO_CUSTOM_EMPIRE) {
            obj->obj.trade_route_id = LEGACY_MAX_ROUTES - 1;
        }

        if (empire_id != SCENARIO_CUSTOM_EMPIRE) {
            while (obj->obj.trade_route_id >= trade_route_count()) {
                trade_route_new();
            }
        }

        if (empire_id == SCENARIO_CUSTOM_EMPIRE &&
            (city->type == EMPIRE_CITY_TRADE || city->type == EMPIRE_CITY_FUTURE_TRADE)) {
            obj->obj.trade_route_id = trade_route_new();
            array_item(objects, obj->obj.id + 1)->obj.trade_route_id = obj->obj.trade_route_id;
            for (int j = obj->obj.id + 2; (unsigned int) j < objects.size; j++) {
                full_empire_object *waypoint = array_item(objects, j);
                if (waypoint->obj.type != EMPIRE_OBJECT_TRADE_WAYPOINT) {
                    break;
                }
                waypoint->obj.trade_route_id = obj->obj.trade_route_id;
            }
        }

        city->route_id = obj->obj.trade_route_id;
        city->is_open = obj->trade_route_open;
        city->cost_to_open = obj->trade_route_cost;
        city->is_sea_trade = empire_object_is_sea_trade_route(obj->obj.trade_route_id);

        for (int resource = RESOURCE_MIN; resource < RESOURCE_MAX; resource++) {
            city->sells_resource[resource] = 0;
            city->buys_resource[resource] = 0;
            if (city->type == EMPIRE_CITY_DISTANT_ROMAN
                || city->type == EMPIRE_CITY_DISTANT_FOREIGN
                || city->type == EMPIRE_CITY_VULNERABLE_ROMAN
                || city->type == EMPIRE_CITY_FUTURE_ROMAN) {
                continue;
            }
            if (empire_object_city_sells_resource(array_index, resource)) {
                city->sells_resource[resource] = 1;
            }
            int buys = empire_object_city_buys_resource(array_index, resource);
            if (buys) {
                city->buys_resource[resource] = 1;
            }
            if (city->type != EMPIRE_CITY_OURS) {
                int amount = 0;
                if (obj->city_buys_resource[resource]) {
                    amount = obj->city_buys_resource[resource];
                } else if (obj->city_sells_resource[resource]) {
                    amount = obj->city_sells_resource[resource];
                }
                trade_route_set(city->route_id, resource, amount, buys);
            }
        }
        city->trader_entry_delay = 4;
        city->trader_figure_ids[0] = 0;
        city->trader_figure_ids[1] = 0;
        city->trader_figure_ids[2] = 0;
        city->empire_object_id = array_index;
    }
    if (empire_id != SCENARIO_CUSTOM_EMPIRE) {
        empire_city_update_our_fish_and_meat_production();
    }
    empire_city_update_trading_data(empire_id);
}

int empire_object_init_distant_battle_travel_months(empire_object_type object_type)
{
    int month = 0;
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use && obj->obj.type == object_type) {
            month++;
            obj->obj.distant_battle_travel_months = month;
        }
    }
    return month;
}

full_empire_object *empire_object_get_full(int object_id)
{
    return array_item(objects, object_id);
}

full_empire_object *empire_object_get_new(void)
{
    full_empire_object *obj;
    array_new_item_after_index(objects, 1, obj);
    return obj;
}

void empire_object_remove(int id)
{
    array_item(objects, id)->in_use = 0;
}

empire_object *empire_object_get(int object_id)
{
    return &array_item(objects, object_id)->obj;
}

int empire_object_get_in_order(int parent_id, int order_index)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->obj.parent_object_id == parent_id && obj->obj.order_index == order_index) {
            if (obj->in_use) {
                return obj->obj.id;
            }
        }
    }
    return 0;
}

int empire_object_get_next_in_order(int parent_id, int *current_order_index)
{
    return empire_object_get_in_order(parent_id, ++*current_order_index);
}

int empire_object_get_highest_index(int parent_id)
{
    int highest_index = 0;
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use) {
            if (obj->obj.parent_object_id == parent_id) {
                highest_index = obj->obj.order_index > highest_index ? obj->obj.order_index : highest_index;
            }
        }
    }
    return highest_index;
}

const empire_object *empire_object_get_our_city(void)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use) {
            if (obj->obj.type == EMPIRE_OBJECT_CITY && obj->city_type == EMPIRE_CITY_OURS) {
                return &obj->obj;
            }
        }
    }
    return 0;
}

const empire_object *empire_object_get_border(void)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use) {
            if (obj->obj.type == EMPIRE_OBJECT_BORDER) {
                return &obj->obj;
            }
        }
    }
    return 0;
}

void empire_object_change_border_width(int width)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use) {
            if (obj->obj.type == EMPIRE_OBJECT_BORDER) {
                obj->obj.width = width;
            }
        }
    }
}

const empire_object *empire_object_get_trade_city(int trade_route_id)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use) {
            if (obj->obj.type == EMPIRE_OBJECT_CITY && obj->obj.trade_route_id == trade_route_id) {
                return &obj->obj;
            }
        }
    }
    return 0;
}

const empire_object *empire_object_get_battle(int path_id, int year)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use) {
            if (obj->obj.type == EMPIRE_OBJECT_BATTLE_ICON && obj->obj.invasion_path_id == path_id
                && obj->obj.invasion_years == year) {
                return &obj->obj;
            }
        }
    }
    return 0;
}

const empire_object *empire_object_get_latest_battle(int path_id)
{
    int highest_year = 0;
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->obj.type == EMPIRE_OBJECT_BATTLE_ICON && obj->obj.invasion_path_id == path_id
            && obj->obj.invasion_years > highest_year) {
            highest_year = obj->obj.invasion_years;
        }
    }
    return empire_object_get_battle(path_id, highest_year);
}

const empire_object *empire_object_get_distant_battle(int month, int enemy)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use && obj->obj.type == (enemy ? EMPIRE_OBJECT_ENEMY_ARMY : EMPIRE_OBJECT_ROMAN_ARMY) &&
            obj->obj.distant_battle_travel_months == month) {
            return &obj->obj;
        }
    }
    return 0;
}

int empire_object_get_latest_distant_battle(int enemy)
{
    int highest_month = 0;
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use && obj->obj.type == (enemy ? EMPIRE_OBJECT_ENEMY_ARMY : EMPIRE_OBJECT_ROMAN_ARMY) &&
            obj->obj.distant_battle_travel_months > highest_month) {
            highest_month = obj->obj.distant_battle_travel_months;
        }
    }
    return highest_month;
}

void empire_object_foreach(void (*callback)(const empire_object *))
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use) {
            callback(&obj->obj);
        }
    }
}
void empire_object_foreach_of_type(void (*callback)(const empire_object *), empire_object_type type)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use && obj->obj.type == type) {
            callback(&obj->obj);
        }
    }
}

int empire_object_get_max_invasion_path(void)
{
    int max_path = 0;
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use && obj->obj.type == EMPIRE_OBJECT_BATTLE_ICON) {
            if (obj->obj.invasion_path_id > max_path) {
                max_path = obj->obj.invasion_path_id;
            }
        }
    }
    return max_path;
}

int empire_object_get_closest(int x, int y)
{
    int min_dist = 10000;
    int min_obj_id = 0;
    int city_is_selected = 0;
    full_empire_object *full;
    array_foreach(objects, full) {
        if (!full->in_use) {
            continue;
        }
        const empire_object *obj = &full->obj;
        if (obj->type == EMPIRE_OBJECT_LAND_TRADE_ROUTE || obj->type == EMPIRE_OBJECT_SEA_TRADE_ROUTE) {
            // make trade route icons unselectable
            continue;
        }
        int obj_x, obj_y, width, height;
        if (city_is_selected && obj->type != EMPIRE_OBJECT_CITY) {
            //Prioritize selecting cities if available
            continue;
        }
        if (scenario_empire_is_expanded()) {
            obj_x = obj->expanded.x;
            obj_y = obj->expanded.y;
        } else {
            obj_x = obj->x;
            obj_y = obj->y;
        }
        int is_edge = obj->type == EMPIRE_OBJECT_TRADE_WAYPOINT || obj->type == EMPIRE_OBJECT_BORDER_EDGE;
        if (obj->height) {
            width = obj->width;
            height = obj->height;
        } else if (is_edge) {
            width = 19;
            height = 18;
        } else {
            const image *img = image_get(obj->image_id);
            width = img->width;
            height = img->height;
        }

        if (obj_x - (is_edge * width / 2) > x || obj_x + width / 1 + is_edge <= x) {
            continue;
        }
        if (obj_y - (is_edge * height / 2) > y || obj_y + height / 1 + is_edge <= y) {
            continue;
        }
        int dist = calc_maximum_distance(x, y, obj_x + obj->width / 2, obj_y + obj->height / 2);

        // Prioritize selecting cities
        if ((dist < min_dist) || (obj->type == EMPIRE_OBJECT_CITY && !city_is_selected)) {
            if (obj->type == EMPIRE_OBJECT_CITY) {
                city_is_selected = 1;
            }
            min_dist = dist;
            min_obj_id = array_index + 1;
        }
    }
    return min_obj_id;
}

int empire_object_get_at(int x, int y)
{
    full_empire_object *full;
    array_foreach(objects, full) {
        if (!full->in_use) {
            continue;
        }
        const empire_object *obj = &full->obj;
        if (obj->type == EMPIRE_OBJECT_BORDER || obj->type == EMPIRE_OBJECT_LAND_TRADE_ROUTE
            || obj->type == EMPIRE_OBJECT_SEA_TRADE_ROUTE) {
            continue;
        }
        int obj_x, obj_y, width, height;
        if (scenario_empire_is_expanded()) {
            obj_x = obj->expanded.x;
            obj_y = obj->expanded.y;
        } else {
            obj_x = obj->x;
            obj_y = obj->y;
        }
        int is_edge = obj->type == EMPIRE_OBJECT_TRADE_WAYPOINT || obj->type == EMPIRE_OBJECT_BORDER_EDGE;
        if (obj->height) {
            width = obj->width;
            height = obj->height;
        } else if (is_edge) {
            width = 19;
            height = 18;
        } else {
            const image *img = image_get(obj->image_id);
            width = img->width;
            height = img->height;
        }
        if ((x >= obj_x - (width / 2 * is_edge) && x <= obj_x + width / 1 + is_edge) &&
            (y >= obj_y - (height / 2 * is_edge) && y <= obj_y + height / 1 + is_edge)) {
            return obj->id;
        }
    }
    return 0;
}

int empire_object_get_nearest_of_type_with_condition(int x, int y, empire_object_type type, int (*condition)(const empire_object *))
{
    int min_dist = 9999;
    int min_id = 0;
    full_empire_object *full;
    array_foreach(objects, full) {
        if (!full->in_use) {
            continue;
        }
        const empire_object *obj = &full->obj;
        if (obj->type != type) {
            continue;
        }
        if (!condition(obj)) {
            continue;
        }
        int obj_x, obj_y;
        if (scenario_empire_is_expanded()) {
            obj_x = obj->expanded.x;
            obj_y = obj->expanded.y;
        } else {
            obj_x = obj->x;
            obj_y = obj->y;
        }
        int dist = calc_euclidean_distance(obj_x, obj_y, x, y);
        if (dist < min_dist) {
            min_dist = dist;
            min_id = obj->id;
        }
    }
    if (min_dist != 9999 && min_id) {
        return min_id;
    }
    return 0;
}

static int object_no_condition(const empire_object *obj)
{
    return 1;
}

int empire_object_get_nearest_of_type(int x, int y, empire_object_type type)
{
    return empire_object_get_nearest_of_type_with_condition(x, y, type, object_no_condition);
}

int empire_object_ornament_image_id_get(int ornament_id)
{
    return ornament_id < ORIGINAL_ORNAMENTS ? BASE_ORNAMENT_IMAGE_ID + ornament_id :
        ORIGINAL_ORNAMENTS - ornament_id - 2;
}

int empire_object_ornament_id_get(int image_id)
{
    return image_id < 0 ? ORIGINAL_ORNAMENTS - 2 - image_id : image_id - BASE_ORNAMENT_IMAGE_ID;
}

int empire_object_count_ornaments(void)
{
    int total_ornaments = 0;
    full_empire_object *full;
    array_foreach(objects, full) {
        if (full->in_use && full->obj.type == EMPIRE_OBJECT_ORNAMENT && full->obj.image_id != -1) {
            total_ornaments++;
        }
    }
    return total_ornaments;
}

int empire_object_get_ornament(int image_id)
{
    full_empire_object *full;
    array_foreach(objects, full) {
        if (full->in_use && full->obj.type == EMPIRE_OBJECT_ORNAMENT && full->obj.image_id == image_id) {
            return full->obj.id;
        }
    }
    return 0;
}

int empire_object_add_ornament(int ornament_id)
{
    int image_id = empire_object_ornament_image_id_get(ornament_id);
    if (empire_object_get_ornament(image_id)) {
        return 1;
    }
    full_empire_object *obj = empire_object_get_new();
    if (!obj) {
        log_error("Error creating new object - out of memory", 0, 0);
        return 0;
    }
    obj->in_use = 1;
    obj->obj.type = EMPIRE_OBJECT_ORNAMENT;
    obj->obj.image_id = image_id;
    obj->obj.x = ORNAMENT_POSITIONS[ornament_id].x;
    obj->obj.y = ORNAMENT_POSITIONS[ornament_id].y;
    const image *img = image_get(assets_lookup_image_id(ASSET_FIRST_ORNAMENT) - 1 - image_id);
    obj->obj.width = img->width;
    obj->obj.height = img->height;
    return 1;
}

void empire_object_set_expanded(int object_id, int new_city_type)
{
    full_empire_object *obj = array_item(objects, object_id);
    obj->city_type = new_city_type;
    if (new_city_type == EMPIRE_CITY_TRADE) {
        obj->obj.expanded.image_id = image_group(GROUP_EMPIRE_CITY_TRADE);
    } else if (new_city_type == EMPIRE_CITY_DISTANT_ROMAN) {
        obj->obj.expanded.image_id = image_group(GROUP_EMPIRE_CITY_DISTANT_ROMAN);
    }
}

int empire_object_city_buys_resource(int object_id, int resource)
{
    const full_empire_object *object = array_item(objects, object_id);
    if (object->city_buys_resource[resource] && resource_is_storable(resource)) {
        return 1;
    }
    return 0;
}

int empire_object_city_sells_resource(int object_id, int resource)
{
    const full_empire_object *object = array_item(objects, object_id);
    if (object->city_sells_resource[resource] && resource_is_storable(resource)) {
        return 1;
    }
    return 0;
}

void empire_object_city_force_sell_resource(int object_id, int resource)
{
    array_item(objects, object_id)->city_sells_resource[resource] = 1;
}

int empire_object_is_sea_trade_route(int route_id)
{
    full_empire_object *obj;
    array_foreach(objects, obj) {
        if (obj->in_use && obj->obj.trade_route_id == route_id) {
            if (obj->obj.type == EMPIRE_OBJECT_SEA_TRADE_ROUTE) {
                return 1;
            }
            if (obj->obj.type == EMPIRE_OBJECT_LAND_TRADE_ROUTE) {
                return 0;
            }
        }
    }
    return 0;
}

void empire_object_set_trade_route_coords(const empire_object *our_city)
{
    int *section_distances = 0;
    for (int i = 0; i < empire_object_count(); i++) {
        full_empire_object *trade_city = empire_object_get_full(i);
        if (
            !trade_city->in_use ||
            trade_city->obj.type != EMPIRE_OBJECT_CITY ||
            trade_city->city_type == EMPIRE_CITY_OURS ||
            (trade_city->city_type != EMPIRE_CITY_TRADE && trade_city->city_type != EMPIRE_CITY_FUTURE_TRADE)
            ) {
            continue;
        }
        empire_object *trade_route = empire_object_get(i + 1);

        if (!section_distances) {
            section_distances = malloc(sizeof(int) * (empire_object_count() - 1));
        }
        int sections = 0;
        int distance = 0;
        int last_x = our_city->x + 25;
        int last_y = our_city->y + 25;
        int x_diff, y_diff;
        for (int j = 0; j < empire_object_count(); ) {
            int obj_id = empire_object_get_next_in_order(i + 1, &j);
            if (!obj_id) {
                break;
            }
            empire_object *obj = empire_object_get(obj_id);
            if (obj->type != EMPIRE_OBJECT_TRADE_WAYPOINT) {
                break;
            }
            x_diff = obj->x - last_x;
            y_diff = obj->y - last_y;
            section_distances[sections] = (int) sqrt(x_diff * x_diff + y_diff * y_diff);
            distance += section_distances[sections];
            last_x = obj->x;
            last_y = obj->y;
            sections++;
        }
        x_diff = trade_city->obj.x + 25 - last_x;
        y_diff = trade_city->obj.y + 25 - last_y;
        section_distances[sections] = (int) sqrt(x_diff * x_diff + y_diff * y_diff);
        distance += section_distances[sections];
        sections++;

        last_x = our_city->x + 25;
        last_y = our_city->y + 25;
        int next_x = trade_city->obj.x + 25;
        int next_y = trade_city->obj.y + 25;

        if (sections == 1) {
            trade_route->x = (next_x + last_x) / 2 - 16;
            trade_route->y = (next_y + last_y) / 2 - 10;
            continue;
        }
        int crossed_distance = 0;
        int current_section = 0;
        int remaining_distance = 0;
        while (current_section < sections) {
            if (current_section == sections - 1) {
                next_x = trade_city->obj.x + 25;
                next_y = trade_city->obj.y + 25;
            } else {
                int obj_id = empire_object_get_next_in_order(i + 1, &current_section);
                if (!obj_id) {
                    break;
                }
                empire_object *obj = empire_object_get(obj_id);
                next_x = obj->x;
                next_y = obj->y;
            }
            if (section_distances[current_section] + crossed_distance > distance / 2) {
                remaining_distance = distance / 2 - crossed_distance;
                break;
            }
            last_x = next_x;
            last_y = next_y;
            crossed_distance += section_distances[current_section];
        }
        x_diff = next_x - last_x;
        y_diff = next_y - last_y;
        int x_factor = calc_percentage(x_diff, section_distances[current_section]);
        int y_factor = calc_percentage(y_diff, section_distances[current_section]);
        trade_route->x = calc_adjust_with_percentage(remaining_distance, x_factor) + last_x - 16;
        trade_route->y = calc_adjust_with_percentage(remaining_distance, y_factor) + last_y - 10;

        i += sections; // We know the following objects are waypoints so we skip them
    }
    free(section_distances);
}

static int get_animation_offset(int image_id, int current_index)
{
    if (current_index <= 0) {
        current_index = 1;
    }
    const image *img = image_get(image_id);
    if (!img->animation) {
        return 0;
    }
    int animation_speed = img->animation->speed_id;
    if (!game_animation_should_advance(animation_speed)) {
        return current_index;
    }
    if (img->animation->can_reverse) {
        int is_reverse = 0;
        if (current_index & 0x80) {
            is_reverse = 1;
        }
        int current_sprite = current_index & 0x7f;
        if (is_reverse) {
            current_index = current_sprite - 1;
            if (current_index < 1) {
                current_index = 1;
                is_reverse = 0;
            }
        } else {
            current_index = current_sprite + 1;
            if (current_index > img->animation->num_sprites) {
                current_index = img->animation->num_sprites;
                is_reverse = 1;
            }
        }
        if (is_reverse) {
            current_index = current_index | 0x80;
        }
    } else {
        // Absolutely normal case
        current_index++;
        if (current_index > img->animation->num_sprites) {
            current_index = 1;
        }
    }
    return current_index;
}

int empire_object_update_animation(const empire_object *obj, int image_id)
{
    return array_item(objects, obj->id)->obj.animation_index = get_animation_offset(image_id, obj->animation_index);
}

static int is_name_rome(const uint8_t *name)
{
    if (strcmp((const char *) name, "Rome") == 0 || strcmp((const char *) name, "Roma") == 0 ||
        strcmp((const char *) name, "Rom") == 0 || strcmp((const char *) name, "Rzym") == 0 ||
        strcmp((const char *) name, "Рим") == 0) {
        return 1;
    }
    return 0;
}
empire_city_icon_type empire_object_get_random_icon_for_empire_object(full_empire_object *full_obj)
{
    if (full_obj->obj.type != EMPIRE_OBJECT_CITY) {
        return EMPIRE_CITY_ICON_DEFAULT; //early return for non-city objects
    }
    static const empire_city_icon_type alloc_our_town[] = { // our town
        EMPIRE_CITY_ICON_OUR_CITY,
    };
    static const empire_city_icon_type alloc_trade_sea[] = { // sea trade
        EMPIRE_CITY_ICON_RESOURCE_FOOD,
        EMPIRE_CITY_ICON_RESOURCE_GOODS,
        EMPIRE_CITY_ICON_RESOURCE_SEA,
        EMPIRE_CITY_ICON_TRADE_TOWN,
        EMPIRE_CITY_ICON_TRADE_VILLAGE,
        EMPIRE_CITY_ICON_TRADE_SEA,
        EMPIRE_CITY_ICON_TRADE_CITY,
    };
    static const empire_city_icon_type alloc_trade_land[] = { // land trade
        EMPIRE_CITY_ICON_RESOURCE_FOOD,
        EMPIRE_CITY_ICON_RESOURCE_GOODS,
        EMPIRE_CITY_ICON_TRADE_TOWN,
        EMPIRE_CITY_ICON_TRADE_VILLAGE,
        EMPIRE_CITY_ICON_TRADE_LAND,
        EMPIRE_CITY_ICON_TRADE_CITY,
    };
    static const empire_city_icon_type alloc_roman_town[] = { // all other roman
        EMPIRE_CITY_ICON_ROMAN_TOWN,
        EMPIRE_CITY_ICON_ROMAN_VILLAGE,
        EMPIRE_CITY_ICON_ROMAN_CITY,
    };
    static const empire_city_icon_type alloc_rome[] = { // rome
        EMPIRE_CITY_ICON_ROMAN_CAPITAL,
    };
    static const empire_city_icon_type alloc_far_away_town[] = { // foreign
        EMPIRE_CITY_ICON_DISTANT_TOWN,
        EMPIRE_CITY_ICON_DISTANT_VILLAGE,
        EMPIRE_CITY_ICON_DISTANT_CITY,
    };
    static const empire_city_icon_type alloc_future_trade[] = { // future trade before conversion
        EMPIRE_CITY_ICON_CONSTRUCTION,
        EMPIRE_CITY_ICON_ROMAN_VILLAGE,
    };

    int array_size = 0;
    static const empire_city_icon_type *random_array;
    const uint8_t *cityname = NULL;

    if (full_obj->city_name_id) {
        cityname = lang_get_string(21, full_obj->city_name_id);
    } else if (full_obj->city_custom_name[0] != 0) {
        cityname = full_obj->city_custom_name;
    } else {
        cityname = string_from_ascii("Invalid city name");
    } // fetch name

    if (is_name_rome(cityname)) { // Rome
        array_size = sizeof(alloc_rome) / sizeof(empire_city_icon_type);
        random_array = alloc_rome;
    } else if (full_obj->city_type == EMPIRE_CITY_OURS) { // our town
        array_size = sizeof(alloc_our_town) / sizeof(empire_city_icon_type);
        random_array = alloc_our_town;
    } else if (full_obj->city_type == EMPIRE_CITY_TRADE) { // trade town
        int is_sea = empire_city_is_trade_route_sea(full_obj->obj.trade_route_id);
        if (is_sea) {
            array_size = sizeof(alloc_trade_sea) / sizeof(empire_city_icon_type); // sea
            random_array = alloc_trade_sea;
        } else {
            array_size = sizeof(alloc_trade_land) / sizeof(empire_city_icon_type); // land
            random_array = alloc_trade_land;
        }
    } else if (full_obj->city_type == EMPIRE_CITY_FUTURE_ROMAN || full_obj->city_type == EMPIRE_CITY_DISTANT_FOREIGN) {
        array_size = sizeof(alloc_far_away_town) / sizeof(empire_city_icon_type); // foreign
        random_array = alloc_far_away_town;
    } else if (full_obj->city_type == EMPIRE_CITY_FUTURE_TRADE) { // future trade
        array_size = sizeof(alloc_future_trade) / sizeof(empire_city_icon_type);
        random_array = alloc_future_trade;
    } else { // all other roman
        array_size = sizeof(alloc_roman_town) / sizeof(empire_city_icon_type);
        random_array = alloc_roman_town;
    }
    empire_city_icon_type random_icon = random_array[random_between_from_stdlib(0, array_size)];
    return random_icon;
}
