#pragma once

namespace dwe::app::android {

// A method of DweActivity.java, by its name and JNI signature.
struct ActivityMethod {
  const char* name = nullptr;
  const char* signature = nullptr;
};

} // namespace dwe::app::android
