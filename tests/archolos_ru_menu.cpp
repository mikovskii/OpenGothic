#include "game/compatibility/archolos/rumenu.h"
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
  return newGame && menu->items[101]=="MENUITEM_RU_CREDIT_VERSION" &&
         menu->items[102]=="MENUITEM_RU_CREDIT_AUTHOR" ? 0 : 1;
  }
