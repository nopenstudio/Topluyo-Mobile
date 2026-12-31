#ifndef NOPEN_ANDROID_SCRIPT_HOST_H
#define NOPEN_ANDROID_SCRIPT_HOST_H

#include <jni.h>
#include <stdbool.h>
#include "nopen_embed.h"

typedef struct {
    JNIEnv *env;
    jobject callbacks;
    jmethodID invoke;
} android_script_host;

bool android_script_register(nopen_runtime_t *, android_script_host *, JNIEnv *, jobject);
#endif
