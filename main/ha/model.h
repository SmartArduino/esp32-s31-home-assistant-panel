// SPDX-License-Identifier: Apache-2.0
// The panel's copy of the home: areas and the entities worth showing.
// Written by the Home Assistant task (or the demo), read by the UI task.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MODEL_MAX_ENTITIES 200
#define MODEL_MAX_AREAS    24

typedef enum {
    DOM_LIGHT = 0,
    DOM_SWITCH,
    DOM_FAN,
    DOM_INPUT_BOOLEAN,
    DOM_CLIMATE,
    DOM_COVER,
    DOM_MEDIA_PLAYER,
    DOM_LOCK,
    DOM_VACUUM,
    DOM_SENSOR,
    DOM_BINARY_SENSOR,
    DOM_SCENE,
    DOM_SCRIPT,
    DOM_WEATHER,
    DOM_COUNT,
    DOM_UNKNOWN = DOM_COUNT,
} ent_domain_t;

enum {
    HVAC_OFF = 1 << 0,
    HVAC_HEAT = 1 << 1,
    HVAC_COOL = 1 << 2,
    HVAC_HEAT_COOL = 1 << 3,
    HVAC_AUTO = 1 << 4,
    HVAC_DRY = 1 << 5,
    HVAC_FAN_ONLY = 1 << 6,
};

typedef struct {
    char id[64];
    char name[48];
    int8_t area;            // index into model_t.area, -1 = no area
    uint8_t domain;         // ent_domain_t
    bool shown;             // false: in the model but not worth a tile
    bool available;
    bool seen;              // got a state from Home Assistant

    char state[32];
    char unit[12];
    char device_class[24];
    uint32_t features;      // supported_features

    int16_t brightness;     // light 0..255, -1 unknown
    int16_t position;       // cover 0..100, -1 unknown
    int16_t volume;         // media 0..100, -1 unknown
    float current_temp;     // climate / weather (NAN unknown)
    float target_temp;
    float temp_step;
    float min_temp, max_temp;
    float humidity;
    uint16_t hvac_modes;    // HVAC_* bits
    char hvac_action[16];
    char media_title[64];
} entity_t;

typedef struct {
    char id[40];
    char name[40];
} area_t;

typedef struct {
    entity_t ent[MODEL_MAX_ENTITIES];
    int count;
    area_t area[MODEL_MAX_AREAS];
    int area_count;
    bool loaded;            // first full state received
    uint32_t layout_version; // entities or areas added / removed
    uint32_t version;        // any change
} model_t;

void model_init(void);
model_t *model_begin(void);                        // locks
void model_commit(bool changed, bool layout);      // unlocks, bumps versions
bool model_copy_if_changed(model_t *dst, uint32_t *seen_version);

ent_domain_t model_domain_of(const char *entity_id);
const char *model_domain_name(ent_domain_t d);
int model_find(const model_t *m, const char *entity_id);
int model_find_area(const model_t *m, const char *area_id);
/** Append an entity with defaults; returns its index or -1 when full. */
int model_add(model_t *m, const char *entity_id, int area);
void model_remove(model_t *m, int index);
void model_clear(model_t *m);

/** Decide whether a sensor / binary_sensor is worth a tile (by device class / unit). */
void model_update_shown(entity_t *e);
/** Use friendly_name, minus a leading area name ("Kitchen Light" in Kitchen -> "Light"). */
void model_set_name(model_t *m, entity_t *e, const char *friendly);
/** HVAC mode string -> HVAC_* bit, 0 if unknown. */
uint16_t model_hvac_bit(const char *mode);
bool model_is_on(const entity_t *e);
