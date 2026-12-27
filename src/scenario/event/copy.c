#include "copy.h"

#include "core/array.h"
#include "core/log.h"
#include "core/string.h"
#include "scenario/event/controller.h"
#include "scenario/event/formula.h"
#include "scenario/event/parameter_data.h"

#define COPIED_FORMULAS_SIZE_STEP 10
#define COPIED_TEXTS_SIZE_STEP 10

static struct {
    struct {
        int is_paste;
        int is_event_details;
        struct {
            int events;
            int event_details;
        } from_another_file;
    } parameters;
    int initialised;
    array(scenario_formula_t) copied_formulas;
    array(scenario_text_t) copied_texts;
} data;

static void new_formula(scenario_formula_t *formula, unsigned int id)
{
    formula->id = id;
}

static void new_text(scenario_text_t *text, unsigned int id)
{
    text->id = id;
}

static unsigned int copied_formula_add(const uint8_t *formatted_calculation, int min_limit, int max_limit)
{
    scenario_formula_t *calculation = array_advance(data.copied_formulas);

    if (!calculation) {
        log_error("Unable to allocate memory for a copied formula. The game will now crash.", 0, 0);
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

static unsigned int copied_text_get_new(const uint8_t *initial_text)
{
    scenario_text_t *text = array_advance(data.copied_texts);

    if (!text) {
        log_error("Unable to allocate memory for a copied scenario text. The game will now crash.", 0, 0);
        return 0;
    }
    string_copy(initial_text, text->text, MAX_SCENARIO_TEXT_LENGTH - 1);

    return text->id;
}

static scenario_text_t *copied_text_get(unsigned int id)
{
    if (id == 0 || id >= data.copied_texts.size) {
        log_error("Invalid scenario text index detected when copying.", 0, 0);
        return NULL;
    }
    return array_item(data.copied_texts, id);
}

static scenario_formula_t *copied_formula_get(unsigned int id)
{
    if (id == 0 || id >= data.copied_formulas.size) {
        log_error("Invalid formula index detected when copying.", 0, 0);
        return NULL;
    }
    return array_item(data.copied_formulas, id);
}


static void init(void)
{
    if (!array_init(data.copied_formulas, COPIED_FORMULAS_SIZE_STEP, new_formula, 0)) {
        log_error("Unable to allocate enough memory to copy formulas. The game will now crash.", 0, 0);
    }
    if (!array_init(data.copied_texts, COPIED_TEXTS_SIZE_STEP, new_text, 0)) {
        log_error("Unable to allocate enough memory to copy scenario texts. The game will now crash.", 0, 0);
    }

    array_advance(data.copied_formulas); // Reserve ID 0 as invalid
    array_advance(data.copied_texts); // Reserve ID 0 as invalid

    data.initialised = 1;
}

void copy_flexible_ids_action(scenario_action_t *action, int **params, int index)
{
    if (!data.initialised) {
        init();
    }
    int *param_value = params[index];
    parameter_type p_type = scenario_events_parameter_data_get_action_parameter_type(
        action->type, index + 1, NULL, NULL);
    if (p_type == PARAMETER_TYPE_FORMULA || p_type == PARAMETER_TYPE_GRID_SLICE) {
        scenario_formula_t *formula = data.parameters.is_paste ? copied_formula_get(*param_value) :
            scenario_formula_get(*param_value);
        if (!formula) {
            return;
        }
        unsigned int id = data.parameters.is_paste ? scenario_formula_add(formula->formatted_calculation,
            formula->min_evaluation, formula->max_evaluation) :
            copied_formula_add(formula->formatted_calculation, formula->min_evaluation, formula->max_evaluation);
        *param_value = id;
    } else if (p_type == PARAMETER_TYPE_CUSTOM_TEXT) {
        scenario_text_t *text = data.parameters.is_paste ? copied_text_get(*param_value) : scenario_text_get(*param_value);
        if (!text) {
            return;
        }
        unsigned int id = data.parameters.is_paste ? scenario_text_get_new(text->text) :
            copied_text_get_new(text->text);
        *param_value = id;
    } else if ((p_type == PARAMETER_TYPE_DECISION || p_type == PARAMETER_TYPE_CUSTOM_VARIABLE) && (data.parameters.is_event_details ?
        data.parameters.from_another_file.event_details : data.parameters.from_another_file.events)) {
        *param_value = 0;
        /* We cannot know whether the action with the scenario text got copied over before hand
        and therefore cannot possibly set this to the right id. So we set it to 0 so the player has to set it again. */
    }
}

void copy_flexible_ids_condition(scenario_condition_t *condition, int **params, int index)
{
    if (!data.initialised) {
        init();
    }
    int *param_value = params[index];
    parameter_type p_type = scenario_events_parameter_data_get_condition_parameter_type(
        condition->type, index + 1, NULL, NULL);
    if (p_type == PARAMETER_TYPE_FORMULA || p_type == PARAMETER_TYPE_GRID_SLICE) {
        scenario_formula_t *formula = data.parameters.is_paste ? copied_formula_get(*param_value) :
            scenario_formula_get(*param_value);
        if (!formula) {
            return;
        }
        unsigned int id = data.parameters.is_paste ? scenario_formula_add(formula->formatted_calculation,
            formula->min_evaluation, formula->max_evaluation) :
            copied_formula_add(formula->formatted_calculation, formula->min_evaluation, formula->max_evaluation);
        *param_value = id;
    } else if (p_type == PARAMETER_TYPE_CUSTOM_TEXT) {
        scenario_text_t *text = data.parameters.is_paste ? copied_text_get(*param_value) : scenario_text_get(*param_value);
        if (!text) {
            return;
        }
        unsigned int id = data.parameters.is_paste ? scenario_text_get_new(text->text) :
            copied_text_get_new(text->text);
        *param_value = id;
    } else if ((p_type == PARAMETER_TYPE_DECISION || p_type == PARAMETER_TYPE_CUSTOM_VARIABLE) && (data.parameters.is_event_details ?
        data.parameters.from_another_file.event_details : data.parameters.from_another_file.events)) {
        *param_value = 0;
        /* We cannot know whether the action with the scenario text got copied over before hand
        and therefore cannot possibly set this to the right id. So we set it to 0 so the player has to set it again. */
    }
}

void scenario_event_copy_set_parameters(int is_paste, int is_event_details)
{
    data.parameters.is_paste = is_paste;
    data.parameters.is_event_details = is_event_details;
}

void scenario_event_copy_set_from_another_file(int events, int event_details)
{
    data.parameters.from_another_file.events = events >= 0 ? events : data.parameters.from_another_file.events;
    data.parameters.from_another_file.event_details = event_details >= 0 ? event_details : data.parameters.from_another_file.event_details;
}
