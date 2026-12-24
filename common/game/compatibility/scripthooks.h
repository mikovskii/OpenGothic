#pragma once

#include <zenkit/DaedalusVm.hh>

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

// Script functions attached to engine addresses with HookEngineI. The engine has
// no x86 code to patch: a native event runs the functions of its address.
class ScriptHooks {
  public:
    // LeGo runs functions in registration order and attaches each one only once.
    bool add(uint32_t address, uint32_t function) {
      auto& list = hooks[address];
      if(std::find(list.begin(),list.end(),function)!=list.end())
        return false;
      list.push_back(function);
      return true;
      }

    // Scripts read the hooked call's registers from global variables.
    bool call(zenkit::DaedalusVm& vm, uint32_t address, std::string_view reg, uint32_t value) const {
      auto it   = hooks.find(address);
      auto* var = vm.find_symbol_by_name(reg);
      if(it==hooks.end() || var==nullptr)
        return false;

      struct Restore {
        zenkit::DaedalusSymbol& var;
        int32_t                 prev;
        ~Restore() { var.set_int(prev); }
        } restore{*var,var->get_int()};

      for(auto id:it->second) {
        var->set_int(int32_t(value));
        vm.call_function<void>(vm.find_symbol_by_index(id));
        }
      return true;
      }

  private:
    std::unordered_map<uint32_t,std::vector<uint32_t>> hooks;
  };
