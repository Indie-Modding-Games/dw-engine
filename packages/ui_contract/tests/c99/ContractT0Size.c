#include "dwe_ui_contract.h"

#include <stdio.h>

unsigned dwe_ui_contract_desktop_desc_bytes(void);

int main(void) {
  const unsigned bytes = (unsigned)(dwe_ui_contract_table.entry_count * sizeof(dwe_ui_entry_desc));
  printf("T0 descriptor table: %u entries x %u B = %u B (budget %u B); desktop descriptor %u B\n",
         (unsigned)dwe_ui_contract_table.entry_count, (unsigned)sizeof(dwe_ui_entry_desc), bytes,
         DWE_UI_CONTRACT_T0_BUDGET_BYTES, dwe_ui_contract_desktop_desc_bytes());
  if (sizeof(dwe_ui_entry_desc) != 8 || sizeof(dwe_ui_key) != 8 || DWE_UI_HAS_NAMES ||
      dwe_ui_contract_table.hash != DWE_UI_CONTRACT_HASH ||
      dwe_ui_contract_table.entry_count != DWE_UI_CONTRACT_T0_ENTRY_COUNT) {
    return 1;
  }
  return bytes <= DWE_UI_CONTRACT_T0_BUDGET_BYTES ? 0 : 1;
}
