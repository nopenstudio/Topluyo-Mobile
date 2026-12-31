#ifndef TOPLUYO_HOST_PROVIDERS_H
#define TOPLUYO_HOST_PROVIDERS_H

#include "napp_native.h"
#include "nopen_embed.h"
#include "nopen_native_context.h"
#include "nopenui/document.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef TOPLUYO_WITH_API4
#include "nopen_os_api1.h"
#include "nopen_host_api1.h"
#include "nopen_net_api35.h"
#include "nopen_script_api1.h"
#include "nopen_script_api2.h"
#include "nopen_script_api35.h"
#endif

enum { TOPLUYO_KV_CAP = 64, TOPLUYO_NOTIF_CAP = 32 };

typedef struct {
    char key[128];
    char *value;
} topluyo_kv_entry;

typedef struct {
    char title[128];
    char body[512];
    char channel[64];
    char tag[128];
} topluyo_notif_entry;

typedef struct {
    topluyo_kv_entry kv[TOPLUYO_KV_CAP];
    size_t kv_count;
    topluyo_notif_entry notifs[TOPLUYO_NOTIF_CAP];
    size_t notif_count;
#ifdef TOPLUYO_WITH_API4
    npa_system_host *sys_host;
    nopen_api_ctx_t *api_ctx;
    char allow_host[128];
    uint16_t allow_port;
    bool allow_http;
#endif
} topluyo_host_state;

static void topluyo_host_set_kv(topluyo_host_state *s, const char *key, const char *value)
{
    for (size_t i = 0; i < s->kv_count; i++) {
        if (!strcmp(s->kv[i].key, key)) {
            free(s->kv[i].value);
            s->kv[i].value = strdup(value ? value : "");
            return;
        }
    }
    if (s->kv_count < TOPLUYO_KV_CAP) {
        snprintf(s->kv[s->kv_count].key, sizeof(s->kv[s->kv_count].key), "%s", key);
        s->kv[s->kv_count].value = strdup(value ? value : "");
        s->kv_count++;
    }
}

static const char *topluyo_host_get_kv(const topluyo_host_state *s, const char *key)
{
    for (size_t i = 0; i < s->kv_count; i++) {
        if (!strcmp(s->kv[i].key, key))
            return s->kv[i].value ? s->kv[i].value : "";
    }
    return "";
}

static void topluyo_host_destroy(topluyo_host_state *s)
{
    for (size_t i = 0; i < s->kv_count; i++)
        free(s->kv[i].value);
    s->kv_count = 0;
#ifdef TOPLUYO_WITH_API4
    if (s->api_ctx) {
        npa_destroy(s->api_ctx);
        s->api_ctx = NULL;
    }
    if (s->sys_host) {
        npa_system_host_destroy(s->sys_host);
        s->sys_host = NULL;
    }
#endif
}

static np_status topluyo_read_str(np_context *ctx, const np_api_v1 *api, np_token tok, char *out, size_t cap)
{
    const uint8_t *text;
    uint64_t len;
    np_status st = api->text(ctx, tok, &text, &len);
    if (st != NP_OK) return st;
    if (len >= cap) len = cap - 1;
    memcpy(out, text, (size_t)len);
    out[len] = '\0';
    return NP_OK;
}

static np_status NP_CALL post_notification(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call)
{
    topluyo_host_state *s = nopen_native_host_data(ctx);
    if (!s || call->explicit_count != 6) return NP_E_ARITY;
    if (s->notif_count < TOPLUYO_NOTIF_CAP) {
        topluyo_notif_entry *e = &s->notifs[s->notif_count++];
        if (topluyo_read_str(ctx, api, call->explicit_args[0], e->title, sizeof(e->title)) != NP_OK ||
            topluyo_read_str(ctx, api, call->explicit_args[1], e->body, sizeof(e->body)) != NP_OK ||
            topluyo_read_str(ctx, api, call->explicit_args[2], e->channel, sizeof(e->channel)) != NP_OK ||
            topluyo_read_str(ctx, api, call->explicit_args[3], e->tag, sizeof(e->tag)) != NP_OK)
            return NP_E_TYPE;
    }
    np_token out;
    np_status st = api->scalar(ctx, NP_TAG_INT, 1, &out);
    return st == NP_OK ? api->emit(ctx, out) : st;
}

static np_status NP_CALL clear_notification(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call)
{
    topluyo_host_state *s = nopen_native_host_data(ctx);
    if (!s || call->explicit_count != 1) return NP_E_ARITY;
    char tag[128];
    if (topluyo_read_str(ctx, api, call->explicit_args[0], tag, sizeof(tag)) != NP_OK) return NP_E_TYPE;
    if (!tag[0]) s->notif_count = 0;
    np_token out;
    np_status st = api->scalar(ctx, NP_TAG_INT, 1, &out);
    return st == NP_OK ? api->emit(ctx, out) : st;
}

static np_status NP_CALL read_private(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call)
{
    topluyo_host_state *s = nopen_native_host_data(ctx);
    if (!s || call->explicit_count != 1) return NP_E_ARITY;
    char key[128];
    if (topluyo_read_str(ctx, api, call->explicit_args[0], key, sizeof(key)) != NP_OK) return NP_E_TYPE;
    const char *val = topluyo_host_get_kv(s, key);
    np_token out;
    np_status st = api->make_text(ctx, (const uint8_t *)val, strlen(val), &out);
    return st == NP_OK ? api->emit(ctx, out) : st;
}

static np_status NP_CALL write_private(np_context *ctx, const np_api_v1 *api, const np_call_v1 *call)
{
    topluyo_host_state *s = nopen_native_host_data(ctx);
    if (!s || call->explicit_count != 2) return NP_E_ARITY;
    char key[128];
    if (topluyo_read_str(ctx, api, call->explicit_args[0], key, sizeof(key)) != NP_OK) return NP_E_TYPE;
    const uint8_t *text;
    uint64_t len;
    if (api->text(ctx, call->explicit_args[1], &text, &len) != NP_OK) return NP_E_TYPE;
    char *copy = malloc((size_t)len + 1);
    if (!copy) return NP_E_RESOURCE;
    memcpy(copy, text, (size_t)len);
    copy[len] = '\0';
    topluyo_host_set_kv(s, key, copy);
    free(copy);
    np_token out;
    np_status st = api->scalar(ctx, NP_TAG_INT, 1, &out);
    return st == NP_OK ? api->emit(ctx, out) : st;
}

#include "android_host_manifest.h"

#ifdef TOPLUYO_WITH_API4
static npa_status topluyo_authorize_all(void *user, npa_service svc)
{
    (void)user; (void)svc;
    return NPA_OK;
}
#endif

static bool topluyo_configure_host(nopen_runtime_t *runtime, void *context)
{
    topluyo_host_state *s = context;
    static const np_module_v1 android_module = {
        sizeof(np_module_v1), 1, 1, sizeof(android_exports) / sizeof(*android_exports),
        android_manifest, sizeof(android_manifest), android_exports
    };
    if (!nopen_embed_allow_policy(runtime, "android", "bildirim", 1) ||
        !nopen_embed_register_native(runtime, "nopen.android", &android_module, s))
        return false;
#ifdef TOPLUYO_WITH_API4
    if (!s->api_ctx) {
        npa_host base = {0};
        if (npa_system_host_create(NULL, NULL, false, &s->sys_host, &base) != NPA_OK) return false;
        base.authorize = topluyo_authorize_all;
        s->api_ctx = npa_create(&base, 0, NULL, 12345);
        if (!s->api_ctx) return false;
        npa_net_config net_cfg = {0};
        if (npa_net_configure(s->api_ctx, &net_cfg) != NPA_OK) return false;
        if (s->allow_host[0]) {
            npa_net_allow_rule rule = {
                .host_pattern = {s->allow_host, strlen(s->allow_host)},
                .port_min = s->allow_port,
                .port_max = s->allow_port,
                .protocols = s->allow_http ? NPA_NET_PROTO_ALL : (NPA_NET_PROTO_HTTPS | NPA_NET_PROTO_WSS),
            };
            if (npa_net_allow(s->api_ctx, rule) != NPA_OK) return false;
        }
    }
    if (!nopen_embed_allow_policy(runtime, "os", "ag", 3) ||
        !npa_script_register(s->api_ctx, runtime) ||
        !npa2_script_register(s->api_ctx, runtime) ||
        !npa35_script_register(s->api_ctx, runtime))
        return false;
#endif
    return true;
}

#endif
