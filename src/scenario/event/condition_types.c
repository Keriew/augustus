#include "condition_types.h"

#include "building/count.h"
#include "building/type.h"
#include "city/data_private.h"
#include "city/emperor.h"
#include "city/festival.h"
#include "city/finance.h"
#include "city/figures.h"
#include "city/gods.h"
#include "city/health.h"
#include "city/labor.h"
#include "city/military.h"
#include "city/population.h"
#include "city/resource.h"
#include "city/ratings.h"
#include "core/random.h"
#include "empire/city.h"
#include "empire/trade_prices.h"
#include "empire/trade_route.h"
#include "game/settings.h"
#include "game/time.h"
#include "map/building.h"
#include "map/desirability.h"
#include "map/figure.h"
#include "map/grid.h"
#include "map/property.h"
#include "map/terrain.h"
#include "scenario/custom_variable.h"
#include "scenario/event/condition_comparison_helper.h"
#include "scenario/event/controller.h"
#include "scenario/event/formula.h"
#include "scenario/request.h"
#include "scenario/scenario.h"

#define BUILDING_RUBBLE -1

static int count_no_condition(int grid_offset)
{
    return 1;
}

static int count_not_overgrown(int grid_offset)
{
    return !map_property_is_plaza_earthquake_or_overgrown_garden(grid_offset);
}

int scenario_condition_type_building_count_active_met(const scenario_condition_t *condition)
{
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);
    int type = condition->parameter3;

    int total_active_count = 0;
    switch (type) {
        case BUILDING_MENU_FARMS:
            total_active_count = building_set_count_farms(1);
            break;
        case BUILDING_MENU_RAW_MATERIALS:
            total_active_count = building_set_count_raw_materials(1);
            break;
        case BUILDING_MENU_WORKSHOPS:
            total_active_count = building_set_count_workshops(1);
            break;
        case BUILDING_MENU_SMALL_TEMPLES:
            total_active_count = building_set_count_small_temples(1);
            break;
        case BUILDING_MENU_LARGE_TEMPLES:
            total_active_count = building_set_count_large_temples(1);
            break;
        case BUILDING_MENU_GRAND_TEMPLES:
            total_active_count = building_count_grand_temples_active();
            break;
        case BUILDING_MENU_TREES:
            total_active_count = building_set_count_deco_trees();
            break;
        case BUILDING_MENU_PATHS:
            total_active_count = building_set_count_deco_paths();
            break;
        case BUILDING_MENU_PARKS:
            total_active_count = building_set_count_deco_statues();
            break;
        case BUILDING_ANY:
            total_active_count = building_count_any_total(1);
            break;
        case BUILDING_ROAD:
            total_active_count = building_count_terrain(TERRAIN_ROAD, count_no_condition);
            break;
        case BUILDING_HIGHWAY:
            total_active_count = building_count_terrain(TERRAIN_HIGHWAY, count_no_condition);
            break;
        case BUILDING_PLAZA:
            total_active_count = building_count_terrain(TERRAIN_ROAD, map_property_is_plaza_earthquake_or_overgrown_garden);
            break;
        case BUILDING_GARDENS:
            total_active_count = building_count_terrain(TERRAIN_GARDEN, count_not_overgrown);
            break;
        case BUILDING_OVERGROWN_GARDENS:
            total_active_count = building_count_terrain(TERRAIN_GARDEN, map_property_is_plaza_earthquake_or_overgrown_garden);
            break;
        case BUILDING_RUBBLE:
            total_active_count = building_count_terrain(TERRAIN_RUBBLE, count_no_condition);
            break;
        case BUILDING_LOW_BRIDGE:
            total_active_count = building_count_bridges(0);
            break;
        case BUILDING_SHIP_BRIDGE:
            total_active_count = building_count_bridges(1);
            break;
        default:
            total_active_count = building_count_active(type);
            break;
    }

    return comparison_helper_compare_values(comparison, total_active_count, value);
}

int scenario_condition_type_building_count_any_met(const scenario_condition_t *condition)
{
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);
    int type = condition->parameter3;

    int total_active_count = 0;
    switch (type) {
        case BUILDING_MENU_FARMS:
            total_active_count = building_set_count_farms(0);
            break;
        case BUILDING_MENU_RAW_MATERIALS:
            total_active_count = building_set_count_raw_materials(0);
            break;
        case BUILDING_MENU_WORKSHOPS:
            total_active_count = building_set_count_workshops(0);
            break;
        case BUILDING_MENU_SMALL_TEMPLES:
            total_active_count = building_set_count_small_temples(0);
            break;
        case BUILDING_MENU_LARGE_TEMPLES:
            total_active_count = building_set_count_large_temples(0);
            break;
        case BUILDING_MENU_GRAND_TEMPLES:
            total_active_count = building_count_grand_temples();
            break;
        case BUILDING_MENU_TREES:
            total_active_count = building_set_count_deco_trees();
            break;
        case BUILDING_MENU_PATHS:
            total_active_count = building_set_count_deco_paths();
            break;
        case BUILDING_MENU_PARKS:
            total_active_count = building_set_count_deco_statues();
            break;
        case BUILDING_ANY:
            total_active_count = building_count_any_total(0);
            break;
        case BUILDING_ROAD:
            total_active_count = building_count_terrain(TERRAIN_ROAD, count_no_condition);
            break;
        case BUILDING_HIGHWAY:
            total_active_count = building_count_terrain(TERRAIN_HIGHWAY, count_no_condition);
            break;
        case BUILDING_PLAZA:
            total_active_count = building_count_terrain(TERRAIN_ROAD, map_property_is_plaza_earthquake_or_overgrown_garden);
            break;
        case BUILDING_GARDENS:
            total_active_count = building_count_terrain(TERRAIN_GARDEN, count_not_overgrown);
            break;
        case BUILDING_OVERGROWN_GARDENS:
            total_active_count = building_count_terrain(TERRAIN_GARDEN, map_property_is_plaza_earthquake_or_overgrown_garden);
            break;
        case BUILDING_RUBBLE:
            total_active_count = building_count_terrain(TERRAIN_RUBBLE, count_no_condition);
            break;
        case BUILDING_LOW_BRIDGE:
            total_active_count = building_count_bridges(0);
            break;
        case BUILDING_SHIP_BRIDGE:
            total_active_count = building_count_bridges(1);
            break;
        default:
            total_active_count = building_count_total(type);
            break;
    }

    return comparison_helper_compare_values(comparison, total_active_count, value);
}

int scenario_condition_type_check_formulas(const scenario_condition_t *condition)
{
    int formula_id1 = condition->parameter1;
    int comparison = condition->parameter2;
    int formula_id2 = condition->parameter3;
    int formula_evaluation1 = scenario_formula_evaluate_formula(formula_id1);
    int formula_evaluation2 = scenario_formula_evaluate_formula(formula_id2);

    return comparison_helper_compare_values(comparison, formula_evaluation1, formula_evaluation2);
}

int scenario_condition_type_terrain_count_area_met(const scenario_condition_t *condition)
{
    int grid_offset1 = condition->parameter1;
    int grid_offset2 = condition->parameter2;
    int terrain_type = condition->parameter3;
    int comparison = condition->parameter4;
    int value = scenario_formula_evaluate_formula(condition->parameter5);

    int current_count = 0;
    grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);
    for (int i = 0; i < slice->size; i++) {
        int grid_offset = slice->grid_offsets[i];
        if (map_terrain_is(grid_offset, terrain_type)) {
            current_count++;
        }
    }
    return comparison_helper_compare_values(comparison, current_count, value);
}

int scenario_condition_type_building_count_area_met(const scenario_condition_t *condition)
{
    int grid_offset1 = condition->parameter1;
    int grid_offset2 = condition->parameter2;
    int type = condition->parameter3;
    int comparison = condition->parameter4;
    int value = scenario_formula_evaluate_formula(condition->parameter5);

    int minx = map_grid_offset_to_x(grid_offset1);
    int miny = map_grid_offset_to_y(grid_offset1);
    int maxx = map_grid_offset_to_x(grid_offset2);
    int maxy = map_grid_offset_to_y(grid_offset2);
    int buildings_in_area = 0;
    switch (type) {
        case BUILDING_MENU_FARMS:
            buildings_in_area = building_set_area_count_farms(minx, miny, maxx, maxy);
            break;
        case BUILDING_MENU_RAW_MATERIALS:
            buildings_in_area = building_set_area_count_raw_materials(minx, miny, maxx, maxy);
            break;
        case BUILDING_MENU_WORKSHOPS:
            buildings_in_area = building_set_area_count_workshops(minx, miny, maxx, maxy);
            break;
        case BUILDING_MENU_SMALL_TEMPLES:
            buildings_in_area = building_set_area_count_small_temples(minx, miny, maxx, maxy);
            break;
        case BUILDING_MENU_LARGE_TEMPLES:
            buildings_in_area = building_set_area_count_large_temples(minx, miny, maxx, maxy);
            break;
        case BUILDING_MENU_GRAND_TEMPLES:
            buildings_in_area = building_set_area_count_grand_temples(minx, miny, maxx, maxy);
            break;
        case BUILDING_MENU_TREES:
            buildings_in_area = building_set_area_count_deco_trees(minx, miny, maxx, maxy);
            break;
        case BUILDING_MENU_PATHS:
            buildings_in_area = building_set_area_count_deco_paths(minx, miny, maxx, maxy);
            break;
        case BUILDING_MENU_PARKS:
            buildings_in_area = building_set_area_count_deco_statues(minx, miny, maxx, maxy);
            break;
        case BUILDING_ROAD:
            buildings_in_area = building_count_terrain_in_area(minx, miny, maxx + 1, maxy + 1,
                TERRAIN_ROAD, count_no_condition);
            break;
        case BUILDING_HIGHWAY:
            buildings_in_area = building_count_terrain_in_area(minx, miny, maxx + 1, maxy + 1,
                TERRAIN_HIGHWAY, count_no_condition);
            break;
        case BUILDING_PLAZA:
            buildings_in_area = building_count_terrain_in_area(minx, miny, maxx + 1, maxy + 1,
                TERRAIN_ROAD, map_property_is_plaza_earthquake_or_overgrown_garden);
            break;
        case BUILDING_GARDENS:
            buildings_in_area = building_count_terrain_in_area(minx, miny, maxx + 1, maxy + 1,
                TERRAIN_GARDEN, count_not_overgrown);
            break;
        case BUILDING_OVERGROWN_GARDENS:
            buildings_in_area = building_count_terrain_in_area(minx, miny, maxx + 1, maxy + 1,
                TERRAIN_GARDEN, map_property_is_plaza_earthquake_or_overgrown_garden);
            break;
        case BUILDING_RUBBLE:
            buildings_in_area = building_count_terrain_in_area(minx, miny, maxx + 1, maxy + 1,
                TERRAIN_RUBBLE, count_no_condition);
            break;
        case BUILDING_LOW_BRIDGE:
            buildings_in_area = building_count_bridges_in_area(minx, miny, maxx + 1, maxy + 1, 0);
            break;
        case BUILDING_SHIP_BRIDGE:
            buildings_in_area = building_count_bridges_in_area(minx, miny, maxx + 1, maxy + 1, 1);
            break;
        default:
            buildings_in_area = building_count_in_area(type, minx, miny, maxx, maxy);
            break;
    }

    return comparison_helper_compare_values(comparison, buildings_in_area, value);
}

int scenario_condition_type_city_population_met(const scenario_condition_t *condition)
{
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);
    int class = condition->parameter3;

    int total = 0;
    int is_group = (class >= HOUSE_GROUP_TENT || class < BUILDING_HOUSE_SMALL_TENT);
    if (class == 1) {
        total = city_population();
    } else if (!is_group) {
        house_level level = class - 10; // convert from building_type to house_level
        int pop_at_level = city_population_count_at_level(level);
        total = pop_at_level;
    } else {
        int min = 0;
        int max = 0;
        switch (class) {
            case HOUSE_GROUP_TENT:   min = HOUSE_SMALL_TENT;   max = HOUSE_LARGE_TENT;    break;
            case HOUSE_GROUP_SHACK:  min = HOUSE_SMALL_SHACK;  max = HOUSE_LARGE_SHACK;   break;
            case HOUSE_GROUP_HOVEL:  min = HOUSE_SMALL_HOVEL;  max = HOUSE_LARGE_HOVEL;   break;
            case HOUSE_GROUP_CASA:   min = HOUSE_SMALL_CASA;   max = HOUSE_LARGE_CASA;    break;
            case HOUSE_GROUP_INSULA: min = HOUSE_SMALL_INSULA; max = HOUSE_GRAND_INSULA;  break;
            case HOUSE_GROUP_VILLA:  min = HOUSE_SMALL_VILLA;  max = HOUSE_GRAND_VILLA;   break;
            case HOUSE_GROUP_PALACE: min = HOUSE_SMALL_PALACE; max = HOUSE_LUXURY_PALACE; break;

            case POP_CLASS_PATRICIAN: min = HOUSE_SMALL_VILLA; max = HOUSE_LUXURY_PALACE; break;
            case POP_CLASS_PLEBEIAN:  min = HOUSE_SMALL_CASA;  max = HOUSE_GRAND_INSULA;  break;
            case POP_CLASS_SLUMS:     min = HOUSE_SMALL_TENT;  max = HOUSE_LARGE_HOVEL;   break;
            default:
                return 0;
        }

        for (int i = min; i <= max; i++) {
            total += city_population_count_at_level(i);
        }
    }

    return comparison_helper_compare_values(comparison, total, value);
}

int scenario_condition_type_count_own_troops_met(const scenario_condition_t *condition)
{
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);
    int in_city_only = condition->parameter3;

    int soldier_count = in_city_only ? city_military_total_soldiers_in_city() : city_military_total_soldiers();

    return comparison_helper_compare_values(comparison, soldier_count, value);
}

int scenario_condition_type_custom_variable_check_met(const scenario_condition_t *condition)
{
    int target_variable = scenario_custom_variable_get_value(condition->parameter1);
    int comparison = condition->parameter2;
    int value = scenario_formula_evaluate_formula(condition->parameter3);

    return comparison_helper_compare_values(comparison, target_variable, value);
}

int scenario_condition_type_difficulty_met(const scenario_condition_t *condition)
{
    int difficulty = setting_difficulty();
    int comparison = condition->parameter1;
    int value = condition->parameter2;

    return comparison_helper_compare_values(comparison, difficulty, value);
}

int scenario_condition_type_money_met(const scenario_condition_t *condition)
{
    int funds = city_finance_treasury();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, funds, value);
}

int scenario_condition_type_population_unemployed_met(const scenario_condition_t *condition)
{
    int use_percentage = condition->parameter1;
    int comparison = condition->parameter2;
    int value = scenario_formula_evaluate_formula(condition->parameter3);

    int unemployed_total = use_percentage ? city_labor_unemployment_percentage() : city_labor_workers_unemployed();

    return comparison_helper_compare_values(comparison, unemployed_total, value);
}

int scenario_condition_type_request_is_ongoing_met(const scenario_condition_t *condition)
{
    int request_id = condition->parameter1;
    int check_for_ongoing = condition->parameter2;
    int is_ongoing = scenario_request_is_ongoing(request_id);

    return check_for_ongoing ? is_ongoing : !is_ongoing;
}

int scenario_condition_type_resource_storage_available_met(const scenario_condition_t *condition)
{
    int resource = city_resource_resolve_random(condition->parameter1);
    int comparison = condition->parameter2;
    int value = scenario_formula_evaluate_formula(condition->parameter3);
    storage_types storage_type = condition->parameter4;

    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    int storage_available = 0;
    switch (storage_type) {
        case STORAGE_TYPE_ALL:
            storage_available += city_resource_get_available_empty_space_warehouses(resource);
            storage_available += city_resource_get_available_empty_space_granaries(resource);
            break;
        case STORAGE_TYPE_GRANARIES:
            storage_available += city_resource_get_available_empty_space_granaries(resource);
            break;
        case STORAGE_TYPE_WAREHOUSES:
            storage_available += city_resource_get_available_empty_space_warehouses(resource);
            break;
        default:
            break;
    }

    return comparison_helper_compare_values(comparison, storage_available, value);
}

int scenario_condition_type_resource_stored_count_met(const scenario_condition_t *condition)
{
    int resource = city_resource_resolve_random(condition->parameter1);
    int comparison = condition->parameter2;
    int value = scenario_formula_evaluate_formula(condition->parameter3);
    storage_types storage_type = condition->parameter4;

    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    int amount_stored = 0;
    switch (storage_type) {
        case STORAGE_TYPE_ALL:
            amount_stored += city_resource_count_warehouses_amount(resource);
            if (resource_is_food(resource)) {
                amount_stored += city_resource_count_food_on_granaries(resource) / RESOURCE_ONE_LOAD;
            }
            break;
        case STORAGE_TYPE_GRANARIES:
            if (resource_is_food(resource)) {
                amount_stored += city_resource_count_food_on_granaries(resource) / RESOURCE_ONE_LOAD;
            }
            break;
        case STORAGE_TYPE_WAREHOUSES:
            amount_stored += city_resource_count_warehouses_amount(resource);
            break;
        default:
            break;
    }

    return comparison_helper_compare_values(comparison, amount_stored, value);
}

int scenario_condition_type_rome_wages_met(const scenario_condition_t *condition)
{
    int wages = city_labor_wages_rome();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, wages, value);
}

int scenario_condition_type_savings_met(const scenario_condition_t *condition)
{
    int funds = city_emperor_personal_savings();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, funds, value);
}

int scenario_condition_type_stats_city_health_met(const scenario_condition_t *condition)
{
    int stat_value = city_health();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, stat_value, value);
}

int scenario_condition_type_stats_culture_met(const scenario_condition_t *condition)
{
    int stat_value = city_rating_culture();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, stat_value, value);
}

int scenario_condition_type_stats_favor_met(const scenario_condition_t *condition)
{
    int stat_value = city_rating_favor();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, stat_value, value);
}

int scenario_condition_type_stats_peace_met(const scenario_condition_t *condition)
{
    int stat_value = city_rating_peace();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, stat_value, value);
}

int scenario_condition_type_stats_prosperity_met(const scenario_condition_t *condition)
{
    int stat_value = city_rating_prosperity();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, stat_value, value);
}

int scenario_condition_type_time_met(const scenario_condition_t *condition)
{
    int total_months = game_time_total_months();
    int comparison = condition->parameter1;
    int target_months = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, total_months, target_months);
}

int scenario_condition_type_trade_route_open_met(const scenario_condition_t *condition)
{
    int route_id = condition->parameter1;
    int check_for_open = condition->parameter2;

    if (!trade_route_is_valid(route_id)) {
        return 0;
    }

    int route_is_open = empire_city_is_trade_route_open(route_id);
    return route_is_open == check_for_open;
}

int scenario_condition_type_trade_route_price_met(const scenario_condition_t *condition)
{
    int route_id = condition->parameter1;
    int comparison = condition->parameter2;
    int value = scenario_formula_evaluate_formula(condition->parameter3);

    if (!trade_route_is_valid(route_id)) {
        return 0;
    }

    int route_is_open = empire_city_is_trade_route_open(route_id);
    int route_price = route_is_open ? 0 : empire_city_get_trade_route_cost(route_id);
    return comparison_helper_compare_values(comparison, route_price, value);
}

int scenario_condition_type_trade_sell_price_met(const scenario_condition_t *condition)
{
    int resource = city_resource_resolve_random(condition->parameter1);
    int comparison = condition->parameter2;
    int value = scenario_formula_evaluate_formula(condition->parameter3);

    if (resource < RESOURCE_MIN || resource > RESOURCE_MAX) {
        return 0;
    }

    int trade_sell_price = trade_price_base_sell(resource);
    return comparison_helper_compare_values(comparison, trade_sell_price, value);
}

int scenario_condition_type_tax_rate_met(const scenario_condition_t *condition)
{
    int tax_rate = city_finance_tax_percentage();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, tax_rate, value);
}

int scenario_condition_type_count_enemies_in_city_met(const scenario_condition_t *condition)
{
    int enemies_in_city = city_figures_total_invading_enemies();
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, enemies_in_city, value);
}

int scenario_condition_type_land_trade_problems_met(const scenario_condition_t *condition)
{
    int trade_problem_duration = city_data.trade.land_trade_problem_duration;
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, trade_problem_duration, value);
}

int scenario_condition_type_sea_trade_problems_met(const scenario_condition_t *condition)
{
    int trade_problem_duration = city_data.trade.sea_trade_problem_duration;
    int comparison = condition->parameter1;
    int value = scenario_formula_evaluate_formula(condition->parameter2);

    return comparison_helper_compare_values(comparison, trade_problem_duration, value);
}

int scenario_condition_type_months_since_last_festival_met(const scenario_condition_t *condition)
{
    int comparison = condition->parameter1;
    god_type god = condition->parameter2;
    int value = scenario_formula_evaluate_formula(condition->parameter3);

    int months_since_last_festival = city_festival_months_since_last();
    if (god != GOD_ALL) {
        months_since_last_festival = city_god_months_since_festival(god);
    }

    return comparison_helper_compare_values(comparison, months_since_last_festival, value);
}

int scenario_condition_type_desirability_in_area_met(const scenario_condition_t *condition)
{
    int grid_offset1 = condition->parameter1;
    int grid_offset2 = condition->parameter2;
    int comparison = condition->parameter3;
    int value = scenario_formula_evaluate_formula(condition->parameter4);

    int desirability_sum = 0;
    grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);

    for (int i = 0; i < slice->size; i++) {
        int grid_offset = slice->grid_offsets[i];
        desirability_sum += map_desirability_get(grid_offset);
    }
    int desirability_mean = desirability_sum / slice->size;

    return comparison_helper_compare_values(comparison, desirability_mean, value);
}

int scenario_condition_type_population_in_area_met(const scenario_condition_t *condition)
{
    int grid_offset1 = condition->parameter1;
    int grid_offset2 = condition->parameter2;
    int class = condition->parameter3;
    int comparison = condition->parameter4;
    int value = scenario_formula_evaluate_formula(condition->parameter5);

    int min_type = condition->parameter3;
    int max_type = condition->parameter3;

    if (class < BUILDING_HOUSE_SMALL_TENT || class >= HOUSE_GROUP_TENT) {
        switch (class) {
            case HOUSE_GROUP_TENT:   min_type = BUILDING_HOUSE_SMALL_TENT;   max_type = BUILDING_HOUSE_LARGE_TENT;    break;
            case HOUSE_GROUP_SHACK:  min_type = BUILDING_HOUSE_SMALL_SHACK;  max_type = BUILDING_HOUSE_LARGE_SHACK;   break;
            case HOUSE_GROUP_HOVEL:  min_type = BUILDING_HOUSE_SMALL_HOVEL;  max_type = BUILDING_HOUSE_LARGE_HOVEL;   break;
            case HOUSE_GROUP_CASA:   min_type = BUILDING_HOUSE_SMALL_CASA;   max_type = BUILDING_HOUSE_LARGE_CASA;    break;
            case HOUSE_GROUP_INSULA: min_type = BUILDING_HOUSE_SMALL_INSULA; max_type = BUILDING_HOUSE_GRAND_INSULA;  break;
            case HOUSE_GROUP_VILLA:  min_type = BUILDING_HOUSE_SMALL_VILLA;  max_type = BUILDING_HOUSE_GRAND_VILLA;   break;
            case HOUSE_GROUP_PALACE: min_type = BUILDING_HOUSE_SMALL_PALACE; max_type = BUILDING_HOUSE_LUXURY_PALACE; break;

            case POP_CLASS_PATRICIAN: min_type = BUILDING_HOUSE_SMALL_VILLA; max_type = BUILDING_HOUSE_LUXURY_PALACE; break;
            case POP_CLASS_PLEBEIAN:  min_type = BUILDING_HOUSE_SMALL_CASA;  max_type = BUILDING_HOUSE_GRAND_INSULA;  break;
            case POP_CLASS_SLUMS:     min_type = BUILDING_HOUSE_SMALL_TENT;  max_type = BUILDING_HOUSE_LARGE_HOVEL;   break;
            case POP_CLASS_ALL:       min_type = BUILDING_HOUSE_SMALL_TENT;  max_type = BUILDING_HOUSE_LUXURY_PALACE; break;
            default:
                return 0;
        }
    }

    int total_population = 0;
    grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);
    array(int) handled_house_ids = {0};
    array_init(handled_house_ids, 4, NULL, NULL);
    // array used to store all house ids which have been handled already to prevent counting merged houses multiple times
    for (int i = 0; i < slice->size; i++) {
        int grid_offset = slice->grid_offsets[i];
        const building *b = building_get(map_building_at(grid_offset));
        if (!b) {
            continue;
        }
        if (!b->size || b->state != BUILDING_STATE_IN_USE) {
            continue;
        }

        if (b->type < min_type || b->type > max_type) {
            continue;
        }

        int found = 0;
        int *item;
        array_foreach(handled_house_ids, item)
        {
            if (*item == b->id) {
                found = 1;
                break;
            }
        }
        if (!found) {
            int *house_id;
            array_new_item(handled_house_ids, house_id);
            // if it hasn't been handled yet add to id to the array
            if (house_id) {
                *house_id = b->id;
            }
        } else {
            // skip if it's been handled already
            continue;
        }

        total_population += b->house_population;
    }

    return comparison_helper_compare_values(comparison, total_population, value);
}

int scenario_condition_type_figures_in_area_met(const scenario_condition_t *condition)
{
    int grid_offset1 = condition->parameter1;
    int grid_offset2 = condition->parameter2;
    int category = condition->parameter3;
    int comparison = condition->parameter4;
    int value = scenario_formula_evaluate_formula(condition->parameter5);

    grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);

    int total_figures = map_count_figures_category_in_area(slice, category);

    return comparison_helper_compare_values(comparison, total_figures, value);
}

int scenario_condition_type_decision_made_met(const scenario_condition_t *condition)
{
    int stem_text_id = condition->parameter1;
    int comparison = condition->parameter2;
    int option = scenario_formula_evaluate_formula(condition->parameter3);

    const scenario_decision_t *decision = scenario_decision_get_from_stem(stem_text_id);
    if (!decision) {
        return 0;
    }

    return comparison_helper_compare_values(comparison, decision->decision, option);
}

int scenario_condition_type_decision_expired_met(const scenario_condition_t *condition)
{
    int stem_text_id = condition->parameter1;

    const scenario_decision_t *decision = scenario_decision_get_from_stem(stem_text_id);
    if (!decision || decision->decision != DECISION_EXPIRED || decision->time_left > 0) {
        return 0;
    }

    return 1;
}
