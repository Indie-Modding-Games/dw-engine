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
/* What a result or one of its fields is: missing at times, a list, a list whose first index is 0. */
enum { DWE_UI_RESULT_OPTIONAL = 1, DWE_UI_RESULT_LIST = 2, DWE_UI_RESULT_FROM_ZERO = 4 };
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

#if DWE_UI_HAS_NAMES
/* The identifiers an <id> placeholder takes, its index in a key: a closed list, or an open set the
 * host fills as the game names them, up to max (count grows; the values already there stay put). */
typedef struct dwe_ui_id_set {
  const char* name;
  uint32_t count;
  uint32_t max;
  const char* const* values;
} dwe_ui_id_set;
/* The id sets of an entry with an <id> or an ENUM value: the index + 1 of each placeholder's, 0 for
 * a <n>, and of the value's, 0 when it is no enum. */
typedef struct dwe_ui_entry_sets {
  uint16_t entry;
  uint8_t sets[3];
  uint8_t value_set; /* ABI 1.3 */
} dwe_ui_entry_sets;
/* A field of a result: a value, a record with fields of its own (DWE_UI_V_TABLE) or a list of
 * either, with room for at most that many (0 when it has no stated limit). */
typedef struct dwe_ui_result_field {
  const char* name;
  uint8_t value_kind;
  uint8_t flags; /* DWE_UI_RESULT_* */
  uint8_t id_set; /* an ENUM's id set: its index + 1 */
  uint8_t reserved;
  uint16_t room;
  uint16_t first_field; /* in result_fields */
  uint16_t field_count;
  uint16_t reserved2;
} dwe_ui_result_field;
/* What a query or an action that gives a TABLE gives, one record or a list of them, and the table
 * of an event. */
typedef struct dwe_ui_result {
  uint16_t entry;
  uint16_t room;
  uint16_t first_field;
  uint16_t field_count;
  uint8_t flags;
  uint8_t reserved[3];
} dwe_ui_result;
#endif

/* The generated table of every entry (dwe_ui_contract_table); host and backend agree on its hash.
 * The host hands the backend a copy whose open id sets it fills. */
typedef struct dwe_ui_contract {
  uint32_t size;
  uint32_t hash;
  uint32_t entry_count;
  const dwe_ui_entry_desc* entries;
#if DWE_UI_HAS_NAMES
  uint32_t screen_count;
  const char* const* screens;
  /* ABI 1.1 */
  uint32_t id_set_count;
  const dwe_ui_id_set* id_sets;
  uint32_t entry_sets_count;
  const dwe_ui_entry_sets* entry_sets; /* sorted by entry */
  /* ABI 1.2 */
  uint32_t result_count;
  const dwe_ui_result* results; /* sorted by entry */
  uint32_t result_field_count;
  const dwe_ui_result_field* result_fields;
#endif
} dwe_ui_contract;

#ifdef __cplusplus
}
#endif

#endif /* DWE_UI_TYPES_H */
