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

// The Russian title of mana regeneration covers its own value, the frame has no room to move the value (CP1251).
inline std::string_view statusTitle(std::string_view name, std::string_view text) {
  if(name=="MENU_ITEM_MANAREGEN_TITLE" &&
     text=="\xC2\xEE\xF1\xF1\xF2\xE0\xED\xEE\xE2\xEB\xE5\xED\xE8\xE5" " " "\xEC\xE0\xED\xFB")
    return "\xC2\xEE\xF1\xF1\xF2" ". " "\xEC\xE0\xED\xFB";
  return text;
  }

}
