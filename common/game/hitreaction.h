#pragma once

#include "game/constants.h"

// How a body answers to a hit, by the rules of oCNpc::OnDamage_Anim (Gothic2.exe 0x675bd0).
enum class HitReaction : uint8_t {
  Stumble, // T_STUMBLE or T_STUMBLEB, breaks off the current action
  Flinch,  // T_GOTHIT over the current animation, breaks off nothing
  };

// uninterruptable: C_NPC.bodyStateInterruptableOverride, which only npcs obey
inline HitReaction hitReaction(BodyState state, bool player, WeaponState weapon, bool uninterruptable) {
  if(player && weapon!=WeaponState::NoWeapon)
    return HitReaction::Flinch;
  if(!player && uninterruptable)
    return HitReaction::Flinch;
  // Monsters like the waran have no body state, a run has no flag of its own.
  if((state & BS_FLAG_INTERRUPTABLE)!=BS_NONE || state==BS_RUN || state==BS_NONE)
    return HitReaction::Stumble;
  return HitReaction::Flinch;
  }
