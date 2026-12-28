#include "world/waypoint.h"
#include <zenkit/addon/daedalus.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>
#include <iostream>
#include <cassert>
#include <bit>
#include <zenkit/DaedalusVm.hh>
#include "game/compatibility/waynet32.h"
#include "game/compatibility/scriptvob.h"
#include "game/compatibility/namedvobs.h"

using namespace Compatibility;

// Exercise the installed Ikarus bytecode against the engine's virtual heap.
struct Instance : zenkit::DaedalusTransientInstance {
  Instance(Mem32& mem,uint32_t ptr):mem(mem),ptr(ptr) {}
  Mem32& mem;
  uint32_t ptr;
  mutable std::string text;
  using Symbol = zenkit::DaedalusSymbol;
  int32_t get_int(const Symbol& s,uint16_t i) const override {
    return mem.readInt(ptr+s.offset_as_member()+4*i);
    }
  void set_int(const Symbol& s,uint16_t i,int32_t value) override {
    mem.writeInt(ptr+s.offset_as_member()+4*i,value);
    }
  const std::string& get_string(const Symbol& s,uint16_t i) const override {
    auto z = mem.deref<zString>(ptr+s.offset_as_member()+sizeof(zString)*i);
    text.assign(static_cast<const char*>(mem.deref(z->ptr,z->len)),z->len);
    return text;
    }
  void set_string(const Symbol&,uint16_t,std::string_view) override { std::abort(); }
  void set_float(const Symbol&,uint16_t,float) override { std::abort(); }
  float get_float(const Symbol&,uint16_t) const override { std::abort(); }
  };

static void checkNamedVobs(zenkit::DaedalusVm& vm, Mem32& mem, uint32_t world, const zenkit::World& source) {
  struct Entry { std::string name; uint32_t flags; };
  std::vector<Entry> entries;
  auto visit = [&](auto& recurse, const auto& objects) -> void {
    for(auto& obj:objects) {
      if(obj->type==zenkit::VirtualObjectType::zCVob && !obj->vob_name.empty() && obj->visual &&
         obj->visual->type==zenkit::VisualType::MULTI_RESOLUTION_MESH) {
        auto name = obj->vob_name;
        for(auto& c:name)
          c = char(std::toupper(static_cast<unsigned char>(c)));
        entries.push_back({name,uint32_t(obj->show_visual | (obj->cd_dynamic<<7))});
        }
      recurse(recurse,obj->children);
      }
    };
  visit(visit,source.world_vobs);
  auto bits = vm.find_symbol_by_name("ZCVOB.BITFIELD")->offset_as_member();
  assert(bits==NamedVobs::bitfield);
  auto cmp = uint32_t(vm.find_symbol_by_name("MEMINT_QSORT.COMPARE_G2")->get_int());
  assert(cmp==NamedVobs::compareG2);
  uint32_t bytes = 0;
  auto base = NamedVobs::bind(mem,world,entries,bytes);
  assert(base && mem.findAllocation(bytes,NamedVobs::tag)==base);
  auto out = mem.alloc(sizeof(zCArray));
  auto array = mem.deref<zCArray>(out);
  auto clear = [&]() {
    mem.free(array->ptr);
    *array = {};
    };
  assert(NamedVobs::search(mem,entries,base,"__absent__",out)==0);
  assert(NamedVobs::unique(mem,out));
  assert(NamedVobs::search(mem,entries,base,"spacer",out)==32);
  auto data = static_cast<ptr32_t*>(mem.derefv(array->ptr,32*4));
  std::reverse(data,data+32);
  assert(!NamedVobs::sort(mem,array->ptr,33,4,0));
  assert(!NamedVobs::sort(mem,array->ptr,32,8,cmp));
  assert(!NamedVobs::sort(mem,array->ptr,-1,4,cmp));
  assert(NamedVobs::sort(mem,array->ptr,32,4,cmp));
  assert(std::is_sorted(data,data+32));
  assert(NamedVobs::unique(mem,out) && array->numInArray==32);
  data[0] = data[1];
  assert(NamedVobs::unique(mem,out) && array->numInArray==31);
  clear();
  int requested = 0;
  vm.override_function("CHANGEVOBCOLLISION",[&](std::string_view name,int32_t,int32_t,int32_t dynamic,int32_t show) {
    assert(!dynamic && !show);
    assert(NamedVobs::search(mem,entries,base,std::string(name),out)==1);
    auto ptr = uint32_t(mem.readInt(array->ptr));
    assert((mem.readInt(ptr+bits)&0x81)==0x81 && mem.readInt(ptr+184)==int32_t(world));
    ++requested;
    clear();
    });
  vm.call_function("MG101_DISABLECOLLISION");
  assert(requested==50);
  mem.free(out);
  mem.free(base);
  std::cout << "MG101: 50 collision targets, 32 SPACER objects and pointer sorting passed" << std::endl;
  }

static void checkVobs(zenkit::DaedalusVm& vm, Mem32& mem, uint32_t world, zenkit::Vfs& vfs) {
  assert(ScriptVob::supported(vm));
  auto& root = mem.deref<oWorld>(world)->GLOBALVOBTREE_FIRSTCHILD;
  auto a = ScriptVob::insert(mem,world,1,2,3);
  auto b = ScriptVob::insert(mem,world,4,5,6);
  auto c = ScriptVob::insert(mem,world,7,8,9);
  assert(!ScriptVob::erase(mem,world+4,c));
  assert(ScriptVob::erase(mem,world,b) && !ScriptVob::erase(mem,world,b));
  assert(ScriptVob::erase(mem,world,c));
  assert(ScriptVob::fromNode(mem,world,root)->node.data==a);
  assert(ScriptVob::erase(mem,world,a) && root==0);
  auto actor = vm.allocate_instance<zenkit::INpc>("NONE_1_JORN");
  int amount = 0, calls = 0;
  vm.register_external("NPC_HASITEMS",[&](std::shared_ptr<zenkit::INpc>,int32_t) { return amount; });
  vm.register_external("INTTOSTRING",[](int32_t n) { return std::to_string(n); });
  vm.register_external("CONCATSTRINGS",[](std::string_view l,std::string_view r) { return std::string(l)+std::string(r); });
  auto insert = [&](std::string_view visual,std::string_view wp) {
    assert(!wp.empty() && root==0);
    assert(vfs.find(std::string(visual.substr(0,visual.rfind('.')))+".MRM"));
    return int32_t(ScriptVob::insert(mem,world,1,2,3));
    };
  auto attach = [&](std::shared_ptr<zenkit::INpc> npc,std::string_view slot,int32_t id,int32_t slotId) {
    assert(npc==actor && slotId==21 && (slot=="ZS_BOW" || slot=="ZS_CROSSBOW"));
    assert(mem.readInt(root+16)==id && uint32_t(mem.readInt(id+184))==world);
    ++calls;
    return id;
    };
  auto release = [&](int32_t id) { assert(ScriptVob::erase(mem,world,id)); };
  auto remove = [](std::shared_ptr<zenkit::INpc>,std::string_view,int32_t,int32_t) -> int32_t { std::abort(); };
  ScriptVob::bind(vm,insert,insert,release,attach,remove);
  for(amount=0;amount<=11;++amount) {
    for(auto fn:{"REFRESHBOWQUIVERMODEL","REFRESHCBOWQUIVERMODEL","REFRESHGOBBOQUIVERMODEL"}) {
      vm.call_function(fn,actor);
      assert(root==0);
      }
    }
  assert(calls==36);
  std::cout << "36 temporary quiver insert/attach/delete calls passed" << std::endl;
  }

static void checkWayNet(zenkit::Vfs& vfs, zenkit::DaedalusVm& vm, Mem32& mem, uint32_t world, const zenkit::WayNet& source) {
  std::vector<WayPoint> points;
  for(auto& wp:source.points)
    points.emplace_back(*wp);
  auto base = WayNet32::bind(mem,world,0xbad40000,points);
  mem.deref<oWorld>(world)->WAYNET = base;
  assert(!points.empty() && !points.front().name.empty());
  assert(vm.call_function<std::string>("MEM_GETANYWP")==points.front().name);
  auto net = mem.deref<WayNet32::Net>(base);
  assert(net->world==world);
  vm.call_function<int32_t>("MEM_INSERTITEM",vm.find_symbol_by_name("ITMI_OLDCOIN")->get_instance(),
                            std::bit_cast<int32_t>(123.f),std::bit_cast<int32_t>(-4.f),std::bit_cast<int32_t>(17.f));
  auto node = uint32_t(mem.readInt(base+0x30));
  for(auto& wp:points) {
    assert(node!=0);
    auto ptr = uint32_t(mem.readInt(node+4));
    auto str = mem.deref<zString>(ptr+0x5c);
    assert(str->len>=0);
    auto text = static_cast<const char*>(mem.deref(str->ptr,uint32_t(str->len)+1));
    assert(text && text[str->len]==0 && std::string_view(text,size_t(str->len))==wp.name);
    auto pos = mem.deref<WayNet32::Point>(ptr)->pos;
    assert(pos[0]==wp.pos.x && pos[1]==wp.pos.y && pos[2]==wp.pos.z);
    node = uint32_t(mem.readInt(node+8));
    }
  assert(node==0);
  assert(WayNet32::bind(mem,world,base,points)==base);
  std::cout << "WayNet points=" << points.size() << " first=" << (points.empty() ? "" : points.front().name) << std::endl;
  if(points.size()>10000)
    checkVobs(vm,mem,world,vfs);
  mem.free(base);
  }

int main(int argc, char** argv) {
  if(argc<5)
    return 2;
  zenkit::Vfs vfs;
  vfs.mount_disk(argv[1]);
  vfs.mount_disk(argv[2]);
  vfs.mount_disk(argv[3]);
  zenkit::DaedalusScript script;
  script.load(vfs.find("GOTHIC.DAT")->open_read().get());
  assert(WayNet32::supported(script));
  assert(script.find_symbol_by_name("OWORLD.WAYNET")->offset_as_member()==offsetof(oWorld,WAYNET));
  Mem32 mem;
  auto worldPtr = mem.alloc(sizeof(oWorld));
  zenkit::IItem::register_(script);
  zenkit::INpc::register_(script);
  zenkit::DaedalusVm vm(std::move(script));
  auto instance = [&](int32_t ptr) -> std::shared_ptr<zenkit::DaedalusInstance> {
    return std::make_shared<Instance>(mem,uint32_t(ptr));
    };
  vm.find_symbol_by_name("MEM_WORLD")->set_instance(instance(worldPtr));
  vm.override_function("MEM_PTRTOINST",instance);
  vm.override_function("_^",instance);
  vm.override_function("MEM_READINT",[&](int32_t address){return mem.readInt(address);});
  auto coin = vm.allocate_instance<zenkit::IItem>("ITMI_OLDCOIN");
  vm.register_external("HLP_GETINSTANCEID",[](std::shared_ptr<zenkit::DaedalusInstance> item) {
    return int32_t(item->symbol_index());
    });
  unsigned inserts = 0;
  size_t count = 0;
  vm.register_external("WLD_INSERTITEM",[&](int32_t id,std::string_view name) {
    auto net = mem.deref<oWorld>(worldPtr)->WAYNET;
    auto first = mem.readInt(mem.readInt(net+0x30)+4);
    auto point = mem.deref<WayNet32::Point>(first);
    assert(id==int32_t(coin->symbol_index()) && !name.empty());
    assert(point->pos[0]==123.f && point->pos[1]==-4.f && point->pos[2]==17.f);
    assert(WayNet32::firstPosition(mem,net,count)==Tempest::Vec3(123.f,-4.f,17.f));
    ++inserts;
    });
  for(int i=4;i<argc;++i) {
    auto entry = vfs.find(argv[i]);
    if(!entry)
      return 3;
    auto input = entry->open_read();
    zenkit::World world;
    world.load(input.get(),zenkit::GameVersion::GOTHIC_2);
    const auto& mesh = world.world_mesh;
    std::cout << argv[i] << " materials=" << mesh.materials.size()
              << " vertices=" << mesh.vertices.size() << " roots=" << world.world_vobs.size() << std::endl;
    if(mesh.materials.empty() || mesh.vertices.empty() || !world.way_net)
      return 4;
    if(std::string_view(argv[i])=="ARCHOLOS_MAINLAND.ZEN")
      checkNamedVobs(vm,mem,worldPtr,world);
    count = world.way_net->points.size();
    checkWayNet(vfs,vm,mem,worldPtr,*world.way_net);
    assert(inserts==unsigned(i-3));
    }
  }
