#pragma once

#include <zenkit/addon/daedalus.hh>
#include "game/constants.h"

namespace Archolos {
inline bool needsItemFlagHook(zenkit::DaedalusScript& script) {
  auto armor = script.find_symbol_by_name("ITEM_KAT_ARMOR");
  return armor && armor->get_int()==ITM_CAT_ARMOR && script.find_symbol_by_name("UNFUCKITEMFLAGS_HOOK");
  }

// UNFUCKITEMFLAGS_HOOK compares the entire category and clears only the
// armor bit in the secondary flags. Equipped items belong to the same list.
inline void normalizeItemFlags(zenkit::IItem& item) {
  if(item.main_flag!=ITM_CAT_ARMOR)
    item.flags = zenkit::ItemFlag(uint32_t(item.flags) & ~uint32_t(ITM_CAT_ARMOR));
  }
}
