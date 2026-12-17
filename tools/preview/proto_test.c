// SPDX-License-Identifier: Apache-2.0
// Feeds recorded-style Home Assistant WebSocket messages to main/ha/ha_proto.c
// and checks what it sends back and what ends up in the entity model.
//
//   proto_test          (exit code 0 = all checks passed)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "ha_proto.h"
#include "model.h"
#include "status.h"

static int64_t s_now;
int64_t plat_now_ms(void) { return s_now; }
time_t plat_time(void) { return 0; }

static char s_sent[16][4096];
static int s_sent_count;
static int s_failures;

static void on_send(const char *json, size_t len, void *ctx)
{
    (void)ctx;
    if (s_sent_count < 16) {
        snprintf(s_sent[s_sent_count], sizeof(s_sent[0]), "%.*s", (int)len, json);
    }
    s_sent_count++;
}

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);      \
            s_failures++;                                               \
        }                                                               \
    } while (0)

static void feed(const char *json)
{
    s_sent_count = 0;
    ha_proto_on_message(json, strlen(json));
}

static cJSON *sent(int i)
{
    return i < s_sent_count ? cJSON_Parse(s_sent[i]) : NULL;
}

static const char *str(cJSON *o, const char *k)
{
    cJSON *v = cJSON_GetObjectItem(o, k);
    return cJSON_IsString(v) ? v->valuestring : "";
}

static const entity_t *ent(model_t *m, const char *id)
{
    const int i = model_find(m, id);
    return i >= 0 ? &m->ent[i] : NULL;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    status_init();
    model_init();
    ha_proto_start(on_send, NULL, "TEST-TOKEN");

    // 1. auth
    printf("step 1\n");
    feed("{\"type\":\"auth_required\",\"ha_version\":\"2026.12.1\"}");
    cJSON *o = sent(0);
    CHECK(s_sent_count == 1);
    CHECK(strcmp(str(o, "type"), "auth") == 0);
    CHECK(strcmp(str(o, "access_token"), "TEST-TOKEN") == 0);
    cJSON_Delete(o);

    // 2. auth_ok -> three registry requests
    printf("step 2\n");
    feed("{\"type\":\"auth_ok\",\"ha_version\":\"2026.12.1\"}");
    CHECK(s_sent_count == 3);
    int id_area = 0, id_dev = 0, id_ent = 0;
    for (int i = 0; i < 3; ++i) {
        o = sent(i);
        const char *t = str(o, "type");
        const int id = cJSON_GetObjectItem(o, "id")->valueint;
        if (strcmp(t, "config/area_registry/list") == 0) id_area = id;
        if (strcmp(t, "config/device_registry/list") == 0) id_dev = id;
        if (strcmp(t, "config/entity_registry/list_for_display") == 0) id_ent = id;
        cJSON_Delete(o);
    }
    CHECK(id_area && id_dev && id_ent);
    app_status_t st;
    uint32_t seen = 0;
    status_copy_if_changed(&st, &seen);
    CHECK(st.ha == HA_LOADING);
    CHECK(strcmp(st.ha_version, "2026.12.1") == 0);

    // 3. registries (answered out of order on purpose)
    printf("step 3\n");
    char buf[4096];
    snprintf(buf, sizeof(buf),
             "{\"id\":%d,\"type\":\"result\",\"success\":true,\"result\":["
             "{\"area_id\":\"living_room\",\"name\":\"Living Room\"},"
             "{\"area_id\":\"kitchen\",\"name\":\"Kitchen\"}]}", id_area);
    feed(buf);
    CHECK(s_sent_count == 0);
    snprintf(buf, sizeof(buf),
             "{\"id\":%d,\"type\":\"result\",\"success\":true,\"result\":{\"entity_categories\":{\"0\":\"config\",\"1\":\"diagnostic\"},\"entities\":["
             "{\"ei\":\"light.living_room_ceiling\",\"di\":\"dev_ceiling\",\"en\":\"Ceiling\"},"
             "{\"ei\":\"light.kitchen\",\"ai\":\"kitchen\"},"
             "{\"ei\":\"sensor.kitchen_temperature\",\"di\":\"dev_kitchen_sensor\"},"
             "{\"ei\":\"sensor.kitchen_sensor_battery\",\"di\":\"dev_kitchen_sensor\",\"ec\":1},"
             "{\"ei\":\"sensor.orphan_signal\"},"
             "{\"ei\":\"switch.hidden_thing\",\"ai\":\"kitchen\",\"hb\":true},"
             "{\"ei\":\"climate.living_room\",\"ai\":\"living_room\"},"
             "{\"ei\":\"weather.forecast_home\"},"
             "{\"ei\":\"weather.second\"},"
             "{\"ei\":\"update.some_firmware\",\"ai\":\"kitchen\"},"
             "{\"ei\":\"scene.movie\"}]}}", id_ent);
    feed(buf);
    CHECK(s_sent_count == 0);
    snprintf(buf, sizeof(buf),
             "{\"id\":%d,\"type\":\"result\",\"success\":true,\"result\":["
             "{\"id\":\"dev_ceiling\",\"area_id\":\"living_room\",\"name\":\"Ceiling\"},"
             "{\"id\":\"dev_kitchen_sensor\",\"area_id\":\"kitchen\"},"
             "{\"id\":\"dev_nowhere\",\"area_id\":null}]}", id_dev);
    feed(buf);

    // 4. subscribe_entities with the filtered list
    printf("step 4\n");
    CHECK(s_sent_count == 1);
    o = sent(0);
    CHECK(strcmp(str(o, "type"), "subscribe_entities") == 0);
    cJSON *ids = cJSON_GetObjectItem(o, "entity_ids");
    const int sub_id = cJSON_GetObjectItem(o, "id")->valueint;
    char list[1024] = "";
    cJSON *it;
    cJSON_ArrayForEach(it, ids) {
        strcat(list, it->valuestring);
        strcat(list, " ");
    }
    printf("subscribed: %s\n", list);
    CHECK(cJSON_GetArraySize(ids) == 6);
    CHECK(strstr(list, "light.living_room_ceiling ") && strstr(list, "light.kitchen "));
    CHECK(strstr(list, "sensor.kitchen_temperature ") && strstr(list, "climate.living_room "));
    CHECK(strstr(list, "weather.forecast_home ") && !strstr(list, "weather.second"));
    CHECK(strstr(list, "scene.movie "));
    CHECK(!strstr(list, "battery") && !strstr(list, "orphan") && !strstr(list, "hidden") && !strstr(list, "update."));
    cJSON_Delete(o);
    model_t *m = model_begin();
    CHECK(m->count == 6 && !m->loaded);
    CHECK(ent(m, "light.living_room_ceiling")->area == model_find_area(m, "living_room"));
    CHECK(ent(m, "sensor.kitchen_temperature")->area == model_find_area(m, "kitchen"));
    model_commit(false, false);

    // 5. first event: compressed states ("a")
    printf("step 5\n");
    snprintf(buf, sizeof(buf), "{\"id\":%d,\"type\":\"result\",\"success\":true,\"result\":null}", sub_id);
    feed(buf);
    snprintf(buf, sizeof(buf),
             "{\"id\":%d,\"type\":\"event\",\"event\":{\"a\":{"
             "\"light.living_room_ceiling\":{\"s\":\"on\",\"a\":{\"friendly_name\":\"Living Room Ceiling\",\"brightness\":204,\"supported_color_modes\":[\"brightness\"]},\"c\":\"01J\",\"lc\":1797536520.1},"
             "\"light.kitchen\":{\"s\":\"off\",\"a\":{\"friendly_name\":\"Kitchen Lights\"},\"c\":\"01K\",\"lc\":1797536520.2},"
             "\"sensor.kitchen_temperature\":{\"s\":\"21.649999\",\"a\":{\"friendly_name\":\"Kitchen Temperature\",\"unit_of_measurement\":\"\xc2\xb0" "C\",\"device_class\":\"temperature\"},\"c\":\"01L\",\"lc\":1},"
             "\"climate.living_room\":{\"s\":\"heat\",\"a\":{\"friendly_name\":\"Living Room\",\"hvac_modes\":[\"off\",\"heat\",\"cool\",\"auto\"],\"current_temperature\":21.5,\"temperature\":23,\"target_temp_step\":0.5,\"min_temp\":7,\"max_temp\":35,\"hvac_action\":\"heating\"},\"c\":\"01M\",\"lc\":1},"
             "\"weather.forecast_home\":{\"s\":\"rainy\",\"a\":{\"friendly_name\":\"Forecast Home\",\"temperature\":9.4,\"temperature_unit\":\"\xc2\xb0" "C\",\"humidity\":88},\"c\":\"01N\",\"lc\":1}"
             "}}}", sub_id);
    feed(buf);
    m = model_begin();
    CHECK(m->loaded);
    CHECK(m->count == 5);  // scene.movie never got a state -> dropped
    const entity_t *e = ent(m, "light.living_room_ceiling");
    CHECK(e && strcmp(e->state, "on") == 0 && e->brightness == 204);
    CHECK(e && strcmp(e->name, "Ceiling") == 0);  // area prefix stripped
    e = ent(m, "light.kitchen");
    CHECK(e && strcmp(e->name, "Lights") == 0);
    e = ent(m, "sensor.kitchen_temperature");
    CHECK(e && e->shown && strcmp(e->device_class, "temperature") == 0);
    e = ent(m, "climate.living_room");
    CHECK(e && strcmp(e->name, "Living Room") == 0);  // nothing left after the prefix: keep the full name
    CHECK(e && e->target_temp == 23.0f && e->current_temp == 21.5f);
    CHECK(e && e->hvac_modes == (HVAC_OFF | HVAC_HEAT | HVAC_COOL | HVAC_AUTO));
    CHECK(e && strcmp(e->hvac_action, "heating") == 0);
    e = ent(m, "weather.forecast_home");
    CHECK(e && !e->shown && fabsf(e->current_temp - 9.4f) < 0.01f && strcmp(e->state, "rainy") == 0);
    model_commit(false, false);
    status_copy_if_changed(&st, &seen);
    CHECK(st.ha == HA_READY && st.ever_ready);

    // 6. change event: "+" new state / attributes, "-" removed attributes
    printf("step 6\n");
    snprintf(buf, sizeof(buf),
             "{\"id\":%d,\"type\":\"event\",\"event\":{\"c\":{"
             "\"light.living_room_ceiling\":{\"+\":{\"s\":\"off\",\"c\":\"01P\",\"lc\":2},\"-\":{\"a\":[\"brightness\"]}},"
             "\"climate.living_room\":{\"+\":{\"a\":{\"temperature\":24.5}}}"
             "}}}", sub_id);
    feed(buf);
    m = model_begin();
    e = ent(m, "light.living_room_ceiling");
    CHECK(e && strcmp(e->state, "off") == 0 && e->brightness == -1);
    e = ent(m, "climate.living_room");
    CHECK(e && e->target_temp == 24.5f && strcmp(e->state, "heat") == 0);
    model_commit(false, false);

    // 7. unavailable, then removal
    printf("step 7\n");
    snprintf(buf, sizeof(buf),
             "{\"id\":%d,\"type\":\"event\",\"event\":{\"c\":{\"light.kitchen\":{\"+\":{\"s\":\"unavailable\"}}}}}", sub_id);
    feed(buf);
    m = model_begin();
    CHECK(!ent(m, "light.kitchen")->available);
    model_commit(false, false);
    snprintf(buf, sizeof(buf), "{\"id\":%d,\"type\":\"event\",\"event\":{\"r\":[\"light.kitchen\"]}}", sub_id);
    feed(buf);
    m = model_begin();
    CHECK(m->count == 4 && !ent(m, "light.kitchen"));
    model_commit(false, false);

    // 8. service call message, and a failed result becomes a toast
    printf("step 8\n");
    s_sent_count = 0;
    ha_proto_call_service("light", "turn_on", "light.living_room_ceiling", "{\"brightness_pct\":40}");
    o = sent(0);
    CHECK(strcmp(str(o, "type"), "call_service") == 0);
    CHECK(strcmp(str(o, "domain"), "light") == 0 && strcmp(str(o, "service"), "turn_on") == 0);
    CHECK(cJSON_GetObjectItem(cJSON_GetObjectItem(o, "service_data"), "brightness_pct")->valueint == 40);
    CHECK(strcmp(str(cJSON_GetObjectItem(o, "target"), "entity_id"), "light.living_room_ceiling") == 0);
    const int call_id = cJSON_GetObjectItem(o, "id")->valueint;
    cJSON_Delete(o);
    snprintf(buf, sizeof(buf),
             "{\"id\":%d,\"type\":\"result\",\"success\":false,\"error\":{\"code\":\"not_found\",\"message\":\"Entity not found\"}}",
             call_id);
    feed(buf);
    status_copy_if_changed(&st, &seen);
    CHECK(strstr(st.toast, "Entity not found") != NULL);
    printf("toast: %s\n", st.toast);

    // 9. keepalive: ping after 30 s, give up without a pong after 75 s
    printf("step 9\n");
    s_now = 1000;
    s_sent_count = 0;
    CHECK(ha_proto_tick(s_now));
    s_now = 31000;
    CHECK(ha_proto_tick(s_now));
    o = sent(0);
    CHECK(o && strcmp(str(o, "type"), "ping") == 0);
    cJSON_Delete(o);
    s_now = 80000;
    CHECK(!ha_proto_tick(s_now));

    // 10. a rejected token closes the connection
    printf("step 10\n");
    ha_proto_start(on_send, NULL, "BAD");
    feed("{\"type\":\"auth_required\"}");
    const char *invalid = "{\"type\":\"auth_invalid\",\"message\":\"Invalid access token or password\"}";
    CHECK(!ha_proto_on_message(invalid, strlen(invalid)));
    status_copy_if_changed(&st, &seen);
    CHECK(st.ha == HA_AUTH_FAILED);

    // 11. no registry access (non-admin user): subscribe to everything, filter by domain
    printf("step 11\n");
    ha_proto_start(on_send, NULL, "USER");
    feed("{\"type\":\"auth_ok\"}");
    feed("{\"id\":1,\"type\":\"result\",\"success\":false,\"error\":{\"code\":\"unauthorized\"}}");
    feed("{\"id\":2,\"type\":\"result\",\"success\":false,\"error\":{\"code\":\"unauthorized\"}}");
    feed("{\"id\":3,\"type\":\"result\",\"success\":false,\"error\":{\"code\":\"unauthorized\"}}");
    o = sent(0);
    CHECK(o && strcmp(str(o, "type"), "subscribe_entities") == 0 && !cJSON_GetObjectItem(o, "entity_ids"));
    cJSON_Delete(o);
    feed("{\"id\":4,\"type\":\"event\",\"event\":{\"a\":{\"light.a\":{\"s\":\"on\",\"a\":{}},\"automation.x\":{\"s\":\"on\",\"a\":{}}}}}");
    m = model_begin();
    CHECK(m->count == 1 && ent(m, "light.a"));
    model_commit(false, false);

    printf(s_failures ? "%d check(s) FAILED\n" : "all checks passed\n", s_failures);
    return s_failures ? 1 : 0;
}
