#pragma once

#include <zenkit/DaedalusScript.hh>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace Archolos {
inline std::string subtitleFile(const std::string& video) {
  return video.substr(0,video.rfind('.'))+".SRT";
  }

struct VideoCue {
  uint64_t begin, end;
  std::string text;
  };

inline std::vector<VideoCue> videoCues(std::string data, zenkit::DaedalusScript& script) {
  std::istringstream input(std::move(data));
  std::vector<VideoCue> cues;
  std::string line;
  auto read = [&]() {
    if(!std::getline(input,line))
      return false;
    if(!line.empty() && line.back()=='\r')
      line.pop_back();
    return true;
    };
  auto ms = [](unsigned h,unsigned m,unsigned s,unsigned f) {
    return ((uint64_t(h)*60+m)*60+s)*1000+f;
    };
  while(read()) {
    if(line.empty())
      continue;
    unsigned h,m,s,f,h2,m2,s2,f2;
    if(!read() || std::sscanf(line.c_str(),"%2u:%2u:%2u,%3u --> %2u:%2u:%2u,%3u",
                              &h,&m,&s,&f,&h2,&m2,&s2,&f2)!=8)
      throw std::runtime_error("invalid subtitle timestamp");
    VideoCue cue{ms(h,m,s,f),ms(h2,m2,s2,f2),{}};
    while(read() && !line.empty()) {
      if(!cue.text.empty())
        cue.text += ' ';
      if(line.front()=='$') {
        auto sym = script.find_symbol_by_name(line.substr(1));
        if(!sym || sym->type()!=zenkit::DaedalusDataType::STRING || !sym->is_const())
          throw std::runtime_error("missing subtitle "+line);
        cue.text += sym->get_string();
        } else {
        cue.text += line;
        }
      }
    if(cue.begin>=cue.end || cue.text.empty())
      throw std::runtime_error("invalid subtitle cue");
    cues.push_back(std::move(cue));
    }
  return cues;
  }

inline std::string_view videoText(const std::vector<VideoCue>& cues, uint64_t ms) {
  for(auto& c:cues)
    if(c.begin<=ms && ms<c.end)
      return c.text;
  return {};
  }
}
