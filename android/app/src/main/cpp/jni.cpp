// SPDX-License-Identifier: GPL-3.0-or-later
// The Kotlin object io.github.one_2.tranceradio.Native. In a JNI name "_1" stands for "_".
#include <jni.h>
#include <stdlib.h>

#include <exception>
#include <string>

#include "session.h"

#define NATIVE(type, name) extern "C" JNIEXPORT type JNICALL Java_io_github_one_12_tranceradio_Native_##name

NATIVE(jobjectArray, stations)(JNIEnv* env, jobject) {
    const auto& all = radio::profiles();
    jobjectArray out = env->NewObjectArray(static_cast<jsize>(all.size()), env->FindClass("java/lang/String"), nullptr);
    for (size_t i = 0; i < all.size(); ++i) {
        jstring title = env->NewStringUTF(radio::station_title(all[i].name).c_str());
        env->SetObjectArrayElement(out, static_cast<jsize>(i), title);
        env->DeleteLocalRef(title);
    }
    return out;
}

// 0 = cannot start. `cache` is where the drum samples are written: Android has no /tmp.
NATIVE(jlong, create)(JNIEnv* env, jobject, jlong seed, jint station, jstring cache) {
    const char* dir = env->GetStringUTFChars(cache, nullptr);
    setenv("TMPDIR", dir, 1);
    env->ReleaseStringUTFChars(cache, dir);
    try {
        std::string error;
        if (!radio::check_profiles(error)) return 0;
        const int count = static_cast<int>(radio::profiles().size());
        return reinterpret_cast<jlong>(new app::Session(static_cast<uint64_t>(seed),
                                                        station >= 0 && station < count ? station : 0));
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

NATIVE(void, setStation)(JNIEnv*, jobject, jlong session, jint station) {
    reinterpret_cast<app::Session*>(session)->set_station(station);
}

NATIVE(void, destroy)(JNIEnv*, jobject, jlong session) { delete reinterpret_cast<app::Session*>(session); }

NATIVE(jfloat, opening)(JNIEnv*, jobject, jlong heard) { return app::opening(heard); }
