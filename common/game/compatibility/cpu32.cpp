#include "cpu32.h"

#include <Tempest/Log>
#include <cstdio>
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
  // The length of an unsupported instruction is unknown, so nothing after it can be executed.
  auto unknown = [&]() {
    std::string bytes;
    char        buf[4] = {};
    for(size_t i=pc; i<len && i<size_t(pc)+4; ++i) {
      std::snprintf(buf,sizeof(buf)," %02x",code[i]);
      bytes += buf;
      }
    Log::e("ASMINT: unsupported instruction at ",basePc+pc," offset ",pc,":",bytes);
    return stop(Stop::Unknown);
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
      case 0x50: // PUSH EAX
        frame.stack.push_back(r.eax);
        break;
      case 0x60: // PUSHAD
        for(auto v:{r.eax,r.ecx,r.edx,r.ebx,r.esp,r.ebp,r.esi,r.edi})
          frame.stack.push_back(v);
        break;
      case 0x61: { // POPAD, the saved ESP is discarded
        uint32_t esp = 0;
        if(frame.stack.size()<8)
          return stop(Stop::InvalidStack);
        for(auto v:{&r.edi,&r.esi,&r.ebp,&esp,&r.ebx,&r.edx,&r.ecx,&r.eax}) {
          *v = frame.stack.back();
          frame.stack.pop_back();
          }
        break;
        }
      case 0xfc: // CLD
        break;
      case 0xc3:
        return stop(Stop::Return);
      default: {
        if(left==1 && (op==0x89 || op==0x8b || op==0x83 || op==0x0f || op==0xf3))
          return stop(Stop::Truncated);
        const auto pair = left>=2 ? uint32_t(op) | (uint32_t(ins[1])<<8) : 0u;
        switch(pair) {
          case 0x0589:   // MOV [addr],EAX
          case 0x0d8b:   // MOV ECX,[addr]
          case 0x358b:   // MOV ESI,[addr]
          case 0x3d8b: { // MOV EDI,[addr]
            width = 6;
            if(left<width)
              return stop(Stop::Truncated);
            const auto addr = load32(ins+2);
            bool ok = false;
            switch(pair) {
              case 0x0589: ok = memory.writeWord(addr,r.eax); break;
              case 0x0d8b: ok = memory.readWord(addr,r.ecx);  break;
              case 0x358b: ok = memory.readWord(addr,r.esi);  break;
              case 0x3d8b: ok = memory.readWord(addr,r.edi);  break;
              }
            if(!ok)
              return stop(Stop::InvalidMemory);
            break;
            }
          case 0xc483: // ADD ESP,imm8
            width = 3;
            if(left<width)
              return stop(Stop::Truncated);
            r.esp += ins[2];
            r.zf = r.esp==0;
            break;
          case 0xa6f3: // REPE CMPSB
            width = 2;
            if(!compareBytes(r))
              return stop(Stop::InvalidMemory);
            break;
          case 0x940f: // SETZ [addr]
            if(left<3)
              return stop(Stop::Truncated);
            if(ins[2]!=0x05)
              return unknown();
            width = 7;
            if(left<width)
              return stop(Stop::Truncated);
            if(!memory.writeByte(load32(ins+3),r.zf ? 1 : 0))
              return stop(Stop::InvalidMemory);
            break;
          default:
            return unknown();
          }
        }
      }
    // End names the last completed instruction, even at UINT32_MAX.
    if(width==left)
      return stop(Stop::End);
    pc += uint32_t(width);
    }
  }

// Ends at the first difference, after ECX bytes or at the end of mapped memory.
bool Cpu32::compareBytes(Registers& r) {
  while(r.ecx!=0) {
    const auto a = memory.read(r.esi,1);
    if(a.empty())
      return false;
    const uint8_t left = a.front(); // the view is lost on the next access
    const auto    b    = memory.read(r.edi,1);
    if(b.empty())
      return false;
    r.zf = left==b.front();
    ++r.esi;
    ++r.edi;
    --r.ecx;
    if(!r.zf)
      break;
    }
  return true;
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
