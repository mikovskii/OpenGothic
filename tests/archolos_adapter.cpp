#include "game/compatibility/adapter/worldbindings.h"
#include "game/compatibility/namedvobs.h"
#include "game/compatibility/scriptvob.h"
#include "game/compatibility/waynet32.h"

#include <zenkit/addon/daedalus.hh>
#include <cassert>
#include <iostream>

using namespace Compatibility;

namespace {
struct State {
  bool visible = true, collision = true;
  uint32_t mesh = 0;
  std::string anim;
  int slot = -1;
  Tempest::Vec3 pos;
  };

class TestAdapter final : public EngineAdapter {
  public:
    TestAdapter(State& state, Actor actor) : state(state), actor(std::move(actor)) {
      objects.push_back({"SPACER",13043,0x81});
      points.push_back({"START",{1,2,3},{0,1,0},false});
      }

    bool setStaticFlags(size_t index, uint32_t id, uint32_t flags) override {
      if(index!=0 || id!=13043)
        return false;
      state.visible = (flags&1)!=0;
      state.collision = (flags&128)!=0;
      return true;
      }

    bool startAnimation(std::string_view vob, std::string_view anim) override {
      if(vob!="SPACER")
        return false;
      state.anim = anim;
      return true;
      }

    std::optional<Tempest::Vec3> position(std::string_view name) const override {
      if(name==points.front().name)
        return points.front().pos;
      return std::nullopt;
      }

    bool teleport(const Actor& npc, std::string_view waypoint) override {
      auto pos = position(waypoint);
      if(!live(npc) || !pos)
        return false;
      state.pos = *pos;
      return true;
      }

    std::vector<Actor> actors() const override { return {actor}; }

    bool insert(uint32_t address, std::string_view visual, const Tempest::Vec3& pos, bool) override {
      if(visual!="quiver")
        return false;
      state.mesh = address;
      state.pos = pos;
      return true;
      }

    void erase(uint32_t address) override {
      if(state.mesh==address)
        state.mesh = 0;
      }

    bool attach(uint32_t address, const Actor& npc, std::string_view slot, int slotId) override {
      if(!live(npc) || slot!="ZS_BOW" || address!=state.mesh)
        return false;
      state.mesh = 0;
      state.slot = slotId;
      return true;
      }

    bool remove(const Actor& npc, std::string_view slot, int slotId) override {
      if(!live(npc) || slot!="ZS_BOW" || slotId!=state.slot)
        return false;
      state.slot = -1;
      return true;
      }

    bool live(const Actor& npc) const override { return npc==actor; }
    Actor partner() const override { return actor; }

  private:
    State& state;
    Actor actor;
  };
}

int main() {
  Mem32 mem;
  auto world = mem.alloc(sizeof(oWorld));
  auto out = mem.alloc(sizeof(zCArray));
  auto first = std::make_shared<zenkit::INpc>();
  auto second = std::make_shared<zenkit::INpc>();
  State state;
  const auto list = mem.alloc(24,"list");
  const auto same = mem.alloc(24,"list");
  assert((mem.findAllocations(24,"list")==std::vector<uint32_t>{list,same}));
  assert(mem.isInside(list,"list") && mem.isInside(list+12,"list") && mem.isInside(same+23,"list"));
  assert(!mem.isInside(same+24,"list") && !mem.isInside(world,"list") && !mem.isInside(0,"list"));
  mem.free(same);
  assert(!mem.isInside(same,"list"));
  // Own blocks must stay out of the Gothic2.exe image; fixed addresses inside it still work.
  const auto large = mem.alloc(0x800000,"large");
  assert(large>=0xb52000);
  assert(mem.alloc(0xab6430,8,"fixed")==0xab6430);
  mem.free(0xab6430);
  mem.free(large);
  WorldBindings bindings(mem);
  auto enter = [&](const EngineAdapter::Actor& actor) {
    bindings.connect(std::make_unique<TestAdapter>(state,actor),world);
    bindings.bindStatics();
    const auto net = bindings.bindWayNet();
    assert(net && net==mem.deref<oWorld>(world)->WAYNET);
    assert(bindings.search(world+4,"SPACER",out)==-1);
    assert(bindings.search(world,"spacer",out)==1);
    auto& array = *mem.deref<zCArray>(out);
    auto address = uint32_t(mem.readInt(array.ptr));
    mem.free(array.ptr);
    array = {};
    assert(bindings.owns(address) && bindings.owns(net));
    return bindings.reference(address);
    };

  auto obj = enter(first);
  assert(bindings.teleport(first,"START") && state.pos==Tempest::Vec3(1,2,3));
  assert(!bindings.teleport(second,"START") && !bindings.teleport(first,"missing"));
  assert(!bindings.setStaticFlags(bindings.reference(obj.address+1),0));
  for(uint32_t bits:{0u,1u,128u,129u}) {
    assert(bindings.setStaticFlags(obj,bits));
    assert(state.visible==bool(bits&1) && state.collision==bool(bits&128));
    assert(uint32_t(mem.readInt(obj.address+NamedVobs::bitfield))==bits);
    }

  assert(bindings.startAnimation("SPACER","S_FALL") && state.anim=="S_FALL");
  assert(!bindings.startAnimation("missing","S_FALLEN") && state.anim=="S_FALL");

  auto root = mem.deref<oWorld>(world);
  const auto net = root->WAYNET;
  auto point = mem.deref<WayNet32::Point>(net+sizeof(WayNet32::Net)+sizeof(WayNet32::Node));
  point->pos[0] = 45;
  assert(bindings.insert("missing","START")==0 && root->GLOBALVOBTREE_FIRSTCHILD==0);
  auto view = bindings.reference(bindings.insert("quiver","START"));
  assert(view.address && state.mesh==view.address && state.pos==Tempest::Vec3(45,2,3));
  assert(bindings.partner()==first && !bindings.live(second));
  assert(!bindings.attach(view,second,"ZS_BOW",21));
  assert(bindings.attach(view,first,"ZS_BOW",21) && state.slot==21);
  assert(!bindings.attach(view,first,"ZS_BOW",21));
  assert(bindings.erase(view) && !bindings.erase(view));
  assert(!bindings.remove(first,"ZS_BOW",22));
  assert(bindings.remove(first,"ZS_BOW",21) && state.slot==-1);
  auto pending = bindings.reference(bindings.insert("quiver","START"));
  bindings.disconnect();
  assert(bindings.stale(obj) && bindings.stale(pending));
  assert(!state.mesh && !root->WAYNET && !root->GLOBALVOBTREE_FIRSTCHILD);
  assert(!bindings.partner() && !bindings.live(first) && !bindings.setStaticFlags(obj,0));

  // Reuse every virtual address, including the root and static object ID.
  auto replacement = enter(second);
  assert(replacement.address==obj.address && root->WAYNET==net);
  assert(bindings.stale(obj) && !bindings.setStaticFlags(obj,0));
  assert(state.visible && state.collision);
  assert(bindings.partner()==second && !bindings.live(first));
  auto next = bindings.reference(bindings.insert("quiver","START"));
  assert(next.address==pending.address);
  assert(!bindings.attach(pending,second,"ZS_BOW",21) && !bindings.erase(pending));
  assert(!bindings.attach(next,first,"ZS_BOW",21));
  assert(bindings.attach(next,second,"ZS_BOW",21));
  assert(bindings.erase(next) && bindings.remove(second,"ZS_BOW",21));
  assert(bindings.setStaticFlags(replacement,0) && !state.visible && !state.collision);
  bindings.disconnect();
  std::cout << "Adapter flags, WayNet, slots, dialogue and world address reuse passed\n";
  }
