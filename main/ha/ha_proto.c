// SPDX-License-Identifier: Apache-2.0
#include "ha_proto.h"
#include "model.h"
#include "platform.h"
#include "status.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

#define MAX_DEVICES     768
#define MAX_CANDIDATES  1024
#define PING_EVERY_MS   30000
#define PONG_TIMEOUT_MS 75000
#define MAX_PENDING     8

typedef struct {
    char id[40];
    char area_id[40];
} dev_area_t;

typedef struct {
    char id[64];
    char area_id[40];       // the entity's own area, if set
    char device_id[40];     // otherwise the device's area applies
    int8_t area;            // resolved once all registries are in
    uint8_t domain;
    uint16_t order;         // registry order, keeps the sort stable
} candidate_t;

static struct {
    ha_send_fn send;
    void *ctx;
    char token[512];
    int next_id;
    int id_areas, id_devices, id_entities, id_sub, id_ping;
    bool got_areas, got_devices, got_entities, entities_ok, subscribed, filtered, ready;
    int64_t last_ping_ms, last_pong_ms;
    dev_area_t *devs;
    int dev_count;
    candidate_t *cands;
    int cand_count;
    struct {
        int id;
        char entity[64];
    } pending[MAX_PENDING];
    int pending_next;
} P;

// Domains the panel can show, in tile priority order (sensors go last when trimming).
static const uint8_t k_priority[DOM_COUNT] = {
    [DOM_WEATHER] = 0, [DOM_LIGHT] = 1, [DOM_CLIMATE] = 2, [DOM_COVER] = 3, [DOM_SWITCH] = 4,
    [DOM_FAN] = 5, [DOM_MEDIA_PLAYER] = 6, [DOM_LOCK] = 7, [DOM_VACUUM] = 8, [DOM_SCENE] = 9,
    [DOM_SCRIPT] = 10, [DOM_INPUT_BOOLEAN] = 11, [DOM_SENSOR] = 12, [DOM_BINARY_SENSOR] = 13,
};

static void send_json(cJSON *o)
{
    char *s = cJSON_PrintUnformatted(o);
    if (s) {
        P.send(s, strlen(s), P.ctx);
        cJSON_free(s);
    }
    cJSON_Delete(o);
}

static int send_cmd(const char *type)
{
    cJSON *o = cJSON_CreateObject();
    const int id = P.next_id++;
    cJSON_AddNumberToObject(o, "id", id);
    cJSON_AddStringToObject(o, "type", type);
    send_json(o);
    return id;
}

static void set_status(ha_state_t st, const char *detail)
{
    app_status_t *s = status_begin();
    s->ha = st;
    if (detail) {
        strlcpy(s->ha_detail, detail, sizeof(s->ha_detail));
    }
    if (st == HA_READY) {
        s->ever_ready = true;
    }
    status_commit();
}

void ha_proto_start(ha_send_fn send, void *ctx, const char *token)
{
    ha_proto_stop();
    memset(&P, 0, sizeof(P));
    P.send = send;
    P.ctx = ctx;
    P.next_id = 1;
    strlcpy(P.token, token, sizeof(P.token));
}

void ha_proto_stop(void)
{
    free(P.devs);
    free(P.cands);
    P.devs = NULL;
    P.cands = NULL;
    P.ready = false;
}

bool ha_proto_ready(void) { return P.ready; }

// ---------------------------------------------------------------------------
// state / attribute parsing

static float num(const cJSON *v, float fallback)
{
    return cJSON_IsNumber(v) ? (float)v->valuedouble : fallback;
}

static void apply_attr(model_t *m, entity_t *e, const cJSON *a)
{
    const char *k = a->string;
    if (!k) {
        return;
    }
    if (strcmp(k, "friendly_name") == 0 && cJSON_IsString(a)) {
        model_set_name(m, e, a->valuestring);
    } else if (strcmp(k, "unit_of_measurement") == 0 && cJSON_IsString(a)) {
        strlcpy(e->unit, a->valuestring, sizeof(e->unit));
    } else if (strcmp(k, "device_class") == 0 && cJSON_IsString(a)) {
        strlcpy(e->device_class, a->valuestring, sizeof(e->device_class));
    } else if (strcmp(k, "supported_features") == 0) {
        e->features = (uint32_t)num(a, 0);
    } else if (strcmp(k, "brightness") == 0) {
        e->brightness = (int16_t)(cJSON_IsNumber(a) ? a->valueint : -1);
    } else if (strcmp(k, "current_position") == 0) {
        e->position = (int16_t)(cJSON_IsNumber(a) ? a->valueint : -1);
    } else if (strcmp(k, "volume_level") == 0) {
        e->volume = (int16_t)(cJSON_IsNumber(a) ? lroundf((float)a->valuedouble * 100.0f) : -1);
    } else if (strcmp(k, "current_temperature") == 0) {
        e->current_temp = num(a, NAN);
    } else if (strcmp(k, "temperature") == 0) {
        if (e->domain == DOM_WEATHER) {
            e->current_temp = num(a, NAN);
        } else {
            e->target_temp = num(a, NAN);
        }
    } else if (strcmp(k, "target_temp_step") == 0) {
        e->temp_step = num(a, 0.5f);
    } else if (strcmp(k, "min_temp") == 0) {
        e->min_temp = num(a, 7);
    } else if (strcmp(k, "max_temp") == 0) {
        e->max_temp = num(a, 35);
    } else if (strcmp(k, "humidity") == 0 || strcmp(k, "current_humidity") == 0) {
        e->humidity = num(a, NAN);
    } else if (strcmp(k, "temperature_unit") == 0 && cJSON_IsString(a)) {
        strlcpy(e->unit, a->valuestring, sizeof(e->unit));
    } else if (strcmp(k, "hvac_action") == 0) {
        strlcpy(e->hvac_action, cJSON_IsString(a) ? a->valuestring : "", sizeof(e->hvac_action));
    } else if (strcmp(k, "hvac_modes") == 0 && cJSON_IsArray(a)) {
        e->hvac_modes = 0;
        const cJSON *mode;
        cJSON_ArrayForEach(mode, a) {
            if (cJSON_IsString(mode)) {
                e->hvac_modes |= model_hvac_bit(mode->valuestring);
            }
        }
    } else if (strcmp(k, "media_title") == 0) {
        strlcpy(e->media_title, cJSON_IsString(a) ? a->valuestring : "", sizeof(e->media_title));
    }
}

static void remove_attr(entity_t *e, const char *k)
{
    if (strcmp(k, "brightness") == 0) {
        e->brightness = -1;
    } else if (strcmp(k, "current_position") == 0) {
        e->position = -1;
    } else if (strcmp(k, "volume_level") == 0) {
        e->volume = -1;
    } else if (strcmp(k, "media_title") == 0) {
        e->media_title[0] = '\0';
    } else if (strcmp(k, "hvac_action") == 0) {
        e->hvac_action[0] = '\0';
    } else if (strcmp(k, "temperature") == 0) {
        e->target_temp = NAN;
    }
}

static void apply_compressed(model_t *m, entity_t *e, const cJSON *c)
{
    const cJSON *s = cJSON_GetObjectItemCaseSensitive(c, "s");
    if (cJSON_IsString(s)) {
        strlcpy(e->state, s->valuestring, sizeof(e->state));
        e->available = strcmp(e->state, "unavailable") != 0;
        e->seen = true;
    }
    const cJSON *attrs = cJSON_GetObjectItemCaseSensitive(c, "a");
    const cJSON *a;
    cJSON_ArrayForEach(a, attrs) {
        apply_attr(m, e, a);
    }
    model_update_shown(e);
}

static void handle_entities_event(const cJSON *ev)
{
    model_t *m = model_begin();
    bool layout = false;

    const cJSON *add = cJSON_GetObjectItemCaseSensitive(ev, "a");
    const cJSON *item;
    cJSON_ArrayForEach(item, add) {
        int idx = model_find(m, item->string);
        if (idx < 0 && !P.filtered) {
            const ent_domain_t d = model_domain_of(item->string);
            if (d != DOM_UNKNOWN) {
                idx = model_add(m, item->string, -1);
                layout = true;
            }
        }
        if (idx >= 0) {
            apply_compressed(m, &m->ent[idx], item);
        }
    }

    const cJSON *chg = cJSON_GetObjectItemCaseSensitive(ev, "c");
    cJSON_ArrayForEach(item, chg) {
        const int idx = model_find(m, item->string);
        if (idx < 0) {
            continue;
        }
        entity_t *e = &m->ent[idx];
        const cJSON *plus = cJSON_GetObjectItemCaseSensitive(item, "+");
        if (plus) {
            apply_compressed(m, e, plus);
        }
        const cJSON *minus = cJSON_GetObjectItemCaseSensitive(item, "-");
        const cJSON *gone = cJSON_GetObjectItemCaseSensitive(minus, "a");
        const cJSON *k;
        cJSON_ArrayForEach(k, gone) {
            if (cJSON_IsString(k)) {
                remove_attr(e, k->valuestring);
            }
        }
    }

    const cJSON *rem = cJSON_GetObjectItemCaseSensitive(ev, "r");
    cJSON_ArrayForEach(item, rem) {
        if (cJSON_IsString(item)) {
            const int idx = model_find(m, item->valuestring);
            if (idx >= 0) {
                model_remove(m, idx);
                layout = true;
            }
        }
    }

    const bool first = !m->loaded;
    if (first) {
        // Registered entities with no state (e.g. disabled) would only show as blanks.
        for (int i = m->count - 1; i >= 0; --i) {
            if (!m->ent[i].seen) {
                model_remove(m, i);
            }
        }
        m->loaded = true;
        layout = true;
    }
    const int count = m->count;
    model_commit(true, layout);

    if (first) {
        P.ready = true;
        char detail[64];
        snprintf(detail, sizeof(detail), "%d entities", count);
        set_status(HA_READY, detail);
    }
}

// ---------------------------------------------------------------------------
// registries

static void handle_areas(const cJSON *result)
{
    model_t *m = model_begin();
    m->area_count = 0;
    const cJSON *a;
    cJSON_ArrayForEach(a, result) {
        if (m->area_count >= MODEL_MAX_AREAS) {
            break;
        }
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(a, "area_id");
        const cJSON *name = cJSON_GetObjectItemCaseSensitive(a, "name");
        if (cJSON_IsString(id) && cJSON_IsString(name)) {
            area_t *ar = &m->area[m->area_count++];
            strlcpy(ar->id, id->valuestring, sizeof(ar->id));
            strlcpy(ar->name, name->valuestring, sizeof(ar->name));
        }
    }
    model_commit(false, true);
}

static int area_index(const char *area_id)
{
    model_t *m = model_begin();
    const int i = model_find_area(m, area_id);
    model_commit(false, false);
    return i;
}

static void handle_devices(const cJSON *result)
{
    P.devs = plat_calloc(MAX_DEVICES, sizeof(dev_area_t));
    if (!P.devs) {
        return;
    }
    const cJSON *d;
    cJSON_ArrayForEach(d, result) {
        if (P.dev_count >= MAX_DEVICES) {
            break;
        }
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(d, "id");
        const cJSON *area = cJSON_GetObjectItemCaseSensitive(d, "area_id");
        if (cJSON_IsString(id) && cJSON_IsString(area)) {
            strlcpy(P.devs[P.dev_count].id, id->valuestring, sizeof(P.devs[0].id));
            strlcpy(P.devs[P.dev_count].area_id, area->valuestring, sizeof(P.devs[0].area_id));
            P.dev_count++;
        }
    }
}

static int device_area(const char *device_id)
{
    for (int i = 0; P.devs && i < P.dev_count; ++i) {
        if (strcmp(P.devs[i].id, device_id) == 0) {
            return area_index(P.devs[i].area_id);
        }
    }
    return -1;
}

static void handle_entities(const cJSON *result)
{
    // config/entity_registry/list_for_display: {"entities":[{"ei","ai","di","ec","hb",...}]}
    const cJSON *list = cJSON_GetObjectItemCaseSensitive(result, "entities");
    if (!cJSON_IsArray(list)) {
        return;
    }
    P.cands = plat_calloc(MAX_CANDIDATES, sizeof(candidate_t));
    if (!P.cands) {
        return;
    }
    const cJSON *e;
    cJSON_ArrayForEach(e, list) {
        if (P.cand_count >= MAX_CANDIDATES) {
            break;
        }
        const cJSON *ei = cJSON_GetObjectItemCaseSensitive(e, "ei");
        if (!cJSON_IsString(ei)) {
            continue;
        }
        if (cJSON_GetObjectItemCaseSensitive(e, "ec") || cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(e, "hb"))) {
            continue;  // config / diagnostic entities, hidden entities
        }
        const ent_domain_t dom = model_domain_of(ei->valuestring);
        if (dom == DOM_UNKNOWN) {
            continue;
        }
        const cJSON *ai = cJSON_GetObjectItemCaseSensitive(e, "ai");
        const cJSON *di = cJSON_GetObjectItemCaseSensitive(e, "di");
        candidate_t *c = &P.cands[P.cand_count];
        strlcpy(c->id, ei->valuestring, sizeof(c->id));
        strlcpy(c->area_id, cJSON_IsString(ai) ? ai->valuestring : "", sizeof(c->area_id));
        strlcpy(c->device_id, cJSON_IsString(di) ? di->valuestring : "", sizeof(c->device_id));
        c->domain = (uint8_t)dom;
        c->order = (uint16_t)P.cand_count;
        P.cand_count++;
    }
    P.entities_ok = true;
}

static int cand_cmp(const void *a, const void *b)
{
    const candidate_t *x = a, *y = b;
    const int d = (int)k_priority[x->domain] - (int)k_priority[y->domain];
    return d ? d : (int)x->order - (int)y->order;
}

/** Resolve areas (the entity's own, else its device's) and drop sensors that have none. */
static void resolve_candidates(void)
{
    int n = 0;
    for (int i = 0; i < P.cand_count; ++i) {
        candidate_t *c = &P.cands[i];
        int area = c->area_id[0] ? area_index(c->area_id) : -1;
        if (area < 0 && c->device_id[0]) {
            area = device_area(c->device_id);
        }
        // Sensors without an area are usually noise (batteries, signal strength...).
        if ((c->domain == DOM_SENSOR || c->domain == DOM_BINARY_SENSOR) && area < 0) {
            continue;
        }
        c->area = (int8_t)area;
        P.cands[n++] = *c;
    }
    P.cand_count = n;
}

static void subscribe(void)
{
    cJSON *o = cJSON_CreateObject();
    P.id_sub = P.next_id++;
    cJSON_AddNumberToObject(o, "id", P.id_sub);
    cJSON_AddStringToObject(o, "type", "subscribe_entities");

    model_t *m = model_begin();
    m->count = 0;
    m->loaded = false;
    if (P.entities_ok) {
        model_commit(false, false);  // area_index() takes the model lock itself
        resolve_candidates();
        m = model_begin();
    }
    if (P.entities_ok && P.cand_count) {
        qsort(P.cands, (size_t)P.cand_count, sizeof(candidate_t), cand_cmp);
        cJSON *ids = cJSON_AddArrayToObject(o, "entity_ids");
        bool have_weather = false;
        for (int i = 0; i < P.cand_count && m->count < MODEL_MAX_ENTITIES; ++i) {
            if (P.cands[i].domain == DOM_WEATHER) {
                if (have_weather) {
                    continue;
                }
                have_weather = true;
            }
            model_add(m, P.cands[i].id, P.cands[i].area);
            cJSON_AddItemToArray(ids, cJSON_CreateString(P.cands[i].id));
        }
        P.filtered = true;
    } else {
        P.filtered = false;  // no registry access: take everything, filter by domain
    }
    model_commit(false, true);
    send_json(o);

    free(P.devs);
    free(P.cands);
    P.devs = NULL;
    P.cands = NULL;
    set_status(HA_LOADING, "Loading entity states");
}

static void maybe_subscribe(void)
{
    if (P.got_areas && P.got_devices && P.got_entities && !P.id_sub) {
        subscribe();
    }
}

// ---------------------------------------------------------------------------

static void handle_result(const cJSON *msg, int id)
{
    const bool ok = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(msg, "success"));
    const cJSON *result = cJSON_GetObjectItemCaseSensitive(msg, "result");
    if (id == P.id_areas) {
        if (ok) {
            handle_areas(result);
        }
        P.got_areas = true;
    } else if (id == P.id_devices) {
        if (ok) {
            handle_devices(result);
        }
        P.got_devices = true;
    } else if (id == P.id_entities) {
        if (ok) {
            handle_entities(result);
        }
        P.got_entities = true;
    } else if (id == P.id_sub) {
        P.subscribed = ok;
        if (!ok) {
            set_status(HA_LOADING, "subscribe_entities failed (Home Assistant 2022.4+ needed)");
        }
    } else if (!ok) {
        const char *entity = "";
        for (int i = 0; i < MAX_PENDING; ++i) {
            if (P.pending[i].id == id) {
                entity = P.pending[i].entity;
            }
        }
        const cJSON *err = cJSON_GetObjectItemCaseSensitive(msg, "error");
        const cJSON *text = cJSON_GetObjectItemCaseSensitive(err, "message");
        status_toast("%s%s%s", entity, entity[0] ? ": " : "",
                     cJSON_IsString(text) ? text->valuestring : "service call failed");
    }
    maybe_subscribe();
}

bool ha_proto_on_message(const char *json, size_t len)
{
    cJSON *msg = cJSON_ParseWithLength(json, len);
    if (!msg) {
        return true;  // ignore garbage, keep the link
    }
    bool keep = true;
    const cJSON *type = cJSON_GetObjectItemCaseSensitive(msg, "type");
    const cJSON *idv = cJSON_GetObjectItemCaseSensitive(msg, "id");
    const int id = cJSON_IsNumber(idv) ? idv->valueint : 0;
    const char *t = cJSON_IsString(type) ? type->valuestring : "";

    if (strcmp(t, "auth_required") == 0) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "type", "auth");
        cJSON_AddStringToObject(o, "access_token", P.token);
        send_json(o);
        set_status(HA_AUTHENTICATING, "Signing in");
    } else if (strcmp(t, "auth_ok") == 0) {
        const cJSON *ver = cJSON_GetObjectItemCaseSensitive(msg, "ha_version");
        app_status_t *s = status_begin();
        strlcpy(s->ha_version, cJSON_IsString(ver) ? ver->valuestring : "", sizeof(s->ha_version));
        s->ha = HA_LOADING;
        strlcpy(s->ha_detail, "Reading areas and devices", sizeof(s->ha_detail));
        status_commit();
        model_t *m = model_begin();
        model_clear(m);
        model_commit(true, true);
        P.id_areas = send_cmd("config/area_registry/list");
        P.id_devices = send_cmd("config/device_registry/list");
        P.id_entities = send_cmd("config/entity_registry/list_for_display");
    } else if (strcmp(t, "auth_invalid") == 0) {
        const cJSON *text = cJSON_GetObjectItemCaseSensitive(msg, "message");
        set_status(HA_AUTH_FAILED, cJSON_IsString(text) ? text->valuestring : "Invalid access token");
        keep = false;
    } else if (strcmp(t, "result") == 0) {
        handle_result(msg, id);
    } else if (strcmp(t, "event") == 0 && id == P.id_sub) {
        handle_entities_event(cJSON_GetObjectItemCaseSensitive(msg, "event"));
    } else if (strcmp(t, "pong") == 0) {
        P.last_pong_ms = plat_now_ms();
    }
    cJSON_Delete(msg);
    return keep;
}

bool ha_proto_tick(int64_t now_ms)
{
    if (!P.subscribed) {
        return true;
    }
    if (!P.last_pong_ms) {
        P.last_pong_ms = now_ms;
    }
    if (now_ms - P.last_ping_ms >= PING_EVERY_MS) {
        P.last_ping_ms = now_ms;
        P.id_ping = send_cmd("ping");
    }
    return now_ms - P.last_pong_ms < PONG_TIMEOUT_MS;
}

void ha_proto_call_service(const char *domain, const char *service, const char *entity_id,
                           const char *data_json)
{
    cJSON *o = cJSON_CreateObject();
    const int id = P.next_id++;
    cJSON_AddNumberToObject(o, "id", id);
    cJSON_AddStringToObject(o, "type", "call_service");
    cJSON_AddStringToObject(o, "domain", domain);
    cJSON_AddStringToObject(o, "service", service);
    if (data_json && data_json[0]) {
        cJSON *data = cJSON_Parse(data_json);
        if (data) {
            cJSON_AddItemToObject(o, "service_data", data);
        }
    }
    if (entity_id && entity_id[0]) {
        cJSON *target = cJSON_AddObjectToObject(o, "target");
        cJSON_AddStringToObject(target, "entity_id", entity_id);
    }
    P.pending[P.pending_next].id = id;
    strlcpy(P.pending[P.pending_next].entity, entity_id ? entity_id : "", sizeof(P.pending[0].entity));
    P.pending_next = (P.pending_next + 1) % MAX_PENDING;
    send_json(o);
}
