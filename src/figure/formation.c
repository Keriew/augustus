#include "formation.h"

#include "building/count.h"
#include "building/monument.h"
#include "city/data_private.h"
#include "city/military.h"
#include "core/array.h"
#include "core/calc.h"
#include "core/config.h"
#include "core/log.h"
#include "figure/enemy_army.h"
#include "figure/figure.h"
#include "figure/formation_enemy.h"
#include "figure/formation_herd.h"
#include "figure/formation_legion.h"
#include "figure/properties.h"
#include "game/save_version.h"
#include "game/cheats.h"
#include "map/grid.h"
#include "sound/effect.h"
#include "sound/speech.h"
#include "widget/sidebar/military.h"

#include <stdio.h>


#define FORMATION_ARRAY_SIZE_STEP 50
#define ORIGINAL_BUFFER_SIZE_PER_FORMATION 128
#define BUFFER_SIZE_FOR_10_LEGIONS 128
#define BUFFER_SIZE_FOR_16_FIGURES 256
// Imperium: 256 + 2 bytes for each extra figure slot (24 - 16 = 8 slots)
#define EXTRA_FIGURE_SLOTS (MAX_FORMATION_FIGURES - ORIGINAL_MAX_FORMATION_FIGURES)
#define BUFFER_SIZE_FOR_24_FIGURES (BUFFER_SIZE_FOR_16_FIGURES + 2 * EXTRA_FIGURE_SLOTS)
// Imperium: + equipment (u8), reserved (u8), equipment wear (u16)
#define BUFFER_SIZE_WITH_EQUIPMENT (BUFFER_SIZE_FOR_24_FIGURES + 4)
// Imperium: + general name (u8), general trait (u8), general experience (u16)
#define BUFFER_SIZE_WITH_GENERAL (BUFFER_SIZE_WITH_EQUIPMENT + 4)
#define CURRENT_BUFFER_SIZE_PER_FORMATION BUFFER_SIZE_WITH_GENERAL
#define MAX_LEGIONS_REGALIA MAX_LEGIONS_TOTAL + 1 // +1 to keep indexing simple with 1 start

static array(formation) formations;
static struct {
    int id_last_in_use;
    int id_last_legion;
    int num_legions;
    unsigned int selected_formation;
} data;
static int8_t available_regalia[MAX_LEGIONS_REGALIA] = { 1 };
static void initialize_new_formation(formation *m, unsigned int position)
{
    m->id = position;
}

static int formation_in_use(const formation *m)
{
    return m->in_use;
}

void formations_clear(void)
{
    if (!array_init(formations, FORMATION_ARRAY_SIZE_STEP, initialize_new_formation, formation_in_use) ||
        !array_next(formations)) { // Ignore first formation
        log_error("Unable to create the formations array. The game will likely crash.", 0, 0);
    }
    data.id_last_in_use = 0;
    data.id_last_legion = 0;
    data.num_legions = 0;
    data.selected_formation = 0;
}

void formation_clear(int formation_id)
{
    array_item(formations, formation_id)->in_use = 0;
    array_trim(formations);
}

int formation_assign_available_legion_regalia(formation *m, int preferred_regalia_id)
{
    if (preferred_regalia_id >= 0 && preferred_regalia_id < MAX_LEGIONS_REGALIA) {// Try preferred first
        if (available_regalia[preferred_regalia_id]) {
            available_regalia[preferred_regalia_id] = 0;
            m->legion_flag_id = widget_sidebar_military_get_standard_image(preferred_regalia_id);
            m->legion_name_id = widget_sidebar_military_get_legion_name_id(preferred_regalia_id);
            m->legion_name_group = widget_sidebar_military_get_legion_name_group(preferred_regalia_id);
            return preferred_regalia_id;
        }
    }

    for (int i = 0; i < MAX_LEGIONS_REGALIA; i++) {//if not, first available
        if (available_regalia[i]) {
            available_regalia[i] = 0;
            m->legion_flag_id = widget_sidebar_military_get_standard_image(i);
            m->legion_name_id = widget_sidebar_military_get_legion_name_id(i);
            m->legion_name_group = widget_sidebar_military_get_legion_name_group(i);
            return i;
        }
    }
    return 0;// no available regalia
}

void formation_release_legion_regalia(formation *m)
{
    int regalia_id = m->legion_id;
    if (regalia_id > 0 && regalia_id <= MAX_LEGIONS_REGALIA) {
        available_regalia[regalia_id] = 1; //mark regalia as available again
    }
}

static void formation_release_all_legion_regalia(void)
{
    for (int i = 0; i < MAX_LEGIONS_REGALIA; i++) {
        available_regalia[i] = 1;
    }
}

void formation_refresh_regalia(void)
{
    formation_release_all_legion_regalia();
    for (int i = 1; i < formation_count(); i++) {
        formation *m = formation_get(i);
        if (m->in_use && m->is_legion) {
            formation_assign_available_legion_regalia(m, m->legion_id);
        }
    }
}

formation *formation_create_legion(int building_id, figure_type type)
{
    formation *m;
    array_new_item_after_index(formations, 1, m);
    if (!m) {
        return array_first(formations);
    }
    m->faction_id = 1;
    m->in_use = 1;
    m->is_legion = 1;
    m->figure_type = type;
    m->building_id = building_id;
    m->layout = FORMATION_DOUBLE_LINE_1;
    m->morale = 50;
    m->equipment = LEGION_EQUIPMENT_MAX;
    m->general_experience = 0;
    m->is_at_fort = 1;
    m->legion_id = data.num_legions + 1; // Legion ID starts at 1
    if (m->legion_id >= 20) {
        m->legion_id = 20;
    }
    building *fort_ground = building_get(building_get(building_id)->next_part_building_id);
    m->x = m->standard_x = m->x_home = fort_ground->x; // home x = destination x = current x position of the legion = x of the fort
    m->y = m->standard_y = m->y_home = fort_ground->y;// home y = destination y = current y position of the legion = y of the fort
    m->target_formation_id = 0;
    formation_legion_assign_general(m);

    data.num_legions++;
    if (m->id > (unsigned int) data.id_last_in_use) {
        data.id_last_in_use = m->id;
    }

    //standards and name
    formation_assign_available_legion_regalia(m, m->legion_id);
    return m;
}

static formation *formation_create(figure_type type, int layout, int orientation, int x, int y)
{
    formation *f;
    array_new_item_after_index(formations, 20, f);
    if (!f) {
        return 0;
    }
    f->faction_id = 0;
    f->x = x;
    f->y = y;
    f->in_use = 1;
    f->is_legion = 0;
    f->figure_type = type;
    f->legion_id = 0; //legions created separately
    f->morale = 100;
    if (layout == FORMATION_ENEMY_DOUBLE_LINE) {
        if (orientation == DIR_0_TOP || orientation == DIR_4_BOTTOM) {
            f->layout = FORMATION_DOUBLE_LINE_1;
        } else {
            f->layout = FORMATION_DOUBLE_LINE_2;
        }
    } else {
        f->layout = layout;
    }
    f->target_formation_id = 0;
    return f;
}

int formation_create_herd(figure_type type, int x, int y, int num_animals)
{
    formation *f = formation_create(type, FORMATION_HERD, 0, x, y);
    if (!f) {
        return 0;
    }
    f->is_herd = 1;
    f->wait_ticks = 24;
    f->max_figures = num_animals;
    return f->id;
}

int formation_create_enemy(figure_type type, int x, int y, int layout, int orientation,
    int enemy_type, int attack_type, int invasion_id, int invasion_sequence)
{
    formation *f = formation_create(type, layout, orientation, x, y);
    if (!f) {
        return 0;
    }
    f->attack_type = attack_type;
    f->orientation = orientation;
    f->enemy_type = enemy_type;
    f->invasion_id = invasion_id;
    f->invasion_sequence = invasion_sequence;
    return f->id;
}

formation *formation_get(int formation_id)
{
    return array_item(formations, formation_id);
}

int formation_count(void)
{
    return formations.size;
}

unsigned int formation_get_selected(void)
{
    return data.selected_formation;
}

void formation_set_selected(int formation_id)
{
    data.selected_formation = formation_id;
}

void formation_toggle_empire_service(int formation_id)
{
    array_item(formations, formation_id)->empire_service ^= 1;
}

void formation_record_missile_fired(formation *m)
{
    m->missile_fired = 6;
}

void formation_record_missile_attack(formation *m, int from_formation_id)
{
    m->missile_attack_timeout = 6;
    m->missile_attack_formation_id = from_formation_id;
}

void formation_record_fight(formation *m)
{
    m->recent_fight = 6;
}

int formation_is_halted(const formation *m)
{
    return m->is_halted;
}

int formation_is_moving(const formation *m)
{
    return m->is_moving;
}

int formation_is_charging(const formation *m)
{
    return m->is_charging;
}

int formation_update_halted_state(formation *m)
{
    int all_figures_idle = 1;

    for (int i = 0; i < m->num_figures; i++) {
        int figure_id = m->figures[i];
        if (figure_id) {
            const figure *f = figure_get(figure_id);
            if (f->direction != DIR_8_NONE) {
                all_figures_idle = 0;
                break;
            }
        }
    }

    m->is_halted = all_figures_idle;
    return all_figures_idle;
}


int formation_update_movement_state(formation *m)
{
    int is_moving_now = (m->standard_x != m->x_home || m->standard_y != m->y_home);
    int current_offset = map_grid_offset(m->x_home, m->y_home);

    if (is_moving_now && !m->is_moving) {
        // Just started moving
        m->is_moving = 1;
        m->started_moving_from_grid_offset = current_offset;
        m->traveled_tiles = 0;
        return 1;
    }

    if (is_moving_now && m->is_moving) {
        // Still moving
        m->traveled_tiles = map_grid_chess_distance(m->started_moving_from_grid_offset, current_offset);
        return 1;
    }

    if (!is_moving_now && m->is_moving) {
        // Just stopped moving
        m->traveled_tiles = map_grid_chess_distance(m->started_moving_from_grid_offset, current_offset);
        m->halted_at_grid_offset = current_offset;
        m->is_moving = 0;
        return 0;
    }

    // Not moving
    return 0;
}

int formation_update_charge_state(formation *m)
{
    int is_charging = 0;

    if (m->is_moving) {
        is_charging = (m->traveled_tiles >= 5);
    } else if (m->is_halted && m->traveled_tiles >= 5) {
        if (m->halted_for_months >= 2) {
            is_charging = (m->recent_fight >= 4);
        } else {
            is_charging = 1;
        }
    }

    m->is_charging = is_charging;
    return is_charging;
}

void formation_update_movement_all_states(formation *m)
{
    formation_update_halted_state(m);
    formation_update_movement_state(m);
    formation_update_charge_state(m);
}


int formation_grid_offset_for_invasion(int invasion_sequence)
{
    formation *m;
    array_foreach(formations, m)
    {
        if (m->in_use == 1 && !m->is_legion && !m->is_herd && m->invasion_sequence == invasion_sequence) {
            if (m->x_home > 0 || m->y_home > 0) {
                return map_grid_offset(m->x_home, m->y_home);
            } else {
                return 0;
            }
        }
    }
    return 0;
}

void formation_caesar_pause(void)
{
    formation *m;
    array_foreach(formations, m)
    {
        if (m->in_use == 1 && m->figure_type == FIGURE_ENEMY_CAESAR_LEGIONARY) {
            m->wait_ticks = 20;
        }
    }
}

void formation_caesar_retreat(void)
{
    formation *m;
    array_foreach(formations, m)
    {
        if (m->in_use == 1 && m->figure_type == FIGURE_ENEMY_CAESAR_LEGIONARY) {
            m->months_low_morale = 1;
        }
    }
}

int formation_has_low_morale(const formation *m)
{
    return m->months_low_morale || m->months_very_low_morale;
}

int formation_get_num_legions_cached(void)
{
    return data.num_legions;
}

void formation_calculate_legion_totals(void)
{
    data.id_last_legion = 0;
    data.num_legions = 0;
    city_military_clear_legionary_legions();
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *m = formation_get(i);
        if (m->in_use) {
            if (m->is_legion) {
                data.id_last_legion = i;
                data.num_legions++;
                if (m->figure_type == FIGURE_FORT_LEGIONARY) {
                    city_military_add_legionary_legion();
                }
            }
            if (m->missile_attack_timeout <= 0 && m->figures[0]) {
                figure *f = figure_get(m->figures[0]);
                if (f->state == FIGURE_STATE_ALIVE) {
                    formation_set_home(m, f->x, f->y);
                }
            }
        }
    }
    formation_refresh_regalia();
}

int formation_get_num_legions(void)
{
    int total = 0;
    formation *m;
    array_foreach(formations, m)
    {
        if (m->in_use && m->is_legion) {
            total++;
        }
    }
    return total;
}

int formation_get_max_legions(void)
{
    // Mars base bonus
    if (game_cheat_extra_legions()) {
        return MAX_LEGIONS_TOTAL;
    } else if (building_monument_working(BUILDING_GRAND_TEMPLE_MARS)) {
        return MAX_LEGIONS + 4;
    } else {
        return MAX_LEGIONS;
    }
}

int formation_for_legion(int legion_index)
{
    int index = 1;
    formation *m;
    array_foreach(formations, m)
    {
        if (m->in_use && m->is_legion) {
            if (index++ == legion_index) {
                return m->id;
            }
        }
    }
    return 0;
}

void formation_change_morale(formation *m, int amount)
{
    int max_morale;
    if (m->figure_type == FIGURE_FORT_LEGIONARY) {
        max_morale = m->has_military_training ? 90 : 80;
    } else if (m->figure_type == FIGURE_ENEMY_CAESAR_LEGIONARY) {
        max_morale = 100;
    } else if (m->figure_type == FIGURE_FORT_JAVELIN || m->figure_type == FIGURE_FORT_MOUNTED
        || m->figure_type == FIGURE_FORT_INFANTRY || m->figure_type == FIGURE_FORT_ARCHER) {
        max_morale = m->has_military_training ? 70 : 60;
    } else {
        switch (m->enemy_type) {
            case ENEMY_0_BARBARIAN:
            case ENEMY_1_NUMIDIAN:
            case ENEMY_2_GAUL:
            case ENEMY_3_CELT:
            case ENEMY_4_GOTH:
                max_morale = 80;
                break;
            case ENEMY_8_GREEK:
            case ENEMY_10_CARTHAGINIAN:
                max_morale = 90;
                break;
            default:
                max_morale = 70;
                break;
        }
    }

    m->morale = calc_bound(m->morale + amount, 0, max_morale + m->mess_hall_max_morale_modifier);
}

void formation_update_morale_after_death(formation *m)
{
    formation_calculate_figures();
    int pct_dead = calc_percentage(1, m->num_figures + 1);
    int morale;
    if (pct_dead < 8) {
        morale = -4;
    } else if (pct_dead < 10) {
        morale = -6;
    } else if (pct_dead < 14) {
        morale = -8;
    } else if (pct_dead < 20) {
        morale = -10;
    } else if (pct_dead < 30) {
        morale = -12;
    } else {
        morale = -16;
    }
    formation_change_morale(m, morale);
}

static void change_all_morale(int legion, int enemy)
{
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *m = formation_get(i);
        if (m->in_use && !m->is_herd) {
            if (m->is_legion) {
                formation_change_morale(m, legion);
            } else {
                formation_change_morale(m, enemy);
            }
        }
    }
}

void formation_update_monthly_morale_deployed(void)
{
    formation *f;
    array_foreach(formations, f)
    {
        if (f->in_use != 1 || f->is_herd) {
            continue;
        }
        if (f->is_legion) {
            if (!f->is_at_fort && !f->in_distant_battle) {
                if (f->morale <= 20 && !f->months_low_morale && !f->months_very_low_morale) {
                    change_all_morale(-5, 10);
                }
                if (f->morale <= 10) {
                    f->months_very_low_morale++;
                } else if (f->morale <= 20) {
                    f->months_low_morale++;
                }
            }
        } else { // enemy
            if (f->morale <= 20 && !f->months_low_morale && !f->months_very_low_morale) {
                change_all_morale(5, -10);
            }
            if (f->morale <= 10) {
                f->months_very_low_morale++;
            } else if (f->morale <= 20) {
                f->months_low_morale++;
            }
        }
    }
}

static void update_morale_for_mess_hall(void)
{
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *f = formation_get(i);
        int max_morale = 0;
        if (f->in_use != 1 || !f->is_legion) {
            continue;
        }

        // food types bonus
        max_morale += calc_bound(((city_data.mess_hall.food_types - 1) * 5), 0, 10);

        // well-fed bonus
        if (city_data.mess_hall.food_stress_cumulative < 3) {
            max_morale += 5;
        }

        // hungry soldiers morale penalty
        if (city_data.mess_hall.food_stress_cumulative > 20) {
            max_morale -= city_data.mess_hall.food_stress_cumulative / 3;
        }

        // Imperium: badly equipped soldiers lose confidence, an inspiring general raises it
        max_morale -= formation_legion_equipment_morale_penalty(f);
        max_morale += formation_legion_general_morale_bonus(f);

        // apply
        f->mess_hall_max_morale_modifier = calc_bound(max_morale, -30, 30);
    }
}

void formation_update_monthly_morale_at_rest(void)
{
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *m = formation_get(i);
        if (m->in_use != 1 || m->is_herd) {
            continue;
        }
        if (m->is_legion) {
            if (m->is_at_fort) {
                m->months_from_home = 0;
                m->months_very_low_morale = 0;
                m->months_low_morale = 0;
                formation_change_morale(m, 5);
                formation_legion_restore_layout(m);
            } else if (!m->recent_fight) {
                m->months_from_home++;
                if (m->months_from_home > 3) {
                    if (m->months_from_home > 100) {
                        m->months_from_home = 100;
                    }
                    formation_change_morale(m, -5);
                }
            }
            update_morale_for_mess_hall();
        } else {
            formation_change_morale(m, 0);
        }
    }
}

void formation_change_all_legions_morale(int amount)
{
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *m = formation_get(i);
        if (!m->is_legion) {
            continue;
        }

        formation_change_morale(m, amount);
    }
}

void formation_decrease_monthly_counters(formation *m)
{
    if (m->is_legion) {
        if (m->cursed_by_mars) {
            m->cursed_by_mars--;
        }
    }
    if (m->missile_fired) {
        m->missile_fired--;
    }
    if (m->missile_attack_timeout) {
        m->missile_attack_timeout--;
    }
    if (m->recent_fight) {
        m->recent_fight--;
    }
    // this one increases
    if (m->is_halted) {
        m->halted_for_months++;
    }
}

void formation_clear_monthly_counters(formation *m)
{
    m->missile_fired = 0;
    m->missile_attack_timeout = 0;
    m->recent_fight = 0;
}

void formation_set_destination(formation *m, int x, int y)
{
    m->destination_x = x;
    m->destination_y = y;
}

void formation_set_destination_building(formation *m, int x, int y, int building_id)
{
    m->destination_x = x;
    m->destination_y = y;
    m->destination_building_id = building_id;
}

void formation_set_home(formation *m, int x, int y)
{
    m->x_home = x;
    m->y_home = y;
}

void formation_retreat(formation *m)
{
    m->months_low_morale = 1;
}

static void clear_figures(void)
{
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *f = formation_get(i);
        for (int fig = 0; fig < MAX_FORMATION_FIGURES; fig++) {
            f->figures[fig] = 0;
        }
        f->num_figures = 0;
        f->is_at_fort = 1;
        f->total_damage = 0;
        f->max_total_damage = 0;
    }
}

int formation_legion_count_alive_soldiers(int formation_id)
{
    formation *m = formation_get(formation_id);
    int alive_soldiers = 0;
    for (int i = 0; i < m->num_figures; i++) {
        if (m->figures[i]) {
            figure *f = figure_get(m->figures[i]);
            if (!figure_is_dead(f)) {
                alive_soldiers++;
            }
        }
    }
    return alive_soldiers;
}

int formation_legion_count_alive_soldiers_by_type(figure_type type)
{
    formation *m;
    int totals = 0;
    array_foreach(formations, m)
    {
        if (m->in_use && m->is_legion && (m->figure_type == type || type == FIGURE_FORT_STANDARD)) {
            // fort_standard used to count all types
            totals += formation_legion_count_alive_soldiers(m->id);
        }
    }
    return totals;
}


static int add_figure(int formation_id, int figure_id, int deployed, int damage, int max_damage)
{
    formation *f = formation_get(formation_id);
    f->num_figures++;
    f->total_damage += damage;
    f->max_total_damage += max_damage;
    if (deployed) {
        f->is_at_fort = 0;
    }
    for (int fig = 0; fig < MAX_FORMATION_FIGURES; fig++) {
        if (!f->figures[fig]) {
            f->figures[fig] = figure_id;
            return fig;
        }
    }

    // The rest of the code can happen on large invasions
    // Try to balance the remaining soldiers evenly instead of stacking them all on one tile
    return figure_id % MAX_FORMATION_FIGURES;
}

void formation_move_herds_away(int x, int y)
{
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *f = formation_get(i);
        if (f->in_use != 1 || f->is_legion || !f->is_herd || f->num_figures <= 0) {
            continue;
        }
        if (calc_maximum_distance(x, y, f->x_home, f->y_home) <= 6) {
            f->wait_ticks = 50;
            f->herd_direction = calc_general_direction(x, y, f->x_home, f->y_home);
        }
    }
}

void formation_calculate_figures(void)
{
    clear_figures();
    for (unsigned int i = 1; i < figure_count(); i++) {
        figure *f = figure_get(i);
        if (f->state != FIGURE_STATE_ALIVE) {
            continue;
        }
        if (!figure_is_legion(f) && !figure_is_enemy(f) && !figure_is_herd(f)) {
            continue;
        }
        if (f->type == FIGURE_ENEMY54_GLADIATOR) {
            continue;
        }
        int index = add_figure(f->formation_id, i,
            f->formation_at_rest != 1, f->damage,
            figure_properties_for_type(f->type)->max_damage
        );
        f->index_in_formation = index;
    }

    enemy_army_totals_clear();
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *m = formation_get(i);
        if (m->in_use && !m->is_herd) {
            if (m->is_legion) {
                if (m->num_figures > 0) {
                    int was_halted = m->is_halted;
                    int was_charging = m->is_charging;
                    formation_update_movement_all_states(m);
                    if (!was_charging && m->is_charging && !m->is_at_fort) {
                        if (m->figure_type == FIGURE_FORT_MOUNTED) {
                            sound_effect_play(SOUND_EFFECT_HORSE_MOVING);//CHAAARGE!
                        } else if (m->figure_type == FIGURE_FORT_INFANTRY) {
                            sound_speech_play_file("wavs/horn3.wav"); //unused horn sound
                        }
                    }
                    if (!was_halted && m->is_halted) { // formation stopped
                        m->halted_at_grid_offset = map_grid_offset(m->x_home, m->y_home);
                        m->started_moving_from_grid_offset = 0;
                        if (m->figure_type == FIGURE_FORT_LEGIONARY) {
                            sound_effect_play(SOUND_EFFECT_FORMATION_SHIELD);
                        }
                    }
                }
            } else {
                // enemy
                if (m->num_figures <= 0) {
                    formation_clear(m->id);
                } else {
                    enemy_army_totals_add_enemy_formation(m->num_figures);
                }
            }
        }
    }

    city_military_update_totals();
}

static void update_direction(int formation_id, int first_figure_direction)
{
    formation *f = formation_get(formation_id);
    if (f->unknown_fired) {
        f->unknown_fired--;
    } else if (f->missile_fired) {
        f->direction = first_figure_direction;
    } else if (f->layout == FORMATION_DOUBLE_LINE_1 || f->layout == FORMATION_SINGLE_LINE_1) {
        if (f->y_home < f->prev.y_home) {
            f->direction = DIR_0_TOP;
        } else if (f->y_home > f->prev.y_home) {
            f->direction = DIR_4_BOTTOM;
        }
    } else if (f->layout == FORMATION_DOUBLE_LINE_2 || f->layout == FORMATION_SINGLE_LINE_2) {
        if (f->x_home < f->prev.x_home) {
            f->direction = DIR_6_LEFT;
        } else if (f->x_home > f->prev.x_home) {
            f->direction = DIR_2_RIGHT;
        }
    } else if (f->layout == FORMATION_TORTOISE || f->layout == FORMATION_COLUMN) {
        int dx = (f->x_home < f->prev.x_home) ? (f->prev.x_home - f->x_home) : (f->x_home - f->prev.x_home);
        int dy = (f->y_home < f->prev.y_home) ? (f->prev.y_home - f->y_home) : (f->y_home - f->prev.y_home);
        if (dx > dy) {
            if (f->x_home < f->prev.x_home) {
                f->direction = DIR_6_LEFT;
            } else if (f->x_home > f->prev.x_home) {
                f->direction = DIR_2_RIGHT;
            }
        } else {
            if (f->y_home < f->prev.y_home) {
                f->direction = DIR_0_TOP;
            } else if (f->y_home > f->prev.y_home) {
                f->direction = DIR_4_BOTTOM;
            }
        }
    }
    f->prev.x_home = f->x_home;
    f->prev.y_home = f->y_home;
}

static void update_directions(void)
{
    formation *m;
    array_foreach(formations, m)
    {
        if (m->in_use && !m->is_herd) {
            update_direction(m->id, figure_get(m->figures[0])->direction);
        }
    }
}

static void set_legion_max_figures(void)
{
    formation *m;
    array_foreach(formations, m)
    {
        if (m->in_use && m->is_legion) {
            m->max_figures = MAX_FORMATION_FIGURES;
        }
    }
}

void formation_update_all(int second_time)
{
    formation_calculate_legion_totals();
    formation_calculate_figures();
    update_directions();
    formation_legion_decrease_damage();
    if (!second_time) {
        formation_update_monthly_morale_deployed();
    }
    set_legion_max_figures();
    formation_legion_update();
    formation_enemy_update();
    formation_herd_update();
}

void formations_save_state(buffer *buf, buffer *totals)
{
    int buf_size = 4 + formations.size * CURRENT_BUFFER_SIZE_PER_FORMATION;
    uint8_t *buf_data = malloc(buf_size);
    memset(buf_data, 0, buf_size);
    buffer_init(buf, buf_data, buf_size);
    buffer_write_i32(buf, CURRENT_BUFFER_SIZE_PER_FORMATION);

    for (unsigned int i = 0; i < formations.size; i++) {
        formation *f = formation_get(i);
        buffer_write_u8(buf, f->in_use);
        buffer_write_u8(buf, f->faction_id);
        buffer_write_u8(buf, f->legion_id);
        buffer_write_u8(buf, f->is_at_fort);
        buffer_write_i16(buf, f->figure_type);
        buffer_write_i16(buf, f->building_id);
        for (int fig = 0; fig < ORIGINAL_MAX_FORMATION_FIGURES; fig++) {
            buffer_write_i16(buf, f->figures[fig]);
        }
        buffer_write_u8(buf, f->num_figures);
        buffer_write_u8(buf, f->max_figures);
        buffer_write_i16(buf, f->layout);
        buffer_write_i16(buf, f->morale);
        buffer_write_u8(buf, f->x_home);
        buffer_write_u8(buf, f->y_home);
        buffer_write_u8(buf, f->standard_x);
        buffer_write_u8(buf, f->standard_y);
        buffer_write_u8(buf, f->x);
        buffer_write_u8(buf, f->y);
        buffer_write_u8(buf, f->destination_x);
        buffer_write_u8(buf, f->destination_y);
        buffer_write_i16(buf, f->destination_building_id);
        buffer_write_i16(buf, f->standard_figure_id);
        buffer_write_u8(buf, f->is_legion);
        buffer_write_u8(buf, f->mess_hall_max_morale_modifier);
        buffer_write_i32(buf, f->legion_flag_id);
        buffer_write_i32(buf, f->legion_name_id);
        buffer_write_i32(buf, f->legion_name_group);
        buffer_write_i16(buf, f->attack_type);
        buffer_write_i16(buf, f->legion_recruit_type);
        buffer_write_i16(buf, f->has_military_training);
        buffer_write_i16(buf, f->total_damage);
        buffer_write_i16(buf, f->max_total_damage);
        buffer_write_i16(buf, f->wait_ticks);
        buffer_write_i16(buf, f->recent_fight);
        buffer_write_i16(buf, f->enemy_state.duration_advance);
        buffer_write_i16(buf, f->enemy_state.duration_regroup);
        buffer_write_i16(buf, f->enemy_state.duration_halt);
        buffer_write_i16(buf, f->enemy_legion_index);
        buffer_write_i16(buf, f->is_halted);
        buffer_write_i16(buf, f->missile_fired);
        buffer_write_i16(buf, f->missile_attack_timeout);
        buffer_write_i16(buf, f->missile_attack_formation_id);
        buffer_write_i16(buf, f->prev.layout);
        buffer_write_i16(buf, f->cursed_by_mars);
        buffer_write_u8(buf, f->months_low_morale);
        buffer_write_u8(buf, f->empire_service);
        buffer_write_u8(buf, f->in_distant_battle);
        buffer_write_u8(buf, f->is_herd);
        buffer_write_u8(buf, f->enemy_type);
        buffer_write_u8(buf, f->direction);
        buffer_write_u8(buf, f->prev.x_home);
        buffer_write_u8(buf, f->prev.y_home);
        buffer_write_u8(buf, f->unknown_fired);
        buffer_write_u8(buf, f->orientation);
        buffer_write_u8(buf, f->months_from_home);
        buffer_write_u8(buf, f->months_very_low_morale);
        buffer_write_u8(buf, f->invasion_id);
        buffer_write_u8(buf, f->herd_wolf_spawn_delay);
        buffer_write_u8(buf, f->herd_direction);
        buffer_write_i32(buf, f->target_formation_id);
        buffer_skip(buf, 13);
        buffer_write_i16(buf, f->invasion_sequence);
        // Imperium: extra figure slots are appended so the original layout stays intact
        for (int fig = ORIGINAL_MAX_FORMATION_FIGURES; fig < MAX_FORMATION_FIGURES; fig++) {
            buffer_write_i16(buf, f->figures[fig]);
        }
        buffer_write_u8(buf, f->equipment);
        buffer_write_u8(buf, 0); // reserved
        buffer_write_u16(buf, f->equipment_wear);
        buffer_write_u8(buf, f->general_name_id);
        buffer_write_u8(buf, f->general_trait);
        buffer_write_u16(buf, f->general_experience);
    }
    buffer_write_i32(totals, data.id_last_in_use);
    buffer_write_i32(totals, data.id_last_legion);
    buffer_write_i32(totals, data.num_legions);
}

void formations_load_state(buffer *buf, buffer *totals, int version)
{
    data.id_last_in_use = buffer_read_i32(totals);
    data.id_last_legion = buffer_read_i32(totals);
    data.num_legions = buffer_read_i32(totals);
    data.selected_formation = 0;

    int formation_buf_size = ORIGINAL_BUFFER_SIZE_PER_FORMATION;
    size_t buf_size = buf->size;
    if (version <= SAVE_GAME_LAST_10_LEGIONS_MAX) {
        formation_buf_size = BUFFER_SIZE_FOR_10_LEGIONS;
    }
    if (version > SAVE_GAME_LAST_STATIC_VERSION) {
        formation_buf_size = buffer_read_i32(buf);
        buf_size -= 4;
    }


    int formations_to_load = (int) buf_size / formation_buf_size;

    if (!array_init(formations, FORMATION_ARRAY_SIZE_STEP, initialize_new_formation, formation_in_use) ||
        !array_expand(formations, formations_to_load)) {
        log_error("Unable to create the formations array. The game will likely crash.", 0, 0);
    }

    // Reduce number of used formations. Improves performance
    int highest_id_in_use = 0;

    for (int i = 0; i < formations_to_load; i++) {
        formation *f = array_next(formations);
        f->in_use = buffer_read_u8(buf);
        f->faction_id = buffer_read_u8(buf);
        f->legion_id = buffer_read_u8(buf);
        f->is_at_fort = buffer_read_u8(buf);
        f->figure_type = buffer_read_i16(buf);
        f->building_id = buffer_read_i16(buf);
        for (int fig = 0; fig < ORIGINAL_MAX_FORMATION_FIGURES; fig++) {
            f->figures[fig] = buffer_read_i16(buf);
        }
        f->num_figures = buffer_read_u8(buf);
        f->max_figures = buffer_read_u8(buf);
        f->layout = buffer_read_i16(buf);
        f->morale = buffer_read_i16(buf);
        f->x_home = buffer_read_u8(buf);
        f->y_home = buffer_read_u8(buf);
        f->standard_x = buffer_read_u8(buf);
        f->standard_y = buffer_read_u8(buf);
        f->x = buffer_read_u8(buf);
        f->y = buffer_read_u8(buf);
        f->destination_x = buffer_read_u8(buf);
        f->destination_y = buffer_read_u8(buf);
        f->destination_building_id = buffer_read_i16(buf);
        f->standard_figure_id = buffer_read_i16(buf);
        f->is_legion = buffer_read_u8(buf);
        f->mess_hall_max_morale_modifier = buffer_read_u8(buf);
        if (version <= SAVE_GAME_LAST_10_LEGIONS_MAX) {
            if (f->is_legion) {
                f->legion_id = f->legion_id + f->is_legion; // 1-based index for legions
            }
            // after increasing number of legions, switched to 1-based index
            f->legion_flag_id = widget_sidebar_military_get_standard_image(f->legion_id);
            f->legion_name_id = widget_sidebar_military_get_legion_name_id(f->legion_id);
            f->legion_name_group = widget_sidebar_military_get_legion_name_group(f->legion_id);
        } else {
            f->legion_flag_id = buffer_read_i32(buf);
            f->legion_name_id = buffer_read_i32(buf);
            f->legion_name_group = buffer_read_i32(buf);
        }
        f->attack_type = buffer_read_i16(buf);
        f->legion_recruit_type = buffer_read_i16(buf);
        f->has_military_training = buffer_read_i16(buf);
        f->total_damage = buffer_read_i16(buf);
        f->max_total_damage = buffer_read_i16(buf);
        f->wait_ticks = buffer_read_i16(buf);
        f->recent_fight = buffer_read_i16(buf);
        f->enemy_state.duration_advance = buffer_read_i16(buf);
        f->enemy_state.duration_regroup = buffer_read_i16(buf);
        f->enemy_state.duration_halt = buffer_read_i16(buf);
        f->enemy_legion_index = buffer_read_i16(buf);
        f->is_halted = buffer_read_i16(buf);
        f->missile_fired = buffer_read_i16(buf);
        f->missile_attack_timeout = buffer_read_i16(buf);
        f->missile_attack_formation_id = buffer_read_i16(buf);
        f->prev.layout = buffer_read_i16(buf);
        f->cursed_by_mars = buffer_read_i16(buf);
        f->months_low_morale = buffer_read_u8(buf);
        f->empire_service = buffer_read_u8(buf);
        f->in_distant_battle = buffer_read_u8(buf);
        f->is_herd = buffer_read_u8(buf);
        f->enemy_type = buffer_read_u8(buf);
        f->direction = buffer_read_u8(buf);
        f->prev.x_home = buffer_read_u8(buf);
        f->prev.y_home = buffer_read_u8(buf);
        f->unknown_fired = buffer_read_u8(buf);
        f->orientation = buffer_read_u8(buf);
        f->months_from_home = buffer_read_u8(buf);
        f->months_very_low_morale = buffer_read_u8(buf);
        f->invasion_id = buffer_read_u8(buf);
        f->herd_wolf_spawn_delay = buffer_read_u8(buf);
        f->herd_direction = buffer_read_u8(buf);
        f->target_formation_id = buffer_read_i32(buf);
        buffer_skip(buf, 13);
        f->invasion_sequence = buffer_read_i16(buf);

        // Imperium: data appended to the original record, present depending on the record size
        int expected_buf_size = BUFFER_SIZE_FOR_16_FIGURES;
        int has_extra_slots = formation_buf_size >= BUFFER_SIZE_FOR_24_FIGURES;
        for (int fig = ORIGINAL_MAX_FORMATION_FIGURES; fig < MAX_FORMATION_FIGURES; fig++) {
            f->figures[fig] = has_extra_slots ? buffer_read_i16(buf) : 0;
        }
        if (has_extra_slots) {
            expected_buf_size = BUFFER_SIZE_FOR_24_FIGURES;
        }
        if (formation_buf_size >= BUFFER_SIZE_WITH_EQUIPMENT) {
            f->equipment = buffer_read_u8(buf);
            buffer_skip(buf, 1); // reserved
            f->equipment_wear = buffer_read_u16(buf);
            expected_buf_size = BUFFER_SIZE_WITH_EQUIPMENT;
        } else {
            f->equipment = LEGION_EQUIPMENT_MAX;
            f->equipment_wear = 0;
        }
        if (formation_buf_size >= BUFFER_SIZE_WITH_GENERAL) {
            f->general_name_id = buffer_read_u8(buf);
            f->general_trait = buffer_read_u8(buf);
            f->general_experience = buffer_read_u16(buf);
            expected_buf_size = BUFFER_SIZE_WITH_GENERAL;
        } else {
            f->general_name_id = 0;
            f->general_trait = 0;
            f->general_experience = 0;
        }
        if (formation_buf_size > expected_buf_size) {
            buffer_skip(buf, formation_buf_size - expected_buf_size);
        }

        if (f->in_use) {
            highest_id_in_use = i;
        }
    }

    // Reduce number of available formations to improve performance
    formations.size = highest_id_in_use + 1;

    // old saves did not write formations to a zeroed out buffer, so check for invalid target_formation_ids
    for (unsigned int i = 0; i < formations.size; i++) {
        formation *f = array_item(formations, i);
        if (f->target_formation_id >= formations.size) {
            f->target_formation_id = 0;
        }
    }

    // Imperium: legions from older saves get a general
    for (unsigned int i = 1; i < formations.size; i++) {
        formation *f = array_item(formations, i);
        if (f->in_use && f->is_legion && !f->general_name_id) {
            formation_legion_assign_general(f);
        }
    }
}
