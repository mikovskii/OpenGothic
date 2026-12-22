#include <zenkit/addon/daedalus.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>
#include <iostream>
#include <cassert>
#include <bit>
#include <zenkit/DaedalusVm.hh>
#include "game/compatibility/waynet32.h"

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

static void checkWayNet(zenkit::DaedalusVm& vm, Mem32& mem, uint32_t world, const zenkit::WayNet& source) {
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
  mem.free(base);
  }

int main(int argc, char** argv) {
  if(argc<4)
    return 2;
  zenkit::Vfs vfs;
  vfs.mount_disk(argv[1]);
  vfs.mount_disk(argv[2]);
  zenkit::DaedalusScript script;
  script.load(vfs.find("GOTHIC.DAT")->open_read().get());
  assert(WayNet32::supported(script));
  assert(script.find_symbol_by_name("OWORLD.WAYNET")->offset_as_member()==offsetof(oWorld,WAYNET));
  Mem32 mem;
  auto worldPtr = mem.alloc(sizeof(oWorld));
  zenkit::IItem::register_(script);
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
  for(int i=3;i<argc;++i) {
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
    count = world.way_net->points.size();
    checkWayNet(vm,mem,worldPtr,*world.way_net);
    assert(inserts==unsigned(i-2));
    }
  }
