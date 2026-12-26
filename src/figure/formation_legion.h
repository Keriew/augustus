#ifndef FIGURE_FORMATION_LEGION_H
#define FIGURE_FORMATION_LEGION_H

#include "building/building.h"
#include "figure/figure.h"
#include "figure/formation.h"
#include "map/point.h"

int formation_legion_create_for_fort(building *fort);

void formation_legion_delete_for_fort(building *fort);

int formation_legion_recruits_needed(void);

void formation_legion_update_recruit_status(building *fort);

void formation_legion_change_layout(formation *m, int new_layout);

void formation_legion_restore_layout(formation *m);

void formation_legion_move_to(formation *m, const map_tile *tile);

int formation_legion_can_return_to_position(const formation *m);

void formation_legion_return_to_position(formation *m);

void formation_legion_return_to_position_all(void);

void formation_legion_return_home(formation *m);

void formation_legion_return_home_all(void);

void formation_legions_dispatch_to_distant_battle(void);

void formation_legions_kill_in_distant_battle(int kill_percentage);

void formation_legions_return_from_distant_battle(void);

int formation_legion_curse(void);

int formation_legion_at_grid_offset(int grid_offset);

int formation_legion_or_herd_at_grid_offset(int grid_offset);

int formation_legion_at_building(int grid_offset);

void formation_legion_update(void);

void formation_legion_decrease_damage(void);

/* Imperium: legion equipment (supply) */

/**
 * Scales an attack value of a legion soldier by the legion's equipment.
 * Non-legion formations are not affected.
 */
int formation_legion_equipment_adjust_attack(const formation *m, int attack);

/**
 * Defense malus (0-2) of a legion soldier because of worn equipment.
 */
int formation_legion_equipment_defense_penalty(const formation *m);

/**
 * Maximum morale malus (0-10) of a legion because of worn equipment.
 */
int formation_legion_equipment_morale_penalty(const formation *m);

/**
 * Records a combat hit (dealt or taken): wears down the legion's equipment and gives its general experience.
 */
void formation_legion_record_combat_hit(formation *m);

/**
 * Monthly update: legions in the field wear down their equipment,
 * legions at their fort are resupplied with weapons from the barracks.
 */
void formation_legion_update_equipment_monthly(void);

/* Imperium: legion generals */

/**
 * Gives the legion a new general with a random name and trait.
 */
void formation_legion_assign_general(formation *m);

/**
 * Rank of the legion's general: 1 = tribune, 2 = legate, 3 = imperator. 0 if the formation has no general.
 */
int formation_legion_general_rank(const formation *m);

/**
 * Name of the legion's general.
 */
const uint8_t *formation_legion_general_name(const formation *m);

/**
 * Melee attack bonus of a legion soldier against the given opponent.
 */
int formation_legion_general_attack_bonus(const formation *m, const figure *opponent);

/**
 * Defense bonus of a legion soldier.
 */
int formation_legion_general_defense_bonus(const formation *m);

/**
 * Maximum morale bonus of a legion.
 */
int formation_legion_general_morale_bonus(const formation *m);

#endif // FIGURE_FORMATION_LEGION_H
