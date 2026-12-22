#pragma once

#include <string>
#include <string_view>

namespace Archolos {
template<class Exists>
std::string musicFile(std::string_view stem, Exists exists) {
  std::string file(stem);
  file += ".ogg";
  if(!exists(file)) {
    file.back() = 'a';
    if(!exists(file))
      return {};
    }
  return file;
  }

inline bool silenceTrack(std::string_view file) {
  constexpr std::string_view name = "nosound.oga";
  if(file.size()!=name.size())
    return false;
  for(size_t i=0;i<name.size();++i) {
    char c = file[i];
    if(c>='A' && c<='Z')
      c = char(c-'A'+'a');
    if(c!=name[i])
      return false;
    }
  return true;
  }

inline std::string decodeAiText(std::string_view text) {
  std::string result;
  result.reserve(text.size());
  for(size_t i=0; i<text.size(); ++i) {
    if(text[i]=='\\' && i+1<text.size()) {
      ++i;
      result.push_back(text[i]=='_' ? ' ' : text[i]);
      } else {
      result.push_back(text[i]);
      }
    }
  return result;
  }
}
