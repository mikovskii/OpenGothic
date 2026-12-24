#include "game/compatibility/scripthooks.h"
#include <zenkit/Vfs.hh>
#include <zenkit/addon/daedalus.hh>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>

using namespace zenkit;

// Runs OCITEM__GETDESCRIPTION_HOOK and a DESCP_* callback from the installed scripts.
int main(int argc, char** argv) {
  assert(argc==2);
  Vfs vfs;
  vfs.mount_disk(argv[1]);
  DaedalusScript script;
  script.load(vfs.find("GOTHIC.DAT")->open_read().get());
  DaedalusVm vm(std::move(script),DaedalusVmExecutionFlag::IGNORE_CONST_SPECIFIER);
  register_all_script_classes(vm);
  vm.override_function("MEM_GetFuncID",[](DaedalusFunction fn) { return int(fn.value->index()); });
  vm.register_external("ConcatStrings",[](std::string_view a, std::string_view b) { return std::string(a)+std::string(b); });
  vm.register_external("IntToString",[](int v) { return std::to_string(v); });
  vm.register_member("OCITEM.MAGIC",&IItem::magic);

  constexpr uint32_t GetDescription = 0x7120e0;
  constexpr uint32_t guestItem      = 0x5000;

  ScriptHooks hooks;
  int         attached = 0, repeated = 0, callbacks = 0;
  vm.override_function("HookEngineI",[&](int address, int, DaedalusFunction fn) {
    if(address==int(GetDescription))
      ++(hooks.add(uint32_t(address),fn.value->index()) ? attached : repeated);
    });

  auto item = std::make_shared<IItem>();
  vm.override_function("_^",[&](int address) -> std::shared_ptr<DaedalusInstance> {
    assert(address==int(guestItem));
    return item;
    });
  vm.override_function("MEM_CallByID",[&](DaedalusVm& vm) -> DaedalusNakedCall {
    ++callbacks;
    vm.unsafe_call(vm.find_symbol_by_index(uint32_t(vm.pop_int())));
    return DaedalusNakedCall();
    });

  auto* ecx = vm.find_symbol_by_name("ECX");
  ecx->set_int(77);
  auto call = [&] {
    ScriptHooks::Register regs[] = {{"ECX",int32_t(guestItem)}};
    return hooks.call(vm,GetDescription,regs);
    };
  assert(!call());

  vm.call_function("INIT_CUSTOMITEMDESCRIPTION");
  vm.call_function("INIT_CUSTOMITEMDESCRIPTION"); // after loading a save
  assert(attached==1 && repeated==1);

  vm.init_instance(item,vm.find_symbol_by_name("ITAT_MEATBUGFLESH"));
  assert(item->magic==int(vm.find_symbol_by_name("DESCP_ITAT_MEATBUGFLESH")->index()));
  const int  hp    = vm.find_symbol_by_name("HP_MEATBUGFLESH")->get_int();
  auto*      bonus = vm.find_symbol_by_name("FOOD_BETTERHEAL_HEALTH");
  const auto name  = item->description;

  // The value follows the hero's perk and does not accumulate over calls.
  for(int percent:{100,150,150,100}) {
    bonus->set_int(percent);
    callbacks = 0;
    assert(call());
    assert(callbacks==1 && ecx->get_int()==77);
    assert(item->change_value[0]==hp*percent/100);
    int shown = 0;
    for(auto v:item->count)
      shown += v==hp*percent/100;
    assert(shown>=1 && item->description==name);
    }

  // Items without a callback stay unchanged.
  item->magic = 0;
  item->change_value[0] = 5;
  callbacks = 0;
  assert(call());
  assert(callbacks==0 && item->change_value[0]==5);
  std::cout << "Item description hook from GOTHIC.DAT passed\n";
  }
