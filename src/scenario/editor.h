#ifndef SCENARIO_EDITOR_H
#define SCENARIO_EDITOR_H

#include <stdint.h>

void scenario_editor_create(int map_size);

void scenario_editor_init_size(int map_size);

/**
 * Functions used to fix editor points (like herd points) when resizing a map
 * First function caches the grid_offsets to a list since they're not saved
 * Second functon calculates the xy values out of cashed offsets after resize
 */
void scenario_editor_resize_cache_points(int *old_grid_offsets);
void scenario_editor_resize_fix_points(int *old_grid_offsets);

int scenario_editor_is_saved(void);
void scenario_editor_set_as_saved(void);
void scenario_editor_set_as_unsaved(void);

void scenario_editor_set_native_images(int image_alt_hut, int image_native_decoration,
    int image_native_monument, int image_native_watchtower, int image_hut, int image_meeting, int image_crops,
    int image_native_well, int image_native_large_hut_alt, int image_native_hut_alt_2, int image_native_large_hut_alt_2,
    int image_native_palisade);

void scenario_editor_cycle_image(int forward);

void scenario_editor_cycle_climate(void);

void scenario_editor_update_brief_description(const uint8_t *new_description);

void scenario_editor_set_enemy(int enemy_id);

void scenario_editor_change_empire(int change);
void scenario_editor_set_custom_empire(const char *file_name);
void scenario_editor_unset_custom_empire(void);

void scenario_editor_set_player_rank(int rank);
void scenario_editor_set_caesar_salary(int salary);

void scenario_editor_set_initial_funds(int amount);
void scenario_editor_set_rescue_loan(int amount);

void scenario_editor_toggle_rome_supplies_wheat(void);

void scenario_editor_toggle_flotsam(void);

int scenario_editor_milestone_year(int milestone_percentage);
void scenario_editor_set_milestone_year(int milestone_percentage, int year);

void scenario_editor_set_start_year(int year);

void scenario_editor_toggle_open_play(void);

void scenario_editor_toggle_favour_reset(void);

void scenario_editor_toggle_culture(void);
void scenario_editor_set_culture(int goal);
void scenario_editor_toggle_prosperity(void);
void scenario_editor_set_prosperity(int goal);
void scenario_editor_toggle_peace(void);
void scenario_editor_set_peace(int goal);
void scenario_editor_toggle_favor(void);
void scenario_editor_set_favor(int goal);

void scenario_editor_toggle_population(void);
void scenario_editor_set_population(int goal);

void scenario_editor_toggle_time_limit(void);
void scenario_editor_set_time_limit(int years);
void scenario_editor_toggle_survival_time(void);
void scenario_editor_set_survival_time(int years);

int scenario_editor_get_custom_message_introduction(void);
void scenario_editor_set_custom_message_introduction(int id);

int scenario_editor_get_custom_victory_message(void);
void scenario_editor_set_custom_victory_message(int id);

#endif // SCENARIO_EDITOR_H
