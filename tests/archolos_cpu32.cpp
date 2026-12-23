#include "game/compatibility/cpu32.h"
#include "game/compatibility/mem32.h"

#include <Tempest/Log>
#include <array>
#include <iostream>

int main() {
  using Tempest::Log;
  constexpr uint32_t base = 0x2000;
  constexpr uint32_t marker = base + 12;
  Mem32 memory;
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
  cpu.exec(base, block.data(), block.size());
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
  std::cout << "Cpu32 ship startup baseline and named call diagnostics passed\n";
  }
