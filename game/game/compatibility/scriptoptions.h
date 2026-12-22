#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace Compatibility {
// Script initialization runs on the loader thread. Keep writes local to its VM
// until the session is installed, while allowing immediate script readback.
class ScriptOptions final {
  public:
    bool set(std::string_view section, std::string_view key, std::string_view value) {
      if(section.empty() || key.empty() || section.find_first_of("[]\r\n")!=section.npos ||
         key.find_first_of("[]=\r\n")!=key.npos || value.find_first_of("\r\n")!=value.npos)
        return false;
      values[normalize(section)][normalize(key)] = value;
      return true;
      }

    bool hasSection(std::string_view section) const {
      return values.contains(normalize(section));
      }

    std::optional<std::string> get(std::string_view section, std::string_view key) const {
      auto s = values.find(normalize(section));
      if(s==values.end())
        return {};
      auto k = s->second.find(normalize(key));
      if(k==s->second.end())
        return {};
      return k->second;
      }

    template<class Apply>
    void drain(Apply apply) {
      if(values.empty())
        return;
      decltype(values) pending;
      pending.swap(values);
      for(auto& [section,entries]:pending)
        for(auto& [key,value]:entries)
          apply(section,key,value);
      }

  private:
    static std::string normalize(std::string_view name) {
      std::string result(name);
      for(char& c:result)
        if(c>='a' && c<='z')
          c = char(c-'a'+'A');
      return result;
      }

    std::map<std::string,std::map<std::string,std::string>> values;
  };
}
