#pragma once

#include <zenkit/addon/daedalus.hh>
#include "game/constants.h"

namespace Archolos {
// UNFUCKITEMFLAGS_HOOK compares the entire category and clears only the
// armor bit in the secondary flags. Equipped items belong to the same list.
inline void normalizeItemFlags(zenkit::IItem& item) {
  if(item.main_flag!=ITM_CAT_ARMOR)
    item.flags = zenkit::ItemFlag(uint32_t(item.flags) & ~uint32_t(ITM_CAT_ARMOR));
  }
}
