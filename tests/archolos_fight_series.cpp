#undef NDEBUG
#include <cassert>

#include "game/fightseries.h"

using Move = zenkit::FightAiMove;

static constexpr auto F = FightAlgo::MV_ATTACK;
static constexpr auto L = FightAlgo::MV_ATTACKL;
static constexpr auto R = FightAlgo::MV_ATTACKR;

static bool is(Move m, bool side, uint32_t rnd, FightSeries::Strikes expected) {
  auto s = FightSeries::of(m,side,[&](uint32_t max) { assert(max==2); return rnd; });
  return s.has_value() && *s==expected;
  }

int main() {
  // a plain attack: straight or left, but always straight with a bow or on the run
  assert(is(Move::ATTACK,true, 0,{F}));
  assert(is(Move::ATTACK,true, 1,{L}));
  assert(is(Move::ATTACK,false,0,{F}));
  assert(is(Move::ATTACK,false,1,{F}));

  assert(is(Move::ATTACK_SIDE,  true,0,{L,R}));
  assert(is(Move::ATTACK_FRONT, true,0,{L,F}));
  assert(is(Move::ATTACK_FRONT, true,1,{F,R}));
  assert(is(Move::ATTACK_TRIPLE,true,0,{F,R,L}));
  assert(is(Move::ATTACK_TRIPLE,true,1,{L,R,F}));
  assert(is(Move::ATTACK_WHIRL, true,0,{L,R,L,R}));
  assert(is(Move::ATTACK_MASTER,true,0,{L,R,F,F,F,F}));

  assert(!FightSeries::of(Move::PARRY,true,[](uint32_t) { return 0u; }));
  return 0;
  }
