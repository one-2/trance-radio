// SPDX-License-Identifier: GPL-3.0-or-later
// The Kotlin object io.github.one_2.tranceradio.Native. In a JNI name "_1" stands for "_".
#include <jni.h>
#include <stdlib.h>
#include <string.h>

#include <exception>
#include <string>

#include "session.h"

#define NATIVE(type, name) extern "C" JNIEXPORT type JNICALL Java_io_github_one_12_tranceradio_Native_##name

NATIVE(jobjectArray, stations)(JNIEnv* env, jobject) {
    const auto& all = radio::profiles();
    const jsize count = static_cast<jsize>(all.size()) - radio::FIRST_STATION;
    jobjectArray out = env->NewObjectArray(count, env->FindClass("java/lang/String"), nullptr);
    for (size_t i = radio::FIRST_STATION; i < all.size(); ++i) {
        jstring title = env->NewStringUTF(radio::station_title(all[i].name).c_str());
        env->SetObjectArrayElement(out, static_cast<jsize>(i) - radio::FIRST_STATION, title);
        env->DeleteLocalRef(title);
    }
    return out;
}

NATIVE(jobjectArray, links)(JNIEnv* env, jobject) {
    const auto& all = radio::profiles();
    const jsize count = (static_cast<jsize>(all.size()) - radio::FIRST_STATION) * 2;
    jobjectArray out = env->NewObjectArray(count, env->FindClass("java/lang/String"), nullptr);
    for (jsize i = 0; i < count; ++i) {
        const radio::Profile& p = all[static_cast<size_t>(i / 2 + radio::FIRST_STATION)];
        jstring text = env->NewStringUTF((i % 2 ? p.linkText : p.link).c_str());
        env->SetObjectArrayElement(out, i, text);
        env->DeleteLocalRef(text);
    }
    return out;
}

// 0 = cannot start. `since` is the seconds since the app loaded: the station is that far past its start
// point. `cache` is where the drum samples are written: Android has no /tmp.
NATIVE(jlong, create)(JNIEnv* env, jobject, jlong seed, jint station, jdouble since, jstring cache) {
    const char* dir = env->GetStringUTFChars(cache, nullptr);
    setenv("TMPDIR", dir, 1);
    env->ReleaseStringUTFChars(cache, dir);
    try {
        std::string error;
        if (!radio::check_profiles(error)) return 0;
        const int count = static_cast<int>(radio::profiles().size()) - radio::FIRST_STATION;
        const int profile = (station >= 0 && station < count ? station : 0) + radio::FIRST_STATION;
        const int64_t from = radio::station_start(static_cast<uint64_t>(seed), profile) +
                             static_cast<int64_t>(since * radio::RATE);
        return reinterpret_cast<jlong>(new app::Session(static_cast<uint64_t>(seed), profile, from));
    } catch (const std::exception&) {
        return 0;
    }
}

// `out` holds app::CHUNK stereo frames.
NATIVE(void, render)(JNIEnv* env, jobject, jlong session, jfloatArray out) {
    static float audio[app::CHUNK * 2];
    if (env->GetArrayLength(out) < app::CHUNK * 2) return;
    reinterpret_cast<app::Session*>(session)->render(audio);
    env->SetFloatArrayRegion(out, 0, app::CHUNK * 2, audio);
}

NATIVE(void, destroy)(JNIEnv*, jobject, jlong session) { delete reinterpret_cast<app::Session*>(session); }

NATIVE(jfloat, opening)(JNIEnv*, jobject, jlong heard) { return app::opening(heard); }

// Width, height, then x, y, w, h of each button in face::Button's order.
NATIVE(jintArray, faceLayout)(JNIEnv* env, jobject, jboolean wide) {
    const face::Layout& l = face::layout(wide);
    jint values[2 + 4 * face::BUTTONS] = {l.width, l.height};
    for (int i = 0; i < face::BUTTONS; ++i) {
        const face::Rect& r = l.buttons[i];
        const jint v[4] = {r.x, r.y, r.w, r.h};
        memcpy(values + 2 + i * 4, v, sizeof v);
    }
    jintArray out = env->NewIntArray(2 + 4 * face::BUTTONS);
    env->SetIntArrayRegion(out, 0, 2 + 4 * face::BUTTONS, values);
    return out;
}

// Draws into a direct buffer of width x height x 4 bytes, which is what Bitmap.copyPixelsFromBuffer
// takes for ARGB_8888. The screen's thread only.
NATIVE(void, faceDraw)(JNIEnv* env, jobject, jobject buffer, jlong heard, jboolean playing, jint station, jint bank,
                       jint mode, jint pressed, jdouble seconds, jboolean wide) {
    static face::HeadUnit unit;
    const face::Layout& l = face::layout(wide);
    const jlong size = static_cast<jlong>(l.width) * l.height * 4;
    void* to = env->GetDirectBufferAddress(buffer);
    if (!to || env->GetDirectBufferCapacity(buffer) < size) return;
    memcpy(to, app::draw_unit(unit, heard, playing, station, bank, mode, static_cast<uint32_t>(pressed), seconds, wide),
           static_cast<size_t>(size));
}
