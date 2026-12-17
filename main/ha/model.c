// SPDX-License-Identifier: Apache-2.0
#include "model.h"
#include "platform.h"

#include <ctype.h>
#include <math.h>
#include <string.h>

static model_t *s_model;
static plat_lock_t s_lock;

static const char *const k_domains[DOM_COUNT] = {
    "light", "switch", "fan", "input_boolean", "climate", "cover", "media_player",
    "lock", "vacuum", "sensor", "binary_sensor", "scene", "script", "weather",
};

void model_init(void)
{
    plat_lock_init(&s_lock);
    s_model = plat_calloc(1, sizeof(model_t));
    s_model->version = 1;
    s_model->layout_version = 1;
}

model_t *model_begin(void)
{
    plat_lock(&s_lock);
    return s_model;
}

void model_commit(bool changed, bool layout)
{
    if (changed || layout) {
        s_model->version++;
    }
    if (layout) {
        s_model->layout_version++;
    }
    plat_unlock(&s_lock);
}

bool model_copy_if_changed(model_t *dst, uint32_t *seen_version)
{
    bool changed = false;
    plat_lock(&s_lock);
    if (s_model->version != *seen_version) {
        memcpy(dst, s_model, sizeof(model_t));
        *seen_version = s_model->version;
        changed = true;
    }
    plat_unlock(&s_lock);
    return changed;
}

ent_domain_t model_domain_of(const char *entity_id)
{
    const char *dot = strchr(entity_id, '.');
    if (!dot) {
        return DOM_UNKNOWN;
    }
    const size_t n = (size_t)(dot - entity_id);
    for (int i = 0; i < DOM_COUNT; ++i) {
        if (strlen(k_domains[i]) == n && strncmp(entity_id, k_domains[i], n) == 0) {
            return (ent_domain_t)i;
        }
    }
    return DOM_UNKNOWN;
}

const char *model_domain_name(ent_domain_t d) { return d < DOM_COUNT ? k_domains[d] : ""; }

int model_find(const model_t *m, const char *entity_id)
{
    for (int i = 0; i < m->count; ++i) {
        if (strcmp(m->ent[i].id, entity_id) == 0) {
            return i;
        }
    }
    return -1;
}

int model_find_area(const model_t *m, const char *area_id)
{
    if (!area_id || !area_id[0]) {
        return -1;
    }
    for (int i = 0; i < m->area_count; ++i) {
        if (strcmp(m->area[i].id, area_id) == 0) {
            return i;
        }
    }
    return -1;
}

int model_add(model_t *m, const char *entity_id, int area)
{
    if (m->count >= MODEL_MAX_ENTITIES) {
        return -1;
    }
    entity_t *e = &m->ent[m->count];
    memset(e, 0, sizeof(*e));
    strlcpy(e->id, entity_id, sizeof(e->id));
    const char *dot = strchr(entity_id, '.');
    strlcpy(e->name, dot ? dot + 1 : entity_id, sizeof(e->name));
    e->area = (int8_t)area;
    e->domain = (uint8_t)model_domain_of(entity_id);
    e->shown = e->domain != DOM_WEATHER;
    e->available = true;
    strcpy(e->state, "unknown");
    e->brightness = -1;
    e->position = -1;
    e->volume = -1;
    e->current_temp = NAN;
    e->target_temp = NAN;
    e->temp_step = 0.5f;
    e->min_temp = 7;
    e->max_temp = 35;
    e->humidity = NAN;
    return m->count++;
}

void model_remove(model_t *m, int index)
{
    if (index < 0 || index >= m->count) {
        return;
    }
    memmove(&m->ent[index], &m->ent[index + 1], (size_t)(m->count - index - 1) * sizeof(entity_t));
    m->count--;
}

void model_clear(model_t *m)
{
    m->count = 0;
    m->area_count = 0;
    m->loaded = false;
}

static bool in_list(const char *s, const char *const *list)
{
    for (; *list; ++list) {
        if (strcmp(s, *list) == 0) {
            return true;
        }
    }
    return false;
}

void model_update_shown(entity_t *e)
{
    static const char *const sensor_classes[] = {
        "temperature", "humidity", "power", "energy", "illuminance", "carbon_dioxide",
        "pm25", "pm10", "volatile_organic_compounds", "aqi", "pressure", NULL};
    static const char *const sensor_units[] = {"\xc2\xb0" "C", "\xc2\xb0" "F", "W", "kW", "kWh", "lx", "ppm", NULL};
    static const char *const binary_classes[] = {
        "door", "window", "opening", "garage_door", "motion", "occupancy", "presence",
        "moisture", "smoke", "gas", "carbon_monoxide", "vibration", NULL};

    if (e->domain == DOM_SENSOR) {
        e->shown = e->device_class[0] ? in_list(e->device_class, sensor_classes)
                                      : in_list(e->unit, sensor_units);
    } else if (e->domain == DOM_BINARY_SENSOR) {
        e->shown = in_list(e->device_class, binary_classes);
    } else if (e->domain == DOM_WEATHER) {
        e->shown = false;  // shown in the header instead
    }
}

static bool prefix_ci(const char *s, const char *prefix)
{
    for (; *prefix; ++s, ++prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) {
            return false;
        }
    }
    return true;
}

void model_set_name(model_t *m, entity_t *e, const char *friendly)
{
    if (!friendly || !friendly[0]) {
        return;
    }
    const char *name = friendly;
    if (e->area >= 0 && e->area < m->area_count) {
        const char *area = m->area[e->area].name;
        const size_t n = strlen(area);
        if (n && prefix_ci(friendly, area)) {
            const char *rest = friendly + n;
            while (*rest == ' ' || *rest == '-' || *rest == '_' || *rest == ':') {
                rest++;
            }
            if (*rest) {
                name = rest;
            }
        }
    }
    strlcpy(e->name, name, sizeof(e->name));
    // Capitalise an ASCII first letter left lower-case by the prefix strip.
    if (name != friendly && e->name[0] >= 'a' && e->name[0] <= 'z') {
        e->name[0] = (char)(e->name[0] - 'a' + 'A');
    }
}

uint16_t model_hvac_bit(const char *mode)
{
    static const char *const modes[] = {"off", "heat", "cool", "heat_cool", "auto", "dry", "fan_only"};
    for (int i = 0; i < 7; ++i) {
        if (strcmp(mode, modes[i]) == 0) {
            return (uint16_t)(1u << i);
        }
    }
    return 0;
}

bool model_is_on(const entity_t *e)
{
    const char *s = e->state;
    switch (e->domain) {
    case DOM_COVER:
        return strcmp(s, "open") == 0 || strcmp(s, "opening") == 0;
    case DOM_CLIMATE:
        return strcmp(s, "off") != 0 && strcmp(s, "unavailable") != 0 && strcmp(s, "unknown") != 0;
    case DOM_MEDIA_PLAYER:
        return strcmp(s, "playing") == 0;
    case DOM_LOCK:
        return strcmp(s, "unlocked") == 0 || strcmp(s, "open") == 0;
    case DOM_VACUUM:
        return strcmp(s, "cleaning") == 0;
    default:
        return strcmp(s, "on") == 0;
    }
}
