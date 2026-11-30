#include "haptics.hpp"

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

namespace dwe::app::android {

void hapticTick() {
#ifdef __ANDROID__
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto* activity = static_cast<jobject>(SDL_GetAndroidActivity());
  if (env == nullptr || activity == nullptr) {
    return;
  }
  jclass type = env->GetObjectClass(activity);
  if (jmethodID method = env->GetMethodID(type, "tick", "()V"); method != nullptr) {
    env->CallVoidMethod(activity, method);
  }
  if (env->ExceptionCheck() != 0) {
    env->ExceptionClear();
  }
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
#endif
}

} // namespace dwe::app::android
