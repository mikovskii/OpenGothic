#pragma once

#include "mem32.h"
#include "world/waypoint.h"
#include <zenkit/DaedalusScript.hh>
#include <cstddef>
#include <cstring>
#include <span>
#include <stdexcept>

namespace Compatibility::WayNet32 {
// Gothic II's list nodes and zStrings contain virtual addresses only.
struct Net {
  uint32_t base[9], world, compare, data, next, rest[6];
  };
struct Node {
  uint32_t compare, data, next;
  };
struct Point {
  uint32_t base[16], underwater;
  float pos[3], dir[3];
  zString name;
  uint32_t rest[3];
  };
static_assert(sizeof(Net)==76 && sizeof(Node)==12 && sizeof(Point)==124);
inline constexpr char tag[] = "Ikarus WayNet";

inline bool supported(zenkit::DaedalusScript& script) {
  auto matches = [&](const char* name, size_t offset) {
    auto field = script.find_symbol_by_name(name);
    return field && field->is_member() && field->offset_as_member()==offset;
    };
  return matches("ZCWAYNET.WPLIST_NEXT",offsetof(Net,next)) &&
         matches("ZCLISTSORT.DATA",offsetof(Node,data)) &&
         matches("ZCLISTSORT.NEXT",offsetof(Node,next)) &&
         matches("ZCWAYPOINT.POS",offsetof(Point,pos)) &&
         matches("ZCWAYPOINT.DIR",offsetof(Point,dir)) &&
         matches("ZCWAYPOINT.NAME",offsetof(Point,name));
  }

inline uint32_t bytes(std::span<const WayPoint> points) {
  uint64_t size = sizeof(Net);
  for(auto& wp:points)
    size += sizeof(Node)+sizeof(Point)+wp.name.size()+1;
  if(size>0x7ffffff0u)
    throw std::length_error("WayNet exceeds script address space");
  return uint32_t(size);
  }

inline Tempest::Vec3 firstPosition(Mem32& mem, uint32_t base, size_t count) {
  const auto first = base+sizeof(Net)+count*sizeof(Node);
  auto wp = mem.deref<const Point>(uint32_t(first));
  return {wp->pos[0],wp->pos[1],wp->pos[2]};
  }

inline uint32_t bind(Mem32& mem, uint32_t world, uint32_t previous, std::span<const WayPoint> points) {
  const auto size = bytes(points);
  // Reuse the saved allocation so existing script references remain valid.
  const auto base = mem.isAllocation(previous,size,tag) ? previous : mem.alloc(size,tag);
  if(!base)
    throw std::bad_alloc();
  auto net = mem.deref<Net>(base);
  *net = {};
  net->world = world;
  uint32_t node = base+sizeof(Net);
  uint32_t data = node+uint32_t(points.size()*sizeof(Node));
  uint32_t text = data+uint32_t(points.size()*sizeof(Point));
  net->next = points.empty() ? 0 : node;
  for(auto& wp:points) {
    auto link = mem.deref<Node>(node);
    *link = {0,data,&wp==&points.back() ? 0u : node+uint32_t(sizeof(Node))};
    auto p = mem.deref<Point>(data);
    *p = {};
    p->underwater = wp.underWater;
    p->pos[0] = wp.pos.x; p->pos[1] = wp.pos.y; p->pos[2] = wp.pos.z;
    p->dir[0] = wp.dir.x; p->dir[1] = wp.dir.y; p->dir[2] = wp.dir.z;
    auto length = uint32_t(wp.name.size());
    p->name = {0,0,text,int32_t(length),int32_t(length+1)};
    std::memcpy(mem.derefv(text,length+1),wp.name.c_str(),length+1);
    node += sizeof(Node);
    data += sizeof(Point);
    text += length+1;
    }
  return base;
  }
}
