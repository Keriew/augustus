#include "action_handler.h"

#include "game/resource.h"
#include "game/save_version.h"
#include "scenario/allowed_building.h"
#include "scenario/event/action_types.h"

int scenario_action_type_execute(scenario_action_t *action)
{
    switch (action->type) {
        case ACTION_TYPE_ADJUST_CITY_HEALTH:
            return scenario_action_type_city_health_execute(action);
        case ACTION_TYPE_ADJUST_FAVOR:
            return scenario_action_type_favor_add_execute(action);
        case ACTION_TYPE_ADJUST_ROME_WAGES:
            return scenario_action_type_rome_wages_execute(action);
        case ACTION_TYPE_ADJUST_MONEY:
            return scenario_action_type_money_add_execute(action);
        case ACTION_TYPE_ADJUST_SAVINGS:
            return scenario_action_type_savings_add_execute(action);
        case ACTION_TYPE_BUILDING_FORCE_COLLAPSE:
            return scenario_action_type_building_force_collapse_execute(action);
        case ACTION_TYPE_CHANGE_ALLOWED_BUILDINGS:
            return scenario_action_type_change_allowed_buildings_execute(action);
        case ACTION_TYPE_CHANGE_CITY_RATING:
            return scenario_action_type_change_city_rating_execute(action);
        case ACTION_TYPE_CHANGE_CUSTOM_VARIABLE:
            return scenario_action_type_change_custom_variable_execute(action);
        case ACTION_TYPE_CHANGE_CUSTOM_VARIABLE_VISIBILITY:
            return scenario_action_type_change_custom_variable_visibility(action);
        case ACTION_TYPE_CHANGE_RESOURCE_PRODUCED:
            return scenario_action_type_change_resource_produced_execute(action);
        case ACTION_TYPE_CHANGE_RESOURCE_STOCKPILES:
            return scenario_action_type_change_resource_stockpiles_execute(action);
        case ACTION_TYPE_EMPIRE_MAP_CONVERT_FUTURE_TRADE_CITY:
            return scenario_action_type_empire_map_convert_future_trade_city_execute(action);
        case ACTION_TYPE_GLADIATOR_REVOLT:
            return scenario_action_type_gladiator_revolt_execute(action);
        case ACTION_TYPE_INVASION_IMMEDIATE:
            return scenario_action_type_invasion_immediate_execute(action);
        case ACTION_TYPE_REQUEST_IMMEDIATELY_START:
            return scenario_action_type_request_immediately_start_execute(action);
        case ACTION_TYPE_SEND_STANDARD_MESSAGE:
            return scenario_action_type_send_standard_message_execute(action);
        case ACTION_TYPE_TRADE_ROUTE_ADD_NEW_RESOURCE:
            return scenario_action_type_trade_add_new_resource_execute(action);
        case ACTION_TYPE_TRADE_ADJUST_PRICE:
            return scenario_action_type_trade_price_adjust_execute(action);
        case ACTION_TYPE_TRADE_ADJUST_ROUTE_AMOUNT:
            return scenario_action_type_trade_route_amount_execute(action);
        case ACTION_TYPE_TRADE_ADJUST_ROUTE_OPEN_PRICE:
            return scenario_action_type_trade_route_adjust_open_price_execute(action);
        case ACTION_TYPE_TRADE_ROUTE_SET_OPEN:
            return scenario_action_type_trade_route_open_execute(action);
        case ACTION_TYPE_TRADE_PROBLEM_LAND:
            return scenario_action_type_trade_problems_land_execute(action);
        case ACTION_TYPE_TRADE_PROBLEM_SEA:
            return scenario_action_type_trade_problems_sea_execute(action);
        case ACTION_TYPE_TRADE_SET_PRICE:
            return scenario_action_type_trade_price_set_execute(action);
        case ACTION_TYPE_TRADE_SET_BUY_PRICE_ONLY:
            return scenario_action_type_trade_set_buy_price_execute(action);
        case ACTION_TYPE_TRADE_SET_SELL_PRICE_ONLY:
            return scenario_action_type_trade_set_sell_price_execute(action);
        case ACTION_TYPE_SHOW_CUSTOM_MESSAGE:
            return scenario_action_type_show_custom_message_execute(action);
        case ACTION_TYPE_TAX_RATE_SET:
            return scenario_action_type_tax_rate_set_execute(action);
        case ACTION_TYPE_CAUSE_BLESSING:
            return scenario_action_type_blessing_execute(action);
        case ACTION_TYPE_CAUSE_MINOR_CURSE:
            return scenario_action_type_minor_curse_execute(action);
        case ACTION_TYPE_CAUSE_MAJOR_CURSE:
            return scenario_action_type_major_curse_execute(action);
        case ACTION_TYPE_CHANGE_CLIMATE:
            return scenario_action_type_change_climate_execute(action);
        case ACTION_TYPE_CHANGE_TERRAIN:
            return scenario_action_type_change_terrain_execute(action);
        case ACTION_TYPE_CHANGE_MODEL_DATA:
            return scenario_action_type_change_model_data_execute(action);
        case ACTION_TYPE_CUSTOM_VARIABLE_FORMULA:
            return scenario_action_type_custom_variable_formula_execute(action);
        case ACTION_TYPE_CUSTOM_VARIABLE_CITY_PROPERTY:
            return scenario_action_type_custom_variable_city_property_execute(action);
        case ACTION_TYPE_GOD_SENTIMENT_CHANGE:
            return scenario_action_type_change_god_sentiment_execute(action);
        case ACTION_TYPE_POP_SENTIMENT_CHANGE:
            return scenario_action_type_change_pop_sentiment_execute(action);
        case ACTION_TYPE_WIN:
            return scenario_action_type_win_execute(action);
        case ACTION_TYPE_LOSE:
            return scenario_action_type_lose_execute(action);
        case ACTION_TYPE_CHANGE_RANK:
            return scenario_action_type_change_rank_execute(action);
        case ACTION_TYPE_CHANGE_PRODUCTION_RATE:
            return scenario_action_type_change_production_rate_execute(action);
        case ACTION_TYPE_CHANGE_HOUSE_MODEL_DATA:
            return scenario_action_type_change_house_model_data_execute(action);
        case ACTION_TYPE_LOCK_TRADE_ROUTE:
            return scenario_action_type_lock_trade_route_execute(action);
        case ACTION_TYPE_CHANGE_GOAL:
            return scenario_action_type_change_goal_execute(action);
        case ACTION_TYPE_MOVE_CAMERA:
            return scenario_action_type_move_camera_execute(action);
        case ACTION_TYPE_CHANGE_WEATHER:
            return scenario_action_type_change_weather_execute(action);
        case ACTION_TYPE_HIDE_TRADE_ROUTE:
            return scenario_action_type_hide_trade_route_execute(action);
        case ACTION_TYPE_CHANGE_VARIABLE_COLOR:
            return scenario_action_type_change_custom_variable_color_execute(action);
        case ACTION_TYPE_IMMIGRATION_PERCENTAGE:
            return scenario_action_type_change_immigration_percentage_execute(action);
        case ACTION_TYPE_CHANGE_MONUMENT_RESOURCES:
            return scenario_action_type_change_monument_resources_execute(action);
        case ACTION_TYPE_RENAME_CITY:
            return scenario_action_type_rename_city_execute(action);
        case ACTION_TYPE_CHANGE_ROUTE_RESOURCE_COST:
            return scenario_action_type_change_route_resources_execute(action);
        case ACTION_TYPE_KILL_WALKERS_IN_AREA:
            return scenario_action_type_kill_walkers_in_area_execute(action);
        case ACTION_TYPE_SEND_CITY_WARNING:
            return scenario_action_type_send_city_warning_execute(action);
        case ACTION_TYPE_ADD_DECISION:
            return scenario_action_type_add_decision_execute(action);
        default:
            return 0;
    }
}

void scenario_action_type_delete(scenario_action_t *action)
{
    memset(action, 0, sizeof(scenario_action_t));
    action->type = ACTION_TYPE_UNDEFINED;
}

void scenario_action_type_save_state(buffer *buf, const scenario_action_t *action, int link_type, int32_t link_id)
{
    buffer_write_i16(buf, link_type);
    buffer_write_i32(buf, link_id);
    buffer_write_i16(buf, action->type);
    buffer_write_i32(buf, action->parameter1);
    buffer_write_i32(buf, action->parameter2);
    buffer_write_i32(buf, action->parameter3);
    buffer_write_i32(buf, action->parameter4);
    buffer_write_i32(buf, action->parameter5);
    buffer_write_i32(buf, action->extra_info);
}

unsigned int scenario_action_type_load_state(buffer *buf, scenario_action_t *action, int *link_type, int32_t *link_id,
    int version)
{
    *link_type = buffer_read_i16(buf);
    *link_id = buffer_read_i32(buf);
    action->type = buffer_read_i16(buf);
    action->parameter1 = buffer_read_i32(buf);
    action->parameter2 = buffer_read_i32(buf);
    action->parameter3 = buffer_read_i32(buf);
    action->parameter4 = buffer_read_i32(buf);
    action->parameter5 = buffer_read_i32(buf);
    if (SCENARIO_LAST_STATIC_ORIGINAL_DATA > SCENARIO_LAST_NO_DECISIONS) {
        action->extra_info = buffer_read_i32(buf);
    }

    if (action->type == ACTION_TYPE_CHANGE_RESOURCE_PRODUCED) {
        action->parameter1 = resource_remap(action->parameter1);
    } else if (action->type == ACTION_TYPE_TRADE_ADJUST_PRICE) {
        action->parameter1 = resource_remap(action->parameter1);
    } else if (action->type == ACTION_TYPE_TRADE_ADJUST_ROUTE_AMOUNT) {
        action->parameter2 = resource_remap(action->parameter2);
    } else if (action->type == ACTION_TYPE_TRADE_ROUTE_ADD_NEW_RESOURCE) {
        action->parameter2 = resource_remap(action->parameter2);
    } else if (action->type == ACTION_TYPE_TRADE_SET_PRICE) {
        action->parameter1 = resource_remap(action->parameter1);
    } else if (action->type == ACTION_TYPE_TRADE_SET_BUY_PRICE_ONLY) {
        action->parameter1 = resource_remap(action->parameter1);
    } else if (action->type == ACTION_TYPE_TRADE_SET_SELL_PRICE_ONLY) {
        action->parameter1 = resource_remap(action->parameter1);
    } else if (action->type == ACTION_TYPE_CHANGE_ALLOWED_BUILDINGS) {
        if (version <= SCENARIO_LAST_STATIC_ORIGINAL_DATA) {
            int original_id = action->parameter1;
            return scenario_action_type_load_allowed_building(action, original_id, 0) ? original_id : 0;
        }
    }
    return 0;
}

unsigned int scenario_action_type_load_allowed_building(scenario_action_t *action, int original_id, unsigned int index)
{
    if (action->type != ACTION_TYPE_CHANGE_ALLOWED_BUILDINGS || !original_id) {
        return 0;
    }
    const building_type *building_list = scenario_allowed_building_get_buildings_from_original_id(original_id);
    action->parameter1 = building_list[index];
    return building_list[index + 1] != BUILDING_NONE ? index + 1 : 0;
}

int scenario_action_uses_custom_variable(const scenario_action_t *action, int custom_variable_id)
{
    switch (action->type) {
        case ACTION_TYPE_CHANGE_CUSTOM_VARIABLE:
            return action->parameter1 == custom_variable_id;
        default:
            return 0;
    }
}
