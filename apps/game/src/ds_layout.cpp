#include "ds_layout.hpp"

#include <algorithm>

#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#include <jni.h>
#endif

namespace dwe::app {

namespace {
constexpr float MinAngle = 30.0F;
// The DS format is on while the hinge is at or under this angle, and off (the game fills the
// window) above it: no animation. (Measured on the user's Pixel Fold: the sensor steps by 5°, the
// DS pose reads 145° and held as wide as it goes it reads 155°.)
constexpr float DsMaxAngle = 147.5F;
// Heights come in steps, so the game's targets are not made again at every pixel of the animation.
constexpr int Step = 16;
// A cover screen is not split: the window must be this wide (in pixels) to be a foldable's big
// screen.
constexpr int MinWidth = 1400;
// The hinge strip, as a share of the window's height.
constexpr float HingeShare = 0.045F;
} // namespace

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

float dsTarget(int width, int height, float angle) {
  if (angle < MinAngle || width < MinWidth || height <= width) {
    return 0.0F;
  }
  return angle <= DsMaxAngle ? 1.0F : 0.0F;
}

DsLayout dsLayout(int width, int height, float progress) {
  DsLayout layout;
  if (progress <= 0.0F || width <= 0 || height <= 0) {
    return layout;
  }
  layout.active = true;
  layout.progress = progress;
  const int hinge = std::max(8, static_cast<int>(static_cast<float>(height) * HingeShare));
  const int dsGame = (height - hinge) / 2;
  const int game =
      std::min(height, static_cast<int>(static_cast<float>(height) +
                                        static_cast<float>(dsGame - height) * progress));
  layout.gameHeight = std::min(height, ((game + Step / 2) / Step) * Step);
  layout.hingeHeight = static_cast<int>(static_cast<float>(hinge) * progress);
  layout.hingeTop = layout.gameHeight;
  layout.panelTop = layout.hingeTop + layout.hingeHeight;
  layout.panelHeight = std::max(0, height - layout.panelTop);
  return layout;
}

} // namespace dwe::app
