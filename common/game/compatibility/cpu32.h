#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "guestmemory.h"

class Cpu32 {
  public:
    using ptr32_t = uint32_t;

    using AddressName = std::function<std::string_view(ptr32_t)>;

    using StringReader = std::optional<std::string> (*)(GuestMemory&,ptr32_t);

    struct Registers {
      uint32_t eax = 0, ecx = 0, edx = 0, esp = 0;
      uint32_t ebx = 0, ebp = 0, esi = 0, edi = 0;
      // Only ZF is modelled. DF is always clear: STD is not supported.
      bool     zf  = false;
      bool operator==(const Registers&) const = default;
      };

    enum class Stop { End, Return, Unknown, Truncated, InvalidCode, InvalidMemory, InvalidStack };

    // Snapshot before frame cleanup. End identifies the last instruction (or base for empty code).
    struct Result {
      Stop      reason;
      ptr32_t   address;
      uint32_t  offset;
      Registers registers;
      size_t    stackDepth;
      };

    Cpu32(GuestMemory& memory, AddressName addressName, StringReader readString = nullptr);

    Result exec(ptr32_t basePc, const uint8_t* code, size_t len);

    template<class R, class...Args>
    void register_stdcall(ptr32_t addr, const std::function<R(Args...)>& callback) {
      register_stdcall_inner(addr, [callback](Cpu32& cpu32) {
        cpu32.callExternal<R,Args...>(callback);
        });
      }

    template<class R, class...Args>
    void register_thiscall(ptr32_t addr, const std::function<R(Args...)>& callback) {
      register_stdcall_inner(addr, [callback](Cpu32& cpu32) {
        cpu32.current->stack.push_back(cpu32.current->regs.ecx);
        cpu32.callExternal<R,Args...>(callback);
        });
      }

    template<class R, class...Args>
    void register_cdecl(ptr32_t addr, const std::function<R(Args...)>& callback) {
      register_stdcall_inner(addr, [callback](Cpu32& cpu32) {
        cpu32.callExternal<R,Args...>(callback);
        });
      }

    template <typename T>
    void register_stdcall(ptr32_t addr, const T& cb) {
      register_stdcall(addr, std::function {cb});
      }

    template <typename T>
    void register_thiscall(ptr32_t addr, const T& cb) {
      register_thiscall(addr, std::function {cb});
      }

    template <typename T>
    void register_cdecl(ptr32_t addr, const T& cb) {
      register_cdecl(addr, std::function {cb});
      }

  private:
    // Each exec owns its arguments. A callback may re-enter the same CPU.
    struct Frame {
      explicit Frame(Cpu32& cpu);
      ~Frame();

      Cpu32&                cpu;
      Frame*                parent;
      Registers             regs;
      std::vector<uint32_t> stack;
      bool                  invalidArgument = false;
      };

    GuestMemory& memory;
    AddressName  addressName;
    StringReader readString;
    Registers    registers;
    Frame*       current = nullptr;

    std::unordered_map<ptr32_t, std::function<void(Cpu32&)>> stdcall_Overrides;
    std::unordered_set<ptr32_t> unknownFunctions;

    void     register_stdcall_inner(ptr32_t addr, std::function<void(Cpu32&)> f);

    void     callFunction(ptr32_t addr);
    bool     compareBytes(Registers& r);

    template<class R, class...Args>
    void     callExternal(const std::function<R(Args...)>& callback) {
      std::tuple<Args...> v{pop<Args>()...};
      if(current->invalidArgument)
        return;
      if constexpr(std::is_same<void,R>::value) {
        std::apply(callback, std::move(v));
        } else {
        auto r = std::apply(callback, std::move(v));
        current->regs.eax = uint32_t(r);
        }
      }

    template<class T>
    T pop() {
      auto& stack = current->stack;
      if(stack.empty())
        return {};
      const auto value = stack.back();
      stack.pop_back();
      if constexpr(std::is_same_v<T,std::string>) {
        if(readString!=nullptr) {
          if(auto text = readString(memory,value))
            return std::move(*text);
          }
        current->invalidArgument = true;
        return {};
        } else {
        return T(value);
        }
      }
  };
