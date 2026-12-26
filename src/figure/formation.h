#ifndef FIGURE_FORMATION_H
#define FIGURE_FORMATION_H

#include "core/buffer.h"
#include "figure/type.h"

// Imperium: base number of legions (original: 6). The Grand Temple of Mars adds 4 more.
#define MAX_LEGIONS 8
// Hard cap on legions: there are only 20 legion standards and names.
#define MAX_LEGIONS_TOTAL 20
// Imperium: soldiers per formation (original: 16).
#define MAX_FORMATION_FIGURES 24
// Figure slots stored inline in the original formation save layout.
#define ORIGINAL_MAX_FORMATION_FIGURES 16

// Imperium: legion equipment (supply). 100 = fully equipped.
#define LEGION_EQUIPMENT_MAX 100

// Imperium: legion generals
typedef enum {
    GENERAL_TRAIT_TACTICIAN = 0,
    GENERAL_TRAIT_DEFENDER = 1,
    GENERAL_TRAIT_QUARTERMASTER = 2,
    GENERAL_TRAIT_INSPIRING = 3,
    GENERAL_TRAIT_SIEGE_EXPERT = 4,
    GENERAL_TRAIT_MAX = 5
} general_trait;

#define NATIVE_FORMATION 0

enum {
    LEGION_RECRUIT_NONE = 0,
    LEGION_RECRUIT_MOUNTED = 1,
    LEGION_RECRUIT_JAVELIN = 2,
    LEGION_RECRUIT_LEGIONARY = 3,
    LEGION_RECRUIT_INFANTRY = 4,
    LEGION_RECRUIT_ARCHER = 5,
};

typedef enum {
    FORMATION_ATTACK_FOOD_CHAIN = 0,
    FORMATION_ATTACK_GOLD_STORES = 1,
    FORMATION_ATTACK_BEST_BUILDINGS = 2,
    FORMATION_ATTACK_TROOPS = 3,
    FORMATION_ATTACK_RANDOM = 4
} formation_attack_enum;

enum {
    FORMATION_COLUMN = 0,
    FORMATION_DOUBLE_LINE_1 = 1,
    FORMATION_DOUBLE_LINE_2 = 2,
    FORMATION_SINGLE_LINE_1 = 3,
    FORMATION_SINGLE_LINE_2 = 4,
    FORMATION_TORTOISE = 5,
    FORMATION_MOP_UP = 6,
    FORMATION_AT_REST = 7,
    FORMATION_ENEMY_MOB = 8,
    FORMATION_HERD = 9,
    FORMATION_ENEMY_DOUBLE_LINE = 10,
    FORMATION_ENEMY_WIDE_COLUMN = 11,
    FORMATION_ENEMY12 = 12,
    FORMATION_MAX = 13
};

typedef struct {
    int duration_halt;
    int duration_advance;
    int duration_regroup;
} formation_state;

/**
 * Formation data
 */
typedef struct {
    unsigned int id; /**< ID of the formation */
    int faction_id; /**< 1 = player, 0 = everyone else */

    /* General variables */
    int in_use; /**< Flag whether this entry is in use */
    int is_herd; /**< Flag to indicate herd */
    int is_legion; /**< Flag to indicate (own) legion */
    int legion_id; /**< Legion ID > 0 for own troops */
    int layout;
    int direction;
    int orientation;

    int morale;
    int months_from_home;
    int months_low_morale;
    int months_very_low_morale;

    /* Figures */
    int figure_type; /**< Type of figure in this formation */
    int num_figures; /**< Current number of figures in the formation */
    int max_figures; /**< Maximum number of figures */
    int figures[MAX_FORMATION_FIGURES]; /**< Figure IDs */
    int total_damage; /**< Total damage of all figures added */
    int max_total_damage; /**< Maximum total damage of all figures added */

    /* Position */
    int x; // legions - x position of the fort
    int y; // legions - y position of the fort
    int x_home; // legions - x position of the formation RIGHT NOW
    int y_home; // legions - y position of the formation RIGHT NOW
    int building_id; // legions - Building ID of home fort
    int standard_x; // legions - x position of the DESTINATION. Standard means 'flag' in this case
    int standard_y; // legions - y position of the DESTINATION. Standard means 'flag' in this case
    int standard_figure_id; // Figure id of the standard slag - position in the array of figures
    int destination_x; //for enemy and animals
    int destination_y; //for enemy and animals
    int destination_building_id;

    /* Movement */
    int wait_ticks;
    int is_halted;
    int is_moving;
    int is_charging; //state of moving for at least 4 tiles
    int recent_fight;
    int unknown_fired;
    int missile_fired;
    int missile_attack_timeout;
    int missile_attack_formation_id;
    int started_moving_from_grid_offset;
    int halted_at_grid_offset;
    int traveled_tiles;
    int halted_for_months;


    /* Legion-related */
    int empire_service; /**< Flag to indicate this legion is selected for empire service */
    int in_distant_battle; /**< Flag to indicate this legion is away in a distant battle */
    int cursed_by_mars; /**< Flag to indicate this legion is cursed */
    int has_military_training; /**< Flag to indicate this legion has had military training */
    int legion_recruit_type; /**< Recruit type: none if this legion is fully occupied */
    int is_at_fort; /**< Flag to indicate this legion is resting at the fort */
    int mess_hall_max_morale_modifier; /**< Mess hall bonus */
    int legion_flag_id; //image id connecting the legion to their unique symbol
    int legion_name_id; //text id connecting the legion to their unique name
    int legion_name_group; //text id for the group
    int equipment; /**< Imperium: equipment condition, 0 - LEGION_EQUIPMENT_MAX */
    int equipment_wear; /**< Imperium: combat hits since the last monthly equipment update */
    int general_name_id; /**< Imperium: general of the legion, 1-based index into the name list, 0 = none */
    int general_trait; /**< Imperium: general_trait */
    int general_experience; /**< Imperium: combat hits under this general */

    /* Enemy-related */
    int enemy_type;
    int enemy_legion_index;
    int attack_type;
    int invasion_id;
    int invasion_sequence;
    formation_state enemy_state;

    /* Herd-related */
    int herd_direction;
    int herd_wolf_spawn_delay;

    struct {
        int layout;
        int x_home;
        int y_home;
    } prev;

    unsigned int target_formation_id;

} formation;

void formations_clear(void);

void formation_clear(int formation_id);

formation *formation_create_legion(int building_id, figure_type type);
int formation_create_herd(figure_type type, int x, int y, int num_animals);
int formation_create_enemy(figure_type type, int x, int y, int layout, int orientation,
                           int enemy_type, int attack_type, int invasion_id, int invasion_sequence);

formation *formation_get(int formation_id);
int formation_count(void);

unsigned int formation_get_selected(void);
void formation_set_selected(int formation_id);

int formation_update_halted_state(formation *m);
int formation_update_movement_state(formation *m);
int formation_update_charge_state(formation *m);

void formation_update_movement_all_states(formation *m);

int formation_is_halted(const formation *m);
int formation_is_moving(const formation *m);
int formation_is_charging(const formation *m);

void formation_toggle_empire_service(int formation_id);

void formation_record_missile_fired(formation *m);
void formation_record_missile_attack(formation *m, int from_formation_id);
void formation_record_fight(formation *m);

int formation_grid_offset_for_invasion(int invasion_sequence);

void formation_caesar_pause(void);

void formation_caesar_retreat(void);

int formation_get_num_legions_cached(void);
void formation_calculate_legion_totals(void);

int formation_get_num_legions(void);
int formation_get_max_legions(void);

int formation_for_legion(int legion_index);

void formation_change_morale(formation *m, int amount);
int formation_has_low_morale(const formation *m);
void formation_update_morale_after_death(formation *m);

void formation_change_all_legions_morale(int amount);

void formation_update_monthly_morale_deployed(void);
void formation_update_monthly_morale_at_rest(void);
void formation_decrease_monthly_counters(formation *m);
void formation_clear_monthly_counters(formation *m);

void formation_set_destination(formation *m, int x, int y);
void formation_set_destination_building(formation *m, int x, int y, int building_id);
void formation_set_home(formation *m, int x, int y);
void formation_retreat(formation *m);

int formation_legion_count_alive_soldiers(int formation_id);
int formation_legion_count_alive_soldiers_by_type(figure_type type);
void formation_move_herds_away(int x, int y);

void formation_calculate_figures(void);

void formation_update_all(int second_time);

void formations_save_state(buffer *buf, buffer *totals);
void formations_load_state(buffer *buf, buffer *totals, int version);

#endif // FIGURE_FORMATION_H
