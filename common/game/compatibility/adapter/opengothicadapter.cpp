#include "engineadapter.h"

#include "gothic.h"
#include "world/world.h"
#include "world/objects/npc.h"

namespace Compatibility {
namespace {
class OpenGothicAdapter final : public EngineAdapter {
  public:
    explicit OpenGothicAdapter(World& world) : world(world) {
      objects.reserve(world.namedStatics().size());
      for(auto& obj:world.namedStatics())
        objects.push_back({obj.name,obj.id,obj.flags});
      points.reserve(world.wayPoints().size());
      for(auto& wp:world.wayPoints())
        points.push_back({wp.name,wp.pos,wp.dir,wp.underWater});
      }

    bool setStaticFlags(size_t index, uint32_t id, uint32_t flags) override {
      const auto& entries = world.namedStatics();
      if(index>=entries.size() || entries[index].id!=id)
        return false;
      world.setStaticFlags(index,flags);
      return entries[index].flags==flags;
      }

    bool startAnimation(std::string_view vob, std::string_view anim) override {
      return world.startStaticAnim(vob,anim);
      }

    std::optional<Tempest::Vec3> position(std::string_view name) const override {
      if(auto wp = world.findPoint(name,false))
        return wp->position();
      return std::nullopt;
      }

    bool teleport(const Actor& actor, std::string_view waypoint) override {
      auto npc = resolve(actor);
      auto wp = world.findPoint(waypoint,false);
      if(!npc || !wp)
        return false;
      npc->clearRoute();
      npc->setPosition(wp->position());
      npc->setDirection(wp->direction());
      return true;
      }

    bool insert(uint32_t address, std::string_view visual, const Tempest::Vec3& pos, bool solid) override {
      if(solid && world.addScriptObject(address,visual,pos))
        return true;
      auto view = world.addView(visual);
      if(view.isEmpty())
        return false;
      Tempest::Matrix4x4 mat;
      mat.identity();
      mat.translate(pos.x,pos.y,pos.z);
      view.setObjMatrix(mat);
      world.addScriptView(address,std::move(view));
      return true;
      }

    void erase(uint32_t address) override {
      world.removeScriptView(address);
      }

    bool attach(uint32_t address, const Actor& actor, std::string_view slot, int slotId) override {
      auto mesh = world.scriptView(address);
      auto npc = resolve(actor);
      if(!mesh || !npc || !npc->putScriptSlot(std::move(*mesh),slot,slotId))
        return false;
      world.removeScriptView(address);
      return true;
      }

    bool remove(const Actor& actor, std::string_view slot, int slotId) override {
      auto npc = resolve(actor);
      return npc && npc->removeScriptSlot(slot,slotId);
      }

    bool live(const Actor& actor) const override {
      return resolve(actor)!=nullptr;
      }

    std::vector<Actor> actors() const override {
      std::vector<Actor> ret;
      ret.reserve(world.npcCount());
      for(uint32_t i=0; i<world.npcCount(); ++i)
        ret.push_back(world.npcById(i)->handlePtr());
      return ret;
      }

    Actor partner() const override {
      auto& gothic = Gothic::inst();
      if(gothic.world()!=&world || !gothic.dialogPartnerFn)
        return {};
      auto npc = gothic.dialogPartnerFn();
      if(!npc || world.npcById(world.npcId(npc))!=npc)
        return {};
      return npc->handlePtr();
      }

  private:
    Npc* resolve(const Actor& actor) const {
      if(!actor || !actor->user_ptr)
        return nullptr;
      auto npc = world.npcById(world.npcId(static_cast<Npc*>(actor->user_ptr)));
      return npc && npc->handlePtr()==actor ? npc : nullptr;
      }

    World& world;
  };
}

std::unique_ptr<EngineAdapter> makeOpenGothicAdapter(World& world) {
  return std::make_unique<OpenGothicAdapter>(world);
  }
}
