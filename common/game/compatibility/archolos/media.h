#pragma once

#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace Archolos {
inline const char* musicZoneField(bool night, bool fight) {
  if(fight)
    return night ? "MUSICZONE.NIGHTFIGHT" : "MUSICZONE.DAYFIGHT";
  return night ? "MUSICZONE.NIGHT" : "MUSICZONE.DAY";
  }

inline std::string musicRequest(std::string_view stem) {
  return stem.empty() ? std::string{} : std::string(stem)+".ogg";
  }

template<class Exists>
std::string musicFile(std::string file, Exists exists) {
  if(file.ends_with(".ogg") && !exists(file)) {
    file.back() = 'a';
    if(!exists(file))
      return {};
    }
  return file;
  }

// SETLOADTEXNAME: one of the numbered pictures when a save is loaded.
template<class Exists>
std::string loadingPicture(uint32_t random, Exists exists) {
  constexpr uint32_t count = 55; // LOADINGTEXCOUNT
  const auto n    = random%count+1;
  auto       name = std::string(n<10 ? "LOA_0" : "LOA_")+std::to_string(n);
  return exists(name+"-C.TEX") ? name+".TGA" : std::string();
  }

// KmLib InitializeMenu uses track 02 with an overlapping loop.
inline constexpr uint64_t menuLoopOverlapMs = 7651;

template<class Exists>
std::string menuMusic(Exists exists) {
  if(!exists("ARCHOLOS_MAINLAND.ZEN"))
    return {};
  return musicFile(musicRequest("02"),exists);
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
      if(text[i]=='x') {
        // LeGo escapes non-ASCII bytes. Gothic fonts index the original code page.
        if(text.size()-i>=3) {
          unsigned char byte = 0;
          auto end = text.data()+i+3;
          auto parsed = std::from_chars(text.data()+i+1,end,byte,16);
          if(parsed.ec==std::errc{} && parsed.ptr==end) {
            result.push_back(char(byte));
            i += 2;
            continue;
            }
          }
        result.push_back('\\');
        }
      result.push_back(text[i]=='_' ? ' ' : text[i]);
      } else {
      result.push_back(text[i]);
      }
    }
  return result;
  }
}
