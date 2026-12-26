#include "game/hitreaction.h"

#undef NDEBUG
#include <cassert>

int main() {
  const auto fist = WeaponState::Fist, none = WeaponState::NoWeapon, w1h = WeaponState::W1H;

  // an ordinary enemy staggers, also in the middle of its strike, but not behind its block
  assert(hitReaction(BS_STAND, false,fist,false)==HitReaction::Stumble);
  assert(hitReaction(BS_HIT,   false,fist,false)==HitReaction::Stumble);
  assert(hitReaction(BS_RUN,   false,fist,false)==HitReaction::Stumble);
  assert(hitReaction(BS_NONE,  false,fist,false)==HitReaction::Stumble);
  assert(hitReaction(BS_PARADE,false,w1h, false)==HitReaction::Flinch);

  // a boss never does
  assert(hitReaction(BS_STAND, false,w1h, true )==HitReaction::Flinch);
  assert(hitReaction(BS_HIT,   false,w1h, true )==HitReaction::Flinch);

  // the hero staggers only without a weapon in hand, the mark of the npcs has no effect
  assert(hitReaction(BS_HIT,   true, w1h, false)==HitReaction::Flinch);
  assert(hitReaction(BS_STAND, true, fist,false)==HitReaction::Flinch);
  assert(hitReaction(BS_STAND, true, none,true )==HitReaction::Stumble);
  return 0;
  }
