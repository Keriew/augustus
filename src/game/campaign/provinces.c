#include "provinces.h"

#include "building/building.h"
#include "building/granary.h"
#include "building/warehouse.h"
#include "city/finance.h"
#include "city/message.h"
#include "city/population.h"
#include "core/buffer.h"
#include "core/dir.h"
#include "core/encoding.h"
#include "core/file.h"
#include "core/log.h"
#include "core/xml_exporter.h"
#include "core/xml_parser.h"
#include "figure/formation.h"
#include "game/campaign.h"
#include "game/time.h"
#include "scenario/property.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define XML_FILE_NAME "imperium_provinces.xml"
#define XML_PARSER_ELEMENTS 3
#define MAX_PROVINCES 64
#define CAMPAIGN_NAME_MAX 256

#define DELIVERY_INTERVAL_MONTHS 3
#define TRIBUTE_POPULATION_DIVISOR 40
#define DELIVERY_PRODUCTION_SHARE_PERCENT 25

typedef struct {
    char campaign[CAMPAIGN_NAME_MAX];
    campaign_province province;
} province_record;

static struct {
    province_record records[MAX_PROVINCES];
    int num_records;
    int is_loaded;
    province_record *parsing;
    // hundredths of a load per resource that were not delivered yet (not saved)
    int pending_goods[RESOURCE_MAX];
} data;

static int xml_start_province(void);
static int xml_start_produces(void);

static const xml_parser_element xml_elements[XML_PARSER_ELEMENTS] = {
    { "provinces" },
    { "province", xml_start_province, 0, "provinces" },
    { "produces", xml_start_produces, 0, "province" }
};

static resource_type resource_from_xml_name(const char *name)
{
    for (resource_type r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
        const char *xml_name = resource_get_data(r)->xml_attr_name;
        if (xml_name && strcmp(xml_name, name) == 0) {
            return r;
        }
    }
    return RESOURCE_NONE;
}

static int xml_start_province(void)
{
    data.parsing = 0;
    if (data.num_records >= MAX_PROVINCES ||
        !xml_parser_has_attribute("campaign") || !xml_parser_has_attribute("scenario")) {
        return 1;
    }
    province_record *record = &data.records[data.num_records++];
    memset(record, 0, sizeof(province_record));
    snprintf(record->campaign, CAMPAIGN_NAME_MAX, "%s", xml_parser_get_attribute_string("campaign"));
    record->province.scenario_id = xml_parser_get_attribute_int("scenario");
    if (xml_parser_has_attribute("name")) {
        snprintf(record->province.name, PROVINCE_NAME_MAX, "%s", xml_parser_get_attribute_string("name"));
    }
    record->province.population = xml_parser_get_attribute_int("population");
    record->province.soldiers = xml_parser_get_attribute_int("soldiers");
    data.parsing = record;
    return 1;
}

static int xml_start_produces(void)
{
    if (!data.parsing || !xml_parser_has_attribute("resource")) {
        return 1;
    }
    resource_type r = resource_from_xml_name(xml_parser_get_attribute_string("resource"));
    if (r != RESOURCE_NONE) {
        data.parsing->province.production[r] = xml_parser_get_attribute_int("per_month");
    }
    return 1;
}

static char *file_to_buffer(const char *filename, size_t *output_length)
{
    FILE *file = file_open(filename, "rb");
    if (!file) {
        return 0;
    }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    if (size <= 0) {
        file_close(file);
        return 0;
    }
    char *buf = malloc(size);
    if (!buf) {
        file_close(file);
        return 0;
    }
    *output_length = fread(buf, 1, size, file);
    file_close(file);
    return buf;
}

static void load_provinces(void)
{
    if (data.is_loaded) {
        return;
    }
    data.is_loaded = 1;
    data.num_records = 0;

    const char *xml_file = dir_get_file_at_location(XML_FILE_NAME, PATH_LOCATION_CONFIG);
    if (!xml_file) {
        return;
    }
    size_t length = 0;
    char *xml_data = file_to_buffer(xml_file, &length);
    if (!xml_data) {
        log_error("Unable to read the provinces file", XML_FILE_NAME, 0);
        return;
    }
    if (!xml_parser_init(xml_elements, XML_PARSER_ELEMENTS, 0)) {
        free(xml_data);
        log_error("Unable to create the provinces xml parser", 0, 0);
        return;
    }
    xml_parser_parse(xml_data, (unsigned int) length, 1);
    xml_parser_free();
    free(xml_data);
    data.parsing = 0;
}

static void save_provinces(void)
{
    int buf_size = 1024 + data.num_records * (512 + RESOURCE_MAX * 64);
    uint8_t *buf_data = malloc(buf_size);
    if (!buf_data) {
        log_error("Unable to save provinces. Out of memory", 0, 0);
        return;
    }
    buffer buf;
    buffer_init(&buf, buf_data, buf_size);
    xml_exporter_init(&buf, "imperium_provinces");
    xml_exporter_new_element("provinces");
    for (int i = 0; i < data.num_records; i++) {
        const province_record *record = &data.records[i];
        xml_exporter_new_element("province");
        xml_exporter_add_attribute_text("campaign", record->campaign);
        xml_exporter_add_attribute_int("scenario", record->province.scenario_id);
        xml_exporter_add_attribute_text("name", record->province.name);
        xml_exporter_add_attribute_int("population", record->province.population);
        xml_exporter_add_attribute_int("soldiers", record->province.soldiers);
        for (resource_type r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
            const char *xml_name = resource_get_data(r)->xml_attr_name;
            if (record->province.production[r] > 0 && xml_name) {
                xml_exporter_new_element("produces");
                xml_exporter_add_attribute_text("resource", xml_name);
                xml_exporter_add_attribute_int("per_month", record->province.production[r]);
                xml_exporter_close_element();
            }
        }
        xml_exporter_close_element();
    }
    xml_exporter_close_element();

    const char *xml_file = dir_append_location(XML_FILE_NAME, PATH_LOCATION_CONFIG);
    FILE *dest = file_open(xml_file, "wb");
    if (!dest) {
        log_error("Unable to create the provinces file", XML_FILE_NAME, 0);
        free(buf_data);
        return;
    }
    fwrite(buf.data, 1, buf.index, dest);
    file_close(dest);
    free(buf_data);
}

static int is_campaign_running(void)
{
    return game_campaign_is_active() && game_campaign_get_name() &&
        !scenario_is_tutorial_1() && !scenario_is_tutorial_2() && !scenario_is_tutorial_3();
}

static province_record *find_record(const char *campaign, int scenario_id)
{
    for (int i = 0; i < data.num_records; i++) {
        if (data.records[i].province.scenario_id == scenario_id &&
            strcmp(data.records[i].campaign, campaign) == 0) {
            return &data.records[i];
        }
    }
    return 0;
}

static int monthly_production(resource_type r)
{
    int total = 0;
    building_type type = resource_get_data(r)->industry;
    if (type == BUILDING_NONE) {
        return 0;
    }
    for (building *b = building_first_of_type(type); b; b = b->next_of_type) {
        if (b->state == BUILDING_STATE_IN_USE) {
            total += b->data.industry.average_production_per_month;
        }
    }
    return total;
}

void campaign_provinces_archive_current_city(void)
{
    if (!is_campaign_running()) {
        return;
    }
    load_provinces();
    const char *campaign = game_campaign_get_name();
    int scenario_id = scenario_campaign_mission();

    province_record *record = find_record(campaign, scenario_id);
    if (!record) {
        if (data.num_records >= MAX_PROVINCES) {
            log_error("Too many provinces, the city is not archived", 0, 0);
            return;
        }
        record = &data.records[data.num_records++];
    }
    memset(record, 0, sizeof(province_record));
    snprintf(record->campaign, CAMPAIGN_NAME_MAX, "%s", campaign);
    record->province.scenario_id = scenario_id;
    encoding_to_utf8(scenario_name(), record->province.name, PROVINCE_NAME_MAX, 0);
    record->province.population = city_population();
    record->province.soldiers = formation_legion_count_alive_soldiers_by_type(FIGURE_FORT_STANDARD);
    for (resource_type r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
        record->province.production[r] = monthly_production(r);
    }
    save_provinces();
    log_info("Archived city as province", record->province.name, scenario_id);
}

static int is_active_record(const province_record *record, const char *campaign, int current_scenario)
{
    return record->province.scenario_id < current_scenario && strcmp(record->campaign, campaign) == 0;
}

int campaign_provinces_count_active(void)
{
    if (!is_campaign_running()) {
        return 0;
    }
    load_provinces();
    const char *campaign = game_campaign_get_name();
    int current_scenario = scenario_campaign_mission();
    int count = 0;
    for (int i = 0; i < data.num_records; i++) {
        if (is_active_record(&data.records[i], campaign, current_scenario)) {
            count++;
        }
    }
    return count;
}

const campaign_province *campaign_provinces_get_active(int index)
{
    if (!is_campaign_running()) {
        return 0;
    }
    load_provinces();
    const char *campaign = game_campaign_get_name();
    int current_scenario = scenario_campaign_mission();
    for (int i = 0; i < data.num_records; i++) {
        if (is_active_record(&data.records[i], campaign, current_scenario)) {
            if (index == 0) {
                return &data.records[i].province;
            }
            index--;
        }
    }
    return 0;
}

static int deliver_goods(resource_type r, int loads)
{
    int remaining = loads;
    if (resource_is_food(r)) {
        remaining = building_granaries_add_resource(r, remaining, 1);
    }
    remaining = building_warehouses_add_resource(r, remaining, 1);
    return loads - remaining;
}

void campaign_provinces_update_monthly(void)
{
    if (game_time_month() % DELIVERY_INTERVAL_MONTHS != 0) {
        return;
    }
    int num_provinces = campaign_provinces_count_active();
    if (!num_provinces) {
        return;
    }
    int tribute = 0;
    int production[RESOURCE_MAX] = { 0 };
    for (int i = 0; i < num_provinces; i++) {
        const campaign_province *province = campaign_provinces_get_active(i);
        tribute += province->population / TRIBUTE_POPULATION_DIVISOR;
        for (resource_type r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
            production[r] += province->production[r];
        }
    }

    int delivered_anything = 0;
    if (tribute > 0) {
        city_finance_treasury_add_miscellaneous(tribute);
        delivered_anything = 1;
    }
    for (resource_type r = RESOURCE_MIN; r < RESOURCE_MAX; r++) {
        data.pending_goods[r] +=
            production[r] * DELIVERY_INTERVAL_MONTHS * DELIVERY_PRODUCTION_SHARE_PERCENT / 100;
        int loads = data.pending_goods[r] / 100;
        if (loads <= 0) {
            continue;
        }
        data.pending_goods[r] -= loads * 100;
        if (deliver_goods(r, loads) > 0) {
            delivered_anything = 1;
        }
    }
    if (delivered_anything) {
        city_message_post(0, MESSAGE_IMPERIUM_PROVINCE_DELIVERY, tribute, 0);
    }
}
