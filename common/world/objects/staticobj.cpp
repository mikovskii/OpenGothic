#include "staticobj.h"

#include <Tempest/Log>

#include "world/world.h"
#include "utils/string_frm.h"

using namespace Tempest;

StaticObj::StaticObj(Vob* parent, World& world, const zenkit::VirtualObject& vob, Flags flags)
  : Vob(parent, world, vob, flags) {
  visual.setVisual(vob,world,(flags & Flags::Static));
  visual.setObjMatrix(transform());

  scheme = vob.visual->name;
  const auto type = vob.visual->type;
  if((flags & Flags::Level) && !vob.vob_name.empty() &&
     (type==zenkit::VisualType::MESH || type==zenkit::VisualType::MULTI_RESOLUTION_MESH ||
      type==zenkit::VisualType::MORPH_MESH))
    world.indexStatic(*this,vob);
  }

bool StaticObj::setScriptFlags(bool visible, bool collision) {
  if(!visual.setMeshFlags(world,visible,collision))
    return false;
  visual.setObjMatrix(transform());
  if(!morphAnim.empty())
    visual.startMorphAnim(morphAnim);
  return true;
  }

bool StaticObj::startMorphAnim(std::string_view name) {
  if(!visual.startMorphAnim(name))
    return false;
  morphAnim = name;
  return true;
  }

void StaticObj::moveEvent() {
  Vob::moveEvent();
  visual.setObjMatrix(transform());
  }

bool StaticObj::setMobState(std::string_view sc, int32_t st) {
  const bool ret = Vob::setMobState(sc,st);

  if(scheme.find(sc)!=0)
    return ret;
  string_frm name("S_S",st);
  if(visual.startAnimAndGet(name,world.tickCount())!=nullptr) {
    // state = st;
    return ret;
    }
  return false;
  }
