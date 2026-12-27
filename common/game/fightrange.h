#pragma once

#include <algorithm>
#include <iterator>

#include <zenkit/addon/daedalus.hh>

// Melee tactics of a target out of the weapon range, as in the choice of oCNpc (Gothic2.exe, 0x67d680):
// my_fk_focus tells how to come closer, my_g_fk_nofocus - what to do with a target aside.
struct FightRange final {
  static bool isFar(bool focus, bool gRange) { return focus && !gRange; }

  // FAI_NAILED and similar ones never run to a target: the npc has to stay on its place.
  static bool isStationary(const zenkit::IFightAi& gFocus, const zenkit::IFightAi& fkFocus) {
    return fkFocus.move[0]!=zenkit::FightAiMove::NOP && !hasRun(gFocus) && !hasRun(fkFocus);
    }

  private:
    static bool hasRun(const zenkit::IFightAi& ai) {
      return std::find(std::begin(ai.move),std::end(ai.move),zenkit::FightAiMove::RUN)!=std::end(ai.move);
      }
  };
