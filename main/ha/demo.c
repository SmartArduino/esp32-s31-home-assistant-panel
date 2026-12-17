// SPDX-License-Identifier: Apache-2.0
#include "demo.h"
#include "model.h"
#include "status.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

typedef struct {
    const char *id;
    const char *en, *zh;
    const char *state;
    int area;            // index into k_areas, -1 none
    const char *cls;     // device_class
    const char *unit;
    float a, b;          // light: brightness %, climate: current / target, cover: position, sensor: -
} demo_ent_t;

static const char *const k_areas[][2] = {
    {"Living Room", "\xe5\xae\xa2\xe5\x8e\x85"},          // 客厅
    {"Kitchen", "\xe5\x8e\xa8\xe6\x88\xbf"},              // 厨房
    {"Bedroom", "\xe5\x8d\xa7\xe5\xae\xa4"},              // 卧室
    {"Office", "\xe4\xb9\xa6\xe6\x88\xbf"},               // 书房
    {"Entrance", "\xe7\x8e\x84\xe5\x85\xb3"},             // 玄关
};

static const demo_ent_t k_ents[] = {
    {"weather.home", "Home", "\xe5\xae\xb6", "partlycloudy", -1, NULL, "\xc2\xb0" "C", 12, 0},
    {"scene.movie_night", "Movie Night", "\xe8\xa7\x82\xe5\xbd\xb1\xe6\xa8\xa1\xe5\xbc\x8f", "", -1, NULL, NULL, 0, 0},  // 观影模式
    {"scene.good_night", "Good Night", "\xe6\x99\x9a\xe5\xae\x89", "", -1, NULL, NULL, 0, 0},                          // 晚安
    {"scene.welcome_home", "Welcome Home", "\xe5\x9b\x9e\xe5\xae\xb6", "", -1, NULL, NULL, 0, 0},                       // 回家
    {"script.morning", "Morning Routine", "\xe6\x97\xa9\xe5\xae\x89\xe6\xa8\xa1\xe5\xbc\x8f", "", -1, NULL, NULL, 0, 0}, // 早安模式

    {"light.living_ceiling", "Ceiling Light", "\xe5\x90\x8a\xe7\x81\xaf", "on", 0, NULL, NULL, 80, 0},                  // 吊灯
    {"light.living_floor_lamp", "Floor Lamp", "\xe8\x90\xbd\xe5\x9c\xb0\xe7\x81\xaf", "off", 0, NULL, NULL, 0, 0},      // 落地灯
    {"light.tv_backlight", "TV Backlight", "\xe7\x94\xb5\xe8\xa7\x86\xe8\x83\x8c\xe5\x85\x89", "on", 0, NULL, NULL, 35, 0}, // 电视背光
    {"climate.living_ac", "Air Conditioner", "\xe7\xa9\xba\xe8\xb0\x83", "heat", 0, NULL, "\xc2\xb0" "C", 21.5f, 23},     // 空调
    {"cover.living_curtains", "Curtains", "\xe7\xaa\x97\xe5\xb8\x98", "open", 0, "curtain", NULL, 100, 0},             // 窗帘
    {"media_player.living_tv", "TV", "\xe7\x94\xb5\xe8\xa7\x86", "playing", 0, "tv", NULL, 40, 0},                    // 电视
    {"sensor.living_temperature", "Temperature", "\xe6\xb8\xa9\xe5\xba\xa6", "21.6", 0, "temperature", "\xc2\xb0" "C", 0, 0}, // 温度
    {"sensor.living_humidity", "Humidity", "\xe6\xb9\xbf\xe5\xba\xa6", "45", 0, "humidity", "%", 0, 0},              // 湿度

    {"light.kitchen", "Kitchen Lights", "\xe5\x8e\xa8\xe6\x88\xbf\xe7\x81\xaf", "on", 1, NULL, NULL, 100, 0},         // 厨房灯
    {"switch.coffee_machine", "Coffee Machine", "\xe5\x92\x96\xe5\x95\xa1\xe6\x9c\xba", "off", 1, "outlet", NULL, 0, 0}, // 咖啡机
    {"sensor.fridge_power", "Fridge", "\xe5\x86\xb0\xe7\xae\xb1", "86", 1, "power", "W", 0, 0},                     // 冰箱
    {"binary_sensor.kitchen_window", "Window", "\xe7\xaa\x97\xe6\x88\xb7", "off", 1, "window", NULL, 0, 0},           // 窗户

    {"light.bedside", "Bedside Lamp", "\xe5\xba\x8a\xe5\xa4\xb4\xe7\x81\xaf", "off", 2, NULL, NULL, 0, 0},            // 床头灯
    {"fan.bedroom", "Ceiling Fan", "\xe5\x90\x8a\xe6\x89\x87", "off", 2, NULL, NULL, 0, 0},                          // 吊扇
    {"cover.bedroom_blinds", "Blinds", "\xe7\x99\xbe\xe5\x8f\xb6\xe7\xaa\x97", "closed", 2, "blind", NULL, 0, 0},     // 百叶窗
    {"sensor.bedroom_temperature", "Temperature", "\xe6\xb8\xa9\xe5\xba\xa6", "20.1", 2, "temperature", "\xc2\xb0" "C", 0, 0},

    {"light.desk_lamp", "Desk Lamp", "\xe5\x8f\xb0\xe7\x81\xaf", "on", 3, NULL, NULL, 60, 0},                         // 台灯
    {"switch.monitor", "Monitor", "\xe6\x98\xbe\xe7\xa4\xba\xe5\x99\xa8", "on", 3, NULL, NULL, 0, 0},                 // 显示器
    {"sensor.office_co2", "CO2", "\xe4\xba\x8c\xe6\xb0\xa7\xe5\x8c\x96\xe7\xa2\xb3", "640", 3, "carbon_dioxide", "ppm", 0, 0}, // 二氧化碳
    {"vacuum.robot", "Robot Vacuum", "\xe6\x89\xab\xe5\x9c\xb0\xe6\x9c\xba\xe5\x99\xa8\xe4\xba\xba", "docked", 3, NULL, NULL, 0, 0}, // 扫地机器人

    {"lock.front_door", "Front Door", "\xe5\xa4\xa7\xe9\x97\xa8", "locked", 4, NULL, NULL, 0, 0},                     // 大门
    {"light.porch", "Porch Light", "\xe9\x97\xa8\xe5\x8e\x85\xe7\x81\xaf", "off", 4, NULL, NULL, 0, 0},              // 门厅灯
    {"binary_sensor.entrance_motion", "Motion", "\xe4\xba\xba\xe4\xbd\x93\xe6\x84\x9f\xe5\xba\x94", "off", 4, "motion", NULL, 0, 0}, // 人体感应
};

void demo_load(bool chinese)
{
    model_t *m = model_begin();
    model_clear(m);
    for (size_t i = 0; i < sizeof(k_areas) / sizeof(k_areas[0]); ++i) {
        area_t *a = &m->area[m->area_count++];
        snprintf(a->id, sizeof(a->id), "area_%u", (unsigned)i);
        strlcpy(a->name, k_areas[i][chinese ? 1 : 0], sizeof(a->name));
    }
    for (size_t i = 0; i < sizeof(k_ents) / sizeof(k_ents[0]); ++i) {
        const demo_ent_t *d = &k_ents[i];
        const int idx = model_add(m, d->id, d->area);
        entity_t *e = &m->ent[idx];
        strlcpy(e->name, chinese ? d->zh : d->en, sizeof(e->name));
        strlcpy(e->state, d->state[0] ? d->state : "2025-01-01T00:00:00", sizeof(e->state));
        e->seen = true;
        if (d->cls) {
            strlcpy(e->device_class, d->cls, sizeof(e->device_class));
        }
        if (d->unit) {
            strlcpy(e->unit, d->unit, sizeof(e->unit));
        }
        switch (e->domain) {
        case DOM_LIGHT:
            e->brightness = d->a > 0 ? (int16_t)lroundf(d->a * 2.55f) : -1;
            break;
        case DOM_CLIMATE:
            e->current_temp = d->a;
            e->target_temp = d->b;
            e->hvac_modes = HVAC_OFF | HVAC_HEAT | HVAC_COOL | HVAC_AUTO | HVAC_DRY | HVAC_FAN_ONLY;
            strcpy(e->hvac_action, "heating");
            e->humidity = 45;
            break;
        case DOM_COVER:
            e->position = (int16_t)d->a;
            e->features = 1 | 2 | 4 | 8;  // open, close, set position, stop
            break;
        case DOM_MEDIA_PLAYER:
            e->volume = (int16_t)d->a;
            strlcpy(e->media_title, chinese ? "\xe5\x91\xa8\xe6\x9c\xab\xe6\x94\xbe\xe6\x9d\xbe\xe6\xad\x8c\xe5\x8d\x95" : "Weekend Chill Mix",
                    sizeof(e->media_title));  // 周末放松歌单
            break;
        case DOM_WEATHER:
            e->current_temp = d->a;
            e->humidity = 62;
            break;
        default:
            break;
        }
        model_update_shown(e);
    }
    m->loaded = true;
    model_commit(true, true);

    app_status_t *st = status_begin();
    st->ha = HA_READY;
    st->ever_ready = true;
    strlcpy(st->ha_version, "demo", sizeof(st->ha_version));
    status_commit();
}

static void set_state(entity_t *e, const char *s) { strlcpy(e->state, s, sizeof(e->state)); }

void demo_call(const char *domain, const char *service, const char *entity_id, const char *data_json)
{
    cJSON *data = data_json ? cJSON_Parse(data_json) : NULL;
    model_t *m = model_begin();
    const int idx = entity_id ? model_find(m, entity_id) : -1;
    entity_t *e = idx >= 0 ? &m->ent[idx] : NULL;
    const bool on = e && model_is_on(e);

    if (e && strcmp(service, "toggle") == 0) {
        if (e->domain == DOM_COVER) {
            set_state(e, on ? "closed" : "open");
            e->position = on ? 0 : 100;
        } else {
            set_state(e, on ? "off" : "on");
            if (e->domain == DOM_LIGHT) {
                e->brightness = on ? -1 : 204;
            }
        }
    } else if (e && strcmp(service, "turn_on") == 0) {
        set_state(e, "on");
        const cJSON *pct = cJSON_GetObjectItem(data, "brightness_pct");
        if (e->domain == DOM_LIGHT) {
            e->brightness = (int16_t)(cJSON_IsNumber(pct) ? lround(pct->valuedouble * 2.55) : 204);
        }
    } else if (e && strcmp(service, "turn_off") == 0) {
        set_state(e, "off");
        e->brightness = -1;
    } else if (e && strcmp(service, "set_temperature") == 0) {
        const cJSON *t = cJSON_GetObjectItem(data, "temperature");
        if (cJSON_IsNumber(t)) {
            e->target_temp = (float)t->valuedouble;
        }
    } else if (e && strcmp(service, "set_hvac_mode") == 0) {
        const cJSON *mode = cJSON_GetObjectItem(data, "hvac_mode");
        if (cJSON_IsString(mode)) {
            set_state(e, mode->valuestring);
            strcpy(e->hvac_action, strcmp(mode->valuestring, "heat") == 0   ? "heating"
                                   : strcmp(mode->valuestring, "cool") == 0 ? "cooling"
                                   : strcmp(mode->valuestring, "off") == 0  ? "off"
                                                                            : "idle");
        }
    } else if (e && (strcmp(service, "open_cover") == 0 || strcmp(service, "close_cover") == 0)) {
        const bool open = strcmp(service, "open_cover") == 0;
        set_state(e, open ? "open" : "closed");
        e->position = open ? 100 : 0;
    } else if (e && strcmp(service, "set_cover_position") == 0) {
        const cJSON *p = cJSON_GetObjectItem(data, "position");
        if (cJSON_IsNumber(p)) {
            e->position = (int16_t)p->valueint;
            set_state(e, e->position > 0 ? "open" : "closed");
        }
    } else if (e && strcmp(service, "media_play_pause") == 0) {
        set_state(e, strcmp(e->state, "playing") == 0 ? "paused" : "playing");
    } else if (e && strcmp(service, "volume_set") == 0) {
        const cJSON *v = cJSON_GetObjectItem(data, "volume_level");
        if (cJSON_IsNumber(v)) {
            e->volume = (int16_t)lround(v->valuedouble * 100);
        }
    } else if (e && (strcmp(service, "lock") == 0 || strcmp(service, "unlock") == 0)) {
        set_state(e, strcmp(service, "lock") == 0 ? "locked" : "unlocked");
    } else if (e && strcmp(service, "start") == 0) {
        set_state(e, "cleaning");
    } else if (e && strcmp(service, "return_to_base") == 0) {
        set_state(e, "returning");
    } else if (e && strcmp(service, "pause") == 0) {
        set_state(e, "paused");
    } else if (e && (strcmp(domain, "scene") == 0 || strcmp(domain, "script") == 0)) {
        // Scenes have no visible state; Home Assistant stores the activation time.
    }
    model_commit(e != NULL, false);
    cJSON_Delete(data);
}
