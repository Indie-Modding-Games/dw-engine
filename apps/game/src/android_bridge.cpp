#include "android_bridge.hpp"

#include <optional>
#include <string>

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

namespace dwe::app::android {

#ifdef __ANDROID__

namespace {

// Calls a method of the activity that takes no string or one and answers "" when it worked, else
// the problem.
core::Result<void> answer(const char* name, const char* signature,
                          const std::optional<std::string>& argument = std::nullopt) {
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto* activity = static_cast<jobject>(SDL_GetAndroidActivity());
  if (env == nullptr || activity == nullptr) {
    return core::fail("the app's activity does not answer");
  }
  jclass type = env->GetObjectClass(activity);
  jmethodID method = env->GetMethodID(type, name, signature);
  bool ok = false;
  std::string problem;
  if (method != nullptr) {
    jstring text = argument ? env->NewStringUTF(argument->c_str()) : nullptr;
    jobject result = text != nullptr ? env->CallObjectMethod(activity, method, text)
                                     : env->CallObjectMethod(activity, method);
    if (env->ExceptionCheck() == 0) {
      ok = true;
      if (result != nullptr) {
        if (const char* chars = env->GetStringUTFChars(static_cast<jstring>(result), nullptr)) {
          problem = chars;
          env->ReleaseStringUTFChars(static_cast<jstring>(result), chars);
        }
      }
    }
    if (result != nullptr) {
      env->DeleteLocalRef(result);
    }
    if (text != nullptr) {
      env->DeleteLocalRef(text);
    }
  }
  if (env->ExceptionCheck() != 0) {
    env->ExceptionClear();
    ok = false;
  }
  env->DeleteLocalRef(type);
  env->DeleteLocalRef(activity);
  if (!ok) {
    return core::fail("the app's activity does not answer");
  }
  if (!problem.empty()) {
    return core::fail(problem);
  }
  return {};
}

} // namespace

core::Result<void> restartToLauncher() {
  return answer("restartToLauncher", "()Ljava/lang/String;");
}

core::Result<void> setPreferredRefreshRate(int hertz) {
  return answer("setPreferredRefreshRate", "(Ljava/lang/String;)Ljava/lang/String;",
                std::to_string(hertz));
}

#else

namespace {
core::Result<void> noActivity() {
  return core::fail("there is no Android activity on this platform");
}
} // namespace

core::Result<void> setPreferredRefreshRate(int /*hertz*/) {
  return noActivity();
}
core::Result<void> restartToLauncher() {
  return noActivity();
}

#endif

} // namespace dwe::app::android
