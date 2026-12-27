#ifndef SCENARIO_EVENT_DATA_H
#define SCENARIO_EVENT_DATA_H

#include "core/array.h"

#include <stdint.h>

#define EVENT_NAME_LENGTH 32
#define SCENARIO_ACTIONS_ARRAY_SIZE_STEP 20
#define SCENARIO_CONDITIONS_ARRAY_SIZE_STEP 20
#define SCENARIO_CONDITION_GROUPS_ARRAY_SIZE_STEP 2
#define CONDITION_GROUP_ITEMS_ARRAY_SIZE_STEP 2
#define CONDITION_GROUP_STRUCT_SIZE (2 * sizeof(uint32_t) + 1 * sizeof(uint16_t) + 1 * sizeof(uint8_t))
#define CONDITION_STRUCT_SIZE (5 * sizeof(int32_t) + 1 * sizeof(int16_t))
#define MAX_FORMULA_LENGTH 100
#define MAX_SCENARIO_TEXT_LENGTH 128

typedef enum {
    EVENT_STATE_UNDEFINED = 0,
    EVENT_STATE_DISABLED = 1,
    EVENT_STATE_ACTIVE = 2,
    EVENT_STATE_PAUSED = 3,
    EVENT_STATE_DELETED = 4
} event_state;

typedef enum {
    FULFILLMENT_TYPE_ALL = 0,
    FULFILLMENT_TYPE_ANY = 1
} fulfillment_type;

typedef enum {
    CONDITION_TYPE_UNDEFINED = 0,
    CONDITION_TYPE_TIME_PASSED = 1,
    CONDITION_TYPE_DIFFICULTY = 2,
    CONDITION_TYPE_MONEY = 3,
    CONDITION_TYPE_SAVINGS = 4,
    CONDITION_TYPE_STATS_FAVOR = 5,
    CONDITION_TYPE_STATS_PROSPERITY = 6,
    CONDITION_TYPE_STATS_CULTURE = 7,
    CONDITION_TYPE_STATS_PEACE = 8,
    CONDITION_TYPE_TRADE_SELL_PRICE = 9,
    CONDITION_TYPE_POPS_UNEMPLOYMENT = 10,
    CONDITION_TYPE_ROME_WAGES = 11,
    CONDITION_TYPE_CITY_POPULATION = 12,
    CONDITION_TYPE_BUILDING_COUNT_ACTIVE = 13,
    CONDITION_TYPE_STATS_CITY_HEALTH = 14,
    CONDITION_TYPE_COUNT_OWN_TROOPS = 15,
    CONDITION_TYPE_REQUEST_IS_ONGOING = 16,
    CONDITION_TYPE_TAX_RATE = 17,
    CONDITION_TYPE_BUILDING_COUNT_ANY = 18,
    CONDITION_TYPE_CUSTOM_VARIABLE_CHECK = 19,
    CONDITION_TYPE_TRADE_ROUTE_OPEN = 20,
    CONDITION_TYPE_TRADE_ROUTE_PRICE = 21,
    CONDITION_TYPE_RESOURCE_STORED_COUNT = 22,
    CONDITION_TYPE_RESOURCE_STORAGE_AVAILABLE = 23,
    CONDITION_TYPE_BUILDING_COUNT_AREA = 24,
    CONDITION_TYPE_CHECK_FORMULA = 25,
    CONDITION_TYPE_TERRAIN_IN_AREA = 26,
    CONDITION_TYPE_ENEMIES_IN_CITY = 27,
    CONDITION_TYPE_LAND_TRADE_PROBLEMS = 28,
    CONDITION_TYPE_SEA_TRADE_PROBLEMS = 29,
    CONDITION_TYPE_MONTHS_SINCE_FESTIVAL = 30,
    CONDITION_TYPE_DESIRABILITY_IN_AREA = 31,
    CONDITION_TYPE_POPULATION_IN_AREA = 32,
    CONDITION_TYPE_FIGURES_IN_AREA = 33,
    CONDITION_TYPE_DECISION_MADE = 34,
    CONDITION_TYPE_DECISION_EXPIRED = 35,
    CONDITION_TYPE_MAX,
    // helper constants
    CONDITION_TYPE_MIN = CONDITION_TYPE_TIME_PASSED,
} condition_types;

typedef enum {
    ACTION_TYPE_UNDEFINED = 0,
    ACTION_TYPE_ADJUST_FAVOR = 1,
    ACTION_TYPE_ADJUST_MONEY = 2,
    ACTION_TYPE_ADJUST_SAVINGS = 3,
    ACTION_TYPE_TRADE_ADJUST_PRICE = 4,
    ACTION_TYPE_TRADE_PROBLEM_LAND = 5,
    ACTION_TYPE_TRADE_PROBLEM_SEA = 6,
    ACTION_TYPE_TRADE_ADJUST_ROUTE_AMOUNT = 7,
    ACTION_TYPE_ADJUST_ROME_WAGES = 8,
    ACTION_TYPE_GLADIATOR_REVOLT = 9,
    ACTION_TYPE_CHANGE_RESOURCE_PRODUCED = 10,
    ACTION_TYPE_CHANGE_ALLOWED_BUILDINGS = 11,
    ACTION_TYPE_SEND_STANDARD_MESSAGE = 12,
    ACTION_TYPE_ADJUST_CITY_HEALTH = 13,
    ACTION_TYPE_TRADE_SET_PRICE = 14,
    ACTION_TYPE_EMPIRE_MAP_CONVERT_FUTURE_TRADE_CITY = 15,
    ACTION_TYPE_REQUEST_IMMEDIATELY_START = 16,
    ACTION_TYPE_SHOW_CUSTOM_MESSAGE = 17,
    ACTION_TYPE_TAX_RATE_SET = 18,
    ACTION_TYPE_CHANGE_CUSTOM_VARIABLE = 19,
    ACTION_TYPE_TRADE_ADJUST_ROUTE_OPEN_PRICE = 20,
    ACTION_TYPE_CHANGE_CITY_RATING = 21,
    ACTION_TYPE_CHANGE_RESOURCE_STOCKPILES = 22,
    ACTION_TYPE_TRADE_ROUTE_SET_OPEN = 23,
    ACTION_TYPE_TRADE_ROUTE_ADD_NEW_RESOURCE = 24,
    ACTION_TYPE_TRADE_SET_BUY_PRICE_ONLY = 25,
    ACTION_TYPE_TRADE_SET_SELL_PRICE_ONLY = 26,
    ACTION_TYPE_BUILDING_FORCE_COLLAPSE = 27,
    ACTION_TYPE_INVASION_IMMEDIATE = 28,
    ACTION_TYPE_CAUSE_BLESSING = 29,
    ACTION_TYPE_CAUSE_MINOR_CURSE = 30,
    ACTION_TYPE_CAUSE_MAJOR_CURSE = 31,
    ACTION_TYPE_CHANGE_CLIMATE = 32,
    ACTION_TYPE_CHANGE_TERRAIN = 33,
    ACTION_TYPE_CHANGE_CUSTOM_VARIABLE_VISIBILITY = 34,
    ACTION_TYPE_CUSTOM_VARIABLE_FORMULA = 35,
    ACTION_TYPE_CUSTOM_VARIABLE_CITY_PROPERTY = 36,
    ACTION_TYPE_GOD_SENTIMENT_CHANGE = 37,
    ACTION_TYPE_POP_SENTIMENT_CHANGE = 38,
    ACTION_TYPE_WIN = 39,
    ACTION_TYPE_LOSE = 40,
    ACTION_TYPE_CHANGE_RANK = 41,
    ACTION_TYPE_CHANGE_MODEL_DATA = 42,
    ACTION_TYPE_CHANGE_PRODUCTION_RATE = 43,
    ACTION_TYPE_LOCK_TRADE_ROUTE = 44,
    ACTION_TYPE_CHANGE_HOUSE_MODEL_DATA = 45,
    ACTION_TYPE_CHANGE_GOAL = 46,
    ACTION_TYPE_MOVE_CAMERA = 47,
    ACTION_TYPE_CHANGE_WEATHER = 48,
    ACTION_TYPE_HIDE_TRADE_ROUTE = 49,
    ACTION_TYPE_CHANGE_VARIABLE_COLOR = 50,
    ACTION_TYPE_IMMIGRATION_PERCENTAGE = 51,
    ACTION_TYPE_CHANGE_MONUMENT_RESOURCES = 52,
    ACTION_TYPE_RENAME_CITY = 53,
    ACTION_TYPE_CHANGE_ROUTE_RESOURCE_COST = 54,
    ACTION_TYPE_KILL_WALKERS_IN_AREA = 55,
    ACTION_TYPE_SEND_CITY_WARNING = 56,
    ACTION_TYPE_ADD_DECISION = 57,
    ACTION_TYPE_MAX,
    // helper constants
    ACTION_TYPE_MIN = ACTION_TYPE_ADJUST_FAVOR,
} action_types;

typedef enum {
    LINK_TYPE_UNDEFINED = -1,
    LINK_TYPE_SCENARIO_EVENT = 0,
    LINK_TYPE_SCENARIO_CONDITION_GROUP = 1
} link_type_t;

enum {
    COMPARISON_TYPE_UNDEFINED = 0,
    COMPARISON_TYPE_EQUAL = 1,
    COMPARISON_TYPE_EQUAL_OR_LESS = 2,
    COMPARISON_TYPE_EQUAL_OR_MORE = 3,
    COMPARISON_TYPE_NOT_EQUAL = 4,
    COMPARISON_TYPE_LESS_THAN = 5,
    COMPARISON_TYPE_GREATER_THAN = 6
};

enum {
    POP_CLASS_UNDEFINED = 0,
    POP_CLASS_ALL = 1,
    POP_CLASS_PATRICIAN = 2,
    POP_CLASS_PLEBEIAN = 3,
    POP_CLASS_SLUMS = 4
};

typedef enum {
    DECISION_NOT_MADE = 0,
    DECISION_OPTION_1 = 1,
    DECISION_OPTION_2 = 2,
    DECISION_OPTION_3 = 3,
    DECISION_EXPIRED = 4,
    DECISION_MIN = DECISION_NOT_MADE,
    DECISION_MAX = DECISION_EXPIRED
} scenario_decision_evaluation;

typedef struct {
    condition_types type;
    int parameter1;
    int parameter2;
    int parameter3;
    int parameter4;
    int parameter5;
    int parent_event_id; // not saved to savefile or scenario file, assigned during load for reference
} scenario_condition_t;

typedef struct {
    fulfillment_type type;
    array(scenario_condition_t) conditions;
} scenario_condition_group_t;

typedef struct {
    action_types type;
    int parameter1;
    int parameter2;
    int parameter3;
    int parameter4;
    int parameter5;
    int parent_event_id; // not saved to savefile or scenario file, assigned during load for reference
} scenario_action_t;

typedef struct {
    unsigned int id;
    event_state state;
    int repeat_days_min; // changed to days from months in scenario version 20, with conversion done in editor
    int repeat_days_max;
    uint8_t repeat_interval; // days between repeats, 0 = every time, 1 = every other time, etc.
    int max_number_of_repeats;
    int execution_count;
    int days_until_active;
    uint8_t name[EVENT_NAME_LENGTH];
    array(scenario_condition_group_t) condition_groups;
    array(scenario_action_t) actions;
} scenario_event_t;

typedef struct {
    unsigned int id; // this number should correspond to the index in array
    uint8_t formatted_calculation[MAX_FORMULA_LENGTH]; // use [custom_variable_id] to get custom variables in the formula
    int evaluation; // the last evaluated result of the formula, or in case of static - the only evaluation
    unsigned char is_static; // flag to indicate if formula needs to be re-evaluated every time or whether its static
    unsigned char is_error; // flag to indicate an error in formula that will prevent it from evaluation
    int min_evaluation; // limits are inherited from xml parameters on adding to the array
    int max_evaluation; // they cannot be set afterwards, because they are dictated by the kind of number expected to be returned
} scenario_formula_t;

typedef struct {
    unsigned int id; // this number should correspond to the index in array
    uint8_t text[MAX_SCENARIO_TEXT_LENGTH]; // the actual text which is used in the action/condition
} scenario_text_t;

typedef struct {
    unsigned int id; // this number should correspond to the index in array
    scenario_decision_evaluation decision; // the option the player chose, DECISION_NOT_MADE if not decided yet
    int time_left; // timer to track time until decision is made by game
    unsigned int text_ids[DECISION_MAX]; /* a list where the scenario_texts are linked to the decision via their ids
    f.e. text_ids[0] = "Which option do you choose?" text_ids[1] = "Option1" ... text_ids[DECISION_OPTION_3] = "Option3" */
} scenario_decision_t;

#endif // SCENARIO_EVENT_DATA_H
