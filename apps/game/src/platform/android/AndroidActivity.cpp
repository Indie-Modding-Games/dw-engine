#include "platform/android/AndroidActivity.hpp"

#include <string>

#include "core/ui/Messages.hpp"

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>

#include <array>
#include <compare>
#include <map>
#include <mutex>
#include <type_traits>
#include <utility>
#include <vector>
#endif

namespace dwe::app::android {

#ifdef __ANDROID__

namespace {

std::unexpected<core::Error> activityDoesNotAnswer() {
  return core::fail(std::string{messages::ActivityDoesNotAnswer});
}

class LocalRef {
public:
  LocalRef(JNIEnv* env, jobject ref) : env_(env), ref_(ref) {}
  LocalRef(const LocalRef&) = delete;
  LocalRef& operator=(const LocalRef&) = delete;
  LocalRef(LocalRef&& other) noexcept
      : env_(other.env_), ref_(std::exchange(other.ref_, nullptr)) {}
  LocalRef& operator=(LocalRef&&) = delete;
  ~LocalRef() {
    if (env_ != nullptr && ref_ != nullptr) {
      env_->DeleteLocalRef(ref_);
    }
  }

  [[nodiscard]] jobject get() const { return ref_; }

private:
  JNIEnv* env_;
  jobject ref_;
};

struct MethodKey {
  std::string name;
  std::string signature;
  auto operator<=>(const MethodKey&) const = default;
};

// The activity's class as a global reference and the ids of its methods already found: both stay
// valid on every thread for the process's life. The JNIEnv does not: it is asked for each call.
class ActivityMethods {
public:
  jmethodID find(JNIEnv* env, jobject activity, const ActivityMethod& method) {
    const std::scoped_lock lock{mutex_};
    if (type_ == nullptr) {
      const LocalRef type{env, env->GetObjectClass(activity)};
      type_ = static_cast<jclass>(env->NewGlobalRef(type.get()));
      if (type_ == nullptr) {
        env->ExceptionClear();
        return nullptr;
      }
    }
    MethodKey key{.name = method.name, .signature = method.signature};
    if (const auto found = methods_.find(key); found != methods_.end()) {
      return found->second;
    }
    jmethodID id = env->GetMethodID(type_, method.name, method.signature);
    if (id == nullptr) {
      env->ExceptionClear();
      return nullptr;
    }
    methods_.emplace(std::move(key), id);
    return id;
  }

private:
  std::mutex mutex_;
  jclass type_ = nullptr;
  std::map<MethodKey, jmethodID> methods_;
};

ActivityMethods& activityMethods() {
  static ActivityMethods methods;
  return methods;
}

bool threw(JNIEnv* env) {
  if (env->ExceptionCheck() == JNI_FALSE) {
    return false;
  }
  env->ExceptionClear();
  return true;
}

jvalue jniValue(JNIEnv* env, const std::string& text, std::vector<LocalRef>& held) {
  held.emplace_back(env, env->NewStringUTF(text.c_str()));
  return jvalue{.l = held.back().get()};
}

std::string textOf(JNIEnv* env, jobject string) {
  if (string == nullptr) {
    return {};
  }
  const auto text = static_cast<jstring>(string);
  const char* chars = env->GetStringUTFChars(text, nullptr);
  if (chars == nullptr) {
    return {};
  }
  std::string copy{chars};
  env->ReleaseStringUTFChars(text, chars);
  return copy;
}

template <typename R>
core::Result<R> invoke(JNIEnv* env, jobject activity, jmethodID method, jvalue* args) {
  if constexpr (std::is_void_v<R>) {
    env->CallVoidMethodA(activity, method, args);
    if (threw(env)) {
      return activityDoesNotAnswer();
    }
    return {};
  } else if constexpr (std::is_same_v<R, float>) {
    const jfloat value = env->CallFloatMethodA(activity, method, args);
    if (threw(env)) {
      return activityDoesNotAnswer();
    }
    return value;
  } else if constexpr (std::is_same_v<R, int>) {
    const jint value = env->CallIntMethodA(activity, method, args);
    if (threw(env)) {
      return activityDoesNotAnswer();
    }
    return value;
  } else {
    static_assert(std::is_same_v<R, std::string>);
    const LocalRef result{env, env->CallObjectMethodA(activity, method, args)};
    if (threw(env)) {
      return activityDoesNotAnswer();
    }
    return textOf(env, result.get());
  }
}

} // namespace

template <typename R, typename... Args>
core::Result<R> callActivity(const ActivityMethod& method, const Args&... args) {
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  if (env == nullptr) {
    return activityDoesNotAnswer();
  }
  const LocalRef activity{env, static_cast<jobject>(SDL_GetAndroidActivity())};
  if (activity.get() == nullptr) {
    return activityDoesNotAnswer();
  }
  jmethodID id = activityMethods().find(env, activity.get(), method);
  if (id == nullptr) {
    return activityDoesNotAnswer();
  }
  std::vector<LocalRef> held;
  held.reserve(sizeof...(Args));
  std::array<jvalue, sizeof...(Args)> values{jniValue(env, args, held)...};
  if (threw(env)) {
    return activityDoesNotAnswer();
  }
  return invoke<R>(env, activity.get(), id, values.data());
}

#else

template <typename R, typename... Args>
core::Result<R> callActivity(const ActivityMethod& /*method*/, const Args&... /*args*/) {
  return core::fail(std::string{messages::NoAndroidActivity});
}

#endif

template core::Result<void> callActivity<void>(const ActivityMethod&);
template core::Result<float> callActivity<float>(const ActivityMethod&);
template core::Result<int> callActivity<int>(const ActivityMethod&);
template core::Result<std::string> callActivity<std::string>(const ActivityMethod&);
template core::Result<std::string> callActivity<std::string, std::string>(const ActivityMethod&,
                                                                          const std::string&);

} // namespace dwe::app::android
