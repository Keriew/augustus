#ifndef SCENARIO_EVENTS_EXPORT_XML_H
#define SCENARIO_EVENTS_EXPORT_XML_H

#include "scenario/event/data.h"

/*
 * Auxiliary functions to correctly copy formulas, texts and partially decisions since they are stored in their own array
 * @param action/condition A pointer to the action or condition in which the formulas to copy are
 * @param params A list of pointers to the values of parameter in the action/condition
 * @param index The index of the parameter to look for the formula
 */
void copy_flexible_ids_action(scenario_action_t *action, int **params, int index);
void copy_flexible_ids_condition(scenario_condition_t *condition, int **params, int index);

void scenario_event_copy_set_parameters(int is_paste, int is_event_details);
void scenario_event_copy_set_from_another_file(int events, int event_details);

#endif // SCENARIO_EVENTS_EXPORT_XML_H
