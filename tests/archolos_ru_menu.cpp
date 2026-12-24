#include "game/compatibility/archolos/rumenu.h"
#include "game/compatibility/archolos/menu.h"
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
  return save && load && resume ? 0 : 2;
  }
