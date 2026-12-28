#pragma once

#include "mem32.h"
#include <zenkit/DaedalusVm.hh>
#include <cstddef>
#include <stdexcept>

namespace Compatibility::ScriptVob {
struct Node {
  ptr32_t parent, child, next, prev, data;
  };

// The native mesh belongs to World or the receiving NPC. Only Gothic data
// and 32-bit virtual addresses are visible to Ikarus.
struct Object {
  uint32_t prefix[15];
  float transform[16];
  uint32_t fields[15];
  ptr32_t home;
  uint32_t rest[25];
  Node node;
  };
static_assert(offsetof(Object,home)==184 && offsetof(Object,node)==288);
inline constexpr char tag[] = "temporary zCVob";

inline bool supported(zenkit::DaedalusScript& vm) {
  auto matches = [&](const char* name, size_t offset) {
    auto field = vm.find_symbol_by_name(name);
    return field && field->is_member() && field->offset_as_member()==offset;
    };
  return matches("ZCVOB.HOMEWORLD",offsetof(Object,home)) &&
         matches("ZCVOB.TRAFOOBJTOWORLD",offsetof(Object,transform)) &&
         matches("OWORLD.GLOBALVOBTREE_FIRSTCHILD",offsetof(oWorld,GLOBALVOBTREE_FIRSTCHILD)) &&
         matches("ZCTREE.DATA",offsetof(Node,data));
  }

template<class Insert, class Object, class Delete, class Attach, class Remove>
void bind(zenkit::DaedalusVm& vm, Insert insert, Object object, Delete release, Attach attach, Remove remove) {
  vm.override_function("MEM_INSERTVOB",insert);
  vm.register_external("WLD_INSERTOBJECT",[object](std::string_view visual,std::string_view wp) {
    object(visual,wp);
    });
  vm.override_function("MEM_DELETEVOB",release);
  vm.override_function("OCNPC_PUTINSLOT",attach);
  if(vm.find_symbol_by_name("OCNPC_REMOVEFROMSLOT"))
    vm.override_function("OCNPC_REMOVEFROMSLOT",remove);
  }

inline Object* lookup(Mem32& mem, ptr32_t world, ptr32_t ptr) {
  if(!ptr || !mem.isAllocation(ptr,sizeof(Object),tag))
    return nullptr;
  auto obj = mem.deref<Object>(ptr);
  return obj->home==world && obj->node.data==ptr ? obj : nullptr;
  }

inline Object* fromNode(Mem32& mem, ptr32_t world, ptr32_t node) {
  if(!node)
    return nullptr;
  auto obj = lookup(mem,world,node-uint32_t(offsetof(Object,node)));
  if(!obj)
    throw std::runtime_error("Invalid temporary zCVob tree link");
  return obj;
  }

inline ptr32_t insert(Mem32& mem, ptr32_t world, float x, float y, float z) {
  auto& first = mem.deref<oWorld>(world)->GLOBALVOBTREE_FIRSTCHILD;
  auto old = fromNode(mem,world,ptr32_t(first));
  auto ptr = mem.alloc(sizeof(Object),tag);
  if(!ptr)
    throw std::bad_alloc();
  auto obj = mem.deref<Object>(ptr);
  *obj = {};
  obj->home = world;
  obj->transform[0] = obj->transform[5] = obj->transform[10] = obj->transform[15] = 1.f;
  obj->transform[3] = x;
  obj->transform[7] = y;
  obj->transform[11] = z;
  obj->node.data = ptr;
  obj->node.parent = world+offsetof(oWorld,GLOBALVOBTREE_PARENT);
  obj->node.next = ptr32_t(first);
  first = int32_t(ptr+offsetof(Object,node));
  if(old)
    old->node.prev = ptr32_t(first);
  return ptr;
  }

inline bool erase(Mem32& mem, ptr32_t world, ptr32_t ptr) {
  auto obj = lookup(mem,world,ptr);
  if(!obj)
    return false;
  auto prev = fromNode(mem,world,obj->node.prev);
  auto next = fromNode(mem,world,obj->node.next);
  if(prev)
    prev->node.next = obj->node.next;
  else
    mem.deref<oWorld>(world)->GLOBALVOBTREE_FIRSTCHILD = int32_t(obj->node.next);
  if(next)
    next->node.prev = obj->node.prev;
  mem.free(ptr);
  return true;
  }
}
