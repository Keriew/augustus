#include "action_types.h"

#include "building/destruction.h"
#include "building/dock.h"
#include "building/granary.h"
#include "building/industry.h"
#include "building/menu.h"
#include "building/monument.h"
#include "building/properties.h"
#include "building/warehouse.h"
#include "city/data_private.h"
#include "city/emperor.h"
#include "city/finance.h"
#include "city/gods.h"
#include "city/health.h"
#include "city/labor.h"
#include "city/message.h"
#include "city/migration.h"
#include "city/resource.h"
#include "city/ratings.h"
#include "city/sentiment.h"
#include "city/trade.h"
#include "city/victory.h"
#include "city/view.h"
#include "core/calc.h"
#include "core/random.h"
#include "core/string.h"
#include "empire/city.h"
#include "empire/object.h"
#include "empire/trade_prices.h"
#include "empire/trade_route.h"
#include "game/time.h"
#include "game/resource.h"
#include "graphics/weather.h"
#include "figure/properties.h"
#include "map/building.h"
#include "map/figure.h"
#include "map/grid.h"
#include "map/property.h"
#include "map/routing_terrain.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "scenario/allowed_building.h"
#include "scenario/criteria.h"
#include "scenario/custom_variable.h"
#include "scenario/data.h"
#include "scenario/event/controller.h"
#include "scenario/event/formula.h"
#include "scenario/event/parameter_city.h"
#include "scenario/gladiator_revolt.h"
#include "scenario/custom_messages.h"
#include "scenario/invasion.h"
#include "scenario/property.h"
#include "scenario/request.h"
#include "scenario/scenario.h"
#include "sound/effect.h"

#include <stdlib.h>

#define BUILDING_RUBBLE -1

int scenario_action_type_change_allowed_buildings_execute(scenario_action_t *action)
{
    int building_id = action->parameter1;
    int allowed = action->parameter2;

    scenario_allowed_building_set(building_id, allowed);
    building_menu_update();

    return 1;
}

int scenario_action_type_change_city_rating_execute(scenario_action_t *action)
{
    selected_rating rating = action->parameter1;
    int value = scenario_formula_evaluate_formula(action->parameter2);
    int is_hard_set = action->parameter3;

    switch (rating) {
        case SELECTED_RATING_PROSPERITY:
            if (is_hard_set) {
                city_ratings_set_prosperity(value);
            } else {
                city_ratings_change_prosperity(value);
            }
            break;
        case SELECTED_RATING_PEACE:
            if (is_hard_set) {
                city_ratings_set_peace(value);
            } else {
                city_ratings_change_peace(value);
            }
            break;
        default:
            break;
    }

    return 1;
}

int scenario_action_type_change_custom_variable_execute(scenario_action_t *action)
{
    int variable_id = action->parameter1;
    int value = scenario_formula_evaluate_formula(action->parameter2);
    int is_hard_set = action->parameter3;

    if (!is_hard_set) {
        value = scenario_custom_variable_get_value(variable_id) + value;
    }

    scenario_custom_variable_set_value(variable_id, value);

    return 1;
}

int scenario_action_type_change_custom_variable_visibility(scenario_action_t *action)
{
    int variable_id = action->parameter1;
    int value = action->parameter2;
    scenario_custom_variable_set_visibility(variable_id, value);
    return 1;
}

int scenario_action_type_custom_variable_formula_execute(scenario_action_t *action)
{
    int variable_id = action->parameter1;
    unsigned int formula_id = (unsigned int) action->parameter2; //cast

    int evaluation = scenario_formula_evaluate_formula(formula_id);
    scenario_custom_variable_set_value(variable_id, evaluation);
    return 1;
}

int scenario_action_type_custom_variable_city_property_execute(scenario_action_t *action)
{
    int value = scenario_event_parameter_city_for_action(action);
    int variable_id = action->parameter1;
    scenario_custom_variable_set_value(variable_id, value);
    return 1;
}

int scenario_action_type_change_resource_produced_execute(scenario_action_t *action)
{
    int resource = city_resource_resolve_random(action->parameter1);
    int new_state = action->parameter2;

    int successfully_changed = empire_city_change_own_resource_availability(resource, new_state);
    building_menu_update();
    building_dock_enable_resource_in_all_docks(resource);

    return successfully_changed;
}

int scenario_action_type_change_resource_stockpiles_execute(scenario_action_t *action)
{
    int resource = city_resource_resolve_random(action->parameter1);
    int amount = scenario_formula_evaluate_formula(action->parameter2);
    storage_types storage_type = action->parameter3;
    int respect_settings = action->parameter4;

    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }
    if (amount == 0) {
        return 1;
    }

    int remaining = abs(amount);
    int to_remove = (amount < 0);
    switch (storage_type) {
        case STORAGE_TYPE_ALL:
            if (to_remove) {
                remaining = building_warehouses_remove_resource(resource, remaining);
                remaining = building_granaries_remove_resource(resource, remaining);
            } else {
                remaining = building_warehouses_add_resource(resource, remaining, respect_settings);
                remaining = building_granaries_add_resource(resource, remaining, respect_settings);
            }
            break;
        case STORAGE_TYPE_GRANARIES:
            if (to_remove) {
                remaining = building_granaries_remove_resource(resource, remaining);
            } else {
                remaining = building_granaries_add_resource(resource, remaining, respect_settings);
            }
            break;
        case STORAGE_TYPE_WAREHOUSES:
            if (to_remove) {
                remaining = building_warehouses_remove_resource(resource, remaining);
            } else {
                remaining = building_warehouses_add_resource(resource, remaining, respect_settings);
            }
            break;
        default:
            break;
    }

    return 1;
}

int scenario_action_type_city_health_execute(scenario_action_t *action)
{
    int is_hard_set = action->parameter2;
    int adjustment = scenario_formula_evaluate_formula(action->parameter1);

    if (is_hard_set) {
        city_health_set(adjustment);
    } else {
        city_health_change(adjustment);
    }

    return 1;
}

int scenario_action_type_empire_map_convert_future_trade_city_execute(scenario_action_t *action)
{
    int target_city_id = action->parameter1;
    int show_message = action->parameter2;

    empire_city *city = empire_city_get(target_city_id);
    if (city->type == EMPIRE_CITY_FUTURE_TRADE) {
        city->type = EMPIRE_CITY_TRADE;
        full_empire_object *full = empire_object_get_full(city->empire_object_id);
        full->city_type = city->type;
        if (!full->obj.future_trade_after_icon) {
            full->obj.future_trade_after_icon = empire_object_get_random_icon_for_empire_object(full);
        }
        building_menu_update();

        if (show_message) {
            city_message_post(1, MESSAGE_EMPIRE_HAS_EXPANDED, 0, 0);
        }
        return 1;
    }

    return 0;
}

int scenario_action_type_favor_add_execute(scenario_action_t *action)
{
    int adjustment = scenario_formula_evaluate_formula(action->parameter1);
    city_ratings_change_favor(adjustment);

    return 1;
}

int scenario_action_type_gladiator_revolt_execute(scenario_action_t *action)
{
    scenario_gladiator_revolt_start_new();

    return 1;
}

int scenario_action_type_invasion_immediate_execute(scenario_action_t *action)
{
    int attack_type = action->parameter1;
    int size = scenario_formula_evaluate_formula(action->parameter2);
    int invasion_point = scenario_formula_evaluate_formula(action->parameter3);
    int target_type = action->parameter4;
    int enemy_id = action->parameter5;

    // Invasion points are internally 0-indexed, but the map editor displays them as 1-indexed, convert to adjust for this
    invasion_point -= 1;

    if (invasion_point < 0 || invasion_point > MAX_INVASION_POINTS) {
        return 0;
    }
    if (enemy_id < ENEMY_UNDEFINED || enemy_id >= ENEMY_MAX) {
        enemy_id = ENEMY_UNDEFINED;
    }

    scenario_invasion_start_from_action(attack_type, size, invasion_point, target_type, enemy_id);

    return 1;
}

int scenario_action_type_money_add_execute(scenario_action_t *action)
{
    int adjustment = scenario_formula_evaluate_formula(action->parameter1);
    city_finance_treasury_add_miscellaneous(adjustment);

    return 1;
}

int scenario_action_type_request_immediately_start_execute(scenario_action_t *action)
{
    int total_months = game_time_total_months();
    if (total_months < 1) {
        return 0; // Firing this (request immediately) event off at the start of the scenario breaks it. So prevent that.
    }

    unsigned int request_id = action->parameter1;
    if (request_id >= scenario_request_count_total()) {
        return 0;
    }

    return scenario_request_force_start(request_id);
}

int scenario_action_type_rome_wages_execute(scenario_action_t *action)
{
    int is_hard_set = action->parameter2;
    int adjustment = scenario_formula_evaluate_formula(action->parameter1);

    city_data.labor.months_since_last_wage_change = 0;

    int current_wages = city_labor_wages_rome();
    if (is_hard_set && adjustment == current_wages) {
        return 1;
    }

    if (is_hard_set) {
        if (adjustment < 1) {
            adjustment = 1;
        }

        city_data.labor.wages_rome = adjustment;
        if (adjustment > current_wages) {
            city_message_post(1, MESSAGE_ROME_RAISES_WAGES, 0, 0);
        } else {
            city_message_post(1, MESSAGE_ROME_LOWERS_WAGES, 0, 0);
        }
    } else {
        if (adjustment == 0) {
            return 1;
        }

        city_data.labor.wages_rome += adjustment;
        if (adjustment > 0) {
            city_message_post(1, MESSAGE_ROME_RAISES_WAGES, 0, 0);
        } else {
            city_message_post(1, MESSAGE_ROME_LOWERS_WAGES, 0, 0);
        }
    }

    if (city_data.labor.wages_rome < 1) {
        city_data.labor.wages_rome = 1;
    }

    return 1;
}

int scenario_action_type_savings_add_execute(scenario_action_t *action)
{
    int adjustment = scenario_formula_evaluate_formula(action->parameter1);
    city_emperor_add_personal_savings(adjustment);

    return 1;
}

int scenario_action_type_building_force_collapse_execute(scenario_action_t *action)
{
    int grid_offset1 = action->parameter1;
    int grid_offset2 = action->parameter2;
    int type = action->parameter3;
    int destroy_all = action->parameter4;
    grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);

    for (int i = 0; i < slice->size; i++) {
        int current_grid_offset = slice->grid_offsets[i];
        if (!map_grid_is_valid_offset(current_grid_offset)) {
            continue;
        }
        if (map_terrain_is(current_grid_offset, (TERRAIN_IMPASSABLE_ENEMY ^ TERRAIN_GARDEN ^ TERRAIN_RUBBLE) | TERRAIN_ACCESS_RAMP)) {
            continue;
        }
        if (type == BUILDING_OVERGROWN_GARDENS || type == BUILDING_PLAZA || destroy_all) {
            map_property_clear_plaza_earthquake_or_overgrown_garden(current_grid_offset);
        }
        if (((type == BUILDING_ROAD || type == BUILDING_GARDENS || type == BUILDING_HIGHWAY ||
            type == BUILDING_OVERGROWN_GARDENS || type == BUILDING_RUBBLE) && !map_terrain_is(current_grid_offset, TERRAIN_BUILDING)) || destroy_all) {
            int terrain = TERRAIN_ROAD;
            switch (type) {
                case BUILDING_GARDENS:
                case BUILDING_OVERGROWN_GARDENS:
                    terrain = TERRAIN_GARDEN;
                    break;
                case BUILDING_HIGHWAY:
                    terrain = TERRAIN_HIGHWAY;
                    break;
                case BUILDING_RUBBLE:
                    terrain = TERRAIN_RUBBLE;
                    break;
                default:
                    break;
            }
            if (type == BUILDING_HIGHWAY || destroy_all) {
                map_tiles_clear_highway(current_grid_offset, 0);
            }
            if (destroy_all) {
                terrain = TERRAIN_ROAD | TERRAIN_GARDEN | TERRAIN_HIGHWAY | TERRAIN_RUBBLE;
            }
            map_terrain_remove(current_grid_offset, terrain);
        }
        int building_id = map_building_at(current_grid_offset);
        if (!building_id) {
            continue;
        }
        building *b = building_main(building_get(building_id));
        if (b->type == BUILDING_BURNING_RUIN) {
            continue;
        }
        if ((b->state != BUILDING_STATE_IN_USE && b->state != BUILDING_STATE_MOTHBALLED) || b->is_deleted) {
            continue;
        }

        int correct_type = 0;
        switch (type) {
            case BUILDING_MENU_FARMS:
                correct_type = building_is_farm(b->type);
                break;
            case BUILDING_MENU_RAW_MATERIALS:
                correct_type = building_is_raw_resource_producer(b->type);
                break;
            case BUILDING_MENU_WORKSHOPS:
                correct_type = building_is_workshop(b->type);
                break;
            case BUILDING_MENU_SMALL_TEMPLES:
                correct_type = building_is_small_temple(b->type);
                break;
            case BUILDING_MENU_LARGE_TEMPLES:
                correct_type = building_is_large_temple(b->type);
                break;
            case BUILDING_MENU_GRAND_TEMPLES:
                correct_type = building_is_grand_temple(b->type);
                break;
            case BUILDING_MENU_TREES:
                correct_type = building_is_decorative_tree(b->type);
                break;
            case BUILDING_MENU_PATHS:
                correct_type = building_is_decorative_path(b->type);
                break;
            case BUILDING_MENU_PARKS:
                correct_type = b->type == BUILDING_GARDENS || b->type == BUILDING_GRAND_GARDEN ||
                (b->type >= BUILDING_SMALL_STATUE && b->type <= BUILDING_LARGE_STATUE) ||
                b->type == BUILDING_GODDESS_STATUE || b->type == BUILDING_SENATOR_STATUE ||
                b->type == BUILDING_LEGION_STATUE || b->type == BUILDING_GLADIATOR_STATUE ||
                b->type == BUILDING_SMALL_POND || b->type == BUILDING_LARGE_POND;
                break;
            case BUILDING_MENU_FORT:
                correct_type = building_is_fort(b->type);
                break;
            case BUILDING_ANY:
                correct_type = 1;
                break;
            default:
                correct_type = b->type == type;
                break;
        }
        if (destroy_all || correct_type) {
            building_destroy_by_collapse(b);
        }
    }

    if (type == BUILDING_ROAD || type == BUILDING_GARDENS || type == BUILDING_HIGHWAY ||
        type == BUILDING_OVERGROWN_GARDENS || type == BUILDING_PLAZA || type == BUILDING_RUBBLE || destroy_all) {
        map_tiles_update_all_empty_land();
        map_tiles_update_all_meadow();
        map_tiles_update_all_highways();
        map_tiles_update_all_gardens();
        map_tiles_update_all_roads();
        map_tiles_update_all_plazas();
    }
    return 1;
}

int scenario_action_type_send_standard_message_execute(scenario_action_t *action)
{
    int text_id = action->parameter1;
    if (text_id < MESSAGE_POPULATION_500 || text_id > MESSAGE_ROAD_TO_ROME_WARNING) {
        return 1;
    }

    city_message_post(1, text_id, 0, 0);

    return 1;
}

int scenario_action_type_trade_price_set_execute(scenario_action_t *action)
{
    int resource = city_resource_resolve_random(action->parameter1);
    int amount = scenario_formula_evaluate_formula(action->parameter2);
    int set_buy_price = action->parameter3;
    int show_message = action->parameter4;

    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    int current_price = 0;
    if (set_buy_price) {
        current_price = trade_price_base_buy(resource);
    } else {
        current_price = trade_price_base_sell(resource);
    }

    int adjustment = 0;
    if (current_price == amount) {
        return 1;
    } else {
        adjustment = amount - current_price;
    }

    int successfully_changed = trade_price_change(resource, adjustment);

    if (successfully_changed && show_message) {
        if (adjustment >= 0) {
            city_message_post(1, MESSAGE_PRICE_INCREASED, adjustment, resource);
        } else {
            city_message_post(1, MESSAGE_PRICE_DECREASED, -adjustment, resource);
        }
    }

    return 1;
}

int scenario_action_type_trade_set_buy_price_execute(scenario_action_t *action)
{
    int resource = city_resource_resolve_random(action->parameter1);
    int amount = scenario_formula_evaluate_formula(action->parameter2);

    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    return trade_price_set_buy(resource, amount);
}

int scenario_action_type_trade_set_sell_price_execute(scenario_action_t *action)
{
    int resource = city_resource_resolve_random(action->parameter1);
    int amount = scenario_formula_evaluate_formula(action->parameter2);

    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    return trade_price_set_sell(resource, amount);
}

int scenario_action_type_trade_add_new_resource_execute(scenario_action_t *action)
{
    int route_id = action->parameter1;
    int resource = city_resource_resolve_random(action->parameter2);
    int amount = scenario_formula_evaluate_formula(action->parameter3);
    int add_as_buying = action->parameter4;
    int show_message = action->parameter5;

    if (amount <= 0) {
        return 0;
    }
    if (!trade_route_is_valid(route_id)) {
        return 0;
    }
    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    int city_id = empire_city_get_for_trade_route(route_id);
    if (show_message && empire_city_is_trade_route_open(route_id)) {
        city_message_post(1, MESSAGE_INCREASED_TRADING, city_id, resource);
    }

    empire_city *empire_city = empire_city_get(city_id);
    if (add_as_buying) {
        empire_city_change_buying_of_resource(empire_city, resource, amount);
    } else {
        empire_city_change_selling_of_resource(empire_city, resource, amount);
        building_menu_update();
    }
    building_dock_enable_resource_in_all_docks(resource);

    return 1;
}

int scenario_action_type_trade_price_adjust_execute(scenario_action_t *action)
{
    int resource = city_resource_resolve_random(action->parameter1);
    int adjustment = scenario_formula_evaluate_formula(action->parameter2);
    int show_message = action->parameter3;

    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    if (adjustment == 0) {
        return 1;
    }

    int successfully_changed = trade_price_change(resource, adjustment);

    if (successfully_changed && show_message) {
        if (adjustment >= 0) {
            city_message_post(1, MESSAGE_PRICE_INCREASED, adjustment, resource);
        } else {
            city_message_post(1, MESSAGE_PRICE_DECREASED, -adjustment, resource);
        }
    }

    return 1;
}

int scenario_action_type_trade_problems_land_execute(scenario_action_t *action)
{
    int duration = scenario_formula_evaluate_formula(action->parameter1);

    city_data.trade.months_since_last_land_trade_problem = 0;
    city_trade_start_land_trade_problems(duration);
    if (scenario_property_climate() == CLIMATE_DESERT) {
        city_message_post(1, MESSAGE_LAND_TRADE_DISRUPTED_SANDSTORMS, 0, 0);
    } else {
        city_message_post(1, MESSAGE_LAND_TRADE_DISRUPTED_LANDSLIDES, 0, 0);
    }

    return 1;
}

int scenario_action_type_trade_problems_sea_execute(scenario_action_t *action)
{
    int duration = scenario_formula_evaluate_formula(action->parameter1);

    city_data.trade.months_since_last_sea_trade_problem = 0;
    city_trade_start_sea_trade_problems(duration);
    city_message_post(1, MESSAGE_SEA_TRADE_DISRUPTED, 0, 0);

    return 1;
}

int scenario_action_type_trade_route_adjust_open_price_execute(scenario_action_t *action)
{
    int route_id = action->parameter1;
    int amount = scenario_formula_evaluate_formula(action->parameter2);
    int is_hard_set = action->parameter3;
    int show_message = action->parameter4;

    if (!trade_route_is_valid(route_id)) {
        return 0;
    }

    int old_cost = empire_city_get_trade_route_cost(route_id);
    if (!is_hard_set) {
        amount = old_cost + amount;
    }

    empire_city_set_trade_route_cost(route_id, amount);

    if (show_message && !empire_city_is_trade_route_open(route_id)) {
        int city_id = empire_city_get_for_trade_route(route_id);
        city_message_post(1, MESSAGE_ROUTE_PRICE_CHANGE, city_id, amount - old_cost);
    }
    return 1;
}

int scenario_action_type_trade_route_open_execute(scenario_action_t *action)
{
    int route_id = action->parameter1;
    int apply_cost = action->parameter2;

    if (!trade_route_is_valid(route_id)) {
        return 0;
    }
    int city_id = empire_city_get_for_trade_route(route_id);

    empire_city_open_trade(city_id, apply_cost);
    building_menu_update();

    return 1;
}

int scenario_action_type_trade_route_amount_execute(scenario_action_t *action)
{
    int route_id = action->parameter1;
    int resource = city_resource_resolve_random(action->parameter2);
    int amount = scenario_formula_evaluate_formula(action->parameter3);
    int show_message = action->parameter4;
    int buys = action->parameter5;

    if (!trade_route_is_valid(route_id)) {
        return 0;
    }
    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    int city_id = empire_city_get_for_trade_route(route_id);
    if (show_message && empire_city_is_trade_route_open(route_id)) {
        int last_amount = trade_route_limit(route_id, resource, buys);

        int change = amount - last_amount;
        if (amount > 0 && change > 0) {
            city_message_post(1, MESSAGE_INCREASED_TRADING, city_id, resource);
        } else if (amount > 0 && change < 0) {
            city_message_post(1, MESSAGE_DECREASED_TRADING, city_id, resource);
        } else if (amount <= 0 && change < 0) {
            city_message_post(1, MESSAGE_TRADE_STOPPED, city_id, resource);
        }
    }
    empire_city *empire_city = empire_city_get(city_id);
    if (buys) {
        empire_city_change_buying_of_resource(empire_city, resource, amount);
    } else {
        empire_city_change_selling_of_resource(empire_city, resource, amount);
        building_menu_update();
    }
    building_dock_enable_resource_in_all_docks(resource);

    return 1;
}

int scenario_action_type_show_custom_message_execute(scenario_action_t *action)
{
    int custom_message_id = action->parameter1;

    int custom_message_count = custom_messages_count();
    if (custom_message_id < 1 || custom_message_id > custom_message_count) {
        return 0;
    }

    custom_message_t *message = custom_messages_get(custom_message_id);

    if (message && message->in_use) {
        city_message_post(1, MESSAGE_CUSTOM_MESSAGE, message->id, 0);
    }
    return 1;
}

int scenario_action_type_tax_rate_set_execute(scenario_action_t *action)
{
    int new_rate = scenario_formula_evaluate_formula(action->parameter1);

    city_finance_set_tax_percentage(new_rate);

    return 1;
}

int scenario_action_type_blessing_execute(scenario_action_t *action)
{
    int god = action->parameter1;

    city_god_blessing(god);

    return 1;
}

int scenario_action_type_minor_curse_execute(scenario_action_t *action)
{
    int god = action->parameter1;

    city_god_curse(god, 0);

    return 1;
}

int scenario_action_type_major_curse_execute(scenario_action_t *action)
{
    int god = action->parameter1;

    city_god_curse(god, 1);

    return 1;
}

int scenario_action_type_change_climate_execute(scenario_action_t *action)
{
    int climate = action->parameter1;

    scenario_change_climate(climate);

    return 1;
}

int scenario_action_type_change_terrain_execute(scenario_action_t *action)
{
    int grid_offset1 = action->parameter1;
    int grid_offset2 = action->parameter2;
    int terrain = action->parameter3;
    int add = action->parameter4;
    grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);

    for (int i = 0; i < slice->size; i++) {
        int current_grid_offset = slice->grid_offsets[i];
        if (!map_grid_is_valid_offset(current_grid_offset)) {
            continue;
        }
        if (add) {
            if (terrain & TERRAIN_NOT_CLEAR) {
                // Destroy buildings if the new terrains doesn't allow for buildings
                int building_id = map_building_at(current_grid_offset);
                if (building_id) {
                    building *b = building_main(building_get(building_id));
                    building_destroy_without_rubble(b);
                }
                // Since the engine only supports one blocking terrain per tile,
                // remove all others before adding a new one
                map_terrain_remove(current_grid_offset, TERRAIN_NOT_CLEAR);
            }
            map_terrain_add(current_grid_offset, terrain);
        } else {
            if (terrain == TERRAIN_WATER && map_terrain_get(current_grid_offset) & TERRAIN_WATER) {
                // Destroy water buildings when removing water
                int building_id = map_building_at(current_grid_offset);
                if (building_id) {
                    building *b = building_main(building_get(building_id));
                    building_destroy_without_rubble(b);
                }

            }
            map_terrain_remove(current_grid_offset, terrain);
        }
    }

    map_tiles_update_all();
    map_routing_update_all();

    return 1;
}

int scenario_action_type_change_model_data_execute(scenario_action_t *action)
{
    int model = action->parameter1;
    int data_type = action->parameter2;
    int amount = scenario_formula_evaluate_formula(action->parameter3);
    int set_to_value = action->parameter4;

    model_building *model_ptr = model_get_building(model);

    int *value = model_get_ptr_for_building_data_type(model_ptr, data_type);
    *value = calc_bound(amount + (set_to_value ? 0 : *value), model_get_min_for_data_type(data_type),
        model_get_max_for_data_type(data_type));

    return 1;
}

int scenario_action_type_change_god_sentiment_execute(scenario_action_t *action)
{
    int god_id = action->parameter1;
    int amount = scenario_formula_evaluate_formula(action->parameter2);
    int is_hard_set = action->parameter3;
    if (is_hard_set) {
        city_god_set_happiness(god_id, amount);
    } else {
        city_god_change_happiness(god_id, amount);
    }

    return 1;
}

int scenario_action_type_change_pop_sentiment_execute(scenario_action_t *action)
{
    int amount = scenario_formula_evaluate_formula(action->parameter1);
    int is_hard_set = action->parameter2;

    if (is_hard_set) {
        city_sentiment_set_happiness(amount);
    } else {
        city_sentiment_change_happiness(amount);
    }

    return 1;
}

int scenario_action_type_win_execute(scenario_action_t *action)
{
    city_victory_force_win();
    city_victory_check();
    return 1;
}

int scenario_action_type_lose_execute(scenario_action_t *action)
{
    city_victory_force_lose();
    city_victory_check();
    return 1;
}

int scenario_action_type_change_rank_execute(scenario_action_t *action)
{
    int new_rank = action->parameter1;
    city_emperor_change_rank(new_rank);
    return 1;
}

int scenario_action_type_change_production_rate_execute(scenario_action_t *action)
{
    resource_type resource = city_resource_resolve_random(action->parameter1);
    int rate = scenario_formula_evaluate_formula(action->parameter2);
    int set_to_value = action->parameter3;

    resource_data *current_data = resource_get_data(resource);
    int new_rate = rate + (!set_to_value * current_data->production_per_month);
    if (new_rate < 0) {
        new_rate = 0;
    }
    current_data->production_per_month = new_rate;

    return 1;
}

int scenario_action_type_change_house_model_data_execute(scenario_action_t *action)
{
    int model = action->parameter1;
    int data_type = action->parameter2;
    int amount = scenario_formula_evaluate_formula(action->parameter3);
    int set_to_value = action->parameter4;

    model_house *model_ptr = model_get_house(model - 10); // convert from building type to housing

    int *value = model_get_ptr_for_house_data_type(model_ptr, data_type);
    *value = calc_bound(amount + (set_to_value ? 0 : *value), model_get_min_for_house_data_type(data_type),
        model_get_max_for_house_data_type(data_type));

    return 1;
}

int scenario_action_type_lock_trade_route_execute(scenario_action_t *action)
{
    int route_id = action->parameter1;
    int lock = action->parameter2;
    int show_message = action->parameter3;

    if (!trade_route_is_valid(route_id)) {
        return 0;
    }

    int city_id = empire_city_get_for_trade_route(route_id);

    if (show_message) {
        if (lock && empire_city_is_trade_route_open(route_id)) {
            city_message_post(1, MESSAGE_TRADE_STOPPED, city_id, RESOURCE_NONE);
        } else if (!lock) {
            city_message_post(1, MESSAGE_INCREASED_TRADING, city_id, RESOURCE_NONE);
        }
    }
    empire_city_set_type(city_id, lock ? EMPIRE_CITY_DISTANT_ROMAN : EMPIRE_CITY_TRADE);
    if (lock) {
        empire_city_get(city_id)->is_open = 0;
    } else {
        empire_city_open_trade(city_id, 0);
    }
    building_menu_update();

    return 1;
}

int scenario_action_type_change_goal_execute(scenario_action_t *action)
{
    int win_condition = action->parameter1;
    int value = scenario_formula_evaluate_formula(action->parameter2);
    int set_to_value = action->parameter3;

    value = calc_bound(value, 0, scenario_criteria_get_max_value(win_condition));
    switch(win_condition) {
        case SCENARIO_WIN_CONDITION_CULTURE:
            if (scenario_criteria_culture_enabled()) {
                scenario.win_criteria.culture.goal = value + scenario.win_criteria.culture.goal * !set_to_value;
            }
            break;
        case SCENARIO_WIN_CONDITION_PROSPERITY:
            if (scenario_criteria_prosperity_enabled()) {
                scenario.win_criteria.prosperity.goal = value + scenario.win_criteria.culture.goal * !set_to_value;
            }
            break;
        case SCENARIO_WIN_CONDITION_PEACE:
            if (scenario_criteria_peace_enabled()) {
                scenario.win_criteria.peace.goal = value + scenario.win_criteria.culture.goal * !set_to_value;
            }
            break;
        case SCENARIO_WIN_CONDITION_FAVOR:
            if (scenario_criteria_favor_enabled()) {
                scenario.win_criteria.favor.goal = value + scenario.win_criteria.culture.goal * !set_to_value;
            }
            break;
        case SCENARIO_WIN_CONDITION_LOOSING_TIME:
            if (scenario_criteria_time_limit_enabled()) {
                scenario.win_criteria.time_limit.years = value + scenario.win_criteria.culture.goal * !set_to_value;
            }
            break;
        case SCENARIO_WIN_CONDITION_WINNING_TIME:
            if (scenario_criteria_survival_enabled()) {
                scenario.win_criteria.survival_time.years = value + scenario.win_criteria.culture.goal * !set_to_value;
            }
            break;
        case SCENARIO_WIN_CONDITION_POPULATION:
            if (scenario_criteria_population_enabled()) {
                scenario.win_criteria.population.goal = value + scenario.win_criteria.culture.goal * !set_to_value;
            }
            break;
    }

    return 1;
}

int scenario_action_type_move_camera_execute(scenario_action_t *action)
{
    int grid_offset = action->parameter1;

    city_view_go_to_grid_offset(grid_offset);

    return 1;
}

int scenario_action_type_change_weather_execute(scenario_action_t *action)
{
    int weather_type = action->parameter1;
    int intensity = action->parameter2;

    set_weather(1, intensity, weather_type);

    return 1;
}

int scenario_action_type_hide_trade_route_execute(scenario_action_t *action)
{
    int route_id = action->parameter1;
    int hide = action->parameter2; // hide or show again

    if (!trade_route_is_valid(route_id)) {
        return 0;
    }

    int city_id = empire_city_get_for_trade_route(route_id);
    full_empire_object *route_obj = empire_object_get_full(empire_city_get(city_id)->empire_object_id + 1);
    route_obj->route_hidden = hide;

    return 1;
}

int scenario_action_type_change_custom_variable_color_execute(scenario_action_t *action)
{
    int variable_id = action->parameter1;
    int color_id = action->parameter2;

    scenario_custom_variable_set_color_group(variable_id, color_id);

    return 1;
}

int scenario_action_type_change_immigration_percentage_execute(scenario_action_t *action)
{
    int percentage = scenario_formula_evaluate_formula(action->parameter1);
    int immigration = action->parameter2;

    if (immigration) {
        city_migration_set_adjust_percentage_immigration(percentage);
    } else {
        city_migration_set_adjust_percentage_emigration(percentage);
    }

    return 1;
}

int scenario_action_type_change_monument_resources_execute(scenario_action_t *action)
{
    int type = action->parameter1;
    int stage = action->parameter2;
    stage--;
    int resource = action->parameter3;
    int amount = scenario_formula_evaluate_formula(action->parameter4);

    building_monument_stage_resource_set(type, stage, resource, amount);

    return 1;
}

int scenario_action_type_rename_city_execute(scenario_action_t *action)
{
    int city_id = action->parameter1;
    const uint8_t *name = scenario_text_parse_text(action->parameter2);

    full_empire_object *city_obj = empire_object_get_full(empire_city_get(city_id)->empire_object_id);
    if (city_obj) {
        string_copy(name, city_obj->city_custom_name, 50);
    }

    return 1;
}

int scenario_action_type_change_route_resources_execute(scenario_action_t *action)
{
    int route_id = action->parameter1;
    int resource = city_resource_resolve_random(action->parameter2);
    int amount = scenario_formula_evaluate_formula(action->parameter3);

    if (!trade_route_is_valid(route_id)) {
        return 0;
    }

    full_empire_object *full = empire_object_get_full(empire_object_get_trade_city(route_id)->id);
    full->route_resource_cost[resource] = amount;

    return 1;
}

int scenario_action_type_kill_walkers_in_area_execute(scenario_action_t *action)
{
    int grid_offset1 = action->parameter1;
    int grid_offset2 = action->parameter2;
    int category = action->parameter3;
    grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);

    map_kill_figures_category_in_area(slice, category);

    return 1;
}

int scenario_action_type_send_city_warning_execute(scenario_action_t *action)
{
    const uint8_t *text = scenario_text_parse_text(action->parameter1);
    int play_fanfare = action->parameter2;

    city_warning_show_custom(text, NEW_WARNING_SLOT);
    if (play_fanfare) {
        sound_effect_play(SOUND_EFFECT_FANFARE_URGENT);
    }

    return 1;
}

int scenario_action_type_add_decision_execute(scenario_action_t *action)
{
    unsigned int stem_text_id = action->parameter1;
    unsigned int option_1_text_id = action->parameter2;
    unsigned int option_2_text_id = action->parameter3;
    unsigned int option_3_text_id = action->parameter4;
    unsigned int initial_text_ids[] = {stem_text_id, option_1_text_id, option_2_text_id, option_3_text_id};
    int timer = scenario_formula_evaluate_formula(action->parameter5);
    timer *= 16; // conversion from months to days
    if (timer <= 0) {
        timer = 1;
    }

    scenario_decision_t *decision = (scenario_decision_t *)scenario_decision_get_from_stem(stem_text_id);
    if (!decision) {
        scenario_decision_get_new(initial_text_ids, timer);
    } else {
        decision->time_left = timer;
        decision->decision = DECISION_NOT_MADE;
        // this only happens with repeating decisions so texts don't have to be updated
    }
    city_message_post(1, MESSAGE_IMPERIAL_DECISION, timer, 0);

    return 1;
}
