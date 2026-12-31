#include "tls.h"
#include "platform_net.h"

#include <jni.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum {
    TLS_STEP_DONE = 0,
    TLS_STEP_NEED_WRITE = 1,
    TLS_STEP_NEED_READ = 2,
    TLS_STEP_IO_ERROR = -1,
    TLS_STEP_CERT_ERROR = -2,
    TLS_RW_NEED_READ = -3,
    TLS_RW_NEED_WRITE = -4
};

struct npa_tls_ctx {
    jlong id;
};

struct npa_tls_conn {
    jlong id;
    npa_sock_t sock;
    bool peer_eof;
    /* Persistent encrypted output staging buffer (F5): preserves unsent ciphertext across EAGAIN. */
    unsigned char out_buf[16384];
    size_t out_pos;
    size_t out_len;
};

static JavaVM *g_tls_vm = NULL;
static jclass g_tls_class = NULL;
static jmethodID g_create_ctx = NULL;
static jmethodID g_destroy_ctx = NULL;
static jmethodID g_create_engine = NULL;
static jmethodID g_destroy_engine = NULL;
static jmethodID g_feed_net_in = NULL;
static jmethodID g_drain_net_out = NULL;
static jmethodID g_handshake_step = NULL;
static jmethodID g_wrap_plaintext = NULL;
static jmethodID g_unwrap_plaintext = NULL;
static jmethodID g_has_pending = NULL;
static jmethodID g_begin_close = NULL;

bool npa_tls_android_jni_init(JavaVM *vm, JNIEnv *env) {
    if (!vm || !env) return false;
    g_tls_vm = vm;
    jclass local = (*env)->FindClass(env, "studio/nopen/topluyo/runtime/AndroidTlsBridge");
    if (!local || (*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return false;
    }
    jclass global = (*env)->NewGlobalRef(env, local);
    (*env)->DeleteLocalRef(env, local);
    if (!global) return false;

    g_create_ctx = (*env)->GetStaticMethodID(env, global, "createContext", "([B[B)J");
    g_destroy_ctx = (*env)->GetStaticMethodID(env, global, "destroyContext", "(J)V");
    g_create_engine = (*env)->GetStaticMethodID(env, global, "createEngine", "(JLjava/lang/String;)J");
    g_destroy_engine = (*env)->GetStaticMethodID(env, global, "destroyEngine", "(J)V");
    g_feed_net_in = (*env)->GetStaticMethodID(env, global, "feedNetIn", "(J[BI)I");
    g_drain_net_out = (*env)->GetStaticMethodID(env, global, "drainNetOut", "(J[B)I");
    g_handshake_step = (*env)->GetStaticMethodID(env, global, "handshakeStep", "(J)I");
    g_wrap_plaintext = (*env)->GetStaticMethodID(env, global, "wrapPlaintext", "(J[BI)I");
    g_unwrap_plaintext = (*env)->GetStaticMethodID(env, global, "unwrapPlaintext", "(J[B)I");
    g_has_pending = (*env)->GetStaticMethodID(env, global, "hasPending", "(J)Z");
    g_begin_close = (*env)->GetStaticMethodID(env, global, "beginClose", "(J)V");

    if ((*env)->ExceptionCheck(env) || !g_create_ctx || !g_destroy_ctx ||
        !g_create_engine || !g_destroy_engine || !g_feed_net_in || !g_drain_net_out ||
        !g_handshake_step || !g_wrap_plaintext || !g_unwrap_plaintext ||
        !g_has_pending || !g_begin_close) {
        (*env)->ExceptionClear(env);
        (*env)->DeleteGlobalRef(env, global);
        return false;
    }
    if (g_tls_class) {
        (*env)->DeleteGlobalRef(env, g_tls_class);
    }
    g_tls_class = global;
    return true;
}

static JNIEnv *acquire_env(bool *detach_out) {
    *detach_out = false;
    if (!g_tls_vm || !g_tls_class) return NULL;
    JNIEnv *env = NULL;
    jint rc = (*g_tls_vm)->GetEnv(g_tls_vm, (void **)&env, JNI_VERSION_1_6);
    if (rc == JNI_OK) return env;
    if (rc == JNI_EDETACHED) {
#if defined(__ANDROID__)
        if ((*g_tls_vm)->AttachCurrentThread(g_tls_vm, &env, NULL) == JNI_OK) {
#else
        if ((*g_tls_vm)->AttachCurrentThread(g_tls_vm, (void **)&env, NULL) == JNI_OK) {
#endif
            *detach_out = true;
            return env;
        }
    }
    return NULL;
}

static void release_env(bool detach) {
    if (detach && g_tls_vm) {
        (*g_tls_vm)->DetachCurrentThread(g_tls_vm);
    }
}

static jbyteArray bytes_to_java(JNIEnv *env, const void *data, size_t len) {
    if (!data || len == 0 || len > INT_MAX) return NULL;
    jbyteArray arr = (*env)->NewByteArray(env, (jsize)len);
    if (!arr) {
        (*env)->ExceptionClear(env);
        return NULL;
    }
    (*env)->SetByteArrayRegion(env, arr, 0, (jsize)len, (const jbyte *)data);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        (*env)->DeleteLocalRef(env, arr);
        return NULL;
    }
    return arr;
}

const char *npa_tls_backend_name(void) {
    return "Android SSLEngine/X509TrustManager JNI (TLS 1.2/1.3, non-blocking)";
}

npa_status npa_tls_ctx_create(const char *ca_file, npa_span ca_pem, npa_tls_ctx **out) {
    if (!out) return NPA_INVALID;
    *out = NULL;
    bool detach = false;
    JNIEnv *env = acquire_env(&detach);
    if (!env) return NPA_IO;

    jbyteArray file_arr = NULL;
    jbyteArray pem_arr = NULL;
    npa_status rc = NPA_OK;

    if (ca_pem.len > 0) {
        if (!ca_pem.data || ca_pem.len > INT_MAX) {
            rc = NPA_INVALID;
        } else {
            pem_arr = bytes_to_java(env, ca_pem.data, ca_pem.len);
            if (!pem_arr) rc = NPA_NOMEM;
        }
    } else if (ca_file && *ca_file) {
        file_arr = bytes_to_java(env, ca_file, strlen(ca_file));
        if (!file_arr) rc = NPA_NOMEM;
    }

    jlong id = 0;
    if (rc == NPA_OK) {
        id = (*env)->CallStaticLongMethod(env, g_tls_class, g_create_ctx, file_arr, pem_arr);
        if ((*env)->ExceptionCheck(env)) {
            (*env)->ExceptionClear(env);
            id = 0;
        }
        if (id <= 0) rc = (ca_pem.len > 0) ? NPA_INVALID : NPA_IO;
    }

    if (file_arr) (*env)->DeleteLocalRef(env, file_arr);
    if (pem_arr) (*env)->DeleteLocalRef(env, pem_arr);

    if (rc == NPA_OK) {
        npa_tls_ctx *wrap = calloc(1, sizeof(*wrap));
        if (!wrap) {
            (*env)->CallStaticVoidMethod(env, g_tls_class, g_destroy_ctx, id);
            (*env)->ExceptionClear(env);
            rc = NPA_NOMEM;
        } else {
            wrap->id = id;
            *out = wrap;
        }
    }

    release_env(detach);
    return rc;
}

void npa_tls_ctx_destroy(npa_tls_ctx *tls_ctx) {
    if (!tls_ctx) return;
    bool detach = false;
    JNIEnv *env = acquire_env(&detach);
    if (env && tls_ctx->id > 0) {
        (*env)->CallStaticVoidMethod(env, g_tls_class, g_destroy_ctx, tls_ctx->id);
        (*env)->ExceptionClear(env);
    }
    release_env(detach);
    free(tls_ctx);
}

static npa_status flush_net_out(JNIEnv *env, nopen_api_ctx_t *ctx, npa_tls_conn *tls,
                                uint64_t deadline_ms, bool has_deadline) {
    for (;;) {
        if (tls->out_pos == tls->out_len) {
            tls->out_pos = 0;
            tls->out_len = 0;
            jbyteArray tmp = (*env)->NewByteArray(env, (jsize)sizeof(tls->out_buf));
            if (!tmp) {
                (*env)->ExceptionClear(env);
                return NPA_NOMEM;
            }
            jint n = (*env)->CallStaticIntMethod(env, g_tls_class, g_drain_net_out, tls->id, tmp);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionClear(env);
                (*env)->DeleteLocalRef(env, tmp);
                return NPA_IO;
            }
            if (n < 0) {
                (*env)->DeleteLocalRef(env, tmp);
                return NPA_IO;
            }
            if (n == 0) {
                (*env)->DeleteLocalRef(env, tmp);
                return NPA_OK;
            }
            (*env)->GetByteArrayRegion(env, tmp, 0, n, (jbyte *)tls->out_buf);
            (*env)->DeleteLocalRef(env, tmp);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionClear(env);
                return NPA_IO;
            }
            tls->out_len = (size_t)n;
        }
        while (tls->out_pos < tls->out_len) {
            if (npa_cancelled(ctx)) return NPA_CANCELLED;
            size_t sent = 0;
            npa_status rc = npa_plat_send_nb(tls->sock,
                                             tls->out_buf + tls->out_pos,
                                             tls->out_len - tls->out_pos,
                                             &sent);
            if (rc == NPA_OK) {
                tls->out_pos += sent;
                continue;
            }
            if (rc != NPA_EMPTY) return rc;
            if (!has_deadline) return NPA_EMPTY;
            uint64_t now = npa_plat_now_ms();
            if (now >= deadline_ms) return NPA_EMPTY;
            uint32_t rem = (deadline_ms - now > UINT32_MAX) ? UINT32_MAX : (uint32_t)(deadline_ms - now);
            uint32_t revents = 0;
            npa_status prc = npa_plat_poll(ctx, tls->sock, NPA_WAIT_WRITE, rem, &revents);
            if (prc != NPA_OK) return prc;
            if (revents & (NPA_WAIT_ERR | NPA_WAIT_HUP)) return NPA_IO;
        }
    }
}

static npa_status pump_net_in(JNIEnv *env, nopen_api_ctx_t *ctx, npa_tls_conn *tls,
                              uint64_t deadline_ms, bool has_deadline) {
    unsigned char buf[16384];
    for (;;) {
        if (npa_cancelled(ctx)) return NPA_CANCELLED;
        size_t got = 0;
        npa_status rc = npa_plat_recv_nb(tls->sock, buf, sizeof(buf), &got);
        if (rc == NPA_OK) {
            if (got == 0) {
                tls->peer_eof = true;
                return NPA_OK;
            }
            jbyteArray arr = bytes_to_java(env, buf, got);
            if (!arr) return NPA_NOMEM;
            jint fed = (*env)->CallStaticIntMethod(env, g_tls_class, g_feed_net_in, tls->id, arr, (jint)got);
            (*env)->DeleteLocalRef(env, arr);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionClear(env);
                return NPA_IO;
            }
            return fed == 0 ? NPA_OK : NPA_IO;
        }
        if (rc != NPA_EMPTY) return rc;
        if (!has_deadline) return NPA_EMPTY;
        uint64_t now = npa_plat_now_ms();
        if (now >= deadline_ms) return NPA_EMPTY;
        uint32_t rem = (deadline_ms - now > UINT32_MAX) ? UINT32_MAX : (uint32_t)(deadline_ms - now);
        uint32_t revents = 0;
        npa_status prc = npa_plat_poll(ctx, tls->sock, NPA_WAIT_READ, rem, &revents);
        if (prc != NPA_OK) return prc;
        if ((revents & NPA_WAIT_ERR) && !(revents & NPA_WAIT_READ)) return NPA_IO;
    }
}

npa_status npa_tls_connect(nopen_api_ctx_t *ctx, npa_tls_ctx *tls_ctx,
                           npa_sock_t sock, const char *hostname,
                           uint32_t timeout_ms, npa_tls_conn **out) {
    if (!ctx || !tls_ctx || tls_ctx->id <= 0 || sock == NPA_INVALID_SOCK ||
        !hostname || !*hostname || !out) {
        return NPA_INVALID;
    }
    *out = NULL;
    if (npa_cancelled(ctx)) return NPA_CANCELLED;

    bool detach = false;
    JNIEnv *env = acquire_env(&detach);
    if (!env) return NPA_IO;

    jstring jhost = (*env)->NewStringUTF(env, hostname);
    if (!jhost || (*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        release_env(detach);
        return NPA_NOMEM;
    }
    jlong eng_id = (*env)->CallStaticLongMethod(env, g_tls_class, g_create_engine, tls_ctx->id, jhost);
    (*env)->DeleteLocalRef(env, jhost);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        eng_id = 0;
    }
    if (eng_id <= 0) {
        release_env(detach);
        return NPA_IO;
    }

    npa_tls_conn *conn = calloc(1, sizeof(*conn));
    if (!conn) {
        (*env)->CallStaticVoidMethod(env, g_tls_class, g_destroy_engine, eng_id);
        (*env)->ExceptionClear(env);
        release_env(detach);
        return NPA_NOMEM;
    }
    conn->id = eng_id;
    conn->sock = sock;

    uint64_t deadline = npa_plat_now_ms() + (timeout_ms ? timeout_ms : 15000u);
    npa_status rc = NPA_OK;

    for (;;) {
        if (npa_cancelled(ctx)) {
            rc = NPA_CANCELLED;
            break;
        }
        jint step = (*env)->CallStaticIntMethod(env, g_tls_class, g_handshake_step, conn->id);
        if ((*env)->ExceptionCheck(env)) {
            (*env)->ExceptionClear(env);
            rc = NPA_IO;
            break;
        }
        npa_status frc = flush_net_out(env, ctx, conn, deadline, true);
        if (frc != NPA_OK) {
            rc = frc;
            break;
        }
        if (step == TLS_STEP_DONE) {
            rc = NPA_OK;
            break;
        }
        if (step == TLS_STEP_NEED_WRITE) {
            continue;
        }
        if (step == TLS_STEP_NEED_READ) {
            rc = pump_net_in(env, ctx, conn, deadline, true);
            if (rc != NPA_OK) break;
            if (conn->peer_eof) {
                rc = NPA_IO;
                break;
            }
            continue;
        }
        rc = (step == TLS_STEP_CERT_ERROR) ? NPA_DENIED : NPA_IO;
        break;
    }

    if (rc != NPA_OK) {
        (*env)->CallStaticVoidMethod(env, g_tls_class, g_destroy_engine, conn->id);
        (*env)->ExceptionClear(env);
        free(conn);
        release_env(detach);
        return rc;
    }

    *out = conn;
    release_env(detach);
    return NPA_OK;
}

npa_status npa_tls_write(nopen_api_ctx_t *ctx, npa_tls_conn *tls,
                         const void *data, size_t len, uint32_t timeout_ms, size_t *done) {
    if (!ctx || !tls || tls->id <= 0 || !done || (!data && len)) return NPA_INVALID;
    *done = 0;
    if (npa_cancelled(ctx)) return NPA_CANCELLED;

    bool detach = false;
    JNIEnv *env = acquire_env(&detach);
    if (!env) return NPA_IO;

    bool has_deadline = timeout_ms > 0;
    uint64_t deadline = has_deadline ? npa_plat_now_ms() + timeout_ms : 0;

    /* F5: Always flush any staged ciphertext before encrypting new plaintext. */
    npa_status pre = flush_net_out(env, ctx, tls, deadline, has_deadline);
    if (pre != NPA_OK) {
        release_env(detach);
        return pre;
    }
    if (len == 0) {
        release_env(detach);
        return NPA_OK;
    }

    size_t chunk = len > 16384u ? 16384u : len;
    jbyteArray arr = bytes_to_java(env, data, chunk);
    if (!arr) {
        release_env(detach);
        return NPA_NOMEM;
    }

    npa_status result = NPA_IO;
    for (;;) {
        if (npa_cancelled(ctx)) {
            result = NPA_CANCELLED;
            break;
        }
        jint r = (*env)->CallStaticIntMethod(env, g_tls_class, g_wrap_plaintext, tls->id, arr, (jint)chunk);
        if ((*env)->ExceptionCheck(env)) {
            (*env)->ExceptionClear(env);
            result = NPA_IO;
            break;
        }
        npa_status frc = flush_net_out(env, ctx, tls, deadline, has_deadline);
        if (r > 0) {
            *done = (size_t)r;
            result = (frc == NPA_EMPTY && !has_deadline) ? NPA_OK : frc;
            break;
        }
        if (frc != NPA_OK) {
            result = frc;
            break;
        }
        if (r == TLS_RW_NEED_WRITE) {
            continue;
        }
        if (r == TLS_RW_NEED_READ) {
            npa_status prc = pump_net_in(env, ctx, tls, deadline, has_deadline);
            if (prc != NPA_OK) {
                result = prc;
                break;
            }
            if (tls->peer_eof) {
                result = NPA_IO;
                break;
            }
            continue;
        }
        result = (r == TLS_STEP_CERT_ERROR) ? NPA_DENIED : NPA_IO;
        break;
    }

    (*env)->DeleteLocalRef(env, arr);
    release_env(detach);
    return result;
}

npa_status npa_tls_read(nopen_api_ctx_t *ctx, npa_tls_conn *tls,
                        void *buf, size_t cap, uint32_t timeout_ms, size_t *done) {
    if (!ctx || !tls || tls->id <= 0 || !done || (!buf && cap)) return NPA_INVALID;
    *done = 0;
    if (npa_cancelled(ctx)) return NPA_CANCELLED;
    if (cap == 0) return NPA_OK;

    bool detach = false;
    JNIEnv *env = acquire_env(&detach);
    if (!env) return NPA_IO;

    bool has_deadline = timeout_ms > 0;
    uint64_t deadline = has_deadline ? npa_plat_now_ms() + timeout_ms : 0;
    size_t want = cap > 16384u ? 16384u : cap;

    jbyteArray out_arr = (*env)->NewByteArray(env, (jsize)want);
    if (!out_arr) {
        (*env)->ExceptionClear(env);
        release_env(detach);
        return NPA_NOMEM;
    }

    npa_status result = NPA_IO;
    for (;;) {
        if (npa_cancelled(ctx)) {
            result = NPA_CANCELLED;
            break;
        }
        (void)flush_net_out(env, ctx, tls, deadline, has_deadline);
        jint r = (*env)->CallStaticIntMethod(env, g_tls_class, g_unwrap_plaintext, tls->id, out_arr);
        if ((*env)->ExceptionCheck(env)) {
            (*env)->ExceptionClear(env);
            result = NPA_IO;
            break;
        }
        (void)flush_net_out(env, ctx, tls, deadline, has_deadline);
        if (r > 0) {
            (*env)->GetByteArrayRegion(env, out_arr, 0, r, (jbyte *)buf);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionClear(env);
                result = NPA_IO;
                break;
            }
            *done = (size_t)r;
            result = NPA_OK;
            break;
        }
        if (r == 0) {
            /* Clean TLS close_notify received. */
            tls->peer_eof = true;
            *done = 0;
            result = NPA_OK;
            break;
        }
        if (r == TLS_RW_NEED_WRITE) {
            npa_status frc = flush_net_out(env, ctx, tls, deadline, has_deadline);
            if (frc != NPA_OK) {
                result = frc;
                break;
            }
            continue;
        }
        if (r == TLS_RW_NEED_READ) {
            /* F1: TCP EOF without TLS close_notify is an unclean truncation error (NPA_IO). */
            if (tls->peer_eof) {
                result = NPA_IO;
                break;
            }
            npa_status prc = pump_net_in(env, ctx, tls, deadline, has_deadline);
            if (prc != NPA_OK) {
                result = prc;
                break;
            }
            if (tls->peer_eof) {
                result = NPA_IO;
                break;
            }
            continue;
        }
        result = (r == TLS_STEP_CERT_ERROR) ? NPA_DENIED : NPA_IO;
        break;
    }

    (*env)->DeleteLocalRef(env, out_arr);
    release_env(detach);
    return result;
}

bool npa_tls_has_pending(const npa_tls_conn *tls) {
    if (!tls || tls->id <= 0) return false;
    bool detach = false;
    JNIEnv *env = acquire_env(&detach);
    if (!env) return false;
    jboolean pending = (*env)->CallStaticBooleanMethod(env, g_tls_class, g_has_pending, tls->id);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        pending = JNI_FALSE;
    }
    release_env(detach);
    return pending == JNI_TRUE;
}

static void best_effort_flush_close(JNIEnv *env, npa_tls_conn *tls) {
    jbyteArray tmp = (*env)->NewByteArray(env, (jsize)sizeof(tls->out_buf));
    if (!tmp) {
        (*env)->ExceptionClear(env);
        return;
    }
    for (int iter = 0; iter < 8; ++iter) {
        if (tls->out_pos == tls->out_len) {
            tls->out_pos = 0;
            tls->out_len = 0;
            jint n = (*env)->CallStaticIntMethod(env, g_tls_class, g_drain_net_out, tls->id, tmp);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionClear(env);
                break;
            }
            if (n <= 0) break;
            (*env)->GetByteArrayRegion(env, tmp, 0, n, (jbyte *)tls->out_buf);
            if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionClear(env);
                break;
            }
            tls->out_len = (size_t)n;
        }
        size_t sent = 0;
        npa_status rc = npa_plat_send_nb(tls->sock, tls->out_buf + tls->out_pos,
                                         tls->out_len - tls->out_pos, &sent);
        if (rc != NPA_OK || sent == 0) break;
        tls->out_pos += sent;
    }
    (*env)->DeleteLocalRef(env, tmp);
}

void npa_tls_close(npa_tls_conn *tls) {
    if (!tls) return;
    bool detach = false;
    JNIEnv *env = acquire_env(&detach);
    if (env && tls->id > 0) {
        best_effort_flush_close(env, tls);
        (*env)->CallStaticVoidMethod(env, g_tls_class, g_begin_close, tls->id);
        (*env)->ExceptionClear(env);
        best_effort_flush_close(env, tls);
        (*env)->CallStaticVoidMethod(env, g_tls_class, g_destroy_engine, tls->id);
        (*env)->ExceptionClear(env);
    }
    release_env(detach);
    free(tls);
}
