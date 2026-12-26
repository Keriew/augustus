#ifndef GAME_CAMPAIGN_PROVINCES_H
#define GAME_CAMPAIGN_PROVINCES_H

/**
 * Imperium: linked cities across a campaign.
 *
 * When a campaign mission is won, the city is archived as a "province" with a small summary
 * (population, soldiers and monthly production per resource). In later missions of the same
 * campaign, earlier provinces periodically send tribute and a share of their production to the
 * city that is currently being played.
 *
 * Province data is stored in imperium_provinces.xml in the config folder, separate from save games.
 */

#include "game/resource.h"

#define PROVINCE_NAME_MAX 64

typedef struct {
    int scenario_id;
    char name[PROVINCE_NAME_MAX]; /**< UTF-8 */
    int population;
    int soldiers;
    int production[RESOURCE_MAX]; /**< Average production per month, in hundredths of a cart load */
} campaign_province;

/**
 * Archives the current city as a province of the active campaign.
 * Does nothing outside of a campaign or in tutorials. Replaces an earlier archive of the same scenario.
 */
void campaign_provinces_archive_current_city(void);

/**
 * Monthly update: every few months, the provinces founded before the current scenario
 * deliver tribute and goods to the current city.
 */
void campaign_provinces_update_monthly(void);

/**
 * Returns the number of provinces that deliver to the current scenario.
 */
int campaign_provinces_count_active(void);

/**
 * Returns the n-th province that delivers to the current scenario, or 0.
 */
const campaign_province *campaign_provinces_get_active(int index);

#endif // GAME_CAMPAIGN_PROVINCES_H
