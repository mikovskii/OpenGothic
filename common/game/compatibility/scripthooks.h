#pragma once

#include <zenkit/DaedalusVm.hh>

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <unordered_map>
#include <utility>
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

    struct Register {
      std::string_view name;
      int32_t          value;
      };

    // Scripts read and change the hooked call's registers through global variables.
    bool call(zenkit::DaedalusVm& vm, uint32_t address, std::span<Register> regs) const {
      auto it = hooks.find(address);
      if(it==hooks.end())
        return false;

      struct Restore {
        std::vector<std::pair<zenkit::DaedalusSymbol*,int32_t>> vars;
        ~Restore() {
          for(auto& [var,value]:vars)
            var->set_int(value);
          }
        } restore;
      for(auto& r:regs) {
        auto* var = vm.find_symbol_by_name(r.name);
        if(var==nullptr)
          return false;
        restore.vars.emplace_back(var,var->get_int());
        var->set_int(r.value);
        }

      for(auto id:it->second)
        vm.call_function<void>(vm.find_symbol_by_index(id));
      for(size_t i=0;i<regs.size();++i)
        regs[i].value = restore.vars[i].first->get_int();
      return true;
      }

  private:
    std::unordered_map<uint32_t,std::vector<uint32_t>> hooks;
  };
