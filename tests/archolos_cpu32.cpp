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

  // Ship startup: PUSHAD, MOV ESI,[disp32]. The current decoder consumes
  // only the MOV opcode and ModR/M, then tries to execute the displacement.
  constexpr std::array<uint8_t,12> block = {
    0x60, 0x8b, 0x35, 0x9c, 0x56, 0x34, 0x12, // synthetic address 0x1234569c
    0xe8, 0, 0, 0, 0                          // CALL marker
    };
  const auto ship = cpu.exec(base, block.data(), block.size());
  assert(ship.reason==Stop::Unknown && ship.offset==3 && ship.address==base+3);
  const bool stopped = calls == 0;
  // Execute just the marker to distinguish an early stop from a broken CALL.
  cpu.exec(base + 7, block.data() + 7, block.size() - 7);
  cpu.exec(base + 8, block.data() + 7, block.size() - 7);
  Log::setOutputCallback({});

  const std::vector<std::string> expected = {
    "ASMINT: unimplemented instruction: 96",
    "ASMINT: unimplemented instruction: 13707",
    "ASMINT: unknown instruction: " + std::to_string(0x1234569c)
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
  std::cout << "Cpu32 ship startup baseline and named call diagnostics passed\n";
  }
