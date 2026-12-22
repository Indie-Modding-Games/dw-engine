// The recording backend as a shared library: the entry a host looks for in the file a UI pack
// names.
#include "RecordingBackend.hpp"

extern "C" DWE_UI_API int dwe_ui_backend_entry(std::uint32_t host_abi, const dwe_ui_host* host,
                                               const dwe_ui_backend_api** out, char* error,
                                               std::uint32_t error_cap) {
  return dwe_ui_backend_entry_recording(host_abi, host, out, error, error_cap);
}
