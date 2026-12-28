#include "bullet.h"

#include <Tempest/Log>

#include "graphics/visualfx.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "utils/parser.h"
#include "focus.h"
#include "world.h"

using namespace Tempest;

Bullet::Bullet(World& owner, const Item& itm, const Vec3& pos, const ParticleFx* shown)
  :wrld(&owner) {
  obj = wrld->physic()->bulletObj(this);
  if(itm.isSpellOrRune()) {
    obj->setSpellId(itm.spellId());
    }

  if(itm.isSpellOrRune()) {
    material   = ItemMaterial::MAT_COUNT;
    int32_t id = itm.spellId();
    const VisualFx* vfx = owner.script().spellVfx(id);
    if(vfx!=nullptr) {
      auto e = Effect(*vfx,owner,pos,SpellFxKey::Cast,shown);
      setView(std::move(e));
      }
    } else {
    material = uint8_t(itm.handle().material);
    setView(owner.addView(itm.handle()));
    }

  setPosition(pos);
  }

Bullet::Bullet(World& owner, const VisualFx& fx, int32_t spellId, const Vec3& pos)
  :wrld(&owner) {
  obj = wrld->physic()->bulletObj(this);
  obj->setSpellId(spellId);
  material = ItemMaterial::MAT_COUNT;
  setView(Effect(fx,owner,pos,SpellFxKey::Cast));
  setPosition(pos);
  }

Bullet::~Bullet() {
  vfx.setBullet(nullptr,*wrld);
  wrld->physic()->deleteObj(obj);
  }

void Bullet::setPosition(const Tempest::Vec3& p) {
  obj->setPosition(p);
  updateMatrix();
  }

void Bullet::setPosition(float x, float y, float z) {
  obj->setPosition(Vec3(x,y,z));
  updateMatrix();
  }

void Bullet::setDirection(const Tempest::Vec3& dir) {
  obj->setDirection(dir);
  updateMatrix();
  }

void Bullet::setTargetRange(float t) {
  obj->setTargetRange(t);
  }

void Bullet::setView(MeshObjects::Mesh &&m) {
  view = std::move(m);
  updateMatrix();
  }

void Bullet::setView(Effect &&p) {
  vfx = std::move(p);
  vfx.setActive(true);
  vfx.setLooped(true);
  vfx.setBullet(this,*wrld);
  vfx.setPhysicsDisable();
  updateMatrix();
  }

bool Bullet::isSpell() const {
  return obj->isSpell();
  }

int32_t Bullet::spellId() const {
  return obj->spellId();
  }

void Bullet::setOrigin(Npc *n) {
  ow = n;
  vfx.setOrigin(n);
  }

Npc *Bullet::origin() const {
  return ow;
  }

void Bullet::setTarget(const Npc* n, const VisualFx::Flight& fly) {
  // The effect has no target: it would be drawn at the target at once.
  target = fly.homing ? n : nullptr;
  path   = SpellPath();
  if(target!=nullptr && fly.winding) {
    const auto& v = *fly.fx;
    path = SpellPath::mk(obj->position(),target->collosionCenter(),
                         {v.emTrjNumKeys,v.emTrjNumKeysVar,v.emTrjAngleElevVar,v.emTrjAngleHeadVar,v.emTrjKeyDistVar},
                         [this]{ return float(wrld->script().rand(1001))/1000.f; });
    }
  }

ItemMaterial Bullet::itemMaterial() const {
  if(material>=ItemMaterial::MAT_COUNT)
    return ItemMaterial::MAT_WOOD;
  return ItemMaterial(material);
  }

bool Bullet::isFinished() const {
  if((flags()&Bullet::Stopped)!=Bullet::Stopped)
    return false;
  return true;
  }

float Bullet::pathLength() const {
  return obj->pathLength();
  }

bool Bullet::onEffectCollide(Npc& other) {
  const bool ret = onCollide(other);
  if(ret)
    onStop();
  return ret;
  }

void Bullet::onStop() {
  flg = Flg(flg|Stopped);
  updateMatrix();
  }

void Bullet::onMove() {
  if(target!=nullptr) {
    Focus f;
    f.npc  = const_cast<Npc*>(target);
    target = wrld->validateFocus(f).npc;
    if(target!=nullptr && !target->isDead()) {
      auto aim = target->collosionCenter();
      if(!path.isEmpty())
        aim = path.at(obj->pathLength()+50.f,aim);
      const auto way = aim-obj->position();
      if(way.length()>obj->speed())
        obj->setDirection(way*(obj->speed()/way.length()));
      }
    }
  updateMatrix();
  }

void Bullet::onCollide(zenkit::MaterialGroup matId) {
  if(isFinished())
    return;
  if(matId != zenkit::MaterialGroup::NONE) {
    if(material < ItemMaterial::MAT_COUNT) {
      wrld->addLandHitEffect(ItemMaterial(material),matId,obj->matrix());
      }
    }
  addMark();
  Effect::onCollide(*wrld,vfx.handle(),obj->position(),nullptr,ow,spellId());
  vfx.setKey(*wrld,SpellFxKey::Collide);
  vfx.stopEmission(); // Gothic2.exe 0x496f84
  vfx.setLooped(false);
  vfx.setPhysicsDisable();
  wrld->runEffect(std::move(vfx));
  }

bool Bullet::onCollide(Npc& npc) {
  if(&npc==origin() || isFinished())
    return false;
  if(focusFx!=nullptr && &npc!=victim)
    return false;

  if(ow!=nullptr) {
    // no damage between ally npc's, only emit pfx effect
    const bool friendlyFire = &npc!=victim && wrld->script().isFriendlyFire(*ow, npc);
    if(!friendlyFire) {
      if(focusFx!=nullptr) {
        npc.takeDamage(*ow,this,focusFx,spellId());
        // otherwise the effect of the collision sends it
        if(focusFx->emFXCollDynPerc==nullptr || !focusFx->emFXCollDynPerc->sendAssessMagic)
          npc.perceptionProcess(*ow,nullptr,0,PERC_ASSESSMAGIC);
        }
      else if(isSpell())
        npc.takeDamage(*ow,this,vfx.handle(),spellId()); else
        npc.takeDamage(*ow,this);
      }
    }
  vfx.setKey(*wrld,SpellFxKey::Collide);
  vfx.stopEmission();
  vfx.setLooped(false);
  vfx.setPhysicsDisable();
  wrld->runEffect(std::move(vfx));

  return true;
  }

void Bullet::addMark() {
  // Gothic2.exe 0x495217: CREATEQUAD, userString has the texture, the size and the blending (always MUL in the mod)
  const auto* fx = vfx.handle();
  if(fx==nullptr || (fx->emActionCollStat & VisualFx::CreateQuad)==0 || fx->userString[0].empty() || obj->speed()<=0)
    return;
  const auto dir = Vec3::normalize(obj->direction());
  const auto hit = wrld->physic()->ray(obj->position()-dir*10.f, obj->position()+dir*500.f);
  if(hit.hasCol)
    wrld->addBurnMark(hit.v, hit.surfaceNormal, Parser::loadVec2(fx->userString[1]).x, fx->userString[0]);
  }

void Bullet::updateMatrix() {
  if(obj==nullptr)
    return;
  auto mat = obj->matrix();
  view.setObjMatrix(mat);
  // HACK: lighting bolt spell
  mat.rotateOY(90);
  vfx.setObjMatrix(mat);
  // vfx .setTarget(obj->position()+obj->direction());
  }
