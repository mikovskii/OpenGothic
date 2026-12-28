#pragma once

#include <zenkit/addon/daedalus.hh>

// Answer to a strike of the enemy (enemy_prehit, enemy_stormprehit). oCNpc looks for it in the middle of
// a side step or a pause too (Gothic2.exe, 0x67dcf5): the move is dropped, if there is an answer.
// The original asks on every frame, here it is once for a strike.
struct FightReaction final {
  // true, if the npc has not answered to this strike yet
  bool start(bool strike) {
    const bool ret = strike && !done;
    done = strike;
    return ret;
    }

  // Another pause or a side step on top of the same one changes nothing.
  static bool isReplacing(zenkit::FightAiMove move, bool sideStep) {
    using zenkit::FightAiMove;
    switch(move) {
      case FightAiMove::NOP:
      case FightAiMove::WAIT:
      case FightAiMove::WAIT_LONGER:
      case FightAiMove::WAIT_EXT:
        return false;
      case FightAiMove::STRAFE:
        return !sideStep;
      default:
        return true;
      }
    }

  private:
    bool done = false;
  };
