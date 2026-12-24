#pragma once

#include <string_view>
#include <zenkit/DaedalusScript.hh>

namespace Archolos {

inline std::string_view menuForSession(const zenkit::DaedalusScript& script,
                                       std::string_view requested, bool inGame) {
  if(inGame && requested=="MENU_MAIN" && script.find_symbol_by_name("MENU_GAME") &&
     script.find_symbol_by_name("MENUITEM_MAIN_INGAME_SAVEGAME_SAVE"))
    return "MENU_GAME";
  return requested;
  }

// These are overlays opened by the mod, not permanent parts of MENU_LOG.
inline bool journalOverlay(std::string_view name) {
  return name.starts_with("MENU_ITEM_BESTIARY_") || name.starts_with("MENU_ITEM_BOUNTYLOG_");
  }

}
