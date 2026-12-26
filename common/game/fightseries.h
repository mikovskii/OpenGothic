#pragma once

#include <array>
#include <optional>

#include "fightalgo.h"

// Strikes behind an attack of a fight tactic, as in oCNpc::FightAttackMelee (Gothic2.exe, 0x67eec0).
// The same for any melee weapon mode: monsters have side strikes of their own.
struct FightSeries final {
  using Strikes = std::array<FightAlgo::Action,FightAlgo::MV_MAX>;

  // side: melee npc, that doesn't run, so it can choose between strikes
  // rand: random number in [0,max)
  static std::optional<Strikes> of(zenkit::FightAiMove move, bool side, auto&& rand) {
    using zenkit::FightAiMove;
    constexpr auto F = FightAlgo::MV_ATTACK;
    constexpr auto L = FightAlgo::MV_ATTACKL;
    constexpr auto R = FightAlgo::MV_ATTACKR;

    switch(move) {
      case FightAiMove::ATTACK:
        return side && rand(2)!=0 ? Strikes{L}   : Strikes{F};
      case FightAiMove::ATTACK_SIDE:
        return Strikes{L,R};
      case FightAiMove::ATTACK_FRONT:
        return rand(2)==0 ? Strikes{L,F}         : Strikes{F,R};
      case FightAiMove::ATTACK_TRIPLE:
        return rand(2)==0 ? Strikes{F,R,L}       : Strikes{L,R,F};
      case FightAiMove::ATTACK_WHIRL:
        return Strikes{L,R,L,R};
      case FightAiMove::ATTACK_MASTER:
        return Strikes{L,R,F,F,F,F};
      default:
        return std::nullopt;
      }
    }
  };
