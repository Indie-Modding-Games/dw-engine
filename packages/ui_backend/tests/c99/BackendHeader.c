/* dwe_ui_backend.h and dwe_ui_documents.h as plain C99 on the desktop profile: the layouts the host
 * and every backend share. */
#include "dwe_ui_backend.h"
#include "dwe_ui_documents.h"

#define DWE_UI_CHECK(name, holds) typedef char dwe_ui_check_##name[(holds) ? 1 : -1]

DWE_UI_CHECK(key_bytes, sizeof(dwe_ui_key) == 8);
DWE_UI_CHECK(value_bytes, sizeof(dwe_ui_value) == 8 + 2 * sizeof(void*));
DWE_UI_CHECK(value_union, offsetof(dwe_ui_value, v) == 8);
DWE_UI_CHECK(vertex_bytes, sizeof(dwe_ui_vertex) == 20);
DWE_UI_CHECK(vertex_colour, offsetof(dwe_ui_vertex, rgba) == 8);
DWE_UI_CHECK(vertex_uv, offsetof(dwe_ui_vertex, u) == 12);
DWE_UI_CHECK(draw_scissor, offsetof(dwe_ui_draw, scissor) == 40);
DWE_UI_CHECK(draw_xform4, offsetof(dwe_ui_draw, xform4) == 64);
DWE_UI_CHECK(draw_list_draws, offsetof(dwe_ui_draw_list, draws) == 8);
DWE_UI_CHECK(host_user, offsetof(dwe_ui_host, user) == 16);
DWE_UI_CHECK(abi_one, DWE_UI_ABI == 0x10008u);
DWE_UI_CHECK(slice_bytes, sizeof(dwe_ui_slice) == 2 * sizeof(void*));
DWE_UI_CHECK(result_bytes, sizeof(dwe_ui_result) == 12);
DWE_UI_CHECK(result_field_bytes,
             sizeof(dwe_ui_result_field) == 12 + sizeof(void*) + (sizeof(void*) == 8 ? 4 : 0));
DWE_UI_CHECK(rect_f_bytes, sizeof(dwe_ui_rect_f) == 16);

unsigned dwe_ui_backend_c99_desktop(void);

unsigned dwe_ui_backend_c99_desktop(void) {
  dwe_ui_value value;
  value.kind = DWE_UI_V_STR;
  value.flags = 0;
  value.aux = 0;
  value.v.s.data = "probe";
  value.v.s.len = 5u;
  return (unsigned)(value.v.s.len + sizeof(dwe_ui_backend_api) - sizeof(dwe_ui_backend_api));
}
