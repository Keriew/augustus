#include "controller.h"

#include "core/array.h"
#include "core/log.h"
#include "core/string.h"
#include "empire/object.h"
#include "game/save_version.h"
#include "map/grid.h"
#include "scenario/custom_variable.h"
#include "scenario/event/action_handler.h"
#include "scenario/event/condition_handler.h"
#include "scenario/event/event.h"
#include "scenario/event/formula.h"
#include "scenario/event/parameter_data.h"
#include "scenario/scenario.h"
#include "widget/map_editor.h"

#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define SCENARIO_EVENTS_SIZE_STEP 50
#define SCENARIO_FORMULAS_SIZE_STEP 100
#define SCENARIO_TEXTS_SIZE_STEP 100
#define SCENARIO_DECISIONS_SIZE_STEP 20

static array(scenario_event_t) scenario_events;
static array(scenario_formula_t) scenario_formulas;
static array(scenario_text_t) scenario_texts;
static array(scenario_decision_t) scenario_decisions;

static void formulas_save_state(buffer *buf);
static void formulas_load_state(buffer *buf);
static void texts_save_state(buffer *buf);
static void texts_load_state(buffer *buf);
static void decisions_save_state(buffer *buf);
static void decisions_load_state(buffer *buf);

void scenario_events_init(void)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) {
        scenario_event_init(current);
    }
}

static void new_formula(scenario_formula_t *formula, unsigned int id)
{
    formula->id = id;
}

static void new_text(scenario_text_t *text, unsigned int id)
{
    text->id = id;
}

static void new_decision(scenario_decision_t *decision, unsigned int id)
{
    decision->id = id;
}

unsigned int scenario_text_get_new(const uint8_t *initial_text)
{
    scenario_text_t *text = array_advance(scenario_texts);

    if (!text) {
        log_error("Unable to allocate memory for a new scenario text. The game will now crash.", 0, 0);
        return 0;
    }
    string_copy(initial_text, text->text, MAX_SCENARIO_TEXT_LENGTH - 1);

    return text->id;
}

scenario_text_t *scenario_text_get(unsigned int id)
{
    if (id == 0 || id >= scenario_texts.size) {
        log_error("Invalid scenario text index.", 0, 0);
        return NULL;
    }
    return array_item(scenario_texts, id);
}

const uint8_t *scenario_text_get_text(unsigned int id)
{
    if (id == 0 || id >= scenario_texts.size) {
        log_error("Invalid scenario text index.", 0, 0);
        return NULL;
    }
    scenario_text_t *text = array_item(scenario_texts, id);

    return text->text;
}

// Parses "name]" or "id]", advancing *text past the ']'.
// Returns the variable ID, or 0 if the reference is invalid.
static unsigned int parse_variable_reference(const uint8_t **text)
{
    const uint8_t *cursor = *text;
    unsigned int variable_id = 0;

    if (isalpha(*cursor)) {
        uint8_t name[CUSTOM_VARIABLE_NAME_LENGTH];
        size_t length = 0;
        while (isalpha(*cursor)) {
            if (length >= CUSTOM_VARIABLE_NAME_LENGTH - 1) {
                return 0; // name too long
            }
            name[length++] = *cursor++;
        }
        name[length] = 0;
        variable_id = scenario_custom_variable_get_id_by_name(name);
    } else {
        for (int digits = 0; isdigit(*cursor); digits++) {
            if (digits >= 9) {
                return 0; // ID too long
            }
            variable_id = variable_id * 10 + (*cursor++ - '0');
        }
    }

    if (!variable_id || *cursor != ']' || !scenario_custom_variable_exists(variable_id)) {
        return 0;
    }

    *text = cursor + 1; // skip ']'
    return variable_id;
}

const uint8_t *scenario_text_parse_text(unsigned int id)
{
    const uint8_t *text = scenario_text_get_text(id);

    // double since parsed texts can be longer
    static uint8_t parsed_text[MAX_SCENARIO_TEXT_LENGTH * 2];
    memset(parsed_text, 0, sizeof(parsed_text));

    const size_t max_index = sizeof(parsed_text) - 1; // keep room for '\0'
    size_t index = 0;

    while (*text && index < max_index) {
        if (*text != '[') {
            parsed_text[index++] = *text++;
            continue;
        }
        text++; // skip '['

        if (*text == '[') { // "[[" is a literal '['
            parsed_text[index++] = *text++;
            continue;
        }

        unsigned int variable_id = parse_variable_reference(&text);
        if (!variable_id) {
            string_copy((const uint8_t *) "Error", parsed_text, sizeof(parsed_text));
            break;
        }

        uint8_t value[16] = {0};
        string_from_int(value, scenario_custom_variable_get_value(variable_id), 0);
        for (const uint8_t *v = value; *v && index < max_index; v++) {
            parsed_text[index++] = *v;
        }
    }

    return parsed_text;
}

void scenario_text_change(unsigned int id, const uint8_t *new_text)
{
    if (id == 0 || id >= scenario_texts.size) {
        log_error("Invalid scenario text ID.", 0, 0);
        return;
    }
    scenario_text_t *text = array_item(scenario_texts, id);
    string_copy(new_text, text->text, MAX_SCENARIO_TEXT_LENGTH - 1);
}

unsigned int scenario_formula_add(const uint8_t *formatted_calculation, int min_limit, int max_limit)
{
    scenario_formula_t *calculation = array_advance(scenario_formulas);

    if (!calculation) {
        log_error("Unable to allocate memory for a new formula. The game will now crash.", 0, 0);
        return 0;
    }
    calculation->min_evaluation = min_limit;
    calculation->max_evaluation = max_limit;
    calculation->evaluation = 0;
    strncpy((char *) calculation->formatted_calculation, (const char *) formatted_calculation, MAX_FORMULA_LENGTH - 1);
    scenario_event_formula_check(calculation);
    // null termination on last char-  treating as string
    return calculation->id;
}

void scenario_formula_change(unsigned int id, const uint8_t *formatted_calculation, int min_eval, int max_eval)
{
    if (id == 0 || id >= scenario_formulas.size) {
        log_error("Invalid formula ID.", 0, 0);
        return;
    }
    scenario_formula_t *formula = array_item(scenario_formulas, id);
    strncpy((char *) formula->formatted_calculation,
        (const char *) formatted_calculation, MAX_FORMULA_LENGTH - 1);
    formula->min_evaluation = min_eval; //update limits too
    formula->max_evaluation = max_eval;
    if (!scenario_event_formula_check(formula)) {
        formula->evaluation = 0;
        formula->is_error = 1;
        formula->is_static = 0;
    }
}

const uint8_t *scenario_formula_get_string(unsigned int id)
{
    if (id == 0 || id >= scenario_formulas.size) {
        log_error("Invalid formula index.", 0, 0);
        return NULL;
    }
    scenario_formula_t *formula = array_item(scenario_formulas, id);
    if (formula->is_error) {
        return (const uint8_t *) "Error";
    } else if (formula->is_static) {
        static uint8_t buffer[16];
        snprintf((char *) buffer, sizeof(buffer), "%d", formula->evaluation);
        return buffer;
    }
    return formula->formatted_calculation;
}

scenario_formula_t *scenario_formula_get(unsigned int id)
{
    if (id == 0 || id >= scenario_formulas.size) {
        log_error("Invalid formula index.", 0, 0);
        return NULL;
    }
    return array_item(scenario_formulas, id);
}

int scenario_formula_evaluate_formula(unsigned int id)
{
    if (id == 0 || id >= scenario_formulas.size) {
        log_error("Invalid formula index.", 0, 0);
        return 0;
    }
    int evaluation = scenario_event_formula_evaluate(array_item(scenario_formulas, id));
    return evaluation;
}

unsigned int scenario_decision_get_new(uint32_t initial_text_ids[DECISION_MAX], int time_left)
{
    scenario_decision_t *decision = array_advance(scenario_decisions);

    if (!decision) {
        log_error("Unable to allocate memory for a new scenario decision. The game will now crash.", 0, 0);
        return 0;
    }

    decision->time_left = time_left;
    for (int i = DECISION_MIN; i < DECISION_MAX; i++)
        decision->text_ids[i] = initial_text_ids[i];

    return decision->id;
}

scenario_decision_t *scenario_decision_get(unsigned int id)
{
    if (id == 0 || id >= scenario_decisions.size) {
        log_error("Invalid scenario decision index.", 0, 0);
        return NULL;
    }
    return array_item(scenario_decisions, id);
}

const scenario_decision_t *scenario_decision_get_visible(int index)
{
    const scenario_decision_t *decision;
    array_foreach(scenario_decisions, decision)
    {
        if (decision->time_left > 0 && decision->decision == DECISION_NOT_MADE) {
            if (index == 0) {
                return scenario_decision_get(decision->id);
            }
            index--;
        }
    }
    return 0;
}

int scenario_decision_count_visible(void)
{
    int count = 0;
    const scenario_decision_t *decision;
    array_foreach(scenario_decisions, decision)
    {
        if (decision->time_left > 0 && decision->decision == DECISION_NOT_MADE) {
            count++;
        }
    }
    return count;
}

int scenario_decision_get_option(const scenario_decision_t *decision, int index)
{
    for (int i = DECISION_OPTION_1; i < DECISION_MAX; i++) {
        if (decision->text_ids[i] && scenario_text_get_text(decision->text_ids[i]) &&
            *scenario_text_get_text(decision->text_ids[i])) {
            index--;
            if (!index) {
                return i;
            }
        }
    }
    return 0;
}

int scenario_decision_count_options(const scenario_decision_t *decision)
{
    int count = 0;
    for (int i = DECISION_OPTION_1; i < DECISION_MAX; i++) {
        if (decision->text_ids[i] && scenario_text_get_text(decision->text_ids[i]) &&
            *scenario_text_get_text(decision->text_ids[i])) {
            count++;
        }
    }
    return count;
}

void scenario_decisions_clear(void)
{
    if (!array_init(scenario_decisions, SCENARIO_DECISIONS_SIZE_STEP, new_decision, 0)) {
        log_error("Unable to allocate enough memory for the scenario decisions array. The game will now crash.", 0, 0);
    }
    array_advance(scenario_decisions); // Reserve ID 0 as invalid
}

void scenario_decision_fill_from_actions(void)
{
    scenario_decisions_clear();

    // loop through all actions and create decisions for them
    scenario_event_t *current;
    array_foreach(scenario_events, current)
    {
        scenario_action_t *action;
        for (unsigned int j = 0; j < current->actions.size; j++) {
            action = array_item(current->actions, j);
            if (action->type != ACTION_TYPE_ADD_DECISION) {
                continue;
            }
            // create new decision from action parameters
            unsigned int initial_text_ids[] = {action->parameter1, action->parameter2, action->parameter3, action->parameter4};
            scenario_decision_get_new(initial_text_ids, 0);
        }
    }
}

const scenario_decision_t *scenario_decision_get_from_stem(int stem_text_id)
{
    const scenario_decision_t *decision;
    array_foreach(scenario_decisions, decision)
    {
        if (decision->text_ids[0] == stem_text_id) {
            return decision;
        }
    }
    return 0;
}

int scenario_decision_count(void)
{
    return scenario_decisions.size;
}

void scenario_events_clear(void)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) {
        scenario_event_delete(current);
    }
    if (!array_init(scenario_events, SCENARIO_EVENTS_SIZE_STEP, scenario_event_new, scenario_event_is_active)) {
        log_error("Unable to allocate enough memory for the scenario events array. The game will now crash.", 0, 0);
    }

    // Clear formulas, texts and decisions
    if (!array_init(scenario_formulas, SCENARIO_FORMULAS_SIZE_STEP, new_formula, 0)) {
        log_error("Unable to allocate enough memory for the scenario formulas array. The game will now crash.", 0, 0);
    }
    if (!array_init(scenario_texts, SCENARIO_TEXTS_SIZE_STEP, new_text, 0)) {
        log_error("Unable to allocate enough memory for the scenario texts array. The game will now crash.", 0, 0);
    }

    scenario_decisions_clear();

    array_advance(scenario_formulas); // Reserve ID 0 as invalid
    array_advance(scenario_texts); // Reserve ID 0 as invalid
}

scenario_event_t *scenario_event_get(int event_id)
{
    return array_item(scenario_events, event_id);
}

scenario_event_t *scenario_event_create(int repeat_min, int repeat_max, int max_repeats)
{
    if (repeat_min < 0) {
        log_error("Event minimum repeat is less than 0.", 0, 0);
        return 0;
    }
    if (repeat_max < 0) {
        log_error("Event maximum repeat is less than 0.", 0, 0);
        return 0;
    }

    if (repeat_max < repeat_min) {
        log_info("Event maximum repeat is less than its minimum. Swapping the two values.", 0, 0);
        int temp = repeat_min;
        repeat_min = repeat_max;
        repeat_max = temp;
    }

    scenario_event_t *event = 0;
    array_new_item(scenario_events, event);
    if (!event) {
        return 0;
    }
    event->state = EVENT_STATE_ACTIVE;
    event->repeat_days_min = repeat_min;
    event->repeat_days_max = repeat_max;
    event->max_number_of_repeats = max_repeats;
    event->repeat_interval = 1; // Default to every day

    return event;
}

void scenario_event_delete(scenario_event_t *event)
{
    scenario_condition_group_t *condition_group;
    array_foreach(event->condition_groups, condition_group) {
        array_clear(condition_group->conditions);
    }
    array_clear(event->condition_groups);
    array_clear(event->actions);
    memset(event, 0, sizeof(scenario_event_t));
    event->state = EVENT_STATE_UNDEFINED;
    array_trim(scenario_events);
}

int scenario_events_get_count(void)
{
    return scenario_events.size;
}

static void info_save_state(buffer *buf)
{
    uint32_t array_size = scenario_events.size;
    uint32_t struct_size =
        (6 * sizeof(int32_t)) + // repeat_days_min, repeat_days_max, days_until_active, max_repeats, exec_count + id
        (1 * sizeof(int16_t)) + // state
        (1 * sizeof(uint8_t)) + // repeat_interval
        (2 * sizeof(uint16_t)) + // actions.size, condition_groups.size
        (EVENT_NAME_LENGTH * 2 * sizeof(char)); // name_utf8

    buffer_init_dynamic_array(buf, array_size, struct_size);

    scenario_event_t *current;
    array_foreach(scenario_events, current)
    {
        scenario_event_save_state(buf, current);
    }
}

static void conditions_save_state(buffer *buf)
{
    unsigned int total_groups = 0;
    unsigned int total_conditions = 0;

    const scenario_event_t *event;
    const scenario_condition_group_t *group;

    array_foreach(scenario_events, event) {
        total_groups += event->condition_groups.size;
        for (unsigned int j = 0; j < event->condition_groups.size; j++) {
            group = array_item(event->condition_groups, j);
            total_conditions += group->conditions.size;
        }
    }

    unsigned int size = total_groups * CONDITION_GROUP_STRUCT_SIZE + total_conditions * CONDITION_STRUCT_SIZE;

    buffer_init_dynamic(buf, size);

    array_foreach(scenario_events, event) {
        for (unsigned int j = 0; j < event->condition_groups.size; j++) {
            group = array_item(event->condition_groups, j);
            scenario_condition_group_save_state(buf, group, LINK_TYPE_SCENARIO_EVENT, event->id);
        }
    }
}

static void actions_save_state(buffer *buf)
{
    int32_t array_size = 0;
    scenario_event_t *current_event;
    array_foreach(scenario_events, current_event) {
        array_size += current_event->actions.size;
    }

    int struct_size = (2 * sizeof(int16_t)) + (6 * sizeof(int32_t));
    buffer_init_dynamic_array(buf, array_size, struct_size);

    for (unsigned int i = 0; i < scenario_events.size; i++) {
        current_event = array_item(scenario_events, i);

        for (unsigned int j = 0; j < current_event->actions.size; j++) {
            scenario_action_t *current_action = array_item(current_event->actions, j);
            scenario_action_type_save_state(buf, current_action, LINK_TYPE_SCENARIO_EVENT, current_event->id);
        }
    }

}

void scenario_events_save_state(buffer *buf_events, buffer *buf_conditions, buffer *buf_actions,
    buffer *buf_formulas, buffer *buf_texts, buffer *buf_decisions)
{
    info_save_state(buf_events);
    conditions_save_state(buf_conditions);
    actions_save_state(buf_actions);
    formulas_save_state(buf_formulas);
    texts_save_state(buf_texts);
    decisions_save_state(buf_decisions);
}

static void info_load_state(buffer *buf, int scenario_version)
{
    size_t array_size = buffer_load_dynamic_array(buf);

    for (size_t i = 0; i < array_size; i++) {
        scenario_event_t *event = scenario_event_create(0, 0, 0);
        scenario_event_load_state(buf, event, scenario_version);
    }
}

static void conditions_load_state_old_version(buffer *buf)
{
    size_t total_conditions = buffer_load_dynamic_array(buf);

    for (size_t i = 0; i < total_conditions; i++) {
        buffer_skip(buf, 2); // Skip the link type
        int event_id = buffer_read_i32(buf);
        scenario_event_t *event = scenario_event_get(event_id);
        scenario_condition_group_t *group = array_item(event->condition_groups, 0);
        scenario_condition_t *condition;
        array_new_item(group->conditions, condition);
        scenario_condition_load_state(buf, group, condition);
    }
}

static void load_link_condition_group(scenario_condition_group_t *condition_group, int link_type, int32_t link_id)
{
    switch (link_type) {
        case LINK_TYPE_SCENARIO_EVENT:
        {
            scenario_event_t *event = scenario_event_get(link_id);
            scenario_event_link_condition_group(event, condition_group);
        }
        break;
        default:
            log_error("Unhandled condition link type. The game will probably crash.", 0, 0);
            break;
    }
}

static void conditions_load_state(buffer *buf)
{
    buffer_load_dynamic(buf);

    int link_type = 0;
    int32_t link_id = 0;

    // Using `buffer_at_end` is a hackish way to load all the condition groups
    // However, we never stored the total condition group count anywhere and, except for some sort of corruption,
    // this should work. Regardless, this is not a good practice.
    while (!buffer_at_end(buf)) {
        scenario_condition_group_t condition_group = { 0 };
        scenario_condition_group_load_state(buf, &condition_group, &link_type, &link_id);
        load_link_condition_group(&condition_group, link_type, link_id);
    }
}

static void load_link_action(scenario_action_t *action, int link_type, int32_t link_id)
{
    switch (link_type) {
        case LINK_TYPE_SCENARIO_EVENT:
        {
            scenario_event_t *event = scenario_event_get(link_id);
            scenario_event_link_action(event, action);
        }
        break;
        default:
            log_error("Unhandled action link type. The game will probably crash.", 0, 0);
            break;
    }
}

static void actions_load_state(buffer *buf, int is_new_version)
{
    size_t array_size = buffer_load_dynamic_array(buf);

    int link_type = 0;
    int32_t link_id = 0;
    for (unsigned int i = 0; i < array_size; i++) {
        scenario_action_t action = { 0 };
        int original_id = scenario_action_type_load_state(buf, &action, &link_type, &link_id, is_new_version);
        load_link_action(&action, link_type, link_id);
        if (original_id) {
            unsigned int index = 1;
            while (index) {
                index = scenario_action_type_load_allowed_building(&action, original_id, index);
                load_link_action(&action, link_type, link_id);
            }
        }
    }
}

static void formulas_save_state(buffer *buf)
{
    int struct_size =
        sizeof(uint32_t)              // id
        + MAX_FORMULA_LENGTH          // formatted_calculation
        + sizeof(int32_t)             // evaluation
        + sizeof(uint8_t) * 2         // is_static + is_error
        + sizeof(int32_t) * 2;        // min_evaluation + max_evaluation
    buffer_init_dynamic_array(buf, scenario_formulas.size, struct_size);

    scenario_formula_t *formula;

    array_foreach(scenario_formulas, formula) {
        if (array_index == 0) {
            continue; // Skip index 0 as it's reserved for invalid formulas
        }
        buffer_write_u32(buf, formula->id);
        buffer_write_raw(buf, formula->formatted_calculation, MAX_FORMULA_LENGTH);
        buffer_write_i32(buf, formula->evaluation);
        buffer_write_u8(buf, formula->is_static);
        buffer_write_u8(buf, formula->is_error);
        buffer_write_i32(buf, formula->min_evaluation);
        buffer_write_i32(buf, formula->max_evaluation);
    }
}

static void formulas_load_state(buffer *buf)
{
    size_t array_size = buffer_load_dynamic_array(buf);

    if (!array_init(scenario_formulas, SCENARIO_FORMULAS_SIZE_STEP, new_formula, 0) ||
        !array_expand(scenario_formulas, array_size)) {
        log_error("Unable to allocate enough memory for the scenario formulas array. The game will now crash.", 0, 0);
    }

    array_advance(scenario_formulas); // Advance once to skip index 0, which is reserved for invalid formulas

    for (size_t i = 0; i < array_size; ++i) {
        scenario_formula_t *formula = array_advance(scenario_formulas);

        unsigned int id = buffer_read_u32(buf);
        if (id != formula->id) {
            log_error("Formula ID mismatch during loading. Something has gone wrong.", 0, 0);
            return;
        }

        buffer_read_raw(buf, formula->formatted_calculation, MAX_FORMULA_LENGTH);
        formula->formatted_calculation[MAX_FORMULA_LENGTH - 1] = '\0'; // ensure safety
        formula->evaluation = buffer_read_i32(buf);
        formula->is_static = buffer_read_u8(buf);
        formula->is_error = buffer_read_u8(buf);
        formula->min_evaluation = buffer_read_i32(buf);
        formula->max_evaluation = buffer_read_i32(buf);
    }
}

static void texts_save_state(buffer *buf)
{
    int struct_size =
        sizeof(uint32_t)                              // id
        + sizeof(uint8_t) * MAX_SCENARIO_TEXT_LENGTH; // text
    buffer_init_dynamic_array(buf, scenario_texts.size, struct_size);

    scenario_text_t *text;

    array_foreach(scenario_texts, text) {
        if (array_index == 0) {
            continue; // Skip index 0 as it's reserved for invalid texts
        }
        buffer_write_u32(buf, text->id);
        buffer_write_raw(buf, text->text, MAX_SCENARIO_TEXT_LENGTH);
    }
}

static void texts_load_state(buffer *buf)
{
    size_t array_size = buffer_load_dynamic_array(buf);

    if (!array_init(scenario_texts, SCENARIO_TEXTS_SIZE_STEP, new_text, 0) ||
        !array_expand(scenario_texts, array_size)) {
        log_error("Unable to allocate enough memory for the scenario texts array. The game will now crash.", 0, 0);
    }

    array_advance(scenario_texts); // Advance once to skip index 0, which is reserved for invalid texts

    for (size_t i = 0; i < array_size; ++i) {
        scenario_text_t *text = array_advance(scenario_texts);

        unsigned int id = buffer_read_u32(buf);
        if (id != text->id) {
            log_error("Text ID mismatch during loading. Something has gone wrong.", 0, 0);
            return;
        }

        buffer_read_raw(buf, text->text, MAX_SCENARIO_TEXT_LENGTH);
        text->text[MAX_SCENARIO_TEXT_LENGTH - 1] = '\0'; // ensure safety
    }
}

static void decisions_save_state(buffer *buf)
{
    int struct_size =
        sizeof(uint32_t)                              // id
        + sizeof(uint8_t)                             // decision taken
        + sizeof(int32_t)                             // timer
        + sizeof(uint32_t) * DECISION_MAX;            // scenario_text_ids
    buffer_init_dynamic_array(buf, scenario_decisions.size, struct_size);

    scenario_decision_t *decision;

    array_foreach(scenario_decisions, decision) {
        if (array_index == 0) {
            continue; // Skip index 0 as it's reserved for invalid decisions
        }
        buffer_write_u32(buf, decision->id);
        buffer_write_u8(buf, decision->decision);
        buffer_write_i32(buf, decision->time_left);
        for (int i = DECISION_MIN; i < DECISION_MAX; i++) {
            buffer_write_u32(buf, decision->text_ids[i]);
        }
    }
}

static void decisions_load_state(buffer *buf)
{
    size_t array_size = buffer_load_dynamic_array(buf);

    if (!array_init(scenario_decisions, SCENARIO_DECISIONS_SIZE_STEP, new_decision, 0) ||
        !array_expand(scenario_decisions, array_size)) {
        log_error("Unable to allocate enough memory for the scenario decisions array. The game will now crash.", 0, 0);
    }

    array_advance(scenario_decisions); // Advance once to skip index 0, which is reserved for invalid decisions

    for (size_t i = 0; i < array_size; ++i) {
        scenario_decision_t *decision = array_advance(scenario_decisions);

        unsigned int id = buffer_read_u32(buf);
        if (id != decision->id) {
            log_error("Decision ID mismatch during loading. Something has gone wrong.", 0, 0);
            return;
        }

        decision->decision = buffer_read_u8(buf);
        decision->time_left = buffer_read_i32(buf);
        for (int i = DECISION_MIN; i < DECISION_MAX; i++) {
            decision->text_ids[i] = buffer_read_u32(buf);
        }
    }
}

void scenario_events_load_state(buffer *buf_events, buffer *buf_conditions, buffer *buf_actions, buffer *buf_formulas,
     buffer *buf_texts, buffer *buf_decisions, int scenario_version)
{
    scenario_events_clear();
    info_load_state(buf_events, scenario_version);
    if (scenario_version > SCENARIO_LAST_STATIC_ORIGINAL_DATA) {
        conditions_load_state(buf_conditions);
    } else {
        conditions_load_state_old_version(buf_conditions);
    }
    actions_load_state(buf_actions, scenario_version > SCENARIO_LAST_STATIC_ORIGINAL_DATA);
    if (scenario_version > SCENARIO_LAST_NO_FORMULAS_AND_MODEL_DATA) {
        formulas_load_state(buf_formulas);
    }
    if (scenario_version > SCENARIO_LAST_NO_HOUSE_MODELS) {
        texts_load_state(buf_texts);
    }
    if (scenario_version > SCENARIO_LAST_NO_DECISIONS) {
        decisions_load_state(buf_decisions);
    }

    scenario_event_t *current;
    array_foreach(scenario_events, current) {
        if (current->state == EVENT_STATE_DELETED) {
            current->state = EVENT_STATE_UNDEFINED;
        }
    }
}

void scenario_events_process_all(void)
{
    scenario_event_t *current;
    scenario_decision_t *decision;
    array_foreach(scenario_events, current) {
        scenario_event_conditional_execute(current);
    }
    array_foreach(scenario_decisions, decision) {
        if (!decision || decision->time_left) {
            continue;
        }
        // check decision expiration
        decision->decision = DECISION_EXPIRED;
    }
}

scenario_event_t *scenario_events_get_using_custom_variable(int custom_variable_id)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) {
        if (scenario_event_uses_custom_variable(current, custom_variable_id)) {
            return current;
        }
    }
    return 0;
}

void scenario_events_progress_paused(int days_passed)
{
    scenario_event_t *current;
    scenario_decision_t *decision;
    array_foreach(scenario_events, current)
    {
        scenario_event_decrease_pause_time(current, days_passed);
    }
    array_foreach(scenario_decisions, decision) {
        if (!decision || decision->time_left < 0) {
            continue;
        }
        decision->time_left -= days_passed;
    }
}

static void migrate_parameters_action(scenario_action_t *action, int **params, int index)
{
    int min_limit = 0, max_limit = 0;
    int *param_value = params[index];
    parameter_type p_type = scenario_events_parameter_data_get_action_parameter_type(
        action->type, index + 1, &min_limit, &max_limit);
    if ((p_type == PARAMETER_TYPE_FORMULA || p_type == PARAMETER_TYPE_GRID_SLICE) && param_value != NULL) {
        char buffer[16];  // Make sure buffer is large enough
        memset(buffer, 0, sizeof(buffer));
        string_from_int((uint8_t *) buffer, *param_value, 0);
        unsigned int id = scenario_formula_add((const uint8_t *) buffer, min_limit, max_limit);
        *param_value = id;
    }
}

static void migrate_parameters_condition(scenario_condition_t *condition, int **params, int index)
{
    int min_limit = 0, max_limit = 0;
    int *param_value = params[index];
    parameter_type p_type = scenario_events_parameter_data_get_condition_parameter_type(
        condition->type, index + 1, &min_limit, &max_limit);
    if ((p_type == PARAMETER_TYPE_FORMULA || p_type == PARAMETER_TYPE_GRID_SLICE) && param_value != NULL) {
        uint8_t buffer[16];  // Make sure buffer is large enough
        memset(buffer, 0, sizeof(buffer));
        string_from_int(buffer, *param_value, 0);
        unsigned int id = scenario_formula_add((const uint8_t *) buffer, min_limit, max_limit);
        *param_value = id;
    }
}

void scenario_events_migrate_to_resolved_display_names(void)
{
    for (unsigned int i = 0; i < scenario_custom_variable_count(); i++) {
        const uint8_t *name = scenario_custom_variable_get_text_display(i);
        uint8_t new_name[CUSTOM_VARIABLE_TEXT_DISPLAY_LENGTH];
        // Format: "<original name> [id]"
        snprintf((char *) new_name, sizeof(new_name), "%s [%u]", (const char *) name, i);
        scenario_custom_variable_set_text_display(i, new_name);
    }
}

void scenario_events_migrate_to_formulas(void)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) //go through all events
    {
        scenario_action_t *action;
        for (unsigned int j = 0; j < current->actions.size; j++) {
            action = array_item(current->actions, j);
            if (action->type == ACTION_TYPE_ADJUST_CITY_HEALTH || action->type == ACTION_TYPE_ADJUST_ROME_WAGES ||
                action->type == ACTION_TYPE_ADJUST_MONEY || action->type == ACTION_TYPE_ADJUST_SAVINGS) {
                continue; // skip these since they are already handled in min max migration
            }
            scenario_parameters_foreach_in_action(action, migrate_parameters_action); //migrate parameters if needed
        }
        scenario_condition_group_t *group;
        scenario_condition_t *condition;
        for (unsigned int j = 0; j < current->condition_groups.size; j++) {
            group = array_item(current->condition_groups, j);
            for (unsigned int k = 0; k < group->conditions.size; k++) {
                condition = array_item(group->conditions, k);
                if (condition->type == CONDITION_TYPE_TIME_PASSED) {
                    continue; // skip this since it is already handled in min max migration
                }
                scenario_parameters_foreach_in_condition(condition, migrate_parameters_condition); //migrate parameters if needed
            }
        }
    }
}

void scenario_events_min_max_migrate_to_formulas(int version)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) //go through all events
    {
        if (version > SCENARIO_LAST_NO_HOUSE_MODELS) {
            continue;
        }
        scenario_condition_group_t *group;
        scenario_condition_t *condition;
        for (unsigned int j = 0; j < current->condition_groups.size; j++) {
            group = array_item(current->condition_groups, j);
            for (unsigned int k = 0; k < group->conditions.size; k++) {
                condition = array_item(group->conditions, k);
                if (condition->type != CONDITION_TYPE_TIME_PASSED) {
                    continue;
                }
                uint8_t buffer[32];
                memset(buffer, 0, sizeof(buffer));
                sprintf((char *)buffer, "{%i,%i}", condition->parameter2, condition->parameter3);
                unsigned int id = scenario_formula_add((const uint8_t *) buffer, 0, 1000000000);
                condition->parameter2 = id;
            }
        }

        if (version > SCENARIO_LAST_NO_FORMULAS_AND_MODEL_DATA) {
            continue;
        }
        scenario_action_t *action;
        for (unsigned int j = 0; j < current->actions.size; j++) { // go through all actions in event
            action = array_item(current->actions, j);
            action_types type = action->type;
            if (type != ACTION_TYPE_ADJUST_CITY_HEALTH && type != ACTION_TYPE_ADJUST_ROME_WAGES &&
                type != ACTION_TYPE_ADJUST_MONEY && type != ACTION_TYPE_ADJUST_SAVINGS) {
                continue;
            }
            int min_limit = 0, max_limit = 0;
            uint8_t buffer[32];
            memset(buffer, 0, sizeof(buffer));
            if (type == ACTION_TYPE_ADJUST_CITY_HEALTH) {
                min_limit = -100;
                max_limit = 100;
            } else if (type == ACTION_TYPE_ADJUST_ROME_WAGES) {
                min_limit = -10000;
                max_limit = 10000;
            } else {
                min_limit = -1000000000;
                max_limit = 1000000000;
            }
            sprintf((char *)buffer, "{%i,%i}", action->parameter1, action->parameter2);
            if (type == ACTION_TYPE_ADJUST_CITY_HEALTH || type == ACTION_TYPE_ADJUST_ROME_WAGES) {
                action->parameter2 = action->parameter3;
            }
            unsigned int id = scenario_formula_add((const uint8_t *) buffer, min_limit, max_limit);
            action->parameter1 = id;
        }
    }
}

void scenario_events_population_migrate_counting(void)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) //go through all events
    {
        scenario_action_t *action;
        for (unsigned int j = 0; j < current->actions.size; j++) {
            action = array_item(current->actions, j);
            if (action->type != ACTION_TYPE_CHANGE_HOUSE_MODEL_DATA) {
                return; // only migrate change house model data for actions
            }
            if (action->parameter1 == HOUSE_GROUP_TENT) {
                action->parameter1 = BUILDING_HOUSE_SMALL_TENT;
            } else if (action->parameter1 == HOUSE_GROUP_SHACK) {
                action->parameter1 = BUILDING_HOUSE_SMALL_SHACK;
            } else if (action->parameter1 == HOUSE_GROUP_HOVEL) {
                action->parameter1 = BUILDING_HOUSE_SMALL_HOVEL;
            } else if (action->parameter1 == HOUSE_GROUP_CASA) {
                action->parameter1 = BUILDING_HOUSE_SMALL_CASA;
            } else if (action->parameter1 == HOUSE_GROUP_INSULA) {
                action->parameter1 = BUILDING_HOUSE_SMALL_INSULA;
            } else if (action->parameter1 == HOUSE_GROUP_VILLA) {
                action->parameter1 = BUILDING_HOUSE_SMALL_VILLA;
            } else if (action->parameter1 == HOUSE_GROUP_PALACE) {
                action->parameter1 = BUILDING_HOUSE_SMALL_PALACE;
            }
        }
    }
}

void scenario_events_assign_parent_single_event_ids(scenario_event_t *event)
{
    int event_id = event->id;
    scenario_action_t *action;
    for (unsigned int i = 0; i < event->actions.size; i++) {
        action = array_item(event->actions, i);
        action->parent_event_id = event_id;
    }
    scenario_condition_group_t *group;
    scenario_condition_t *condition;
    for (unsigned int j = 0; j < event->condition_groups.size; j++) {
        group = array_item(event->condition_groups, j);
        for (unsigned int k = 0; k < group->conditions.size; k++) {
            condition = array_item(group->conditions, k);
            condition->parent_event_id = event_id;
        }
    }
}

void scenario_events_migrate_to_buys_sells(void)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) //go through all events
    {
        scenario_action_t *action;
        for (unsigned int j = 0; j < current->actions.size; j++) { // go through all actions in event
            action = array_item(current->actions, j);
            action_types type = action->type;
            if (type != ACTION_TYPE_TRADE_ADJUST_ROUTE_AMOUNT) {
                continue;
            }
            const empire_object *city = empire_object_get_trade_city(action->parameter1);
            if (!city) {
                action->parameter5 = 1;
                continue;
            }
            action->parameter5 = empire_object_get_full(city->id)->city_buys_resource[action->parameter2] ? 1 : 0;
        }
    }
}

void scenario_events_assign_parent_event_ids(void)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) //go through all events
    {
        scenario_events_assign_parent_single_event_ids(current);
    }
}

void scenario_events_fetch_event_tiles_to_editor(void)
{
    widget_map_editor_clear_draw_context_event_tiles();
    scenario_event_t *current;
    array_foreach(scenario_events, current) //go through all events
    {
        int event_id = current->id;
        scenario_action_t *action;
        for (unsigned int j = 0; j < current->actions.size; j++) {
            action = array_item(current->actions, j);
            if (scenario_events_parameter_data_get_action_parameter_type(
                action->type, 1, NULL, NULL) == PARAMETER_TYPE_GRID_SLICE &&
                scenario_events_parameter_data_get_action_parameter_type(
                action->type, 2, NULL, NULL) == PARAMETER_TYPE_GRID_SLICE) {
                int grid_offset1 = action->parameter1;
                int grid_offset2 = action->parameter2;
                grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);
                for (int i = 0; i < slice->size; i++) {
                    widget_map_editor_add_draw_context_event_tile(slice->grid_offsets[i], event_id);
                }

            }
        }
        scenario_condition_group_t *group;
        scenario_condition_t *condition;
        for (unsigned int j = 0; j < current->condition_groups.size; j++) {
            group = array_item(current->condition_groups, j);
            for (unsigned int k = 0; k < group->conditions.size; k++) {
                condition = array_item(group->conditions, k);
                if (scenario_events_parameter_data_get_condition_parameter_type(
                condition->type, 1, NULL, NULL) == PARAMETER_TYPE_GRID_SLICE &&
                scenario_events_parameter_data_get_condition_parameter_type(
                condition->type, 2, NULL, NULL) == PARAMETER_TYPE_GRID_SLICE) {
                    int grid_offset1 = condition->parameter1;
                    int grid_offset2 = condition->parameter2;
                    grid_slice *slice = map_grid_get_grid_slice_from_corner_offsets(grid_offset1, grid_offset2);
                    for (int i = 0; i < slice->size; i++) {
                        widget_map_editor_add_draw_context_event_tile(slice->grid_offsets[i], event_id);
                    }
                }
            }
        }
    }
}

void scenario_events_migrate_to_grid_slices(void)
{
    scenario_event_t *current;
    array_foreach(scenario_events, current) //go through all events
    {
        scenario_action_t *action;
        for (unsigned int j = 0; j < current->actions.size; j++) {
            action = array_item(current->actions, j);
            if (action->type == ACTION_TYPE_BUILDING_FORCE_COLLAPSE ||
                action->type == ACTION_TYPE_CHANGE_TERRAIN) {
                // For these action types, we need to convert grid offset and radius into grid offset corners
                // into two GRID_SLICE parameters (corner1 and corner2)
                int old_grid_offset = scenario_formula_evaluate_formula(action->parameter1);
                int radius = scenario_formula_evaluate_formula(action->parameter2);
                int corner1 = 0, corner2 = 0;
                grid_slice *slice = map_grid_get_grid_slice_from_center(old_grid_offset, radius);
                map_grid_get_corner_offsets_from_grid_slice(slice, &corner1, &corner2);
                action->parameter1 = corner1; // test on value not formula
                action->parameter2 = corner2;
            }
        }
        scenario_condition_group_t *group;
        scenario_condition_t *condition;
        for (unsigned int j = 0; j < current->condition_groups.size; j++) {
            group = array_item(current->condition_groups, j);
            for (unsigned int k = 0; k < group->conditions.size; k++) {
                condition = array_item(group->conditions, k);
                if (condition->type == CONDITION_TYPE_BUILDING_COUNT_AREA) {
                    // CONDITION_TYPE_TERRAIN_IN_AREA introduced with the new parameters from start
                    int old_grid_offset = scenario_formula_evaluate_formula(condition->parameter1);
                    int radius = scenario_formula_evaluate_formula(condition->parameter2);
                    int corner1 = 0, corner2 = 0;
                    grid_slice *slice = map_grid_get_grid_slice_from_center(old_grid_offset, radius);
                    map_grid_get_corner_offsets_from_grid_slice(slice, &corner1, &corner2);
                    condition->parameter1 = corner1;
                    condition->parameter2 = corner2;
                }
            }
        }
    }
}
