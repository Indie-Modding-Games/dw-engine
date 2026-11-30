#include "android_bridge.hpp"

#include <dwe/assets/file_system.hpp>

#include <atomic>
#include <string>
#include <vector>

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

namespace dwe::app::android {

#ifdef __ANDROID__

namespace {

// The activity and its JNI environment for one call, released with it.
class ActivityCall {
public:
  ActivityCall()
      : env_{static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv())},
        activity_{static_cast<jobject>(SDL_GetAndroidActivity())} {}
  ActivityCall(const ActivityCall&) = delete;
  ActivityCall& operator=(const ActivityCall&) = delete;
  ~ActivityCall() {
    if (env_ != nullptr && activity_ != nullptr) {
      env_->DeleteLocalRef(activity_);
    }
  }

  [[nodiscard]] bool ready() const { return env_ != nullptr && activity_ != nullptr; }

  // Calls a method of the activity that takes strings and gives a string (null gives empty).
  // `ok` is false when the method does not exist or threw.
  std::string call(const char* name, const char* signature,
                   const std::vector<std::string>& arguments, bool& ok) {
    ok = false;
    if (!ready()) {
      return {};
    }
    jclass type = env_->GetObjectClass(activity_);
    jmethodID method = env_->GetMethodID(type, name, signature);
    std::string result;
    if (method != nullptr) {
      std::vector<jstring> strings;
      for (const std::string& text : arguments) {
        strings.push_back(env_->NewStringUTF(text.c_str()));
      }
      jobject answer = nullptr;
      switch (arguments.size()) {
      case 0:
        answer = env_->CallObjectMethod(activity_, method);
        break;
      case 1:
        answer = env_->CallObjectMethod(activity_, method, strings[0]);
        break;
      default:
        answer = env_->CallObjectMethod(activity_, method, strings[0], strings[1]);
        break;
      }
      if (env_->ExceptionCheck() == 0) {
        ok = true;
        if (answer != nullptr) {
          const char* chars = env_->GetStringUTFChars(static_cast<jstring>(answer), nullptr);
          if (chars != nullptr) {
            result = chars;
            env_->ReleaseStringUTFChars(static_cast<jstring>(answer), chars);
          }
        }
      }
      if (answer != nullptr) {
        env_->DeleteLocalRef(answer);
      }
      for (jstring text : strings) {
        env_->DeleteLocalRef(text);
      }
    }
    if (env_->ExceptionCheck() != 0) {
      env_->ExceptionClear();
      ok = false;
    }
    env_->DeleteLocalRef(type);
    return result;
  }

private:
  JNIEnv* env_;
  jobject activity_;
};

// The activity's copy and share methods answer "" when they worked, else the problem.
core::Result<void> answer(const char* name, const char* signature,
                          const std::vector<std::string>& arguments) {
  ActivityCall activity;
  bool ok = false;
  const std::string problem = activity.call(name, signature, arguments, ok);
  if (!ok) {
    return core::fail("the app's activity does not answer");
  }
  if (!problem.empty()) {
    return core::fail(problem);
  }
  return {};
}

constexpr const char* TwoStrings = "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;";

} // namespace

core::Result<void> copyUriToFile(std::string_view uri, const std::filesystem::path& file) {
  return answer("copyUriToFile", TwoStrings, {std::string{uri}, assets::pathText(file)});
}

core::Result<void> copyFileToUri(const std::filesystem::path& file, std::string_view uri) {
  return answer("copyFileToUri", TwoStrings, {assets::pathText(file), std::string{uri}});
}

std::string collectLogcat() {
  ActivityCall activity;
  bool ok = false;
  std::string text = activity.call("collectLogcat", "()Ljava/lang/String;", {}, ok);
  return ok ? text : std::string{};
}

std::string deviceSummary() {
  ActivityCall activity;
  bool ok = false;
  std::string text = activity.call("deviceSummary", "()Ljava/lang/String;", {}, ok);
  return ok ? text : std::string{};
}

core::Result<void> shareText(std::string_view subject, std::string_view text) {
  return answer("shareText", TwoStrings, {std::string{subject}, std::string{text}});
}

namespace {
std::atomic<bool>& notificationRequest() {
  static std::atomic<bool> pending{false};
  return pending;
}

void SDLCALL onNotificationAnswer(void* /*userdata*/, const char* /*permission*/,
                                  bool /*granted*/) {
  notificationRequest() = false;
}
} // namespace

bool notificationsAllowed() {
  ActivityCall activity;
  bool ok = false;
  const std::string text = activity.call("notificationsAllowed", "()Ljava/lang/String;", {}, ok);
  return ok && text == "yes";
}

bool requestNotificationPermission() {
  if (notificationRequest().exchange(true)) {
    return true;
  }
  if (!SDL_RequestAndroidPermission("android.permission.POST_NOTIFICATIONS", onNotificationAnswer,
                                    nullptr)) {
    notificationRequest() = false;
    return false;
  }
  return true;
}

bool notificationRequestPending() {
  return notificationRequest();
}

core::Result<void> restartToLauncher() {
  return answer("restartToLauncher", "()Ljava/lang/String;", {});
}

core::Result<void> openNotificationSettings() {
  return answer("openNotificationSettings", "()Ljava/lang/String;", {});
}

core::Result<void> setPreferredRefreshRate(int hertz) {
  return answer("setPreferredRefreshRate", "(Ljava/lang/String;)Ljava/lang/String;",
                {std::to_string(hertz)});
}

#else

namespace {
core::Result<void> noActivity() {
  return core::fail("there is no Android activity on this platform");
}
} // namespace

core::Result<void> copyUriToFile(std::string_view /*uri*/, const std::filesystem::path& /*file*/) {
  return noActivity();
}
core::Result<void> copyFileToUri(const std::filesystem::path& /*file*/, std::string_view /*uri*/) {
  return noActivity();
}
std::string collectLogcat() {
  return {};
}
std::string deviceSummary() {
  return {};
}
core::Result<void> shareText(std::string_view /*subject*/, std::string_view /*text*/) {
  return noActivity();
}
core::Result<void> setPreferredRefreshRate(int /*hertz*/) {
  return noActivity();
}
bool notificationsAllowed() {
  return false;
}
bool requestNotificationPermission() {
  return false;
}
bool notificationRequestPending() {
  return false;
}
core::Result<void> openNotificationSettings() {
  return noActivity();
}
core::Result<void> restartToLauncher() {
  return noActivity();
}

#endif

} // namespace dwe::app::android
