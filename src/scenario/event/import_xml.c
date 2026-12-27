#include "import_xml.h"

#include "core/encoding.h"
#include "core/file.h"
#include "core/lang.h"
#include "core/log.h"
#include "core/string.h"
#include "core/xml_parser.h"
#include "empire/city.h"
#include "empire/type.h"
#include "scenario/custom_messages.h"
#include "scenario/custom_variable.h"
#include "scenario/event/controller.h"
#include "scenario/event/data.h"
#include "scenario/event/event.h"
#include "scenario/event/parameter_city.h"
#include "scenario/event/parameter_data.h"
#include "window/plain_message_dialog.h"
#include "window/editor/select_city_trade_route.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define XML_TOTAL_ELEMENTS 99
#define ERROR_MESSAGE_LENGTH 200

// check_decision may appear in the file before its add_decision, so the reference is resolved
// after all events are read. Until then condition->parameter1 holds a negative placeholder:
//   -1, -2, ...                  number of the add_decision action (decision_number="1")
//   -1000000, -1000001, ...      index of a saved name in data.decision_names (decision="...")
// This offset keeps the two ranges apart.
#define PENDING_NAME_OFFSET 1000000

static struct {
    int success;
    char error_message[ERROR_MESSAGE_LENGTH];
    int error_line_number;
    uint8_t error_line_number_text[50];
    int version;
    scenario_event_t *current_event;
    scenario_condition_group_t *current_group;
    int variables_count;
    // decision names waiting for all events to be read
    uint8_t (*decision_names)[MAX_SCENARIO_TEXT_LENGTH];
    int decision_names_count;
} data;

static int xml_import_start_scenario_events(void);
static int xml_import_start_event(void);
static void xml_import_end_event(void);
static int xml_import_start_group(void);
static void xml_import_end_group(void);
static int xml_import_create_condition(void);
static int xml_import_create_action(void);
static int xml_import_start_custom_variables(void);
static int xml_import_create_custom_variable(void);
static void xml_import_log_error(const char *msg);
static const uint8_t *string_from_utf8(const char *value);

static int xml_import_special_parse_attribute(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_building_counting(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_future_city(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_limited_number(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_min_max_number(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_resource(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_route(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_custom_message(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_custom_variable(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_formula(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_number(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_city(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_decision(xml_data_attribute_t *attr, int *target);
static int xml_import_special_parse_text(xml_data_attribute_t *attr, int *target);

static condition_types get_condition_type_from_element_name(const char *name);
static action_types get_action_type_from_element_name(const char *name);

static int condition_populate_parameters(scenario_condition_t *condition);
static int action_populate_parameters(scenario_action_t *action);

static const xml_parser_element xml_elements[XML_TOTAL_ELEMENTS] = {
    { "events", xml_import_start_scenario_events },
    { "event", xml_import_start_event, xml_import_end_event, "events" },
    { "conditions", 0, 0, "event" },
    { "group", xml_import_start_group, xml_import_end_group, "conditions" },
    { "actions", 0, 0, "event" },
    { "time", xml_import_create_condition, 0, "conditions|group" },
    { "difficulty", xml_import_create_condition, 0, "conditions|group" },
    { "money", xml_import_create_condition, 0, "conditions|group" },
    { "savings", xml_import_create_condition, 0, "conditions|group" },
    { "stats_favor", xml_import_create_condition, 0, "conditions|group" },
    { "stats_prosperity", xml_import_create_condition, 0, "conditions|group" }, //10
    { "stats_culture", xml_import_create_condition, 0, "conditions|group" },
    { "stats_peace", xml_import_create_condition, 0, "conditions|group" },
    { "trade_sell_price", xml_import_create_condition, 0, "conditions|group" },
    { "population_unemployed", xml_import_create_condition, 0, "conditions|group" },
    { "rome_wages", xml_import_create_condition, 0, "conditions|group" },
    { "city_population", xml_import_create_condition, 0, "conditions|group" },
    { "building_count_active", xml_import_create_condition, 0, "conditions|group" },
    { "stats_health", xml_import_create_condition, 0, "conditions|group" },
    { "count_own_troops", xml_import_create_condition, 0, "conditions|group" },
    { "request_is_ongoing", xml_import_create_condition, 0, "conditions|group" }, //20
    { "tax_rate", xml_import_create_condition, 0, "conditions|group" },
    { "favor_add", xml_import_create_action, 0, "actions" },
    { "money_add", xml_import_create_action, 0, "actions" },
    { "savings_add", xml_import_create_action, 0, "actions" },
    { "trade_price_adjust", xml_import_create_action, 0, "actions" },
    { "trade_problems_land", xml_import_create_action, 0, "actions" },
    { "trade_problems_sea", xml_import_create_action, 0, "actions" },
    { "trade_route_amount", xml_import_create_action, 0, "actions" },
    { "change_rome_wages", xml_import_create_action, 0, "actions" },
    { "gladiator_revolt", xml_import_create_action, 0, "actions" }, //30
    { "change_resource_produced", xml_import_create_action, 0, "actions" },
    { "change_allowed_buildings", xml_import_create_action, 0, "actions" },
    { "send_standard_message", xml_import_create_action, 0, "actions" },
    { "city_health", xml_import_create_action, 0, "actions" },
    { "trade_price_set", xml_import_create_action, 0, "actions" },
    { "empire_map_convert_future_trade_city", xml_import_create_action, 0, "actions" },
    { "request_immediately_start", xml_import_create_action, 0, "actions" },
    { "show_custom_message", xml_import_create_action, 0, "actions" },
    { "tax_rate_set", xml_import_create_action, 0, "actions" },
    { "building_count_any", xml_import_create_condition, 0, "conditions|group" }, //40
    { "variable_check", xml_import_create_condition, 0, "conditions|group" },
    { "trade_route_open", xml_import_create_condition, 0, "conditions|group" },
    { "trade_route_price", xml_import_create_condition, 0, "conditions|group" },
    { "change_variable", xml_import_create_action, 0, "actions" },
    { "change_trade_route_open_price", xml_import_create_action, 0, "actions" },
    { "variables", xml_import_start_custom_variables, 0, "events" },
    { "variable", xml_import_create_custom_variable, 0, "variables" },
    { "change_city_rating", xml_import_create_action, 0, "actions" },
    { "change_resource_stockpiles", xml_import_create_action, 0, "actions" },
    { "resource_stored_count", xml_import_create_condition, 0, "conditions|group" }, //50
    { "resource_storage_available", xml_import_create_condition, 0, "conditions|group" },
    { "trade_route_set_open", xml_import_create_action, 0, "actions" },
    { "trade_route_add_new_resource", xml_import_create_action, 0, "actions" },
    { "trade_set_buy_price_only", xml_import_create_action, 0, "actions" },
    { "trade_set_sell_price_only", xml_import_create_action, 0, "actions" },
    { "building_force_collapse", xml_import_create_action, 0, "actions" },
    { "invasion_start_immediate", xml_import_create_action, 0, "actions" },
    { "building_count_area", xml_import_create_condition, 0, "conditions|group" },
    { "terrain_in_area", xml_import_create_condition, 0, "conditions|group" },
    { "check_formulas", xml_import_create_condition, 0, "conditions|group" }, // 60
    { "cause_blessing", xml_import_create_action, 0, "actions" },
    { "cause_minor_curse", xml_import_create_action, 0, "actions" },
    { "cause_major_curse", xml_import_create_action, 0, "actions" },
    { "change_climate", xml_import_create_action, 0, "actions"},
    { "change_terrain", xml_import_create_action, 0, "actions"},
    { "change_model_data", xml_import_create_action, 0, "actions"},
    { "change_variable_visibility", xml_import_create_action, 0, "actions"},
    { "variable_formula", xml_import_create_action, 0, "actions"},
    { "variable_city_property", xml_import_create_action, 0, "actions"},
    { "change_god_sentiment", xml_import_create_action, 0, "actions"}, // 70
    { "change_pop_sentiment", xml_import_create_action, 0, "actions"},
    { "win", xml_import_create_action, 0, "actions"},
    { "lose", xml_import_create_action, 0, "actions"},
    { "change_rank", xml_import_create_action, 0, "actions"},
    { "change_production_rate", xml_import_create_action, 0, "actions"},
    { "lock_trade_route", xml_import_create_action, 0, "actions"},
    { "change_goal", xml_import_create_action, 0, "actions"},
    { "enemies_in_city", xml_import_create_condition, 0, "conditions|group"},
    { "land_trade_problem_duration", xml_import_create_condition, 0, "conditions|group"},
    { "sea_trade_problem_duration", xml_import_create_condition, 0, "conditions|group"}, // 80
    { "move_camera", xml_import_create_action, 0, "actions"},
    { "hide_trade_route", xml_import_create_action, 0, "actions"},
    { "months_since_last_festival", xml_import_create_condition, 0, "conditions|group"},
    { "change_variable_color", xml_import_create_action, 0, "actions"},
    { "change_weather", xml_import_create_action, 0, "actions"},
    { "desirability_in_area", xml_import_create_condition, 0, "conditions|group"},
    { "population_in_area", xml_import_create_condition, 0, "conditions|group"},
    { "change_immigration_percentage", xml_import_create_action, 0, "actions"},
    { "change_monument_resources", xml_import_create_action, 0, "actions"},
    { "rename_city", xml_import_create_action, 0, "actions"}, // 90
    { "change_resource_cost", xml_import_create_action, 0, "actions"},
    { "kill_walkers_in_area", xml_import_create_action, 0, "actions"},
    { "figures_in_area", xml_import_create_condition, 0, "conditions|group"},
    { "send_city_warning", xml_import_create_action, 0, "actions"},
    { "add_decision", xml_import_create_action, 0, "actions"},
    { "check_decision", xml_import_create_condition, 0, "conditions|group"},
    { "check_decision_expired", xml_import_create_condition, 0, "conditions|group"},
    { "change_house_model_data", xml_import_create_action, 0, "actions"},
};

// XML files are UTF-8, the game stores text in its own encoding
static const uint8_t *string_from_utf8(const char *value)
{
    static uint8_t buffer[300];
    encoding_from_utf8(value, buffer, sizeof(buffer));
    return buffer;
}

static int xml_import_start_scenario_events(void)
{
    if (!data.success) {
        return 0;
    }

    data.version = xml_parser_get_attribute_int("version");
    if (!data.version) {
        data.success = 0;
        log_error("No version set", 0, 0);
        return 0;
    }
    return 1;
}

static int xml_import_start_custom_variables(void)
{
    if (!data.success) {
        return 0;
    }

    scenario_custom_variable_delete_all();
    data.variables_count = 0;
    return 1;
}

static int xml_import_create_custom_variable(void)
{
    if (!data.success) {
        return 0;
    }

    if (!xml_parser_has_attribute("uid") && !xml_parser_has_attribute("name")) {
        xml_import_log_error("Variable has no unique identifier (uid)");
        return 0;
    }

    int value = 0;
    if (xml_parser_has_attribute("initial_value")) {
        value = xml_parser_get_attribute_int("initial_value");
    } else if (xml_parser_has_attribute("value")) {
        value = xml_parser_get_attribute_int("value");
    }

    const char *name = xml_parser_get_attribute_string("uid");
    if (!name) {
        name = xml_parser_get_attribute_string("name");
    }

    uint8_t encoded_name[300];
    encoding_from_utf8(name, encoded_name, 300);
    unsigned int id = scenario_custom_variable_get_id_by_name(encoded_name);
    if (id) {
        xml_import_log_error("Variable unique identifier is not unique");
        return 0;
    }

    id = scenario_custom_variable_create(encoded_name, value);
    if (!id) {
        xml_import_log_error("Could not import the variable!");
        return 0;
    }

    // Import optional fields
    if (xml_parser_has_attribute("visible")) {
        int visible = xml_parser_get_attribute_int("visible");
        scenario_custom_variable_set_visibility(id, visible);
    }

    if (xml_parser_has_attribute("text")) {
        const char *text = xml_parser_get_attribute_string("text");
        uint8_t encoded_text[300];
        encoding_from_utf8(text, encoded_text, 300);
        scenario_custom_variable_set_text_display(id, encoded_text);
    }

    if (xml_parser_has_attribute("colour_group")) {
        int colour_group = xml_parser_get_attribute_int("colour_group");
        scenario_custom_variable_set_color_group(id, colour_group);
    }

    return 1;
}

static int xml_import_start_event(void)
{
    if (!data.success) {
        return 0;
    }

    int min = xml_parser_get_attribute_int("repeat_days_min");
    if (!min) {
        min = 0;
    }

    int max = xml_parser_get_attribute_int("repeat_days_max");
    if (!max) {
        max = min;
    }

    int max_repeats = xml_parser_get_attribute_int("max_number_of_repeats");
    if (!max_repeats) {
        max_repeats = 0;
    }

    data.current_event = scenario_event_create(min, max, max_repeats);

    if (!data.current_event) {
        data.success = 0;
        log_error("Could not create the event - out of memory", 0, 0);
        return 0;
    }
    if (xml_parser_has_attribute("name")) {
        encoding_from_utf8(xml_parser_get_attribute_string("name"), data.current_event->name, EVENT_NAME_LENGTH);
    }
    return 1;
}

static void xml_import_end_event(void)
{
    if (data.current_event->condition_groups.size == 0) {
        array_advance(data.current_event->condition_groups);
    }
}

static scenario_condition_group_t *get_first_group(void)
{
    if (data.current_event->condition_groups.size == 0) {
        return array_advance(data.current_event->condition_groups);
    }
    return array_item(data.current_event->condition_groups, 0);
}

static int xml_import_start_group(void)
{
    if (!data.success) {
        return 0;
    }

    fulfillment_type type = FULFILLMENT_TYPE_ANY;
    if (xml_parser_has_attribute("fulfillment_type")) {
        const char *values[2] = { "all", "any" };
        int result = xml_parser_get_attribute_enum("fulfillment_type", values, 2, 0);
        if (result != -1) {
            type = result;
        }
    }
    // Only group 0 has fulfillment type all
    if (type == FULFILLMENT_TYPE_ALL) {
        data.current_group = get_first_group();
    } else {
        array_new_item_after_index(data.current_event->condition_groups, 1, data.current_group);
    }
    return data.current_group != 0;
}

static void xml_import_end_group(void)
{
    data.current_group = 0;
}

static condition_types get_condition_type_from_element_name(const char *name)
{
    for (condition_types i = CONDITION_TYPE_MIN; i < CONDITION_TYPE_MAX; i++) {
        const char *condition_name = scenario_events_parameter_data_get_conditions_xml_attributes(i)->xml_attr.name;
        if (condition_name && xml_parser_compare_multiple(condition_name, name)) {
            return i;
        }
    }
    return CONDITION_TYPE_UNDEFINED;
}

static int condition_populate_parameters(scenario_condition_t *condition)
{
    scenario_condition_data_t *condition_data = scenario_events_parameter_data_get_conditions_xml_attributes(condition->type);
    int success = 1;
    success &= xml_import_special_parse_attribute(&condition_data->xml_parm1, &condition->parameter1);
    success &= xml_import_special_parse_attribute(&condition_data->xml_parm2, &condition->parameter2);
    success &= xml_import_special_parse_attribute(&condition_data->xml_parm3, &condition->parameter3);
    success &= xml_import_special_parse_attribute(&condition_data->xml_parm4, &condition->parameter4);
    success &= xml_import_special_parse_attribute(&condition_data->xml_parm5, &condition->parameter5);

    return success;
}

static int xml_import_create_condition(void)
{
    if (!data.success) {
        return 0;
    }

    const char *name = xml_parser_get_current_element_name();
    condition_types type = get_condition_type_from_element_name(name);
    if (type == CONDITION_TYPE_UNDEFINED) {
        log_info("Invalid condition type specified", 0, 0);
        return 0;
    }
    scenario_condition_group_t *group = data.current_group ? data.current_group : get_first_group();
    scenario_condition_t *condition = scenario_event_condition_create(group, type);
    return condition_populate_parameters(condition);
}

static action_types get_action_type_from_element_name(const char *name)
{
    for (action_types i = ACTION_TYPE_MIN; i < ACTION_TYPE_MAX; i++) {
        const char *action_name = scenario_events_parameter_data_get_actions_xml_attributes(i)->xml_attr.name;
        if (xml_parser_compare_multiple(action_name, name)) {
            return i;
        }
    }
    return ACTION_TYPE_UNDEFINED;
}

static int xml_import_special_parse_attribute_with_resolved_type(xml_data_attribute_t *attr, parameter_type resolved_type, int *target);

static int action_populate_parameters(scenario_action_t *action)
{
    scenario_action_data_t *action_data = scenario_events_parameter_data_get_actions_xml_attributes(action->type);
    int success = 1;
    success &= xml_import_special_parse_attribute(&action_data->xml_parm1, &action->parameter1);
    success &= xml_import_special_parse_attribute(&action_data->xml_parm2, &action->parameter2);

    // Handle flexible parameters - resolve them to their actual types and get proper attribute names before parsing
    // Note: parameter2 must be parsed first as it contains the city_property that determines the flexible types
    if (action_data->xml_parm3.type == PARAMETER_TYPE_FLEXIBLE) {
        parameter_type type3 = scenario_events_parameter_data_resolve_flexible_type(action, 3);
        city_property_info_t info = city_property_get_param_info(action->parameter2);
        if (type3 != PARAMETER_TYPE_UNDEFINED && info.count >= 1) {
            xml_data_attribute_t resolved_attr = action_data->xml_parm3;
            resolved_attr.type = type3;
            resolved_attr.name = info.param_names[0];
            success &= xml_import_special_parse_attribute_with_resolved_type(&resolved_attr, type3, &action->parameter3);
        }
    } else {
        success &= xml_import_special_parse_attribute(&action_data->xml_parm3, &action->parameter3);
    }

    if (action_data->xml_parm4.type == PARAMETER_TYPE_FLEXIBLE) {
        parameter_type type4 = scenario_events_parameter_data_resolve_flexible_type(action, 4);
        city_property_info_t info = city_property_get_param_info(action->parameter2);
        if (type4 != PARAMETER_TYPE_UNDEFINED && info.count >= 2) {
            xml_data_attribute_t resolved_attr = action_data->xml_parm4;
            resolved_attr.type = type4;
            resolved_attr.name = info.param_names[1];
            success &= xml_import_special_parse_attribute_with_resolved_type(&resolved_attr, type4, &action->parameter4);
        }
    } else {
        success &= xml_import_special_parse_attribute(&action_data->xml_parm4, &action->parameter4);
    }

    if (action_data->xml_parm5.type == PARAMETER_TYPE_FLEXIBLE) {
        parameter_type type5 = scenario_events_parameter_data_resolve_flexible_type(action, 5);
        city_property_info_t info = city_property_get_param_info(action->parameter2);
        if (type5 != PARAMETER_TYPE_UNDEFINED && info.count >= 3) {
            xml_data_attribute_t resolved_attr = action_data->xml_parm5;
            resolved_attr.type = type5;
            resolved_attr.name = info.param_names[2];
            success &= xml_import_special_parse_attribute_with_resolved_type(&resolved_attr, type5, &action->parameter5);
        }
    } else {
        success &= xml_import_special_parse_attribute(&action_data->xml_parm5, &action->parameter5);
    }
    // since xml exports route and resource separately, we need to combine them into one parameter here
    if (action_data->type == ACTION_TYPE_CUSTOM_VARIABLE_CITY_PROPERTY) {
        if (action->parameter2 == CITY_PROPERTY_QUOTA_FILL) {
            int trade_route_id = action->parameter3;
            int raw_resource_id = action->parameter4;
            action->parameter4 = window_editor_select_city_trade_route_encode_route_resource(trade_route_id, raw_resource_id);
        }
    }
    return success;
}

static int xml_import_create_action(void)
{
    if (!data.success) {
        return 0;
    }

    const char *name = xml_parser_get_current_element_name();
    action_types type = get_action_type_from_element_name(name);
    if (type == ACTION_TYPE_UNDEFINED) {
        xml_import_log_error("Invalid action type specified");
        return 0;
    }

    scenario_action_t *action = scenario_event_action_create(data.current_event, type);
    return action_populate_parameters(action);
}

static void xml_import_log_error(const char *msg)
{
    data.success = 0;
    data.error_line_number = xml_parser_get_current_line_number();
    snprintf(data.error_message, ERROR_MESSAGE_LENGTH, "%s", msg);
    log_error("Error while import scenario events from XML. ", data.error_message, 0);
    log_error("Line:", 0, data.error_line_number);

    string_copy(translation_for(TR_EDITOR_IMPORT_LINE), data.error_line_number_text, 50);
    int length = string_length(data.error_line_number_text);

    uint8_t number_as_text[15];
    string_from_int(number_as_text, data.error_line_number, 0);
    string_copy(number_as_text, data.error_line_number_text + length, 50);

    window_plain_message_dialog_show_with_extra(
        TR_EDITOR_UNABLE_TO_LOAD_EVENTS_TITLE, TR_EDITOR_CHECK_LOG_MESSAGE,
        string_from_ascii(data.error_message),
        data.error_line_number_text);
}

static int xml_import_special_parse_type(xml_data_attribute_t *attr, parameter_type type, int *target)
{
    if (!attr->name) {
        return 1;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        // For boolean types, default to false (0) if attribute is missing
        if (type == PARAMETER_TYPE_BOOLEAN) {
            *target = 0;
            return 1;
        }
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    special_attribute_mapping_t *found = scenario_events_parameter_data_get_attribute_mapping_by_text(type, value);
    if (found == 0) {
        xml_import_log_error("Could not resolve the given value.");
        return 0;
    }

    *target = found->value;
    return 1;
}

static int xml_import_special_parse_attribute_with_resolved_type(xml_data_attribute_t *attr, parameter_type resolved_type, int *target)
{
    switch (resolved_type) {
        case PARAMETER_TYPE_INVASION_TYPE:
        case PARAMETER_TYPE_BOOLEAN:
        case PARAMETER_TYPE_BUILDING:
        case PARAMETER_TYPE_ALLOWED_BUILDING:
        case PARAMETER_TYPE_CHECK:
        case PARAMETER_TYPE_DIFFICULTY:
        case PARAMETER_TYPE_ENEMY_TYPE:
        case PARAMETER_TYPE_POP_CLASS:
        case PARAMETER_TYPE_RATING_TYPE:
        case PARAMETER_TYPE_STANDARD_MESSAGE:
        case PARAMETER_TYPE_STORAGE_TYPE:
        case PARAMETER_TYPE_TARGET_TYPE:
        case PARAMETER_TYPE_GOD:
        case PARAMETER_TYPE_CLIMATE:
        case PARAMETER_TYPE_TERRAIN:
        case PARAMETER_TYPE_DATA_TYPE:
        case PARAMETER_TYPE_HOUSE_DATA_TYPE:
        case PARAMETER_TYPE_MODEL:
        case PARAMETER_TYPE_PERCENTAGE:
        case PARAMETER_TYPE_HOUSING_TYPE_WITH_GROUPS:
        case PARAMETER_TYPE_AGE_GROUP:
        case PARAMETER_TYPE_ENEMY_CLASS:
        case PARAMETER_TYPE_PLAYER_TROOPS:
        case PARAMETER_TYPE_COVERAGE_BUILDINGS:
        case PARAMETER_TYPE_RANK:
        case PARAMETER_TYPE_CITY_PROPERTY:
        case PARAMETER_TYPE_MEDIA_TYPE:
        case PARAMETER_TYPE_WIN_CONDITION:
        case PARAMETER_TYPE_WEATHER:
        case PARAMETER_TYPE_ROUTE_TYPE:
        case PARAMETER_TYPE_VARIABLE_COLOR:
        case PARAMETER_TYPE_HOUSING_TYPE:
        case PARAMETER_TYPE_MONUMENT:
            return xml_import_special_parse_type(attr, resolved_type, target);
        case PARAMETER_TYPE_ROUTE_RESOURCE:
            return xml_import_special_parse_number(attr, target);
        case PARAMETER_TYPE_DECISION:
            return xml_import_special_parse_decision(attr, target);
        case PARAMETER_TYPE_BUILDING_COUNTING:
            return xml_import_special_parse_building_counting(attr, target);
        case PARAMETER_TYPE_FUTURE_CITY:
            return xml_import_special_parse_future_city(attr, target);
        case PARAMETER_TYPE_REQUEST:
        case PARAMETER_TYPE_NUMBER:
        case PARAMETER_TYPE_GRID_SLICE:
        case PARAMETER_TYPE_GRID_OFFSET:
        case PARAMETER_TYPE_FIGURE_CATEGORY:
            return xml_import_special_parse_limited_number(attr, target);
        case PARAMETER_TYPE_MIN_MAX_NUMBER:
            return xml_import_special_parse_min_max_number(attr, target);
        case PARAMETER_TYPE_RESOURCE:
        case PARAMETER_TYPE_RESOURCE_ALL:
        case PARAMETER_TYPE_RESOURCE_MONUMENT:
            return xml_import_special_parse_resource(attr, target);
        case PARAMETER_TYPE_ROUTE:
            return xml_import_special_parse_route(attr, target);
        case PARAMETER_TYPE_CUSTOM_MESSAGE:
            return xml_import_special_parse_custom_message(attr, target);
        case PARAMETER_TYPE_CUSTOM_VARIABLE:
            return xml_import_special_parse_custom_variable(attr, target);
        case PARAMETER_TYPE_FORMULA:
            return xml_import_special_parse_formula(attr, target);
        case PARAMETER_TYPE_UNDEFINED:
            return 1;
        case PARAMETER_TYPE_FLEXIBLE:
            // FLEXIBLE should have been resolved before calling this function
            xml_import_log_error("Unresolved FLEXIBLE parameter type encountered during import");
            return 0;
        case PARAMETER_TYPE_CITY:
            return xml_import_special_parse_city(attr, target);
        case PARAMETER_TYPE_CUSTOM_TEXT:
            return xml_import_special_parse_text(attr, target);
        default:
            xml_import_log_error("Something is very wrong. Failed to find attribute type.");
            return 0;
    }
}

static int xml_import_special_parse_attribute(xml_data_attribute_t *attr, int *target)
{
    return xml_import_special_parse_attribute_with_resolved_type(attr, attr->type, target);
}

static int xml_import_special_parse_building_counting(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 0;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    special_attribute_mapping_t *found = scenario_events_parameter_data_get_attribute_mapping_by_text(PARAMETER_TYPE_BUILDING, value);
    if (found == 0) {
        xml_import_log_error("Could not find the given building type for counting.");
        return 0;
    }

    switch (found->value) {
        case BUILDING_CLEAR_LAND:
        case BUILDING_REPAIR_LAND:
        case BUILDING_DISTRIBUTION_CENTER_UNUSED:
        case BUILDING_BURNING_RUIN:
            xml_import_log_error("I cannot count that.");
            return 0;
        default:
            break;
    }

    *target = found->value;
    return 1;
}

static int xml_import_special_parse_future_city(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 0;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    const uint8_t *converted_name = string_from_utf8(value);
    int city_id = empire_city_get_id_by_name(converted_name);
    empire_city *city = empire_city_get(city_id);
    if (city) {
        if (city->type == EMPIRE_CITY_FUTURE_TRADE) {
            *target = city_id;
            return 1;
        } else {
            xml_import_log_error("Can only target cities with the future_trade type");
            return 0;
        }
    } else {
        xml_import_log_error("Could not find city");
        return 0;
    }
}

static int xml_import_special_parse_city(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 0;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    const uint8_t *converted_name = string_from_utf8(value);
    int city_id = empire_city_get_id_by_name(converted_name);
    empire_city *city = empire_city_get(city_id);
    if (city) {
        *target = city_id;
        return 1;
    } else {
        xml_import_log_error("Could not find city");
        return 0;
    }
}

static int xml_import_special_parse_resource(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 0;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    for (resource_type i = RESOURCE_NONE; i < RESOURCE_ALL; i++) { // starting at RESOURCE_NONE to cover Architects
        const char *resource_name = i ? resource_get_data(i)->xml_attr_name : "architects";
        if (xml_parser_compare_multiple(resource_name, value)) {
            *target = (int) i;
            return 1;
        }
    }

    xml_import_log_error("Could not find a matching resource.");
    return 0;
}

static int xml_import_special_parse_route(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 0;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    const uint8_t *converted_name = string_from_utf8(value);
    int city_id = empire_city_get_id_by_name(converted_name);
    empire_city *city = empire_city_get(city_id);
    if (city) {
        *target = city->route_id;
        return 1;
    } else {
        xml_import_log_error("Could not find city");
        return 0;
    }
}

static int xml_import_special_parse_limited_number(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 0;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    int param_value = xml_parser_get_attribute_int(attr->name);

    if (param_value < attr->min_limit) {
        xml_import_log_error("Number too small.");
        return 0;
    }

    if (param_value > attr->max_limit) {
        xml_import_log_error("Number too big.");
        return 0;
    }

    *target = param_value;
    return 1;
}


static int xml_import_special_parse_number(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 0;
    }
    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }
    int param_value = xml_parser_get_attribute_int(attr->name);

    *target = param_value;
    return 1;
}

static int xml_import_special_parse_decision(xml_data_attribute_t *attr, int *target)
{
    // "decision_number" is the position of the add_decision action in the file.
    // It is stored as a negative value until all events are read, then resolved to the stem text id.
    if (xml_parser_has_attribute("decision_number")) {
        *target = -xml_parser_get_attribute_int("decision_number");
        return 1;
    }
    const char *value = xml_parser_get_attribute_string("decision");
    if (!value || !*value) {
        *target = 0;
        return 1;
    }

    // Older files store the stem text id directly
    if (value[strspn(value, "0123456789")] == 0) {
        return xml_import_special_parse_number(attr, target);
    }

    uint8_t (*names)[MAX_SCENARIO_TEXT_LENGTH] = realloc(data.decision_names,
        (data.decision_names_count + 1) * sizeof(*names));
    if (!names) {
        return 0;
    }
    data.decision_names = names;
    encoding_from_utf8(value, names[data.decision_names_count], MAX_SCENARIO_TEXT_LENGTH);
    *target = -(PENDING_NAME_OFFSET + data.decision_names_count++);
    return 1;
}

static int find_decision_stem_text_id(int decision_number)
{
    const uint8_t *name = decision_number >= PENDING_NAME_OFFSET ?
        data.decision_names[decision_number - PENDING_NAME_OFFSET] : 0;
    int count = 0;
    int event_count = scenario_events_get_count();
    for (int i = 0; i < event_count; i++) {
        scenario_event_t *event = scenario_event_get(i);
        for (unsigned int j = 0; j < event->actions.size; j++) {
            scenario_action_t *action = array_item(event->actions, j);
            if (action->type != ACTION_TYPE_ADD_DECISION) {
                continue;
            }
            const uint8_t *stem = scenario_text_get_text(action->parameter1);
            if (name ? stem && string_equals(name, stem) : ++count == decision_number) {
                return action->parameter1;
            }
        }
    }
    log_error("Could not find the decision", name ? (const char *) name : 0, name ? 0 : decision_number);
    return 0;
}

static void resolve_decision_references(void)
{
    int event_count = scenario_events_get_count();
    for (int i = 0; i < event_count; i++) {
        scenario_event_t *event = scenario_event_get(i);
        for (unsigned int j = 0; j < event->condition_groups.size; j++) {
            scenario_condition_group_t *group = array_item(event->condition_groups, j);
            for (unsigned int k = 0; k < group->conditions.size; k++) {
                scenario_condition_t *condition = array_item(group->conditions, k);
                if ((condition->type == CONDITION_TYPE_DECISION_MADE ||
                    condition->type == CONDITION_TYPE_DECISION_EXPIRED) && condition->parameter1 < 0) {
                    condition->parameter1 = find_decision_stem_text_id(-condition->parameter1);
                }
            }
        }
    }
}

static int xml_import_special_parse_min_max_number(xml_data_attribute_t *attr, int *target)
{
    int has_attr = xml_parser_has_attribute("amount");
    if (has_attr) {
        int param_value = xml_parser_get_attribute_int("amount");
        if (param_value >= attr->min_limit && param_value <= attr->max_limit) {
            *target = param_value;
            return 1;
        }
    }

    return xml_import_special_parse_limited_number(attr, target);
}

static int xml_import_special_parse_custom_message(xml_data_attribute_t *attr, int *target)
{
    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    const uint8_t *converted_name = string_from_utf8(value);
    int message_id = custom_messages_get_id_by_uid(converted_name);

    if (message_id) {
        *target = message_id;
        return 1;
    } else {
        xml_import_log_error("Could not find custom message. Setup custom messages first.");
        return 0;
    }
}

static int xml_import_special_parse_custom_variable(xml_data_attribute_t *attr, int *target)
{
    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    const uint8_t *converted_name = string_from_utf8(value);
    int variable_id = scenario_custom_variable_get_id_by_name(converted_name);

    if (variable_id) {
        *target = variable_id;
        return 1;
    } else {
        xml_import_log_error("Could not find custom variable. Setup custom variables first via import or editor.");
        return 0;
    }
}

static int xml_import_special_parse_formula(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 1;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        // If attribute is missing, create a formula with "0"
        unsigned int formula_id = scenario_formula_add(string_from_ascii("0"), -1000000000, 1000000000);
        if (formula_id) {
            *target = formula_id;
            return 1;
        }
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    if (!value || !*value) {
        // If attribute is empty, treat as "0"
        value = "0";
    }
    const uint8_t *converted_formula = string_from_utf8(value);

    // Create a new formula with the imported string
    // Using default limits of -1000000000 to 1000000000 (no effective limit)
    unsigned int formula_id = scenario_formula_add(converted_formula, -1000000000, 1000000000);

    if (formula_id) {
        *target = formula_id;
        return 1;
    } else {
        xml_import_log_error("Could not create formula from imported string.");
        return 0;
    }
}

static int xml_import_special_parse_text(xml_data_attribute_t *attr, int *target)
{
    if (!attr->name) {
        return 1;
    }

    int has_attr = xml_parser_has_attribute(attr->name);
    if (!has_attr) {
        xml_import_log_error("Missing attribute.");
        return 0;
    }

    const char *value = xml_parser_get_attribute_string(attr->name);
    const uint8_t *converted_text = string_from_utf8(value);
    unsigned int text_id = scenario_text_get_new(converted_text);

    if (text_id) {
        *target = text_id;
        return 1;
    } else {
        xml_import_log_error("Could not create scenario text from imported string.");
        return 0;
    }
}

static void reset_data(void)
{
    data.success = 1;
    data.version = -1;
    data.error_line_number = -1;
}

static int parse_xml(char *buf, int buffer_length)
{
    reset_data();
    scenario_events_clear();
    data.success = 1;
    if (!xml_parser_init(xml_elements, XML_TOTAL_ELEMENTS, 1)) {
        data.success = 0;
    }
    if (data.success) {
        if (!xml_parser_parse(buf, buffer_length, 1)) {
            data.success = 0;
            scenario_events_clear();
        }
    }
    xml_parser_free();

    if (data.success) {
        resolve_decision_references();
    }
    free(data.decision_names);
    data.decision_names = 0;
    data.decision_names_count = 0;

    return data.success;
}

static char *file_to_buffer(const char *filename, int *output_length)
{
    FILE *file = file_open(filename, "r");
    if (!file) {
        log_error("Error opening event file", filename, 0);
        return 0;
    }
    fseek(file, 0, SEEK_END);
    int size = ftell(file);
    rewind(file);

    char *buf = malloc(size);
    if (!buf) {
        log_error("Error opening event file", filename, 0);
        file_close(file);
        return 0;
    }
    memset(buf, 0, size);
    if (!buf) {
        log_error("Unable to allocate buffer to read XML file", filename, 0);
        free(buf);
        file_close(file);
        return 0;
    }
    *output_length = (int) fread(buf, 1, size, file);
    if (*output_length > size) {
        log_error("Unable to read file into buffer", filename, 0);
        free(buf);
        file_close(file);
        *output_length = 0;
        return 0;
    }
    file_close(file);
    return buf;
}

int scenario_events_xml_parse_file(const char *filename)
{
    int output_length = 0;
    char *xml_contents = file_to_buffer(filename, &output_length);
    if (!xml_contents) {
        return 0;
    }
    int success = parse_xml(xml_contents, output_length);
    free(xml_contents);
    if (!success) {
        log_error("Error parsing file", filename, 0);
        scenario_events_clear();
    }
    return success;
}
