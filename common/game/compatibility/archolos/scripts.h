#pragma once

#include "hardcore.h"
#include "rumenu.h"

namespace Archolos {

// INIT_FEATURES_ALWAYS changes the hero's face during INIT_GLOBAL.
inline bool requiresHeroForInit(zenkit::DaedalusScript& script) {
  return script.find_symbol_by_name("INIT_FEATURES_ALWAYS")!=nullptr &&
         script.find_symbol_by_name("NPC_CHANGEFACE.HEADTEX")!=nullptr;
  }

// Only scripts resolved by their full archive name receive parser hooks.
template<class Log>
zenkit::DaedalusScript loadScript(zenkit::Read& input, std::string_view datFile,
                                  std::string_view gameDat, Log log) {
  zenkit::DaedalusScript script;
  script.load(&input);
  const bool menu = datFile=="MENU.DAT";
  auto restored = menu ? restoreMenuPrototype(script,input) : std::nullopt;
  if(restored)
    log("Restored RU MENU_MAIN base constructor");
  auto& active = restored ? *restored : script;
  if(hardcoreEnabled() && (menu || datFile==gameDat)) {
    enableHardcore(active,!menu);
    log("Archolos Hardcore enabled for ",datFile);
    }
  return std::move(active);
  }
}
