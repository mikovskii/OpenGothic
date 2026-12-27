#include "game/compatibility/cpu32.h"
#include "game/compatibility/mem32.h"
#include "game/compatibility/zenginarguments.h"

#include <Tempest/Log>
#include <cassert>
#include <initializer_list>
#include <array>
#include <iostream>

namespace {
class ArrayMemory final : public GuestMemory {
  private:
    std::array<uint8_t,8> data{};
    static constexpr uint32_t base = 0x4000;

    std::span<const uint8_t> readBytes(uint32_t address, size_t size) override {
      const auto offset = address-base;
      if(offset>=data.size() || size>data.size()-offset)
        return {};
      return {data.data()+offset,size};
      }

    bool writeBytes(uint32_t address, std::span<const uint8_t> bytes) override {
      if(readBytes(address,bytes.size()).empty())
        return false;
      std::memcpy(data.data()+(address-base),bytes.data(),bytes.size());
      return true;
      }
  };

using Stop = Cpu32::Stop;
std::string_view unnamed(uint32_t) { return {}; }

Cpu32::Result run(Cpu32& cpu, std::initializer_list<uint8_t> bytes) {
  return cpu.exec(0x3000,bytes.begin(),bytes.size());
  }

// The caller of a cdecl function removes the arguments: values pushed earlier must survive.
void checkCdecl(GuestMemory& memory) {
  Cpu32 cpu(memory,unnamed);
  std::vector<int> args;
  cpu.register_cdecl(0x3014,[&](int a, int b) {
    args.push_back(a);
    args.push_back(b);
    return a-b;
    });
  cpu.register_stdcall(0x301c,[&](int value) { args.push_back(value); });
  const auto result = run(cpu,{0x68,5,0,0,0, 0x68,2,0,0,0, 0x68,9,0,0,0, 0xe8,0,0,0,0,  // push 5, 2, 9; call cdecl(9,2)
                               0x83,0xc4,8, 0xe8,0,0,0,0, 0xc3});     // ADD ESP,8; call stdcall(5); RET
  assert(result.reason==Stop::Return && result.stackDepth==0 && result.registers.eax==7);
  assert((args==std::vector<int>{9,2,5}));
  }

void checkCalls(GuestMemory& memory) {
  assert(memory.writeWord(0x4000,11));
  Cpu32 cpu(memory,unnamed);
  std::vector<int> args;
  cpu.register_stdcall(0x2015,[&](int arg) {
    args.push_back(arg);
    return arg+1;
    });
  cpu.register_thiscall(0x201b,[&](uint32_t self,int arg) {
    args.push_back(int(self));
    args.push_back(arg);
    return self+arg;
    });

  constexpr uint8_t code[] = {
    0xa1,0,0x40,0,0, 0xb9,22,0,0,0, 0xba,33,0,0,0, // load EAX, ECX, EDX
    0x50,0xe8,0,0,0,0, 0x50,0xe8,0,0,0,0,          // pass EAX to each callback
    0x89,5,4,0x40,0,0, 0x83,0xc4,4, 0xc3            // store EAX, adjust ESP, RET
    };
  const auto result = cpu.exec(0x2000,code,sizeof(code));
  assert(result.reason==Stop::Return && result.offset==36 && result.address==0x2024);
  assert((result.registers==Cpu32::Registers{34,22,33,4}));
  assert(result.stackDepth==0 && (args==std::vector<int>{11,22,12}));
  uint32_t word = 0;
  assert(memory.readWord(0x4000,word) && word==11);
  assert(memory.readWord(0x4004,word) && word==34);

  args.clear();
  cpu.register_stdcall(0x3005,[&](int value) { args.push_back(value); });
  auto error = run(cpu,{0x68,42,0,0,0,0xff});
  assert(error.reason==Stop::Unknown && error.address==0x3005 && error.offset==5 && error.stackDepth==1);
  auto again = run(cpu,{0xe8,0,0,0,0});
  assert(again.reason==Stop::End && again.stackDepth==0 && args==std::vector<int>{0});

  args.clear();
  cpu.register_stdcall(0x300a,[&] {
    auto inner = run(cpu,{0xe8,0,0,0,0,0xb9,99,0,0,0,0xc3});
    assert(inner.reason==Stop::Return && inner.registers.ecx==99);
    });
  auto outer = run(cpu,{0x68,73,0,0,0,0xe8,0,0,0,0,0xe8,0xf6,0xff,0xff,0xff});
  assert(outer.reason==Stop::End && outer.registers==result.registers && outer.stackDepth==0);
  assert((args==std::vector<int>{0,73}));

  args.clear();
  assert(run(cpu,{0xe8}).reason==Stop::Truncated && args.empty());
  auto truncated = run(cpu,{0x50,0xb8,1,2,3});
  assert(truncated.reason==Stop::Truncated && truncated.address==0x3001 && truncated.offset==1);
  assert(truncated.registers==result.registers && truncated.stackDepth==1);
  assert(run(cpu,{0x89}).reason==Stop::Truncated);
  assert(run(cpu,{0x89,5,4,0x40,0}).reason==Stop::Truncated);
  assert(run(cpu,{0x83,0xc4}).reason==Stop::Truncated);
  assert(run(cpu,{0x0f,0x94}).reason==Stop::Truncated);
  assert(run(cpu,{0x89,5,5,0x40,0,0}).reason==Stop::InvalidMemory);
  assert(memory.readWord(0x4004,word) && word==34);
  assert(run(cpu,{0x8b,0x0d,5,0x40,0,0}).reason==Stop::InvalidMemory);
  assert(cpu.exec(0,nullptr,0).reason==Stop::End);
  assert(cpu.exec(0,nullptr,1).reason==Stop::InvalidCode);
  assert(cpu.exec(UINT32_MAX,code,2).reason==Stop::InvalidCode);
  assert(cpu.exec(UINT32_MAX,code+sizeof(code)-1,1).reason==Stop::Return);
  }

void checkMem32() {
  Mem32 memory;
  memory.alloc(0x4000,8,"pair");
  checkCalls(memory);
  checkCdecl(memory);
  assert(memory.read(0x4007,1).size()==1 && memory.read(0x4007,2).empty());
  assert(memory.read(0x4000,0).empty() && memory.read(0x4000,SIZE_MAX).empty());
  assert(GuestMemory::validRange(UINT32_MAX-3,4) && !GuestMemory::validRange(UINT32_MAX-2,4));
  assert(!memory.writeWord(UINT32_MAX-2,0));
  assert(memory.alloc(UINT32_MAX)==0 && memory.realloc(0x4000,UINT32_MAX)==0);

  // MEM_WriteByte may patch the last byte of a .text block. Never touch its neighbour.
  memory.alloc(0x4008,8,"next");
  assert(memory.writeWord(0x4008,0x44332211));
  assert(memory.writeByte(0x4007,0xfe));
  assert(memory.read(0x4007,1).front()==0xfe);
  assert(!memory.writeWord(0x4007,0));
  assert(memory.read(0x4007,1).front()==0xfe && memory.readInt(0x4008)==0x44332211);
  memory.free(0x4008);
  assert(memory.read(0x4007,1).front()==0xfe && !memory.writeByte(0x4008,1));

  Cpu32 cpu(memory,unnamed,Compatibility::readStringArgument);
  Compatibility::zString str{};
  str.ptr = 0x4000;
  str.len = 3;
  memory.pin(&str,0x5000,sizeof(str));
  memory.writeWord(str.ptr,0x636261);
  std::vector<std::string> strings;
  cpu.register_stdcall(0x300a,[&](std::string value) { strings.push_back(value); });
  auto send = [&] { return run(cpu,{0x68,0,0x50,0,0,0xe8,0,0,0,0}); };
  assert(send().reason==Stop::End && strings==std::vector<std::string>{"abc"});
  str.len = -1;
  assert(send().reason==Stop::InvalidMemory);
  str.len = 9;
  assert(send().reason==Stop::InvalidMemory);
  str.len = 3;
  memory.free(0x4000);
  assert(send().reason==Stop::InvalidMemory && strings.size()==1);
  assert(run(cpu,{0xa1,0,0x40,0,0}).reason==Stop::InvalidMemory);
  assert(!memory.writeWord(0x4000,1));
  str.len = 0;
  assert(send().reason==Stop::End && strings.size()==2 && strings.back().empty());

  const auto type = Mem32::Type::firstScriptReference;
  uint32_t value = 17, word = 0;
  memory.pin(0x6000,6,type);
  assert(!memory.readWord(0x6000,word));
  memory.setCallbackR(type,[&](uint32_t& v,uint32_t) { v = value; });
  assert(memory.readWord(0x6000,word) && word==17);
  assert(!memory.writeWord(0x6000,23));
  memory.setCallbackW(type,[&](uint32_t& v,uint32_t) { value = v; });
  assert(memory.writeWord(0x6000,23) && value==23);
  assert(!memory.writeWord(0x6002,1) && value==23);
  assert(memory.writeByte(0x6003,0x12) && value==0x12000017);
  }

// Free blocks next to each other become one, in whatever order they were freed.
void checkMem32Reuse() {
  const int order[6][3] = {{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
  for(auto& o:order) {
    Mem32 memory;
    const uint32_t block[3] = {memory.alloc(8),memory.alloc(8),memory.alloc(8)};
    const uint32_t tail     = memory.alloc(8);
    assert(block[1]==block[0]+8 && block[2]==block[1]+8 && tail==block[2]+8);
    for(int i:o)
      memory.free(block[i]);
    assert(memory.alloc(24)==block[0]);
    assert(memory.alloc(8)==tail+8);
    }

  Mem32 memory;
  const uint32_t a = memory.alloc(24), b = memory.alloc(8), tail = memory.alloc(8);
  memory.free(b);
  assert(memory.realloc(a,8)==a);
  assert(memory.alloc(24)==a+8);
  assert(memory.alloc(8)==tail+8);
  }

// MEM_CompareBytes from Ikarus, run at ship startup:
// PUSHAD; MOV ESI,[p1]; MOV EDI,[p2]; MOV ECX,[n]; CLD; REPE CMPSB; SETZ [ret]; POPAD; RET
void checkCompareBytes() {
  Mem32 memory;
  memory.alloc(0x4000,16,"args");
  memory.alloc(0x5000,8,"left");
  memory.alloc(0x6000,8,"right");
  Cpu32 cpu(memory,unnamed);
  run(cpu,{0xb8,1,0,0,0, 0xb9,2,0,0,0, 0xba,3,0,0,0});

  constexpr std::array<uint8_t,31> code = {
    0x60, 0x8b,0x35,0,0x40,0,0, 0x8b,0x3d,4,0x40,0,0, 0x8b,0x0d,8,0x40,0,0,
    0xfc, 0xf3,0xa6, 0x0f,0x94,0x05,12,0x40,0,0, 0x61, 0xc3
    };
  auto compare = [&](uint32_t p1, uint32_t p2, uint32_t count) {
    memory.writeWord(0x4000,p1);
    memory.writeWord(0x4004,p2);
    memory.writeWord(0x4008,count);
    memory.writeWord(0x400c,0x11223344);
    return cpu.exec(0x3000,code.data(),code.size());
    };
  auto ret = [&] {
    uint32_t v = 0;
    assert(memory.readWord(0x400c,v) && (v>>8)==0x112233); // SETZ stores one byte
    return v&0xff;
    };
  auto equal = [&](uint32_t p1, uint32_t p2, uint32_t count) {
    const auto r = compare(p1,p2,count);
    assert(r.reason==Stop::Return && r.offset==30 && r.stackDepth==0);
    assert(r.registers.eax==1 && r.registers.ecx==2 && r.registers.edx==3);
    assert(r.registers.esi==0 && r.registers.edi==0 && r.registers.zf==(ret()==1));
    return ret()==1;
    };
  memory.writeWord(0x5000,0x5f544943); // CIT_DAY
  memory.writeWord(0x5004,0x00594144);
  memory.writeWord(0x6000,0x5f544943); // CIT_NGT
  memory.writeWord(0x6004,0x0054474e);
  assert(equal(0x5000,0x6000,4) && equal(0x5000,0x5000,8));
  assert(!equal(0x5000,0x6000,5) && !equal(0x5001,0x6000,1));
  assert(equal(0x5007,0x6007,1));                 // last byte of both blocks
  assert(!equal(0x5000,0x6000,UINT32_MAX));       // stops at the difference
  assert(equal(0x5000,0x6000,4) && equal(0x5000,0x6000,0)); // no bytes: ZF is unchanged

  // Leaving mapped memory is an error and must not look like a result.
  auto fault = compare(0x5000,0x5000,UINT32_MAX);
  assert(fault.reason==Stop::InvalidMemory && fault.offset==20 && fault.stackDepth==8);
  assert(fault.registers.esi==0x5008 && fault.registers.ecx==UINT32_MAX-8 && memory.readInt(0x400c)==0x11223344);
  assert(compare(0x5000,0x7000,1).reason==Stop::InvalidMemory);

  // Registers advance past the first difference.
  run(cpu,{0xb8,1,0,0,0});
  memory.writeWord(0x4000,0x5000);
  memory.writeWord(0x4004,0x6000);
  memory.writeWord(0x4008,8);
  auto regs = run(cpu,{0x8b,0x35,0,0x40,0,0, 0x8b,0x3d,4,0x40,0,0, 0x8b,0x0d,8,0x40,0,0, 0xf3,0xa6}).registers;
  assert(regs.esi==0x5005 && regs.edi==0x6005 && regs.ecx==3 && !regs.zf);

  assert(run(cpu,{0x61}).reason==Stop::InvalidStack);
  assert(run(cpu,{0xf3}).reason==Stop::Truncated);
  assert(run(cpu,{0x8b,0x35,0,0x40,0}).reason==Stop::Truncated);
  assert(run(cpu,{0x0f,0x94,0x05,12,0x40,0}).reason==Stop::Truncated);
  assert(run(cpu,{0x0f,0x94,0x05,0,0x70,0,0}).reason==Stop::InvalidMemory);
  }
}

int main() {
  using Tempest::Log;
  constexpr uint32_t base = 0x2000;
  constexpr uint32_t marker = base + 12;
  ArrayMemory memory;
  Cpu32 cpu(memory, [](uint32_t address) -> std::string_view {
    return address == marker + 1 ? "TEST_UNKNOWN" : "";
    });

  int calls = 0;
  cpu.register_stdcall(marker, [&] { ++calls; });
  std::vector<std::string> errors;
  std::vector<std::string> debug;
  Log::setOutputCallback([&](Log::Mode mode, const char* text) {
    if(mode == Log::Error)
      errors.emplace_back(text);
    if(mode == Log::Debug)
      debug.emplace_back(text);
    });

  // Unsupported code stops before the CALL that follows it.
  constexpr std::array<uint8_t,7> block = {0x89, 0xe0, 0xe8, 0, 0, 0, 0}; // MOV EAX,ESP; CALL marker
  const auto unsupported = cpu.exec(marker-7, block.data(), block.size());
  assert(unsupported.reason==Stop::Unknown && unsupported.offset==0 && unsupported.address==marker-7);
  const bool stopped = calls == 0;
  // Execute just the CALL to distinguish an early stop from a broken CALL.
  cpu.exec(marker - 5, block.data() + 2, 5);
  cpu.exec(marker - 4, block.data() + 2, 5);
  Log::setOutputCallback({});

  const std::vector<std::string> expected = {
    "ASMINT: unsupported instruction at " + std::to_string(marker-7) + " offset 0: 89 e0 e8 00"
    };
  if(!stopped || calls != 1 || errors != expected) {
    std::cerr << "Unexpected Cpu32 decode or call sequence\n";
    return 1;
    }
  if(debug != std::vector<std::string>{"ASMINT_OP_call: unknown external function: \"TEST_UNKNOWN\""}) {
    std::cerr << "Missing Cpu32 external function name\n";
    return 1;
    }
  checkCalls(memory);
  checkMem32();
  checkMem32Reuse();
  checkCompareBytes();
  std::cout << "Cpu32 byte comparison and named call diagnostics passed\n";
  }
