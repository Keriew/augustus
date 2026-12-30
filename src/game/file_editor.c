#include "file_editor.h"

#include "assets/assets.h"
#include "building/building.h"
#include "building/construction.h"
#include "building/image.h"
#include "building/menu.h"
#include "building/storage.h"
#include "city/data.h"
#include "city/message.h"
#include "city/victory.h"
#include "city/view.h"
#include "core/image.h"
#include "core/image_group.h"
#include "core/image_group_editor.h"
#include "empire/editor.h"
#include "empire/empire.h"
#include "empire/object.h"
#include "figure/enemy_army.h"
#include "figure/figure.h"
#include "figure/formation.h"
#include "figure/name.h"
#include "figure/route.h"
#include "figure/trader.h"
#include "figuretype/editor.h"
#include "figuretype/water.h"
#include "game/animation.h"
#include "game/file_io.h"
#include "game/state.h"
#include "game/time.h"
#include "map/aqueduct.h"
#include "map/bridge.h"
#include "map/building.h"
#include "map/desirability.h"
#include "map/elevation.h"
#include "map/figure.h"
#include "map/image.h"
#include "map/image_context.h"
#include "map/natives.h"
#include "map/property.h"
#include "map/random.h"
#include "map/road_network.h"
#include "map/routing_terrain.h"
#include "map/soldier_strength.h"
#include "map/sprite.h"
#include "map/terrain.h"
#include "map/tiles.h"
#include "scenario/custom_messages.h"
#include "scenario/distant_battle.h"
#include "scenario/editor.h"
#include "scenario/empire.h"
#include "scenario/event/controller.h"
#include "scenario/event/copy.h"
#include "scenario/invasion.h"
#include "scenario/map.h"
#include "scenario/property.h"
#include "sound/city.h"
#include "sound/music.h"
#include "widget/map_editor.h"

void game_file_editor_clear_data(void)
{
    city_victory_reset();
    building_construction_clear_type();
    city_data_init();
    city_data_init_scenario();
    city_message_init_scenario();
    game_state_init();
    game_animation_init();
    sound_city_init();
    building_menu_enable_all();
    building_clear_all();
    building_storage_clear_all();
    figure_init_scenario();
    enemy_armies_clear();
    figure_name_init();
    formations_clear();
    figure_route_clear_all();
    traders_clear();
    game_time_init(2098);
    scenario_invasion_clear();
    scenario_events_clear();
    custom_messages_clear_all();
    scenario_editor_set_custom_message_introduction(0);
    scenario_editor_set_custom_victory_message(0);
}

static void clear_map_data(void)
{
    map_image_clear();
    map_marsh_image_clear();
    map_beach_image_clear();
    map_building_clear();
    building_clear_all();
    map_terrain_clear();
    map_aqueduct_clear();
    map_figure_clear();
    map_property_clear();
    map_sprite_clear();
    map_random_clear();
    map_desirability_clear();
    map_elevation_clear();
    map_soldier_strength_clear();
    map_road_network_clear();

    map_image_context_init();
    map_terrain_init_outside_map();
    map_random_init();
    map_property_init_alternate_terrain();
}

static void create_blank_map(int size)
{
    scenario_editor_create(size);
    scenario_map_init();
    clear_map_data();
    empire_reset_map();
    map_image_init_edges();
    city_view_set_scale(100);
    city_view_set_camera(76, 152);
    city_view_reset_orientation();
}

static void prepare_map_for_editing(int is_resize)
{
    if (!is_resize) {
        image_load_climate(scenario_property_climate(), 1, 0, 0);

        int empire_id = scenario_empire_id();
        empire_load(1, empire_id);
        empire_object_init_cities(empire_id);
        empire_editor_init(0);

        figure_init_scenario();
        figure_create_editor_flags();
        figure_create_flotsam();
    }

    map_tiles_update_all_elevation_editor();
    map_tiles_update_all_water();
    map_tiles_update_all_marshland();
    map_tiles_update_all_beach();
    map_tiles_update_all_earthquake();
    map_tiles_update_all_rocks();
    map_tiles_update_all_hills();
    map_tiles_update_all_empty_land();
    map_tiles_update_all_meadow();
    map_tiles_update_all_rubble();
    map_tiles_update_all_roads();
    map_tiles_update_all_highways();
    map_tiles_update_all_plazas();
    map_tiles_update_all_walls();
    map_tiles_update_all_aqueducts(0);
    widget_map_editor_custom_earthquake_request_refresh();
    // Reconstruct bridges first: map_natives_init_editor wipes terrain on
    // tiles with TERRAIN_BUILDING whose image isn't a native — bridges'
    // image_grid still shows water, so they'd be wiped. Reconstructing first
    // sets map_building_at so natives skips those tiles.
    if (!is_resize) {
        map_bridge_recalculate_buildings_from_sprites();
        map_natives_init_editor();
        map_routing_update_all();

        scenario_editor_set_as_saved();
        scenario_event_copy_set_from_another_file(1, 1);
    } else {
        scenario_editor_set_as_unsaved();
    }

    city_view_init();
    game_state_unpause();
}

void game_file_editor_create_scenario(int size)
{
    create_blank_map(size);
    prepare_map_for_editing(0);
    scenario_editor_set_custom_message_introduction(0);
    scenario_editor_set_custom_victory_message(0);
}

void game_file_editor_resize_scenario(int new_size)
{
    int old_grid_offsets[5] = {0, 0, 0, 0, 0};

    scenario_editor_resize_cache_points(old_grid_offsets);

    scenario_editor_init_size(new_size);
    scenario_map_init();

    scenario_editor_resize_fix_points(old_grid_offsets);

    map_terrain_clear_outside_map();

    map_image_context_init();
    map_terrain_init_outside_map();
    map_property_init_alternate_terrain();

    map_image_init_edges();

    prepare_map_for_editing(1);
}

int game_file_editor_load_scenario(const char *scenario_file)
{
    clear_map_data();
    building_clear_all();
    if (!game_file_io_read_scenario(scenario_file)) {
        return 0;
    }
    scenario_map_init();

    prepare_map_for_editing(0);
    return 1;
}

int game_file_editor_write_scenario(const char *scenario_file)
{
    int image_alt_hut;
    switch (scenario_property_climate()) {
        case CLIMATE_NORTHERN:
            image_alt_hut = assets_get_image_id("Terrain_Maps", "Native_Hut_Northern_01");
            break;
        case CLIMATE_DESERT:
            image_alt_hut = assets_get_image_id("Terrain_Maps", "Native_Hut_Southern_01");
            break;
        default:
            image_alt_hut = assets_get_image_id("Terrain_Maps", "Native_Hut_Central_01");
    }
    int image_native_decoration = building_image_get_for_type(BUILDING_NATIVE_DECORATION);
    int image_native_monument = building_image_get_for_type(BUILDING_NATIVE_MONUMENT);
    int image_native_watchtower = building_image_get_for_type(BUILDING_NATIVE_WATCHTOWER);
    int image_native_well = building_image_get_for_type(BUILDING_NATIVE_WELL);
    int image_native_large_hut_alt = building_image_get_for_type(BUILDING_NATIVE_LARGE_HUT_ALT);
    int image_native_large_hut_alt_2 = building_image_get_for_type(BUILDING_NATIVE_LARGE_HUT_ALT_2);
    int image_native_hut_alt_2 = building_image_get_native_hut_alt_2_base(scenario_property_climate());
    int image_native_palisade;
    switch (scenario_property_climate()) {
        case CLIMATE_NORTHERN:
            image_native_palisade = assets_get_image_id("Military", "Pal Wall N 01");
            break;
        case CLIMATE_DESERT:
            image_native_palisade = assets_get_image_id("Military", "Pal Wall S 01");
            break;
        default:
            image_native_palisade = assets_get_image_id("Military", "Pal Wall C 01");
    }

    scenario_editor_set_native_images(
        image_alt_hut,
        image_native_decoration,
        image_native_monument,
        image_native_watchtower,
        image_group(GROUP_EDITOR_BUILDING_NATIVE),
        image_group(GROUP_EDITOR_BUILDING_NATIVE) + 2,
        image_group(GROUP_EDITOR_BUILDING_CROPS),
        image_native_well,
        image_native_large_hut_alt,
        image_native_hut_alt_2,
        image_native_large_hut_alt_2,
        image_native_palisade
    );
    scenario_distant_battle_set_roman_travel_months();
    scenario_distant_battle_set_enemy_travel_months();

    // Native crop variants: the editor displays the proper variant via the aux
    // atlas (c3.555 group 100). For save/in-game compat the on-disk image_id
    // must be in the editor crops group + variant*5 form (decoded by
    // map_natives_init). Encode for the duration of the write, then restore the
    // aux-based image so the editor keeps displaying the right variant.
    int editor_crops_base = image_group(GROUP_EDITOR_BUILDING_CROPS);
    int aux_crops_base = image_aux_is_loaded() ? image_group_aux(GROUP_BUILDING_FARM_CROPS) : 0;
    for (building *b = building_first_of_type(BUILDING_NATIVE_CROPS); b; b = b->next_of_type) {
        if (b->state != BUILDING_STATE_IN_USE && b->state != BUILDING_STATE_CREATED) {
            continue;
        }
        int variant = b->subtype.orientation;
        if (variant < 0 || variant > 5) {
            variant = 0;
        }
        map_image_set(b->grid_offset, editor_crops_base + variant * 5);
    }

    int result = game_file_io_write_scenario(scenario_file);

    for (building *b = building_first_of_type(BUILDING_NATIVE_CROPS); b; b = b->next_of_type) {
        if (b->state != BUILDING_STATE_IN_USE && b->state != BUILDING_STATE_CREATED) {
            continue;
        }
        if (aux_crops_base) {
            map_image_set(b->grid_offset,
                aux_crops_base + building_image_get_native_crop_offset(b->subtype.orientation));
        } else {
            map_image_set(b->grid_offset, editor_crops_base);
        }
    }

    if (result) {
        scenario_editor_set_as_saved();
        return 1;
    }
    return 0;
}
