#pragma once

#include "mem32.h"
#include <algorithm>
#include <cctype>
#include <limits>
#include <string_view>
#include <stdexcept>

namespace Compatibility::NamedVobs {
inline constexpr uint32_t stride = 288, bitfield = 260;
inline constexpr char tag[] = "named static zCVobs";
inline constexpr ptr32_t compareG2 = 0x553ca0;

template<class Entries>
uint32_t bind(Mem32& mem, ptr32_t world, const Entries& entries, uint32_t& bytes) {
  if(entries.empty())
    return 0;
  if(entries.size()>0x7ffffff0u/stride)
    throw std::length_error("Too many named static objects");
  bytes = uint32_t(entries.size())*stride;
  auto base = mem.findAllocation(bytes,tag);
  if(!base)
    base = mem.alloc(bytes,tag);
  if(!base)
    throw std::bad_alloc();
  auto data = static_cast<uint32_t*>(mem.derefv(base,bytes));
  for(size_t i=0;i<entries.size();++i) {
    auto row = data+i*(stride/4);
    row[184/4] = world;
    row[bitfield/4] = entries[i].flags;
    }
  return base;
  }

// MEM_SearchAllVobsByName supplies a fresh zCArray and owns both allocations.
template<class Entries>
int search(Mem32& mem, const Entries& entries, ptr32_t base, std::string name, ptr32_t out) {
  if(!mem.isAllocation(out,sizeof(zCArray),"") || (!base && !entries.empty()))
    return -1;
  auto array = mem.deref<zCArray>(out);
  if(array->ptr || array->numAlloc || array->numInArray)
    return -1;
  for(char& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  std::vector<ptr32_t> found;
  for(size_t i=0;i<entries.size();++i)
    if(entries[i].name==name)
      found.push_back(base+uint32_t(i)*stride);
  if(found.empty())
    return 0;
  auto bytes = uint32_t(found.size()*sizeof(ptr32_t));
  auto ptr = mem.alloc(bytes,"Vob search results");
  if(!ptr)
    throw std::bad_alloc();
  auto dst = static_cast<ptr32_t*>(mem.derefv(ptr,bytes));
  std::copy(found.begin(),found.end(),dst);
  *array = {ptr,int32_t(found.size()),int32_t(found.size())};
  return array->numInArray;
  }

// Ikarus normally advances this loop by rewriting MEM_STACKPOS.POSITION.
// Keep only adjacent distinct entries, just like MEM_ArrayUnique.
inline bool unique(Mem32& mem, ptr32_t out) {
  if(!out || out%4 || out>UINT32_MAX-sizeof(zCArray))
    return false;
  auto array = mem.deref<zCArray>(out);
  if(!array || array->numInArray<0 || array->numInArray>array->numAlloc)
    return false;
  auto count = uint32_t(array->numInArray);
  if(count==0)
    return true;
  if(!array->ptr || array->ptr%4 || uint64_t(array->ptr)+uint64_t(count)*4>UINT32_MAX)
    return false;
  auto data = static_cast<ptr32_t*>(mem.derefv(array->ptr,count*4));
  if(!data)
    return false;
  array->numInArray = int32_t(std::unique(data,data+count)-data);
  return true;
  }

inline bool sort(Mem32& mem,ptr32_t base,int count,int size,ptr32_t comparator) {
  if(size!=4 || count<0 || comparator!=compareG2)
    return false;
  if(count==0)
    return true;
  if(!base || base%4!=0 || uint64_t(base)+uint64_t(count)*4>std::numeric_limits<uint32_t>::max())
    return false;
  auto data = static_cast<int32_t*>(mem.derefv(base,uint32_t(count)*4));
  if(!data)
    return false;
  std::sort(data,data+count);
  return true;
  }
}
