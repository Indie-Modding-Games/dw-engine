/* dwe_ui_backend.h under the T0 profile (DWE_UI_PROFILE_PS1): no doubles, no strings, 8-byte values. */
#include "dwe_ui_backend.h"

#define DWE_UI_CHECK(name, holds) typedef char dwe_ui_check_##name[(holds) ? 1 : -1]

DWE_UI_CHECK(t0_value_bytes, sizeof(dwe_ui_value) == 8);
DWE_UI_CHECK(t0_field_bytes, sizeof(dwe_ui_field) == 16);
DWE_UI_CHECK(t0_no_f64, DWE_UI_HAS_F64 == 0);

unsigned dwe_ui_backend_c99_t0(void);

unsigned dwe_ui_backend_c99_t0(void) {
  dwe_ui_value value;
  value.kind = DWE_UI_V_INT;
  value.flags = 0;
  value.aux = 0;
  value.v.i = 7;
  return (unsigned)value.v.i;
}
