#include "device_sensors.hpp"

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

namespace dwe::app::android {

float foldAngle() {
#ifdef __ANDROID__
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto* activity = static_cast<jobject>(SDL_GetAndroidActivity());
  if (env == nullptr || activity == nullptr) {
    return -1.0F;
  }
  float angle = -1.0F;
  jclass type = env->GetObjectClass(activity);
  if (jmethodID method = env->GetMethodID(type, "foldAngle", "()F"); method != nullptr) {
    angle = env->CallFloatMethod(activity, method);
  }
  if (env->ExceptionCheck() != 0) {
    env->ExceptionClear();
    angle = -1.0F;
  }
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
  return angle;
#else
  return -1.0F;
#endif
}

int deviceShakeCount() {
#ifdef __ANDROID__
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto* activity = static_cast<jobject>(SDL_GetAndroidActivity());
  if (env == nullptr || activity == nullptr) {
    return 0;
  }
  int count = 0;
  jclass type = env->GetObjectClass(activity);
  if (jmethodID method = env->GetMethodID(type, "shakeCount", "()I"); method != nullptr) {
    count = env->CallIntMethod(activity, method);
  }
  if (env->ExceptionCheck() != 0) {
    env->ExceptionClear();
    count = 0;
  }
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
  return count;
#else
  return 0;
#endif
}

int batteryState() {
#ifdef __ANDROID__
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto* activity = static_cast<jobject>(SDL_GetAndroidActivity());
  if (env == nullptr || activity == nullptr) {
    return -1;
  }
  int state = -1;
  jclass type = env->GetObjectClass(activity);
  if (jmethodID method = env->GetMethodID(type, "batteryState", "()I"); method != nullptr) {
    state = env->CallIntMethod(activity, method);
  }
  if (env->ExceptionCheck() != 0) {
    env->ExceptionClear();
    state = -1;
  }
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
  return state;
#else
  return -1;
#endif
}

} // namespace dwe::app::android
