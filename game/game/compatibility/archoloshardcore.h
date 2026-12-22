#pragma once

#include <zenkit/DaedalusScript.hh>
#include <cstdlib>
#include <stdexcept>
#include <string_view>

namespace Archolos {
inline bool hardcoreEnabled() {
  const auto flag = std::getenv("OPENGOTHIC_ARCHOLOS_HARDCORE");
  return flag && std::string_view(flag)=="1";
  }

// Native counterparts of the two parser hooks in ZARCHOLOSHARDCORE.PATCH.
// Each freshly loaded script has its own symbol table.
inline void enableHardcore(zenkit::DaedalusScript& script, bool game) {
  auto mode = script.find_symbol_by_name("HARDCORE");
  auto version = script.find_symbol_by_name("SAVE_VERSION");
  if(!mode || (game && (!version || version->get_int()!=2)))
    throw std::runtime_error("Unsupported Archolos Hardcore script version");
  mode->set_int(1);
  if(game)
    version->set_int(102);
  }

inline std::string_view difficultyTarget(std::string_view item, const std::string* targets, int difficulty) {
  if(item=="MENUITEM_HARDCORE_LEVEL_START" && difficulty==3 && !targets[1].empty())
    return targets[1];
  return targets[0];
  }
}
