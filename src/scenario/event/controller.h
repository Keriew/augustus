#ifndef SCENARIO_EVENTS_CONTOLLER_H
#define SCENARIO_EVENTS_CONTOLLER_H

#include "core/buffer.h"
#include "scenario/event/data.h"

typedef enum {
    SCENARIO_EVENTS_VERSION = 1,

    SCENARIO_EVENTS_VERSION_NONE = 0,
    SCENARIO_EVENTS_VERSION_INITIAL = 1,
} scenario_events_version;

unsigned int scenario_text_get_new(const uint8_t *initial_text);
scenario_text_t *scenario_text_get(unsigned int id);
const uint8_t *scenario_text_get_text(unsigned int id);
/**
 * @brief Parses a scenario text to insert custom variable values
 * @param id The id of the scenario_text
 * @WARNING You have to copy the result if you want to store it somewhere since all parsed results are stored
 * in one single static array inside the function.
 */
const uint8_t *scenario_text_parse_text(unsigned int id);
void scenario_text_change(unsigned int id, const uint8_t *new_text);

unsigned int scenario_formula_add(const uint8_t *formatted_calculation, int min_limit, int max_limit);
void scenario_formula_change(unsigned int id, const uint8_t *formatted_calculation, int min_eval, int max_eval);
const uint8_t *scenario_formula_get_string(unsigned int id);
scenario_formula_t *scenario_formula_get(unsigned int id);
int scenario_formula_evaluate_formula(unsigned int id);

unsigned int scenario_decision_get_new(uint32_t initial_text_ids[DECISION_MAX], int time_left);
scenario_decision_t *scenario_decision_get(unsigned int id);
const scenario_decision_t *scenario_decision_get_visible(int index);
const scenario_decision_t *scenario_decision_get_from_stem(int stem_text_id);
int scenario_decision_count_visible(void);
int scenario_decision_count(void);
int scenario_decision_get_option(const scenario_decision_t *decision, int index);
int scenario_decision_count_options(const scenario_decision_t *decision);
void scenario_decisions_clear(void);
/**
 * @brief Clears the decision array and refills it by looping through all actions (only to be used in editor)
 */
void scenario_decision_fill_from_actions(void);

void scenario_events_init(void);

void scenario_events_clear(void);
scenario_event_t *scenario_event_get(int event_id);
scenario_event_t *scenario_event_create(int repeat_min, int repeat_max, int max_repeats);
void scenario_event_delete(scenario_event_t *event);
int scenario_events_get_count(void);

void scenario_events_save_state(buffer *buf_events, buffer *buf_conditions, buffer *buf_actions,
    buffer *buf_formulas, buffer *buf_texts, buffer *buf_decisions);
void scenario_events_load_state(buffer *buf_events, buffer *buf_conditions, buffer *buf_actions,
    buffer *buf_formulas, buffer *buf_texts, buffer *buf_decisions, int is_new_version);

void scenario_events_process_all(void);
void scenario_events_progress_paused(int days_passed);
scenario_event_t *scenario_events_get_using_custom_variable(int custom_variable_id);

void scenario_events_migrate_to_resolved_display_names(void);
void scenario_events_migrate_to_formulas(void);
void scenario_events_min_max_migrate_to_formulas(int version);
void scenario_events_migrate_to_buys_sells(void);
void scenario_events_population_migrate_counting(void);

void scenario_events_assign_parent_single_event_ids(scenario_event_t *event);
void scenario_events_assign_parent_event_ids(void);

void scenario_events_fetch_event_tiles_to_editor(void);

void scenario_events_migrate_to_grid_slices(void);

#endif // SCENARIO_EVENTS_CONTOLLER_H
