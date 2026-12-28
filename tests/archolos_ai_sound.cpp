#include "game/serialize.h"
#include "world/aiqueue.h"
#include <Tempest/MemReader>
#include <Tempest/MemWriter>
#include <zenkit/DaedalusVm.hh>
#include <zenkit/Vfs.hh>
#include <cassert>
#include <iostream>

using namespace zenkit;

// The external must match the declaration in the installed scripts, and a real caller must reach it.
static void installedCaller(const char* scripts) {
  Vfs vfs;
  vfs.mount_disk(scripts);
  DaedalusScript script;
  script.load(vfs.find("GOTHIC.DAT")->open_read().get());
  INpc::register_(script);
  DaedalusVm vm(std::move(script));

  AiQueue queue;
  bool    inDialog  = true;
  int     immediate = 0;
  auto    hero      = vm.allocate_instance<INpc>("PC_HERO");
  vm.global_self()->set_instance(hero);
  vm.register_external("AI_SND_PLAY",[&](std::shared_ptr<INpc> npc, std::string_view sound) {
    assert(npc==hero);
    queue.pushBack(AiQueue::aiSndPlay(sound));
    });
  vm.register_external("SND_PLAY",[&](std::string_view) { ++immediate; });
  vm.register_external("INFOMANAGER_HASFINISHED",[&]() { return !inDialog; });
  vm.register_external("LOG_SETTOPICSTATUS",[](std::string_view, int) {});
  vm.override_function("TELEMETRY_SENDLOGSETTOPICSTATUSEVENT",[](std::string_view, int) {});
  vm.override_function("MEM_WRITEINT",[](int, int) {});
  vm.override_function("RGBA",[](int, int, int, int) { return 0; });
  vm.override_function("CS2",[](std::string_view, std::string_view) { return std::string(); });
  vm.override_function("PRINTS_EXT_QUEST",[](std::string_view, int) {});
  vm.override_function("AI_PRINTS_EXT_QUEST",[](std::shared_ptr<INpc>, std::string_view, int) {});

  const int success = vm.find_symbol_by_name("LOG_SUCCESS")->get_int();
  // The scripts queue the sound only while a dialogue is open.
  vm.call_function("LOG_SETSTATUS",0,std::string_view("topic"),success);
  assert(queue.size()==1 && immediate==0);
  auto act = queue.pop();
  assert(act.act==AI_SndPlay && act.s0=="LogEntry");

  inDialog = false;
  vm.call_function("LOG_SETSTATUS",0,std::string_view("topic"),success);
  assert(queue.size()==0 && immediate==1);

  // Chest animation: wait, positional sound, then put the lockpick away.
  std::vector<std::string> order;
  vm.register_external("AI_WAIT",[&](std::shared_ptr<INpc>, float) { order.push_back("wait"); });
  vm.register_external("AI_SND_PLAY3D",[&](std::shared_ptr<INpc> npc, std::shared_ptr<INpc> source, std::string_view sound) {
    assert(npc==hero && source==hero);
    order.emplace_back(sound);
    });
  vm.register_external("HLP_ISVALIDNPC",[](std::shared_ptr<INpc>) { return true; });
  vm.register_default_external([](std::string_view) {});
  vm.call_function("B_USEFAKECHEST");
  assert((order==std::vector<std::string>{"wait","PICKLOCK_SUCCESS"}));

  // Rat poison: the effect burns at once and ends in the queue, after the line of the hero.
  order.clear();
  hero->id                                      = 0;
  hero->attribute[int(NpcAttribute::HITPOINTS)] = 40;
  vm.register_external("WLD_PLAYEFFECT",[&](std::string_view effect, std::shared_ptr<DaedalusInstance>, std::shared_ptr<DaedalusInstance>, int, int, int, int) {
    order.push_back("play "+std::string(effect));
    });
  vm.override_function("B_SAY",[&](std::shared_ptr<INpc>, std::shared_ptr<INpc>, std::string_view) { order.push_back("say"); });
  vm.register_external("AI_STOPFX",[&](std::shared_ptr<INpc> npc, std::string_view effect) {
    assert(npc==hero);
    order.push_back("stop "+std::string(effect));
    });
  vm.call_function("USE_RATPOISON");
  assert((order==std::vector<std::string>{"play VOB_MAGICBURN","say","stop VOB_MAGICBURN"}));
  }

static void queueOrder() {
  AiQueue queue;
  queue.pushBack(AiQueue::aiWait(100));
  queue.pushBack(AiQueue::aiSndPlay("Geldbeutel"));
  queue.pushBack(AiQueue::aiSndPlay("Geldbeutel"));
  queue.pushBack(AiQueue::aiStopFx("VOB_MAGICBURN"));
  queue.pushBack(AiQueue::aiStandup());

  std::vector<uint8_t> bytes;
  Tempest::MemWriter writer(bytes);
  {
    Serialize out(writer);
    out.setEntry("queue");
    queue.save(out);
    }
  Tempest::MemReader reader(bytes);
  Serialize in(reader);
  assert(in.setEntry("queue"));
  AiQueue restored;
  restored.load(in);

  for(AiQueue* q:{&queue,&restored}) {
    assert(q->size()==5);
    assert(q->pop().act==AI_Wait);
    auto a = q->pop(), b = q->pop();
    assert(a.act==AI_SndPlay && a.s0=="Geldbeutel");
    assert(b.act==AI_SndPlay && b.s0=="Geldbeutel");
    assert(a.ticket!=b.ticket);
    auto fx = q->pop();
    assert(fx.act==AI_StopFx && fx.s0=="VOB_MAGICBURN");
    assert(q->pop().act==AI_StandUp);
    assert(q->size()==0);
    }

  // Interruption drops sounds that have not started.
  queue.pushBack(AiQueue::aiSndPlay("Geldbeutel"));
  queue.clear();
  assert(queue.size()==0);
  }

int main(int argc, char** argv) {
  assert(argc==2);
  installedCaller(argv[1]);
  queueOrder();
  std::cout << "AI_SND_PLAY, AI_SND_PLAY3D and AI_STOPFX callers, order, save and interruption passed\n";
  }
