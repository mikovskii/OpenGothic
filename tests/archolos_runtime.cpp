#include "game/compatibility/mem32instances.h"
#include "game/compatibility/archolos/items.h"
#include "game/questlog.h"
#include "game/compatibility/scriptoptions.h"
#include "world/musiczone.h"
#include <zenkit/DaedalusVm.hh>
#include <zenkit/Vfs.hh>
#include <cassert>
#include <iostream>

using namespace zenkit;

static void itemFlags(DaedalusVm& vm) {
  vm.override_function("NPC_CHANGEFACE",[](std::shared_ptr<INpc>,int) {});
  vm.override_function("B_UNFUCKITEMFLAGS",[](std::shared_ptr<INpc>) {});
  vm.override_function("ENABLEMUSICZONE",[](std::string_view,int) {});
  vm.override_function("LOG_MOVETOTOP",[](std::string_view) {});
  auto cls = vm.find_symbol_by_name("ZCLISTSORT");
  auto node = std::make_shared<DaedalusOpaqueInstance>(*cls,vm.find_class_members(*cls));
  vm.allocate_instance(node,"UNFUCKITEMFLAGS_HOOK.L");
  vm.find_symbol_by_name("ZCLISTSORT.DATA")->set_int(2,0,node.get());
  auto item = vm.allocate_instance<IItem>("ITMI_OLDCOIN");
  vm.override_function("_^",[&](int addr) -> std::shared_ptr<DaedalusInstance> {
    if(addr==1)
      return node;
    assert(addr==2);
    return item;
    });
  for(int category:{0,1,16,17,32,128})
    for(uint32_t flags:{0u,16u,17u,0x80000010u,0xffffffffu}) {
      item->main_flag = category;
      item->flags = ItemFlag(flags);
      vm.call_function("UNFUCKITEMFLAGS_HOOK",1);
      const auto expected = item->flags;
      item->flags = ItemFlag(flags);
      Archolos::normalizeItemFlags(*item);
      assert(item->flags==expected);
      }
  std::cout << "30 inventory cases matched Daedalus\n";
  }

static void talkLoop(DaedalusVm& vm) {
  auto cls = vm.find_symbol_by_name("OCINFORMATIONMANAGER");
  auto manager = std::make_shared<DaedalusOpaqueInstance>(*cls,vm.find_class_members(*cls));
  vm.allocate_instance(manager,"MEM_INFORMATIONMAN");
  auto partner = vm.find_symbol_by_name("OCINFORMATIONMANAGER.NPC");
  auto jorn = vm.allocate_instance<INpc>("NONE_1_JORN");
  auto hero = vm.allocate_instance<INpc>("PC_HERO");
  vm.global_self()->set_instance(jorn);
  vm.global_other()->set_instance(hero);
  vm.register_external("INFOMANAGER_HASFINISHED",[partner,manager]() -> int32_t {
    return partner->get_int(0,manager.get())==0;
    });
  vm.register_external("NPC_ISPLAYER",[hero](std::shared_ptr<INpc> npc) -> int32_t { return npc==hero; });
  vm.override_function("B_STOPLOOKAT",[](std::shared_ptr<INpc>) {});
  vm.register_external("MDL_STARTFACEANI",[](std::shared_ptr<INpc>,std::string_view,float,float) {});
  auto tick = [&]() { return vm.call_function<int32_t>("ZS_TALK_LOOP"); };
  for(int repeat=0;repeat<2;++repeat) {
    vm.find_symbol_by_name("ZSTALKBUGFIX")->set_int(0);
    vm.find_symbol_by_name("ZSTALKBUGFIX2")->set_int(0);
    hero->aivar[4] = jorn->aivar[4] = 1;
    jorn->aivar[49] = 0x201;
    partner->set_int(0,0,manager.get());
    for(int i=0;i<60;++i)
      assert(tick()==0);
    assert(hero->aivar[4]==1 && jorn->aivar[49]==0x201);
    assert(vm.call_function<int32_t>("ISHEROINVISIBLE")==1);
    partner->set_int(0x10000,0,manager.get());
    assert(tick()==0);
    assert(hero->aivar[4]==1);
    partner->set_int(0,0,manager.get());
    assert(tick()==1);
    assert(vm.call_function<int32_t>("ISHEROINVISIBLE")==0);
    assert(!hero->aivar[4] && !jorn->aivar[4] && jorn->aivar[49]==1);
    }
  std::cout << "ZS_TALK_LOOP: reproduced stall and verified cleanup twice\n";
  }

int main(int argc, char** argv) {
  static_assert(sizeof(Compatibility::zCTimer)==40);
  Compatibility::zCTimer motionTimer{};
  assert(std::bit_cast<float>(motionTimer.FACTORMOTION)==1.f);
  motionTimer.FACTORMOTION = 0;
  motionTimer.restoreMotionFactor();
  assert(std::bit_cast<float>(motionTimer.FACTORMOTION)==1.f);
  motionTimer.FACTORMOTION = std::bit_cast<int32_t>(0.5f);
  motionTimer.restoreMotionFactor();
  assert(std::bit_cast<float>(motionTimer.FACTORMOTION)==0.5f);

  if(argc!=2)
    return 2;
  Vfs vfs;
  vfs.mount_disk(argv[1]);
  DaedalusScript script;
  script.load(vfs.find("GOTHIC.DAT")->open_read().get());
  IItem::register_(script);
  INpc::register_(script);
  script.register_as_opaque("ZCLISTSORT");
  DaedalusVm vm(std::move(script));
  itemFlags(vm);
  auto manager = vm.find_symbol_by_name("MEMINT_OCINFORMATIONMANAGER_ADDRESS");
  auto partner = vm.find_symbol_by_name("OCINFORMATIONMANAGER.NPC");
  assert(manager && partner && manager->get_int()+partner->offset_as_member()==0xaac478);
  // Opaque registration changes member offsets. Check the original DAT layout first.
  vm.register_as_opaque("OCINFORMATIONMANAGER");
  talkLoop(vm);
  Compatibility::ScriptOptions options;
  assert(!options.get("GAME","x"));
  assert(!options.set("GAME","bad=key","value"));
  assert(!options.set("GAME","x","0\n[OTHER]"));
  assert(options.set("Game","x",""));
  assert(options.hasSection("game") && options.get("GAME","X").value().empty());
  assert(options.set("game","X","1"));
  int writes = 0;
  options.drain([&](auto& section, auto& key, auto& value) {
    ++writes;
    assert(section=="GAME" && key=="X" && value=="1");
    assert(options.set("GAME","other","2"));
    });
  assert(writes==1 && !options.get("GAME","x") && options.get("game","OTHER")=="2");
  std::cout << "Dialogue address and script option tests passed\n";
  QuestLog log;
  log.add("a",QuestLog::Note);
  log.addEntry("a","first");
  log.add("b",QuestLog::Mission);
  log.add("c",QuestLog::Mission);
  log.moveToTop("a");
  log.moveToTop("a");
  log.moveToTop("absent");
  assert(log.questCount()==3 && log.quest(0).name=="b" && log.quest(1).name=="c");
  assert(log.quest(2).section==QuestLog::Note && log.quest(2).entry.at(0)=="first");
  struct Zone {
    std::string name;
    int priority;
    bool enabled;
    bool checkPos(int x) const { return x>=0; }
    };
  Zone zones[]={{"FISHERS_KAR",5,false},{"FISHERS_FIS",1,true}};
  Zone fallback{"DEFAULT_DEF",0,true};
  uint64_t timer=100;
  assert(MusicZone::select(zones,&fallback,&fallback,1)==zones+1);
  assert(MusicZone::setEnabled(zones,"FISHERS_KAR",true,timer) && timer==0);
  assert(MusicZone::select(zones,&fallback,zones+1,1)==zones);
  assert(MusicZone::select(zones,&fallback,zones,-1)==&fallback);
  assert(MusicZone::setEnabled(zones,"FISHERS_KAR",false,timer));
  assert(MusicZone::select(zones,&fallback,zones,1)==zones+1);
  assert(!MusicZone::setEnabled(zones,"unknown",true,timer));
  std::cout << "Journal and music zone tests passed\n";
  }
