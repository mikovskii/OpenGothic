#include "worldbindings.h"
#include "../namedvobs.h"
#include "../scriptvob.h"
#include "../waynet32.h"

namespace Compatibility {
void WorldBindings::connect(std::unique_ptr<EngineAdapter> adapter, uint32_t address) {
  if(engine || !adapter || !address)
    throw std::logic_error("Invalid world adapter binding");
  engine = std::move(adapter);
  world = address;
  }

bool WorldBindings::owns(uint32_t address) const {
  return (address>=staticBase && address-staticBase<staticBytes) ||
         (address>=wayNetAddress && address-wayNetAddress<wayNetBytes) ||
         (engine && mem.isAllocation(address,sizeof(ScriptVob::Object),ScriptVob::tag));
  }

void WorldBindings::disconnect() {
  if(!engine)
    return;
  auto root = mem.deref<oWorld>(world);
  while(root && root->GLOBALVOBTREE_FIRSTCHILD!=0) {
    auto node = uint32_t(root->GLOBALVOBTREE_FIRSTCHILD);
    if(!erase(reference(node-uint32_t(offsetof(ScriptVob::Object,node)))))
      break; // The next node may belong to a different owner.
    }
  if(staticBase && mem.isAllocation(staticBase,staticBytes,NamedVobs::tag))
    mem.free(staticBase);
  if(wayNetAddress && mem.isAllocation(wayNetAddress,wayNetBytes,WayNet32::tag)) {
    if(root)
      root->WAYNET = 0;
    mem.free(wayNetAddress);
    }
  engine.reset();
  ++generation;
  world = staticBase = staticBytes = wayNetAddress = wayNetBytes = 0;
  }

void WorldBindings::bindStatics() {
  if(!engine)
    throw std::logic_error("Cannot bind static objects without a world");
  staticBase = NamedVobs::bind(mem,world,engine->statics(),staticBytes);
  }

uint32_t WorldBindings::bindWayNet() {
  if(!engine)
    throw std::logic_error("Cannot bind WayNet without a world");
  auto root = mem.deref<oWorld>(world);
  if(!root)
    throw std::runtime_error("Missing virtual oWorld");
  const auto& points = engine->wayPoints();
  wayNetAddress = WayNet32::bind(mem,world,root->WAYNET,points);
  wayNetBytes = WayNet32::bytes(points);
  root->WAYNET = wayNetAddress;
  Tempest::Log::i("[WayNet] points=",points.size()," first=",points.empty() ? "<empty>" : points.front().name);
  return wayNetAddress;
  }

bool WorldBindings::itemPosition(std::string_view name, Tempest::Vec3& pos) const {
  if(!wayNetAddress)
    return false;
  const auto& points = engine->wayPoints();
  if(points.empty() || points.front().name!=name || !mem.isAllocation(wayNetAddress,wayNetBytes,WayNet32::tag))
    return false;
  pos = WayNet32::firstPosition(mem,wayNetAddress,points.size());
  return pos!=points.front().pos;
  }

int WorldBindings::search(uint32_t address, std::string name, uint32_t out) {
  if(!engine || world!=address)
    return -1;
  return NamedVobs::search(mem,engine->statics(),staticBase,std::move(name),out);
  }

bool WorldBindings::isStatic(uint32_t address) const {
  return address>=staticBase && address-staticBase<staticBytes &&
         (address-staticBase)%NamedVobs::stride==0;
  }

bool WorldBindings::setStaticFlags(Reference ref, uint32_t flags) {
  if(ref.generation!=generation || !isStatic(ref.address) ||
     !mem.isAllocation(staticBase,staticBytes,NamedVobs::tag))
    return false;
  auto index = (ref.address-staticBase)/NamedVobs::stride;
  const auto& entries = engine->statics();
  if(index>=entries.size() || !engine->setStaticFlags(index,entries[index].id,flags))
    return false;
  return mem.writeWord(ref.address+NamedVobs::bitfield,flags);
  }

uint32_t WorldBindings::insert(std::string_view visual, std::string_view waypoint, bool solid) {
  auto pos = engine ? engine->position(waypoint) : std::nullopt;
  if(!pos || visual.empty()) {
    Tempest::Log::e("[ScriptVob] invalid spawn visual=",visual," wp=",waypoint);
    return 0;
    }
  itemPosition(waypoint,*pos);
  auto ptr = ScriptVob::insert(mem,world,pos->x,pos->y,pos->z);
  if(!engine->insert(ptr,visual,*pos,solid)) {
    ScriptVob::erase(mem,world,ptr);
    Tempest::Log::e("[ScriptVob] missing visual=",visual);
    return 0;
    }
  return ptr;
  }

bool WorldBindings::erase(Reference ref) {
  if(!engine || ref.generation!=generation || !ScriptVob::erase(mem,world,ref.address))
    return false;
  engine->erase(ref.address);
  return true;
  }

bool WorldBindings::attach(Reference ref, const Actor& actor, std::string_view slot, int slotId) {
  return engine && ref.generation==generation && ScriptVob::lookup(mem,world,ref.address) &&
         engine->attach(ref.address,actor,slot,slotId);
  }

bool WorldBindings::remove(const Actor& actor, std::string_view slot, int slotId) {
  return engine && engine->remove(actor,slot,slotId);
  }

WorldBindings::Actor WorldBindings::partner() const {
  return engine ? engine->partner() : nullptr;
  }
}
