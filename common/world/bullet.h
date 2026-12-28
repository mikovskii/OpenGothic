#pragma once

#include <cstdint>

#include "spellpath.h"
#include "physics/dynamicworld.h"

#include "game/damagecalculator.h"
#include "graphics/meshobjects.h"
#include "graphics/effect.h"

class World;
class Item;
class Npc;

class Bullet final : public DynamicWorld::BulletCallback {
  public:
    Bullet()=default;
    Bullet(World &owner, const Item &itm, const Tempest::Vec3& pos, const ParticleFx* shown=nullptr);
    Bullet(World &owner, const VisualFx& vfx, int32_t spellId, const Tempest::Vec3& pos);
    Bullet(Bullet&&)=default;
    ~Bullet() override;
    Bullet& operator=(Bullet&&)=default;

    enum Flg:uint8_t {
      NoFlags = 0,
      Stopped = 1,
      };

    void     setPosition  (const Tempest::Vec3& p);
    void     setPosition  (float x,float y,float z);

    void     setDirection (const Tempest::Vec3& dir);
    void     setTargetRange(float tgRange);

    void     setView      (MeshObjects::Mesh&&   m);
    void     setView      (Effect&& p);

    bool     isSpell() const;
    int32_t  spellId() const;

    void     setOrigin(Npc* n);
    Npc*     origin() const;

    void     setTarget(const Npc* n, const VisualFx::Flight& fly);
    // Npc chosen by a script: gets damage regardless of attitudes.
    void     setVictim(const Npc* n) { victim=n; }
    // A spell on the focused npc: flies through others, `fx` is the part of the effect with a collision.
    void     setFocusSpell(const VisualFx* fx) { focusFx=fx; }

    Flg      flags()     const { return flg;  }
    ItemMaterial itemMaterial() const;

    auto     damage() const -> const DamageCalculator::Damage& { return dmg; }
    void     setDamage(DamageCalculator::Damage d) { dmg=d; }
    // Damage types given by a script. Zero: types of the weapon or the spell.
    int32_t  damageType() const { return dmgType; }
    void     setDamageType(int32_t t) { dmgType=t; }

    float    critChance() const { return critCh; }
    void     setCritChance(float v) { critCh=v; }
    float    hitChance() const { return hitCh; }
    void     setHitChance(float v) { hitCh=v; }

    bool     isFinished() const;
    float    pathLength() const;

    bool     onEffectCollide(Npc& other);

  protected:
    void     onStop() override;
    void     onMove() override;
    void     onCollide(zenkit::MaterialGroup matId) override;
    bool     onCollide(Npc& other) override;

  private:
    DynamicWorld::BulletBody* obj=nullptr;
    World*                    wrld=nullptr;
    Npc*                      ow=nullptr;
    const Npc*                victim=nullptr; // only for comparison
    const Npc*                target=nullptr; // of a homing projectile
    const VisualFx*           focusFx=nullptr;
    SpellPath                 path;

    DamageCalculator::Damage  dmg        = {};
    int32_t                   dmgType    = 0;
    float                     hitCh      = 1.f;
    float                     critCh     = 0.f;

    MeshObjects::Mesh         view;
    Effect                    vfx;

    uint8_t                   material=0;
    Flg                       flg=NoFlags;

    void updateMatrix();
    void addMark();
  };

