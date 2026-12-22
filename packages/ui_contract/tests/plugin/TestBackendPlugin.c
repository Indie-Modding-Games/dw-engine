/* A backend as a shared library in plain C99, for the plugin tests of BackendChoiceTests.cpp: it
 * shows nothing, draws nothing and names itself "test_plugin". Built a second time with another
 * contract hash (DWE_TEST_PLUGIN_HASH), which a host must refuse. */
#include <stdlib.h>

#include "dwe_ui_backend.h"

#ifndef DWE_TEST_PLUGIN_HASH
#define DWE_TEST_PLUGIN_HASH 0u
#endif

struct dwe_ui_backend {
  int frames;
};

static int noEvent(dwe_ui_backend* backend, const dwe_ui_event* event) {
  (void)backend;
  (void)event;
  return 0;
}

static void tick(dwe_ui_backend* backend, const uint8_t* steps, uint32_t count, uint32_t device,
                 double seconds) {
  (void)backend;
  (void)steps;
  (void)count;
  (void)device;
  (void)seconds;
}

static void settingsChanged(dwe_ui_backend* backend, const dwe_ui_key* keys, uint32_t count) {
  (void)backend;
  (void)keys;
  (void)count;
}

static uint32_t fireEvent(dwe_ui_backend* backend, dwe_ui_key event, const dwe_ui_field* fields,
                          uint32_t count) {
  (void)backend;
  (void)event;
  (void)fields;
  (void)count;
  return 0;
}

static void update(dwe_ui_backend* backend, double seconds) {
  (void)seconds;
  ++backend->frames;
}

static int drawList(dwe_ui_backend* backend, dwe_ui_draw_list* out) {
  (void)backend;
  out->size = sizeof(dwe_ui_draw_list);
  out->count = 0;
  out->draws = NULL;
  return 1;
}

static int no(const dwe_ui_backend* backend) {
  (void)backend;
  return 0;
}

static void directionsFree(dwe_ui_backend* backend, int free_directions) {
  (void)backend;
  (void)free_directions;
}

static uint32_t promptActions(const dwe_ui_backend* backend, uint8_t* out, uint32_t cap) {
  (void)backend;
  (void)out;
  (void)cap;
  return 0;
}

static int editingField(const dwe_ui_backend* backend, dwe_ui_rect* out) {
  (void)backend;
  (void)out;
  return 0;
}

static const dwe_ui_frame_api Frame = {sizeof(dwe_ui_frame_api), noEvent, tick, settingsChanged,
                                       fireEvent, update, drawList, no, no, directionsFree,
                                       promptActions, editingField};

static int open(dwe_ui_backend* backend, uint32_t screen, int modal, const dwe_ui_field* args,
                uint32_t count) {
  (void)backend;
  (void)screen;
  (void)modal;
  (void)args;
  (void)count;
  return 0;
}

static void screenCall(dwe_ui_backend* backend, uint32_t screen) {
  (void)backend;
  (void)screen;
}

static int isOpen(const dwe_ui_backend* backend, uint32_t screen) {
  (void)backend;
  (void)screen;
  return 0;
}

static void menuShut(dwe_ui_backend* backend, int shut) {
  (void)backend;
  (void)shut;
}

static const dwe_ui_screen_api Screens = {sizeof(dwe_ui_screen_api), open, screenCall, isOpen,
                                          screenCall, menuShut};

static int create(const dwe_ui_host* host, const dwe_ui_create* config, dwe_ui_backend** out,
                  char* error, uint32_t error_cap) {
  (void)host;
  (void)config;
  (void)error;
  (void)error_cap;
  *out = calloc(1, sizeof(dwe_ui_backend));
  return *out != NULL;
}

static void destroy(dwe_ui_backend* backend) {
  free(backend);
}

static const dwe_ui_backend_api Table = {
    sizeof(dwe_ui_backend_api),
    {sizeof(dwe_ui_backend_info), DWE_UI_ABI, "test_plugin", "1.0.0",
     {{0, 0, 0}, {65535, 0, 0}}, DWE_TEST_PLUGIN_HASH, 0, 0, 0},
    create,
    destroy,
    &Frame,
    &Screens,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL,
    NULL};

DWE_UI_API int dwe_ui_backend_entry(uint32_t host_abi, const dwe_ui_host* host,
                                    const dwe_ui_backend_api** out, char* error,
                                    uint32_t error_cap) {
  (void)host;
  if ((host_abi >> 16) != DWE_UI_ABI_MAJOR) {
    if (error != NULL && error_cap > 0) {
      error[0] = '\0';
    }
    return 1;
  }
  *out = &Table;
  return 0;
}
