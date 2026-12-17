// SPDX-License-Identifier: Apache-2.0
#include "status.h"
#include "platform.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static app_status_t s_status;
static plat_lock_t s_lock;

void status_init(void)
{
    plat_lock_init(&s_lock);
    memset(&s_status, 0, sizeof(s_status));
    s_status.brightness = 80;
    s_status.version = 1;
}

app_status_t *status_begin(void)
{
    plat_lock(&s_lock);
    return &s_status;
}

void status_commit(void)
{
    s_status.version++;
    plat_unlock(&s_lock);
}

void status_abort(void) { plat_unlock(&s_lock); }

bool status_copy_if_changed(app_status_t *out, uint32_t *seen_version)
{
    bool changed = false;
    plat_lock(&s_lock);
    if (s_status.version != *seen_version) {
        *out = s_status;
        *seen_version = s_status.version;
        changed = true;
    }
    plat_unlock(&s_lock);
    return changed;
}

void status_toast(const char *fmt, ...)
{
    app_status_t *st = status_begin();
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(st->toast, sizeof(st->toast), fmt, ap);
    va_end(ap);
    st->toast_seq++;
    status_commit();
}
