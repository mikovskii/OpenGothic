#include "game/compatibility/archolos/rumenu.h"
#include "game/compatibility/archolos/menu.h"
#include "game/compatibility/archolos/raytracingmenu.h"
#include "game/compatibility/archolos/graphicsmenu.h"
#include <cassert>
#include <zenkit/DaedalusVm.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/addon/daedalus.hh>
#include <iostream>

int main(int argc, char** argv) {
  using namespace zenkit;
  if(argc!=2)
    return 2;
  Vfs vfs;
  vfs.mount_disk(argv[1]);
  auto node = vfs.find("MENU.DAT");
  if(!node)
    return 3;
  auto input = node->open_read();
  DaedalusScript raw;
  raw.load(input.get());
  auto restored = Archolos::restoreMenuPrototype(raw,*input);
  if(!restored)
    return 4;
  auto& script = *restored;
  IMenu::register_(script);
  IMenuItem::register_(script);
  DaedalusVm vm(std::move(script), DaedalusVmExecutionFlag::ALLOW_NULL_INSTANCE_ACCESS);
  auto menu = vm.init_instance<IMenu>("MENU_MAIN");
  bool newGame = false;
  size_t count = 0;
  for(auto& name : menu->items) {
    if(name.empty())
      continue;
    auto item = vm.init_instance<IMenuItem>(name);
    std::cout << name << "\n";
    ++count;
    if(name=="MENUITEM_MAIN_NEWGAME")
      newGame = item->text[0]=="\xcd\xee\xe2\xe0\xff \xe8\xe3\xf0\xe0"; // CP1251
    }
  std::cout << "Items: " << count << ", RU new game: " << newGame << "\n";
  if(!newGame || menu->items[101]!="MENUITEM_RU_CREDIT_VERSION" ||
     menu->items[102]!="MENUITEM_RU_CREDIT_AUTHOR")
    return 1;

  assert(Archolos::menuForSession(vm,"MENU_MAIN",false)=="MENU_MAIN");
  assert(Archolos::menuForSession(vm,"MENU_LOG",true)=="MENU_LOG");
  assert(Archolos::menuForSession(vm,"MENU_MAIN",true)=="MENU_GAME");
  auto pause = vm.init_instance<IMenu>("MENU_GAME");
  bool save = false, load = false, resume = false;
  for(const auto& name : pause->items) {
    if(name.empty())
      continue;
    auto item = vm.init_instance<IMenuItem>(name);
    if(name=="MENUITEM_MAIN_INGAME_SAVEGAME_SAVE")
      save = item->on_sel_action[0]==int(MenuItemSelectAction::START_MENU) &&
             item->on_sel_action_s[0]=="MENU_SAVEGAME_SAVE" && vm.find_symbol_by_name("MENU_SAVEGAME_SAVE");
    else if(name=="MENUITEM_MAIN_INGAME_SAVEGAME_LOAD")
      load = item->on_sel_action_s[0]=="MENU_SAVEGAME_LOAD";
    else if(name=="MENUITEM_MAIN_INGAME_RESUME")
      resume = item->on_sel_action[0]==int(MenuItemSelectAction::BACK);
    }
  std::cout << "Pause menu: save=" << save << ", load=" << load << ", resume=" << resume << "\n";
  auto log = vm.init_instance<IMenu>("MENU_LOG");
  int overlays = 0, categories = 0;
  for(const auto& name : log->items) {
    if(name.empty())
      continue;
    auto item = vm.init_instance<IMenuItem>(name);
    if(Archolos::journalOverlay(name)) {
      ++overlays;
      assert(!(item->flags & MenuItemFlag::SELECTABLE));
      }
    if(name.starts_with("MENU_ITEM_SEL_") && !(item->flags & MenuItemFlag::DISABLED)) {
      assert(!Archolos::journalOverlay(name));
      ++categories;
      }
    }
  assert(overlays==15 && categories==4);

  struct Slot { std::string name; std::shared_ptr<IMenuItem> handle; };
  Slot slots[IMenu::item_count];
  auto video = vm.init_instance<IMenu>("MENU_OPT_VIDEO");
  size_t videoItems = 0;
  for(size_t i=0; i<IMenu::item_count; ++i) {
    if(video->items[i].empty())
      continue;
    slots[i] = {video->items[i], vm.init_instance<IMenuItem>(video->items[i])};
    ++videoItems;
    }
  assert(Archolos::addRayTracingOption(slots,IMenu::item_count));
  assert(!Archolos::addRayTracingOption(slots,IMenu::item_count)); // only once
  size_t after = 0, rt = 0;
  for(size_t i=0; i<IMenu::item_count; ++i) {
    after += slots[i].name.empty() ? 0 : 1;
    if(slots[i].name=="MENUITEM_VID_RAYTRACING")
      rt = i;
    }
  assert(after==videoItems+2);
  assert(slots[rt-1].name=="MENUITEM_VID_GAMMA_SLIDER" && slots[rt+1].name=="MENUITEM_VID_RAYTRACING_CHOICE");
  assert(slots[rt+2].name=="MENUITEM_VID_PLAYVIDEOS"   && slots[after-1].name=="MENUITEM_VID_BACK");
  assert(slots[rt].handle->text[0].starts_with("\xD2\xF0\xE0\xF1\xF1")); // CP1251
  assert(slots[rt+1].handle->on_chg_set_option=="rayTracing");
  assert(slots[rt+2].handle->pos_y-slots[rt].handle->pos_y==650);
  assert(slots[rt].handle->pos_y-slots[rt-2].handle->pos_y==650);
  // the source row is not changed
  for(size_t i=0; i<after; ++i)
    if(slots[i].name=="MENUITEM_VID_WINDOWED_CHOICE")
      assert(slots[i].handle->on_chg_set_option=="zStartupWindowed");

  // ambient occlusion and anti-aliasing take existing rows
  auto fill = [&](const char* name) {
    auto m = vm.init_instance<IMenu>(name);
    for(size_t i=0; i<IMenu::item_count; ++i)
      slots[i] = m->items[i].empty() ? Slot() : Slot{m->items[i], vm.init_instance<IMenuItem>(m->items[i])};
    };
  auto row = [&](std::string_view name) {
    for(size_t i=0; i<IMenu::item_count; ++i)
      if(slots[i].name==name)
        return i;
    assert(false);
    return size_t(0);
    };
  fill("MENU_OPT_GRAPHICS");
  assert(Archolos::updateGraphicsOptions(slots,IMenu::item_count));
  const size_t aa = row("MENUITEM_GRA_LOD");
  assert(slots[aa].handle->text[0].starts_with("\xD1\xE3\xEB")); // CP1251
  assert(slots[aa+1].handle->on_chg_set_option_section=="VIDEO" && slots[aa+1].handle->on_chg_set_option=="antiAliasing");
  assert(slots[row("MENUITEM_GRA_BLOOD_CHOICE")].handle->on_chg_set_option=="bloodDetail");
  fill("MENU_OPT_EXT");
  assert(Archolos::updateGraphicsOptions(slots,IMenu::item_count));
  const size_t ao = row("MENUITEM_EXT_CLOUDSHADOW");
  assert(slots[ao].handle->text[0].starts_with("\xC7\xE0\xF2")); // CP1251
  assert(slots[ao+1].handle->on_chg_set_option=="zCloudShadowScale");
  const size_t wet = row("MENUITEM_EXT_WATERFADE");
  assert(slots[wet].handle->text[0].starts_with("\xCC\xEE\xEA")); // CP1251
  assert(slots[wet+1].handle->on_chg_set_option_section=="VIDEO" && slots[wet+1].handle->on_chg_set_option=="wetSurfaces");
  fill("MENU_MAIN");
  assert(!Archolos::updateGraphicsOptions(slots,IMenu::item_count));

  // the long Russian title makes room for its value, other texts stay
  const std::string_view mana = "\xC2\xEE\xF1\xF1\xF2\xE0\xED\xEE\xE2\xEB\xE5\xED\xE8\xE5" " " "\xEC\xE0\xED\xFB";
  assert(Archolos::statusTitle("MENU_ITEM_MANAREGEN_TITLE",mana).size()==11);
  assert(Archolos::statusTitle("MENU_ITEM_MANAREGEN_TITLE","Mana regeneration")=="Mana regeneration");
  assert(Archolos::statusTitle("MENU_ITEM_TALENT_5_TITLE",mana)==mana);
  return save && load && resume ? 0 : 2;
  }
