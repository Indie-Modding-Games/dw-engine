#include "dwe_ui_contract.h"

unsigned dwe_ui_contract_desktop_desc_bytes(void);

unsigned dwe_ui_contract_desktop_desc_bytes(void) {
  return (unsigned)sizeof(dwe_ui_entry_desc);
}
