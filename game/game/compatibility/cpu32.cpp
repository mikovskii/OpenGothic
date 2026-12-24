#include "cpu32.h"

#include <Tempest/Log>
#include <cstring>

using namespace Tempest;

Cpu32::Cpu32(GuestMemory& memory, AddressName addressName, StringReader readString)
  : memory(memory), addressName(std::move(addressName)), readString(readString) {
  }

Cpu32::Frame::Frame(Cpu32& cpu)
  : cpu(cpu), parent(cpu.current), regs(parent ? parent->regs : cpu.registers) {
  cpu.current = this;
  }

Cpu32::Frame::~Frame() {
  cpu.current = parent;
  if(!parent)
    cpu.registers = regs;
  }

static uint32_t load32(const uint8_t* bytes) {
  uint32_t value;
  std::memcpy(&value,bytes,sizeof(value));
  return value;
  }

Cpu32::Result Cpu32::exec(ptr32_t basePc, const uint8_t* code, size_t len) {
  Frame frame(*this);
  auto& r = frame.regs;
  uint32_t pc = 0;
  auto stop = [&](Stop reason) {
    return Result{reason,basePc+pc,pc,r,frame.stack.size()};
    };
  if(len==0)
    return stop(Stop::End);
  if(!code || !GuestMemory::validRange(basePc,len))
    return stop(Stop::InvalidCode);

  for(;;) {
    const auto* ins = code+pc;
    const auto left = len-pc;
    const auto op = ins[0];
    size_t width = 1;
    switch(op) {
      case 0x68: // PUSH imm32
      case 0xb8: // MOV EAX,imm32
      case 0xb9: // MOV ECX,imm32
      case 0xba: // MOV EDX,imm32
      case 0xa1: // MOV EAX,[addr]
      case 0xe8: { // CALL rel32
        width = 5;
        if(left<width)
          return stop(Stop::Truncated);
        const auto imm = load32(ins+1);
        switch(op) {
          case 0x68: frame.stack.push_back(imm); break;
          case 0xb8: r.eax = imm; break;
          case 0xb9: r.ecx = imm; break;
          case 0xba: r.edx = imm; break;
          case 0xa1:
            if(!memory.readWord(imm,r.eax))
              return stop(Stop::InvalidMemory);
            break;
          case 0xe8:
            callFunction(basePc+pc+5+imm);
            if(frame.invalidArgument)
              return stop(Stop::InvalidMemory);
            break;
          }
        break;
        }
      case 0x50:
        frame.stack.push_back(r.eax);
        break;
      case 0xc3:
        return stop(Stop::Return);
      case 0xe9: case 0xa2:
        if(left<5)
          return stop(Stop::Truncated);
        [[fallthrough]];
      case 0xfc: case 0xf3: case 0xa6: case 0x51:
      case 0x58: case 0x59: case 0x60: case 0x61:
        Log::e("ASMINT: unimplemented instruction: ",int32_t(op));
        break;
      default: {
        if(left==1 && (op==0x89 || op==0x8b || op==0x8a || op==0x88 ||
                       op==0x83 || op==0xd9 || op==0x0f))
          return stop(Stop::Truncated);
        const auto pair = left>=2 ? uint32_t(op) | (uint32_t(ins[1])<<8) : 0u;
        width = 2;
        switch(pair) {
          case 0x0589: // MOV [addr],EAX
          case 0x0d8b: { // MOV ECX,[addr]
            width = 6;
            if(left<width)
              return stop(Stop::Truncated);
            const auto addr = load32(ins+2);
            const bool ok = pair==0x0589 ? memory.writeWord(addr,r.eax) : memory.readWord(addr,r.ecx);
            if(!ok)
              return stop(Stop::InvalidMemory);
            break;
            }
          case 0xc483: // ADD ESP,imm8
            width = 3;
            if(left<width)
              return stop(Stop::Truncated);
            r.esp += ins[2];
            break;
          case 0x940f:
            if(left<3)
              return stop(Stop::Truncated);
            if(ins[2]==0x05) {
              if(left<7)
                return stop(Stop::Truncated);
              width = 3;
              Log::e("ASMINT: unimplemented instruction: ",int32_t(0x05940f));
              break;
              }
            [[fallthrough]];
          default:
            Log::e("ASMINT: unknown instruction: ",int32_t(left>=4 ? load32(ins) : 0));
            return stop(Stop::Unknown);
          case 0x1dd9: case 0x0d8a: case 0x158b: case 0x3d8b: case 0x358b:
            // Preserve the stage 2 diagnostic sequence for unsupported MOV ESI.
            if(left<6)
              return stop(Stop::Truncated);
            [[fallthrough]];
          case 0xc083:
            if(left<3)
              return stop(Stop::Truncated);
            [[fallthrough]];
          case 0x008a: case 0x0888: case 0xc18b: case 0xc48b: case 0xc189:
          case 0xd889: case 0xc58b: case 0xc78b:
            Log::e("ASMINT: unimplemented instruction: ",int32_t(pair));
            break;
          }
        }
      }
    // End names the last completed instruction, even at UINT32_MAX.
    if(width==left)
      return stop(Stop::End);
    pc += uint32_t(width);
    }
  }

void Cpu32::register_stdcall_inner(ptr32_t addr, std::function<void (Cpu32&)> f) {
  stdcall_Overrides[addr] = std::move(f);
  }

void Cpu32::callFunction(ptr32_t func) {
  if(func==0x1) {
    //TODO: better representation of *.dll in memory
    Log::d("ASMINT_OP_call: won't invoke function obtained by GetProcAddress ");
    return;
    }

  auto fn = stdcall_Overrides.find(func);
  if(fn!=stdcall_Overrides.end()) {
    fn->second(*this);
    return;
    }

  if(!unknownFunctions.insert(func).second)
    return;

  auto str = addressName(func);
  if(!str.empty())
    Log::d("ASMINT_OP_call: unknown external function: \"", str, "\"");else
    Log::d("ASMINT_OP_call: unknown external function: ", func);
  }
