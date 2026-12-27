#pragma once

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>
#include <zenkit/addon/daedalus.hh>

namespace Archolos {

// Rows of the mod's menu for features of the original engine, that OpenGothic doesn't have. Their places
// are taken by options of OpenGothic. Texts are in Windows-1251.
struct OptionRow {
  std::string_view name; // label, its value is the next item: name_CHOICE
  const char*      section;
  const char*      option;
  const char*      en[2];
  const char*      ru[2];
  };

inline const OptionRow optionRows[] = {
  {"MENUITEM_AUTO_SCALING", "VIDEO", "wetSurfaces",
   {"Wet ground", "The ground gets wet and glossy in the rain."},
   {"\xCC\xEE\xEA\xF0\xE0\xFF \xE7\xE5\xEC\xEB\xFF", "\xC7\xE5\xEC\xEB\xFF \xF2\xE5\xEC\xED\xE5\xE5\xF2 \xE8 \xE1\xEB\xE5\xF1\xF2\xE8\xF2 \xE2 \xE4\xEE\xE6\xE4\xFC."}},
  {"MENUITEM_GRA_SIGHT", "VIDEO", "groundFog",
   {"Ground fog", "Fog in hollows and woods, thick at dawn and after the rain."},
   {"\xD2\xF3\xEC\xE0\xED \xF3 \xE7\xE5\xEC\xEB\xE8", "\xD2\xF3\xEC\xE0\xED \xE2 \xED\xE8\xE7\xE8\xED\xE0\xF5 \xE8 \xEB\xE5\xF1\xF3: \xE3\xF3\xF1\xF2\xEE\xE9 \xED\xE0 \xF0\xE0\xF1\xF1\xE2\xE5\xF2\xE5 \xE8 \xEF\xEE\xF1\xEB\xE5 \xE4\xEE\xE6\xE4\xFF."}},
  {"MENUITEM_EXT_AMBIENTPFX", "VIDEO", "fireHalo",
   {"Fire glow", "Soft glow around torches and campfires, wide in the fog."},
   {"\xCE\xF0\xE5\xEE\xEB\xFB \xF3 \xEE\xE3\xED\xE5\xE9", "\xCC\xFF\xE3\xEA\xE8\xE9 \xF1\xE2\xE5\xF2 \xE2\xEE\xEA\xF0\xF3\xE3 \xF4\xE0\xEA\xE5\xEB\xEE\xE2 \xE8 \xEA\xEE\xF1\xF2\xF0\xEE\xE2, \xE2 \xF2\xF3\xEC\xE0\xED\xE5 \xF8\xE8\xF0\xE5."}},
  {"MENUITEM_GRA_SKY_EFFECTS", "ENGINE", "zCloudShadowScale",
   {"Ambient occlusion", "Soft shadows in corners and under objects."},
   {"\xC7\xE0\xF2\xE5\xED\xE5\xED\xE8\xE5", "\xCC\xFF\xE3\xEA\xE8\xE5 \xF2\xE5\xED\xE8 \xE2 \xF3\xE3\xEB\xE0\xF5 \xE8 \xEF\xEE\xE4 \xEF\xF0\xE5\xE4\xEC\xE5\xF2\xE0\xEC\xE8."}},
  {"MENUITEM_GRA_LOD", "VIDEO", "antiAliasing",
   {"Anti-aliasing", "Smooths edges of objects at full resolution."},
   {"\xD1\xE3\xEB\xE0\xE6\xE8\xE2\xE0\xED\xE8\xE5", "\xD1\xE3\xEB\xE0\xE6\xE8\xE2\xE0\xE5\xF2 \xEA\xF0\xE0\xFF \xEF\xF0\xE5\xE4\xEC\xE5\xF2\xEE\xE2 \xEF\xF0\xE8 \xEF\xEE\xEB\xED\xEE\xEC \xF0\xE0\xE7\xF0\xE5\xF8\xE5\xED\xE8\xE8."}},
  {"MENUITEM_VID_PLAYVIDEOS", "GAME", "playVideos",
   {nullptr, nullptr},
   {"\xC2\xE8\xE4\xE5\xEE\xF0\xEE\xEB\xE8\xEA\xE8", nullptr}}, // the long title goes under the value
  {"MENUITEM_VID_WINDOWED", "VIDEO", "zStartupWindowed",
   {nullptr, "Turn off to play in full screen."},
   {nullptr, "\xC2\xFB\xEA\xEB\xFE\xF7\xE8\xF2\xE5, \xF7\xF2\xEE\xE1\xFB \xE8\xE3\xF0\xE0\xF2\xFC \xED\xE0 \xE2\xE5\xF1\xFC \xFD\xEA\xF0\xE0\xED."}},
  };

// Nothing in the engine or in the scripts reads these options.
inline const std::string_view unusedRows[] = {
  "MENUITEM_GRA_TEXQUAL", "MENUITEM_GRA_MODEL_DETAIL", "MENUITEM_VOB_SIGHT",
  "MENUITEM_EXT_WATERFADE", "MENUITEM_EXT_CLOUDSHADOW", // moved to the graphics options, see above
  "MENUITEM_EXT_AMBIENTVOBS",
  "MENUITEM_AUDIO_SPEEKER", "MENUITEM_AUDIO_REVERB", "MENUITEM_AUDIO_SAMPLERATE",
  "MENUITEM_GAME_INTERACTFOCUS", "MENUITEM_GAME_ITEM_SWELL", "MENUITEM_GAME_STEPBACKFOCUS",
  };

// Item is a slot of the menu with `name` and `handle`; empty slots have no name.
// The rest of the rows move up to the free places. Returns true if any row was changed.
template<class Item>
bool updateOptionRows(Item* items, size_t count) {
  auto isRow = [&](size_t i) {
    if(i+1>=count || items[i].name.empty())
      return false;
    const std::string_view next = items[i+1].name;
    return next.starts_with(items[i].name) &&
           (next.substr(items[i].name.size())=="_CHOICE" || next.substr(items[i].name.size())=="_SLIDER");
    };

  bool   changed = false;
  size_t unused  = 0;
  for(size_t i=0; i<count; ++i) {
    if(!isRow(i))
      continue;
    unused += size_t(std::count(std::begin(unusedRows), std::end(unusedRows), std::string_view(items[i].name)));
    for(auto& r:optionRows) {
      if(items[i].name!=r.name)
        continue;
      auto& label  = *items[i].handle;
      auto& choice = *items[i+1].handle;
      const auto isRu = [](const std::string& s) { return !s.empty() && uint8_t(s[0])>=0xC0; };
      const bool ru   = isRu(choice.text[0]) || isRu(label.text[0]);
      if(std::count(choice.text[0].begin(), choice.text[0].end(), '|')>1)
        choice.text[0] = ru ? "\xEE\xF2\xEA\xEB|\xE2\xEA\xEB" : "off|on";
      for(size_t t=0; t<2; ++t)
        if(auto* text = ru ? r.ru[t] : r.en[t])
          label.text[t] = text;
      choice.on_chg_set_option_section = r.section;
      choice.on_chg_set_option         = r.option;
      changed = true;
      }
    }
  if(unused==0)
    return changed;

  std::vector<int32_t> places;
  for(size_t i=0; i<count; ++i)
    if(isRow(i))
      places.push_back(items[i].handle->pos_y);
  std::sort(places.begin(), places.end());

  size_t place = 0, to = 0;
  for(size_t i=0; i<count; ++i) {
    size_t size = 1;
    if(isRow(i)) {
      size = 2;
      if(std::count(std::begin(unusedRows), std::end(unusedRows), std::string_view(items[i].name))!=0) {
        items[i] = items[i+1] = Item();
        ++i;
        continue;
        }
      const int32_t dy = places[place++] - items[i].handle->pos_y;
      items[i]  .handle->pos_y += dy;
      items[i+1].handle->pos_y += dy;
      }
    for(size_t r=0; r<size; ++r) {
      if(to!=i+r) {
        items[to]  = std::move(items[i+r]);
        items[i+r] = Item();
        }
      ++to;
      }
    i += size-1;
    }
  return true;
  }

}
