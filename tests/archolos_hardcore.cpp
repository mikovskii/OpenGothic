#include "game/compatibility/archolos/scripts.h"
#include <zenkit/DaedalusVm.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/addon/daedalus.hh>
#include <iostream>

static int checkMode(const char* root, bool hardcore) {
  using namespace zenkit;
  if(setenv("OPENGOTHIC_ARCHOLOS_HARDCORE",hardcore ? "1" : "0",1)!=0)
    return 2;
  if(Archolos::startScreen()!=(hardcore ? "STARTSCREEN_HARDCORE.TGA" : "STARTSCREEN.TGA") ||
     Archolos::loadingScreen()!=(hardcore ? "LOADING_HARDCORE.TGA" : "LOADING.TGA"))
    return 12;
  const std::string targets[] = {"base","custom"};
  auto custom = [](std::string_view section,std::string_view key) {
    return section=="HARDCORE" && key=="Hardcore_Difficulty" ? 3 : -1;
    };
  if(Archolos::menuTarget("MENUITEM_HARDCORE_LEVEL_START",targets,0,custom)!=(hardcore ? "custom" : "base") ||
     Archolos::menuTarget("MENUITEM_MAIN_NEWGAME",targets,0,custom)!="base")
    return 13;
  Vfs vfs;
  vfs.mount_disk(root);
  auto game = vfs.find("GOTHIC.DAT");
  auto menu = vfs.find("MENU.DAT");
  if(!game || !menu)
    return 3;
  auto log = [](const auto&... args) { (std::cout << ... << args) << '\n'; };
  auto content = Archolos::loadScript(*game->open_read(),"GOTHIC.DAT","GOTHIC.DAT",log);
  if(!Archolos::requiresHeroForInit(content))
    return 10;
  if(content.find_symbol_by_name("SAVE_VERSION")->get_int()!=(hardcore ? 102 : 2) ||
     content.find_symbol_by_name("HARDCORE")->get_int()!=int(hardcore))
    return 4;

  auto script = Archolos::loadScript(*menu->open_read(),"MENU.DAT","GOTHIC.DAT",log);
  if(Archolos::requiresHeroForInit(script))
    return 11;
  if(script.find_symbol_by_name("HARDCORE")->get_int()!=int(hardcore))
    return 5;
  IMenu::register_(script);
  IMenuItem::register_(script);
  DaedalusVm vm(std::move(script),DaedalusVmExecutionFlag::ALLOW_NULL_INSTANCE_ACCESS);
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
  if(start->text[0]!="\xcd\xee\xe2\xe0\xff \xe8\xe3\xf0\xe0") // Новая игра (CP1251)
    return 9;
  if(!hardcore) {
    auto yes = readMenu(start->on_sel_action_s[0],"MENUITEM_GAMESTART_CONFIRM_YES");
    if(yes->on_sel_action_s[0]!="NEW_GAME")
      return 10;
    std::cout << "Hardcore=0 SAVE_VERSION=2, regular new game\n";
    return 0;
    }
  auto warning = readMenu(start->on_sel_action_s[0],"MENUITEM_HARDCORE_WARNING_FIRSTTIME_NEXT");
  const auto level = warning->on_sel_action_s[0];
  auto choice = readMenu(level,"MENUITEM_HARDCORE_DIFFICULTY_SLIDER");
  if(choice->type!=MenuItemType::CHOICEBOX || choice->on_chg_set_option!="Hardcore_Difficulty")
    return 6;
  const auto button = "MENUITEM_HARDCORE_LEVEL_START";
  auto next = readMenu(level,button);
  for(int difficulty=0; difficulty<4; ++difficulty) {
    const auto target = Archolos::menuTarget(button,next->on_sel_action_s,0,
      [difficulty](std::string_view,std::string_view) { return difficulty; });
    if(difficulty==3) {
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
  return 0;
  }

int main(int argc, char** argv) {
  if(argc!=2)
    return 2;
  if(int result = checkMode(argv[1],false))
    return result;
  return checkMode(argv[1],true);
  }
