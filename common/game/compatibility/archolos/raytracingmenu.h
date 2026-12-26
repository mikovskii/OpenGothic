#pragma once

#include <memory>
#include <string_view>
#include <utility>
#include <zenkit/addon/daedalus.hh>

namespace Archolos {

// Adds "Ray tracing" row to the video options of the mod: MENU_OPT_VIDEO has a free row after gamma.
// Label and choice are copies of the windowed mode row, so font, columns and on/off text match the menu.
// Item is a slot of the menu with `name` and `handle`; empty slots have no name.
template<class Item>
bool addRayTracingOption(Item* items, size_t count) {
  size_t used=0, video=count, windowed=count, device=count;
  for(size_t i=0; i<count; ++i) {
    if(items[i].name.empty())
      continue;
    used = i+1;
    if(items[i].name=="MENUITEM_VID_PLAYVIDEOS")
      video = i;
    else if(items[i].name=="MENUITEM_VID_WINDOWED")
      windowed = i;
    else if(items[i].name=="MENUITEM_VID_DEVICE")
      device = i;
    else if(items[i].name=="MENUITEM_VID_RAYTRACING")
      return false;
    }
  if(video==count || device==count || windowed+1>=used || used+2>count ||
     items[windowed+1].name!="MENUITEM_VID_WINDOWED_CHOICE")
    return false;

  auto label  = std::make_shared<zenkit::IMenuItem>(*items[windowed].handle);
  auto choice = std::make_shared<zenkit::IMenuItem>(*items[windowed+1].handle);

  // Windows-1251
  const bool ru = choice->text[0]=="\xEE\xF2\xEA\xEB|\xE2\xEA\xEB"; // откл|вкл
  label->text[0] = ru ? "\xD2\xF0\xE0\xF1\xF1\xE8\xF0\xEE\xE2\xEA\xE0 \xEB\xF3\xF7\xE5\xE9" : "Ray tracing"; // Трассировка лучей
  label->text[1] = items[device].handle->text[1]; // restart is required
  choice->on_chg_set_option_section = "VIDEO";
  choice->on_chg_set_option         = "rayTracing";

  // rows of the menu are 650 units apart: brightness, contrast and gamma make room for the new one
  for(size_t i=0; i<used; ++i) {
    const std::string_view name = items[i].name;
    if(name.starts_with("MENUITEM_VID_BRIGHTNESS") || name.starts_with("MENUITEM_VID_CONTRAST") || name.starts_with("MENUITEM_VID_GAMMA"))
      items[i].handle->pos_y -= 300;
    }
  const int32_t offset = items[video].handle->pos_y - 650 - label->pos_y;
  label ->pos_y += offset;
  choice->pos_y += offset;

  for(size_t i=used; i>video; --i)
    items[i+1] = std::move(items[i-1]);
  items[video]   = Item();
  items[video+1] = Item();
  items[video]  .name   = "MENUITEM_VID_RAYTRACING";
  items[video]  .handle = std::move(label);
  items[video+1].name   = "MENUITEM_VID_RAYTRACING_CHOICE";
  items[video+1].handle = std::move(choice);
  return true;
  }

}
