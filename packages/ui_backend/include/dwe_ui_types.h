/* dwe_ui_types.h - the contract's keys and descriptors, shared by dwe_ui_backend.h and the generated
 * dwe_ui_contract.h (apps/docs/modding/ui-api.md#ids-and-tiers). C99. */
#ifndef DWE_UI_TYPES_H
#define DWE_UI_TYPES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef DWE_UI_HAS_NAMES
#if defined(DWE_UI_PROFILE_PS1)
#define DWE_UI_HAS_NAMES 0
#else
#define DWE_UI_HAS_NAMES 1
#endif
#endif

#define DWE_UI_INDEX_UNBOUNDED 0u

/* What a value holds; ANY and TABLE are entries whose values only cross as STR (serialized). */
enum {
  DWE_UI_V_NONE = 0,
  DWE_UI_V_BOOL = 1,
  DWE_UI_V_INT = 2,
  DWE_UI_V_FIXED = 3,
  DWE_UI_V_TEXTKEY = 4,
  DWE_UI_V_ENUM = 5,
  DWE_UI_V_ASSET = 6,
  DWE_UI_V_F64 = 7,
  DWE_UI_V_STR = 8,
  DWE_UI_V_ANY = 9,
  DWE_UI_V_TABLE = 10
};
enum {
  DWE_UI_K_SETTING = 0,
  DWE_UI_K_COMMAND = 1,
  DWE_UI_K_OPTION = 2,
  DWE_UI_K_ARGUMENT = 3,
  DWE_UI_K_QUERY = 4,
  DWE_UI_K_ACTION = 5,
  DWE_UI_K_EVENT = 6,
  DWE_UI_K_REPORT = 7
};
enum { DWE_UI_RATE_FRAME = 0, DWE_UI_RATE_CHANGE = 1, DWE_UI_RATE_DEMAND = 2 };
enum { DWE_UI_TIER_T0 = 1, DWE_UI_TIER_T1 = 2, DWE_UI_TIER_T2 = 4, DWE_UI_TIER_T3 = 8 };

/* A contract entry and up to three placeholder indices (<n>, or an <id>'s index in its id set). */
typedef struct dwe_ui_key {
  uint16_t entry;
  uint16_t index[3];
} dwe_ui_key;

#if defined(DWE_UI_PROFILE_PS1)
typedef struct dwe_ui_entry_desc {
  uint16_t entry;
  uint8_t kind_rate_indices;
  uint8_t value_kind;
  uint8_t index_max[3];
  uint8_t screen;
} dwe_ui_entry_desc;
#define DWE_UI_DESC_KIND(desc) ((desc)->kind_rate_indices & 7u)
#define DWE_UI_DESC_RATE(desc) (((desc)->kind_rate_indices >> 3) & 3u)
#define DWE_UI_DESC_INDEX_COUNT(desc) (((desc)->kind_rate_indices >> 5) & 3u)
#else
typedef struct dwe_ui_entry_desc {
  uint16_t entry;
  uint8_t kind;
  uint8_t value_kind;
  uint8_t index_count;
  uint8_t rate;
  uint16_t index_max[3];
  uint16_t screen;
  uint16_t tiers;
#if DWE_UI_HAS_NAMES
  const char* name;
#endif
} dwe_ui_entry_desc;
#define DWE_UI_DESC_KIND(desc) ((desc)->kind)
#define DWE_UI_DESC_RATE(desc) ((desc)->rate)
#define DWE_UI_DESC_INDEX_COUNT(desc) ((desc)->index_count)
#endif

/* The generated table of every entry (dwe_ui_contract_table); host and backend agree on its hash. */
typedef struct dwe_ui_contract {
  uint32_t size;
  uint32_t hash;
  uint32_t entry_count;
  const dwe_ui_entry_desc* entries;
#if DWE_UI_HAS_NAMES
  uint32_t screen_count;
  const char* const* screens;
#endif
} dwe_ui_contract;

#ifdef __cplusplus
}
#endif

#endif /* DWE_UI_TYPES_H */
