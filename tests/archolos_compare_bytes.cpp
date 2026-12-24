#include "game/compatibility/cpu32.h"
#include "game/compatibility/mem32.h"
#include <zenkit/DaedalusVm.hh>
#include <zenkit/Vfs.hh>
#include <cassert>
#include <iostream>

using namespace zenkit;

// Runs MEM_CompareBytes from the installed scripts: the bytecode emits x86, Cpu32 executes it.
int main(int argc, char** argv) {
  assert(argc==2);
  Vfs vfs;
  vfs.mount_disk(argv[1]);
  DaedalusScript script;
  script.load(vfs.find("GOTHIC.DAT")->open_read().get());
  DaedalusVm vm(std::move(script),DaedalusVmExecutionFlag::IGNORE_CONST_SPECIFIER);

  Mem32 memory;
  memory.alloc(0x4000,16,"args");
  memory.alloc(0x5000,8,"left");
  memory.alloc(0x6000,8,"right");
  Cpu32 cpu(memory,[](uint32_t) { return std::string_view(); });

  std::vector<uint8_t> code;
  uint32_t             args = 0;
  auto emit = [&code](int size) {
    return [&code,size](int v) {
      for(int i=0;i<size;++i)
        code.push_back(uint8_t(uint32_t(v)>>(i*8)));
      };
    };
  vm.override_function("CALL_BEGIN",[&](int) { code.clear(); args = 0; return 1; });
  vm.override_function("ASM_OPEN",  [](int size) { assert(size==31); });
  vm.override_function("ASM_1",emit(1));
  vm.override_function("ASM_2",emit(2));
  vm.override_function("ASM_3",emit(3));
  vm.override_function("ASM_4",emit(4));
  // Give each referenced script variable a guest address, in order: ptr1, ptr2, byteCount, ret.
  vm.override_function("_@",[&](int value) {
    const uint32_t address = 0x4000+4*args++;
    assert(memory.writeWord(address,uint32_t(value)));
    return int(address);
    });
  auto ret = vm.find_symbol_by_name("MEM_COMPAREBYTES.RET");
  vm.override_function("CALL_END",[&]() {
    code.push_back(0xc3);
    assert(args==4 && code.size()==31);
    assert(cpu.exec(0x3000,code.data(),code.size()).reason==Cpu32::Stop::Return);
    ret->set_int(memory.readInt(0x400c));
    return 0x3000;
    });

  auto equal = [&](int p1, int p2, int count) { return vm.call_function<int>("MEM_COMPAREBYTES",p1,p2,count); };
  memory.writeWord(0x5000,0x5f544943); // CIT_DAY
  memory.writeWord(0x5004,0x00594144);
  memory.writeWord(0x6000,0x5f544943); // CIT_NGT
  memory.writeWord(0x6004,0x0054474e);
  assert(equal(0x5000,0x6000,4)==1);
  assert(equal(0x5000,0x6000,5)==0);
  assert(equal(0x5000,0x6000,4)==1);
  std::cout << "MEM_CompareBytes from GOTHIC.DAT passed\n";
  }
