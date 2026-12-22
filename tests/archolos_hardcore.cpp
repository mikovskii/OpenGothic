#include "game/compatibility/archoloshardcore.h"
#include "game/compatibility/rumenu.h"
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
  auto game = vfs.find("GOTHIC.DAT");
  auto menu = vfs.find("MENU.DAT");
  if(!game || !menu)
    return 3;
  DaedalusScript content;
  content.load(game->open_read().get());
  Archolos::enableHardcore(content,true);
  if(content.find_symbol_by_name("SAVE_VERSION")->get_int()!=102 ||
     content.find_symbol_by_name("HARDCORE")->get_int()!=1)
    return 4;

  auto input = menu->open_read();
  DaedalusScript raw;
  raw.load(input.get());
  auto script = Archolos::restoreMenuPrototype(raw,*input);
  if(!script)
    return 5;
  Archolos::enableHardcore(*script,false);
  IMenu::register_(*script);
  IMenuItem::register_(*script);
  DaedalusVm vm(std::move(*script),DaedalusVmExecutionFlag::ALLOW_NULL_INSTANCE_ACCESS);
  auto readMenu = [&](std::string_view name, std::string_view button) {
    auto page = vm.init_instance<IMenu>(name);
    std::shared_ptr<IMenuItem> next;
    for(auto& id:page->items) {
      if(id.empty())
        continue;
      auto item = vm.init_instance<IMenuItem>(id);
      if(id==button)
        next = item;
      }
    if(!next)
      throw std::runtime_error(std::string(button));
    std::cout << name << " -> " << next->on_sel_action_s[0] << std::endl;
    return next;
    };
  auto start = readMenu("MENU_MAIN","MENUITEM_MAIN_NEWGAME");
  auto warning = readMenu(start->on_sel_action_s[0],"MENUITEM_HARDCORE_WARNING_FIRSTTIME_NEXT");
  const auto level = warning->on_sel_action_s[0];
  auto choice = readMenu(level,"MENUITEM_HARDCORE_DIFFICULTY_SLIDER");
  if(choice->type!=MenuItemType::CHOICEBOX || choice->on_chg_set_option!="Hardcore_Difficulty")
    return 6;
  const auto button = "MENUITEM_HARDCORE_LEVEL_START";
  auto next = readMenu(level,button);
  for(int i=0; i<4; ++i) {
    const auto target = Archolos::difficultyTarget(button,next->on_sel_action_s,i);
    if(i==3) {
      for(int page=1; page<=8; ++page) {
        auto id = "MENU_GAMESTART_HARDCORE_PAGE"+std::to_string(page);
        auto view = vm.init_instance<IMenu>(id);
        for(auto& name:view->items)
          if(!name.empty())
            vm.init_instance<IMenuItem>(name);
        }
      if(target!="MENU_GAMESTART_HARDCORE_PAGE1")
        return 7;
      } else {
      auto yes = readMenu(target,"MENUITEM_GAMESTART_CONFIRM_YES");
      if(yes->on_sel_action_s[0]!="NEW_GAME")
        return 8;
      }
    }
  std::cout << "Hardcore=1 SAVE_VERSION=102, 4 difficulties, 8 custom pages\n";
  }
