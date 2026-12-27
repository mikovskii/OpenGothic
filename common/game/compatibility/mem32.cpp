#include "mem32.h"
#include "game/serialize.h"

#include <Tempest/Log>
#include <cassert>
#include <cstring>
#include <algorithm>
#include <cstddef>

using namespace Tempest;

Mem32::Mem32() {
  /*
   *  [0x00001000 .. 0x80000000] - (2GB) user space
   *  [0x80000000 .. 0xc0000000] - (1GB) extra space(reserved for opengothic use; pinned memory)
   *  [0xc0000000 .. 0xffffffff] - (1GB) kernel space
   */
  region.emplace_back(Region(0x1000,0x80000000));
  }

Mem32::~Mem32() {
  for(auto& rgn:region) {
    if((rgn.status==S_Allocated || rgn.status==S_Callback) && rgn.real!=nullptr) {
      std::free(rgn.real);
      rgn.real = nullptr;
      }
    }
  }

void Mem32::save(Serialize& out) const {
  uint32_t count = 0;
  uint64_t total = 0;
  for(const auto& r : region) {
    if(r.status==S_Unused)
      continue;
    ++count;
    total += r.size;
    }
  if(count>100000 || total>512ull*1024*1024)
    throw std::runtime_error("Compatibility heap exceeds snapshot limits");
  out.write(count);
  for(const auto& r : region) {
    if(r.status==S_Unused)
      continue;
    out.write(uint8_t(r.status),uint32_t(r.type),r.address,r.size,r.comment,r.real!=nullptr);
    if(r.real)
      out.writeBytes(r.real,r.size);
    }
  }

void Mem32::load(Serialize& in, const std::function<void*(std::string_view,uint32_t)>& pinTarget) {
  // Stage allocations before replacing the live map. Pinned data contains only
  // Gothic values/virtual addresses; resolve its native destination afresh.
  Mem32 next;
  struct PinData { void* dst; std::vector<uint8_t> bytes; };
  std::vector<PinData> pins;
  std::unordered_set<void*> pinAddresses;
  uint32_t count = 0;
  in.read(count);
  if(count>100000)
    throw std::runtime_error("Invalid compatibility region count");
  uint64_t total = 0, end = 0x1000;
  for(uint32_t i=0;i<count;++i) {
    uint8_t status = 0;
    uint32_t type = 0, address = 0, size = 0;
    std::string comment;
    bool data = false;
    uint32_t commentSize = 0;
    in.read(status,type,address,size,commentSize);
    if(commentSize>1024) throw std::runtime_error("Invalid compatibility region name");
    comment.resize(commentSize);
    in.readBytes(comment.data(),comment.size());
    in.read(data);
    total += size;
    if(size==0 || address<end || uint64_t(address)+size>0x80001000ull ||
       total>512ull*1024*1024 || status<S_Allocated || status>S_Callback ||
       type>uint32_t(Type::firstScriptReference)+100000 || (status!=S_Callback && (!data || type!=uint32_t(Type::plain))) ||
       (status==S_Callback && type==uint32_t(Type::plain)))
      throw std::runtime_error("Invalid compatibility memory region");
    end = uint64_t(address)+size;
    auto* r = next.implAllocAt(address,size);
    if(!r)
      throw std::runtime_error("Overlapping compatibility memory region");
    r->status = Status(status);
    r->size = size;
    r->type = Type(type);
    r->comment = std::move(comment);
    if(r->status==S_Callback && r->type<Type::firstScriptReference) {
      const auto* old = implTranslate(address);
      if(!old || old->address!=address || old->status!=S_Callback || old->type!=r->type || old->size!=size)
        throw std::runtime_error("Incompatible fixed memory binding");
      }
    if(r->status==S_Pin) {
      for(const auto& old : region)
        if(old.status==S_Pin && old.comment==r->comment && old.size==size) {
          r->real = old.real;
          break;
          }
      if(!r->real)
        r->real = pinTarget(r->comment,size);
      if(!r->real || !pinAddresses.insert(r->real).second)
        throw std::runtime_error("Unknown or duplicate compatibility pin: "+r->comment);
      pins.push_back({r->real,std::vector<uint8_t>(size)});
      in.readBytes(pins.back().bytes.data(),size);
      } else if(data) {
      r->real = std::calloc(size,1);
      if(!r->real)
        throw std::bad_alloc();
      in.readBytes(r->real,size);
      }
    }
  for(const auto& old : region) {
    if(old.status!=S_Pin && !(old.status==S_Callback && old.type<Type::firstScriptReference))
      continue;
    auto* r = next.implTranslate(old.address);
    if(!r || r->address!=old.address || r->size!=old.size || r->status!=old.status || r->type!=old.type || r->comment!=old.comment)
      throw std::runtime_error("Incompatible native memory layout");
    }
  region.swap(next.region);
  for(auto& p : pins)
    std::memcpy(p.dst,p.bytes.data(),p.bytes.size());
  std::erase_if(memMap,[](const auto& p) { return p.first>=Type::firstScriptReference; });
  }

Mem32::Type Mem32::regionType(ptr32_t address, uint32_t size) const {
  for(const auto& r : region)
    if(r.status==S_Callback && r.address==address && r.size==size)
      return r.type;
  throw std::runtime_error("Missing compatibility reference region");
  }

Mem32::ptr32_t Mem32::findAllocation(uint32_t size, std::string_view comment) const {
  for(auto& r:region)
    if(r.comment==comment && isAllocation(r.address,size,comment))
      return r.address;
  return 0;
  }

std::vector<Mem32::ptr32_t> Mem32::findAllocations(uint32_t size, std::string_view comment) const {
  std::vector<ptr32_t> ret;
  for(auto& r:region)
    if(r.comment==comment && isAllocation(r.address,size,comment))
      ret.push_back(r.address);
  return ret;
  }

bool Mem32::isInside(ptr32_t address, std::string_view comment) const {
  auto r = std::upper_bound(region.begin(),region.end(),address,[](ptr32_t ptr, const Region& r) {
    return ptr<r.address;
    });
  if(r==region.begin())
    return false;
  --r;
  return r->status==S_Allocated && address-r->address<r->size && r->comment==comment;
  }

bool Mem32::isAllocation(ptr32_t address, uint32_t size, std::string_view comment) const {
  // Splitting/coalescing regions and snapshot loading preserve address order.
  const auto r = std::lower_bound(region.begin(),region.end(),address,[](const Region& r, ptr32_t ptr) {
    return r.address<ptr;
    });
  return r!=region.end() && r->address==address && r->status==S_Allocated && r->type==Type::plain &&
         r->size==((size+memAlign-1)/memAlign)*memAlign && r->comment==comment;
  }

void Mem32::validateCallbacks() const {
  for(const auto& r : region)
    if(r.status!=S_Unused && r.type!=Type::plain && !memMap.contains(r.type))
      throw std::runtime_error("Missing compatibility memory binding");
  }

Mem32::ptr32_t Mem32::pinAddress(std::string_view comment) const {
  for(const auto& r : region)
    if(r.status==S_Pin && r.comment==comment)
      return r.address;
  return 0;
  }

Mem32::Type Mem32::nextScriptReferenceType() const {
  constexpr auto first = uint32_t(Type::firstScriptReference);
  for(uint32_t type=first; type<=first+100000; ++type) {
    const auto value = Type(type);
    if(!memMap.contains(value) && std::none_of(region.begin(),region.end(),[value](const auto& r) {
         return r.status==S_Callback && r.type==value;
         }))
      return value;
    }
  throw std::bad_alloc();
  }

void Mem32::implSetCallbackR(Type t, std::function<void(void*, uint32_t)> fn, size_t elt) {
  auto& m       = memMap[t];
  m.read        = std::move(fn);
  m.elementSize = uint32_t(elt);
  }

void Mem32::implSetCallbackW(Type t, std::function<void(void*, uint32_t)> fn, size_t elt) {
  auto& m       = memMap[t];
  m.write       = std::move(fn);
  m.elementSize = uint32_t(elt);
  }

Mem32::ptr32_t Mem32::pin(void* mem, ptr32_t address, uint32_t size, const char* comment) {
  if(auto rgn = implAllocAt(address,size)) {
    rgn->size    = size;
    rgn->real    = mem;
    rgn->status  = S_Pin;
    rgn->comment = comment==nullptr ? "" : comment;
    return address;
    }
  throw std::bad_alloc();
  }

Mem32::ptr32_t Mem32::pin(void* mem, uint32_t size, const char* comment) {
  if(auto rgn = implAlloc(size)) {
    rgn->size    = size;
    rgn->real    = mem;
    rgn->status  = S_Pin;
    rgn->comment = comment==nullptr ? "" : comment;
    return rgn->address;
    }
  throw std::bad_alloc();
  }

Mem32::ptr32_t Mem32::pin(ptr32_t address, uint32_t size, Type type) {
  if(auto rgn = implAllocAt(address,size)) {
    rgn->type   = type;
    rgn->size   = size;
    rgn->real   = nullptr; // allocated on demand
    rgn->status = S_Callback;
    return address;
    }
  throw std::bad_alloc();
  }

Mem32::ptr32_t Mem32::alloc(ptr32_t address, uint32_t size, const char* comment) {
  if(auto rgn = implAllocAt(address,size)) {
    rgn->real = std::calloc(rgn->size,1);
    if(rgn->real==nullptr) {
      compactage();
      return 0;
      }
    rgn->size    = size;
    rgn->status  = S_Allocated;
    rgn->comment = comment==nullptr ? "" : comment;
    return address;
    }
  throw std::bad_alloc();
  }

Mem32::ptr32_t Mem32::alloc(uint32_t size, const char* comment) {
  if(auto rgn = implAlloc(size)) {
    rgn->real = std::calloc(rgn->size,1);
    if(rgn->real==nullptr) {
      compactage();
      return 0;
      }
    rgn->status  = S_Allocated;
    rgn->comment = comment==nullptr ? "" : comment;
    return rgn->address;
    }
  return 0;
  }

Mem32::ptr32_t Mem32::alloc(uint32_t size, Type type, const char* comment) {
  if(auto rgn = implAlloc(size)) {
    rgn->type    = type;
    rgn->status  = S_Callback;
    rgn->comment = comment==nullptr ? "" : comment;
    return rgn->address;
    }
  return 0;
  }

void Mem32::free(ptr32_t address) {
  if(address==0)
    return;
  // regions are sorted by address
  const auto it = std::lower_bound(region.begin(),region.end(),address,[](const Region& r, ptr32_t ptr) {
    return r.address<ptr;
    });
  if(it!=region.end() && it->address==address) {
    if(it->status!=S_Pin)
      std::free(it->real);
    it->type   = Type::plain;
    it->real   = nullptr;
    it->status = S_Unused;
    mergeUnused(size_t(it-region.begin()));
    return;
    }
  Log::e("mem_free: heap block wan't allocated by script: ", reinterpret_cast<void*>(uint64_t(address)));
  }

const void* Mem32::deref(ptr32_t address, uint32_t size) {
  auto r = translate(address);
  if(r==nullptr) {
    Log::e("deref: address translation failure: ", reinterpret_cast<void*>(uint64_t(address)));
    return nullptr;
    }
  if(size>r->size-(address-r->address)) {
    Log::e("deref: memmory block is too small: ", reinterpret_cast<void*>(uint64_t(address)), " ", size);
    return nullptr;
    }
  const auto rgn = *r;
  memSyncRead(rgn.type, rgn, address, size);
  address -= rgn.address;
  return reinterpret_cast<uint8_t*>(rgn.real)+address;
  }

void* Mem32::derefv(ptr32_t address, uint32_t size) {
  auto rgn = translate(address);
  if(rgn==nullptr) {
    Log::e("deref: address translation failure: ", reinterpret_cast<void*>(uint64_t(address)));
    return nullptr;
    }
  if(size>rgn->size-(address-rgn->address)) {
    Log::e("deref: memmory block is too small: ", reinterpret_cast<void*>(uint64_t(address)), " ", size);
    return nullptr;
    }
  if(rgn->status==S_Callback) {
    Log::e("deref: unable to deref callback-memory: ", reinterpret_cast<void*>(uint64_t(address)));
    return nullptr;
    }
  // memSyncRead(rgn->type, rgn, address, size);
  address -= rgn->address;
  return reinterpret_cast<uint8_t*>(rgn->real)+address;
  }

auto Mem32::deref(ptr32_t address) -> std::tuple<void*, uint32_t> {
  auto r = translate(address);
  if(r==nullptr) {
    Log::e("deref: address translation failure: ", reinterpret_cast<void*>(uint64_t(address)));
    return {nullptr,0};
    }

  const auto     rgn   = *r;
  const ptr32_t  dAddr = address - rgn.address;
  const uint32_t size  = rgn.size - dAddr;
  memSyncRead(rgn.type, rgn, address, size);
  return {reinterpret_cast<uint8_t*>(rgn.real)+dAddr, size};
  }

void Mem32::mergeUnused(size_t i) {
  // everything else is already merged: only neighbours of the block matter
  const auto canMerge = [this](size_t a) {
    return a+1<region.size() && region[a].status==S_Unused && region[a+1].status==S_Unused &&
           region[a].address+region[a].size==region[a+1].address;
    };
  if(canMerge(i)) {
    region[i].size += region[i+1].size;
    region.erase(region.begin()+ptrdiff_t(i+1));
    }
  if(i>0 && canMerge(i-1)) {
    region[i-1].size += region[i].size;
    region.erase(region.begin()+ptrdiff_t(i));
    }
  }

void Mem32::compactage() {
  for(size_t i=0; i+1<region.size(); ) {
    auto& a = region[i+0];
    auto& b = region[i+1];
    if(a.status==S_Unused && a.status==b.status && a.address+a.size==b.address) {
      a.size += b.size;
      b.size = 0;
      region.erase(region.begin()+ptrdiff_t(i+1));
      } else {
      ++i;
      }
    }
  }

Mem32::Region* Mem32::checkedRegion(ptr32_t address, size_t size, bool writing) {
  auto r = implTranslate(address);
  if(!r || !address)
    return nullptr;
  const auto offset = address-r->address;
  if(size>r->size-offset)
    return nullptr;
  if(r->type!=Type::plain) {
    auto cb = memMap.find(r->type);
    if(cb==memMap.end() || !cb->second.read || (writing && !cb->second.write))
      return nullptr;
    // Synchronization touches whole elements, even for an unaligned read.
    const auto stride = cb->second.elementSize;
    if(!stride || offset+size>r->size-r->size%stride)
      return nullptr;
    }
  if(r->status==S_Callback && !r->real)
    return translate(address);
  return r->real ? r : nullptr;
  }

std::span<const uint8_t> Mem32::readBytes(uint32_t address, size_t size) {
  auto r = checkedRegion(address,size,false);
  if(!r)
    return {};
  // A callback may allocate another region and move the region table.
  const auto regionCopy = *r;
  memSyncRead(regionCopy.type,regionCopy,address,uint32_t(size));
  return {static_cast<const uint8_t*>(regionCopy.real)+(address-regionCopy.address),size};
  }

bool Mem32::writeBytes(uint32_t address, std::span<const uint8_t> bytes) {
  auto r = checkedRegion(address,bytes.size(),true);
  if(!r)
    return false;
  const auto regionCopy = *r;
  memSyncRead(regionCopy.type,regionCopy,address,uint32_t(bytes.size()));
  std::memcpy(static_cast<uint8_t*>(regionCopy.real)+(address-regionCopy.address),bytes.data(),bytes.size());
  memSyncWrite(regionCopy.type,regionCopy,address,uint32_t(bytes.size()));
  return true;
  }

void Mem32::writeInt(ptr32_t address, int32_t v) {
  if(!writeWord(address,uint32_t(v)))
    Log::e("mem_writeint: address translation failure: ", reinterpret_cast<void*>(uint64_t(address)));
  }

int32_t Mem32::readInt(ptr32_t address) {
  uint32_t value = 0;
  if(!readWord(address,value))
    Log::e("mem_readint:  address translation failure: ", reinterpret_cast<void*>(uint64_t(address)));
  return int32_t(value);
  }

void Mem32::copyBytes(ptr32_t psrc, ptr32_t pdst, uint32_t size) {
  auto s = translate(psrc);
  auto d = translate(pdst);
  if(s==nullptr || s->status==S_Unused) {
    Log::e("mem_copybytes: address translation failure: ", reinterpret_cast<void*>(uint64_t(psrc)));
    return;
    }
  if(d==nullptr || d->status==S_Unused) {
    Log::e("mem_copybytes: address translation failure: ", reinterpret_cast<void*>(uint64_t(pdst)));
    return;
    }
  const auto    src   = *s;
  const auto    dst   = *d;

  size_t sOff = psrc - src.address;
  size_t dOff = pdst - dst.address;
  size_t sz   = size;
  if(src.size<sOff+size) {
    Log::e("mem_copybytes: copy-size exceed source block size: ", size);
    sz = std::min(src.size-sOff,sz);
    }
  if(dst.size<dOff+size) {
    Log::e("mem_copybytes: copy-size exceed destination block size: ", size);
    sz = std::min(dst.size-dOff,sz);
    }
  memSyncRead(src.type, src, ptr32_t(src.address+sOff), uint32_t(sz));
  memSyncRead(dst.type, dst, ptr32_t(dst.address+dOff), uint32_t(sz));
  std::memcpy(reinterpret_cast<uint8_t*>(dst.real)+dOff,
              reinterpret_cast<uint8_t*>(src.real)+sOff,
              sz);
  memSyncWrite(dst.type, dst, ptr32_t(dst.address+dOff), uint32_t(sz));
  }

Mem32::Region* Mem32::implAlloc(uint32_t size) {
  if(size>UINT32_MAX-(memAlign-1))
    return nullptr;
  size = ((size+memAlign-1)/memAlign)*memAlign;

  // Scripts address globals of Gothic2.exe directly. Keep our own blocks out of its
  // image, otherwise such an access silently reads or damages unrelated data.
  constexpr uint64_t imageBegin = 0x400000, imageEnd = 0xb52000;
  for(const auto& r : region) {
    if(r.status!=S_Unused)
      continue;
    uint64_t at = (uint64_t(r.address)+memAlign-1)/memAlign*memAlign;
    if(at<imageEnd && at+size>imageBegin)
      at = imageEnd;
    if(at+size<=uint64_t(r.address)+r.size)
      return implAllocAt(ptr32_t(at),size);
    }

  return nullptr;
  }

Mem32::ptr32_t Mem32::realloc(ptr32_t address, uint32_t size) {
  if(size>UINT32_MAX-(memAlign-1))
    return 0;
  size = ((size+memAlign-1)/memAlign)*memAlign;
  if(implRealloc(address,size))
    return address;

  auto next = implAlloc(size);
  if(next==nullptr)
    return 0;

  auto src = translate(address);
  if(src==nullptr) {
    if(address!=0) {
      Log::e("realloc: address translation failure: ", reinterpret_cast<void*>(uint64_t(address)));
      compactage();
      return 0;
      }
    }

  auto ret = next->address;
  next->status = S_Allocated;

  if(src!=nullptr) {
    next->type    = src->type;
    next->real    = std::realloc(src->real, next->size);
    next->comment = src->comment;
    if(size>src->size)
      std::memset(reinterpret_cast<uint8_t*>(next->real)+src->size, 0, size-src->size);

    src->real     = nullptr;
    src->status   = S_Unused;
    compactage();
    } else {
    next->real    = std::calloc(next->size, 1);
    }

  return ret;
  }

Mem32::Region* Mem32::implAllocAt(ptr32_t address, uint32_t size) {
  size_t first = 0;
  if(address!=0) {
    // regions are sorted by address and don't overlap: only the last one that starts before can fit
    const auto it = std::upper_bound(region.begin(),region.end(),address,[](ptr32_t ptr, const Region& r) {
      return ptr<r.address;
      });
    if(it!=region.begin())
      first = size_t(it-region.begin())-1;
    }

  for(size_t i=first; i<region.size(); ++i) {
    auto& rgn = region[i];

    if(address!=0) {
      if(address<rgn.address || size>rgn.size || address-rgn.address>rgn.size-size)
        continue;
      } else {
      if(rgn.size<size)
        continue;
      }

    if(rgn.status!=S_Unused) {
      Log::e("DMA: failed to pin a ",size," bytes of memory: block is in use");
      return 0;
      }

    if(address==0)
      address = region[i].address;

    if(region[i].address<address) {
      uint32_t off = (address-region[i].address);
      auto p2 = region[i];
      p2.address+=off;
      p2.size   -=off;
      region.insert(region.begin()+ptrdiff_t(i+1),p2);
      region[i].size = off;
      ++i;
      }
    if(size!=region[i].size) {
      auto p2 = region[i];
      p2.address+=size;
      p2.size   -=size;
      region.insert(region.begin()+ptrdiff_t(i+1),p2);
      }
    region[i].size = size;
    return &region[i];
    }
  return nullptr;
  }

bool Mem32::implRealloc(ptr32_t address, uint32_t nsize) {
  if(address==0)
    return false;
  // NOTE: in place only
  for(size_t i=0; i<region.size(); ++i) {
    auto& rgn = region[i];
    if(rgn.address!=address)
      continue; //TODO: binary-search

    if(nsize==rgn.size)
      return true;

    if(nsize<rgn.size) {
      auto next = std::realloc(rgn.real, nsize);
      if(next==nullptr)
        return false;
      rgn.real = next;
      Region frgn(address+nsize, rgn.size-nsize);
      rgn.size = nsize;
      region.insert(region.begin() + intptr_t(i + 1), frgn);
      mergeUnused(i+1);
      return true;
      }

    if(i+1==region.size())
      return false; // can't expand

    auto& rgn1 = region[i+1];
    if(rgn1.status==S_Unused && rgn.size + rgn1.size>=nsize) {
      auto next = std::realloc(rgn.real, nsize);
      if(next==nullptr)
        return false;
      std::memset(reinterpret_cast<uint8_t*>(next)+rgn.size, 0, nsize-rgn.size);
      rgn1.address += (nsize-rgn.size);
      rgn1.size    -= (nsize-rgn.size);
      rgn.real      = next;
      rgn.size      = nsize;
      if(rgn1.size==0)
        compactage();
      return true;
      }

    return false;
    }
  return false;
  }

Mem32::Region* Mem32::implTranslate(ptr32_t address) {
  // Splitting/coalescing regions and snapshot loading preserve address order.
  auto r = std::upper_bound(region.begin(),region.end(),address,[](ptr32_t ptr, const Region& r) {
    return ptr<r.address;
    });
  if(r==region.begin())
    return nullptr;
  --r;
  if(address-r->address<r->size && r->status!=S_Unused)
    return &*r;
  return nullptr;
  }

Mem32::Region* Mem32::translate(ptr32_t address) {
  if(address==0)
    return nullptr;

  auto ret = implTranslate(address);
  if(ret==nullptr)
    return nullptr;

  auto& rgn = *ret;
  if(rgn.status!=S_Callback)
    return ret;

  if(rgn.real==nullptr) {
    rgn.real = std::calloc(rgn.size, 1);
    if(rgn.real==nullptr)
      throw std::bad_alloc();
    }
  return ret;
  }

void Mem32::memSyncRead(Type type, const Region& rgn, ptr32_t address, uint32_t size) {
  if(type==Type::plain)
    return;
  auto m = memMap.find(type);
  if(m==memMap.end()) {
    throw std::logic_error("DMA: callback is not provided for callback memory!");
    }
  memSyncRead(m->second, rgn, address, size);
  }

void Mem32::memSyncRead(Callback& cb, const Region& rgn, ptr32_t address, uint32_t size) {
  address -= rgn.address;

  const uint32_t begin = address/cb.elementSize;
  const uint32_t end   = (address+size+cb.elementSize-1)/cb.elementSize;

  auto ptr = reinterpret_cast<uint8_t*>(rgn.real);
  for(size_t i=begin; i<end; ++i) {
    cb.read(ptr+i*cb.elementSize, uint32_t(i));
    }
  }

void Mem32::memSyncWrite(Type type, const Region& rgn, ptr32_t address, uint32_t size) {
  if(type==Type::plain)
    return;
  auto m = memMap.find(type);
  if(m==memMap.end()) {
    Log::e("memSyncWrite: unable to write to mapped memory: ", reinterpret_cast<void*>(uint64_t(address)));
    return;
    }
  memSyncWrite(m->second, rgn, address, size);
  }

void Mem32::memSyncWrite(Callback& cb, const Region& rgn, ptr32_t address, uint32_t size) {
  if(!cb.write) {
    Log::e("memSyncWrite: unable to write to mapped memory: ", reinterpret_cast<void*>(uint64_t(address)));
    return;
    }

  address -= rgn.address;
  const uint32_t begin = address/cb.elementSize;
  const uint32_t end   = (address+size+cb.elementSize-1)/cb.elementSize;

  auto ptr = reinterpret_cast<uint8_t*>(rgn.real);
  for(size_t i=begin; i<end; ++i) {
    cb.write(ptr+i*cb.elementSize, uint32_t(i));
    }
  }
