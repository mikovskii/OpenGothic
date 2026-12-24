#pragma once

#include <zenkit/addon/daedalus.hh>

#include <string>

#include "game/constants.h"

class Npc;
class Bullet;

class DamageCalculator {
  public:
    enum {
      MinDamage = 5, //TODO: NPC_MINIMAL_DAMAGE?
      };

    struct Val final {
      Val()=default;
      Val(int32_t v,bool b):value(v),hasHit(b){}
      Val(int32_t v,bool b,bool i):value(v),hasHit(b),invincible(i){}

      int32_t value      = 0;
      bool    hasHit     = false;
      bool    invincible = false;
      };

    struct Damage final {
      int32_t  val[zenkit::DamageType::NUM] = {};
      int32_t& operator[](size_t i) { return val[i]; }
      void     operator *= (int32_t v) { for(auto& i:val) i*=v; }
      void     operator /= (int32_t v) { for(auto& i:val) i/=v; }
      int32_t  total() const { int32_t ret=0; for(auto i:val) ret+=i; return ret; }
      };

    static Val     damageValue(Npc& src, Npc& other, const Bullet* b, bool isSpell, const DamageCalculator::Damage& splDmg, const CollideMask bMsk, const Damage& bonus);
    static bool    isHit(Npc& src, const Bullet& b);
    // Turns damage added by scripts to a melee attack into a bonus to the native damage.
    static Damage  meleeBonus(Npc& src, Damage added);
    static Val     damageFall(Npc& src, float speed);
    static float   fallDamage(Npc& src, float speed);
    static auto    rangeDamageValue(Npc& src) -> Damage;
    static int32_t damageTypeMask(Npc& npc);

  private:
    static bool    checkDamageMask(Npc& src, Npc& other, const Bullet* b);

    static Val     rangeDamage(Npc& src, Npc& other, const Bullet& b, const CollideMask bMsk, const Damage& bonus);
    static Val     rangeDamage(Npc& src, Npc& other, Damage dmg, const CollideMask bMsk, const Damage& bonus);
    static Val     swordDamage(Npc& src, Npc& other, const Damage& bonus);
  };

// One hit as seen by script hooks.
struct DamageEvent final {
  enum WeaponType : int32_t { // oETypeWeapon
    Unspecified = 0,
    Fist        = 1,
    Melee       = 2,
    Range       = 4,
    };

  Npc*                     attacker      = nullptr;
  std::string              effect;            // name of the spell effect in upper case
  int32_t                  spellId       = 0; // zero or negative without spell
  int32_t                  spellCategory = 0;
  int32_t                  spellLevel    = 0;
  int32_t                  damageType    = 0; // mask of zenkit::DamageType
  int32_t                  weaponType    = Unspecified;
  DamageCalculator::Damage damage;            // before protections; zero in melee, where the engine adds its own damage
  bool                     dontKill      = false;
  };

