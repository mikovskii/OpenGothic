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
  auto items = [&]() {
    size_t n = 0;
    while(n<IMenu::item_count && !slots[n].name.empty())
      ++n;
    for(size_t i=n; i<IMenu::item_count; ++i)
      assert(slots[i].name.empty() && slots[i].handle==nullptr); // no gaps
    return n;
    };
  auto option = [&](std::string_view name, std::string_view text, std::string_view sec, std::string_view opt) {
    const size_t i = row(name);
    assert(slots[i].handle->text[0].starts_with(text)); // CP1251
    assert(slots[i+1].handle->on_chg_set_option_section==sec && slots[i+1].handle->on_chg_set_option==opt);
    return slots[i].handle->pos_y;
    };
  // unused rows are gone, the rest stay in order on the first places
  fill("MENU_OPT_GRAPHICS");
  assert(Archolos::updateOptionRows(slots,IMenu::item_count));
  assert(items()==2+2*5);
  assert(option("MENUITEM_AUTO_SCALING",   "\xCC\xEE\xEA","VIDEO", "wetSurfaces")==2250);
  assert(option("MENUITEM_GRA_SKY_EFFECTS","\xC7\xE0\xF2","ENGINE","zCloudShadowScale")==2900);
  assert(option("MENUITEM_GRA_LOD",        "\xD1\xE3\xEB","VIDEO", "antiAliasing")==3550);
  assert(slots[row("MENUITEM_GRA_LOD_CHOICE")].handle->pos_y==3670);
  assert(option("MENUITEM_GRA_SIGHT",      "\xD2\xF3\xEC","VIDEO", "groundFog")==1600);
  assert(option("MENUITEM_GRA_BLOOD",      "\xCA\xF0\xEE","GAME",  "bloodDetail")==4200); // the row of the mod
  assert(slots[row("MENUITEM_GRA_SIGHT_CHOICE")].handle->text[0]=="\xEE\xF2\xEA\xEB|\xE2\xEA\xEB");
  fill("MENU_OPT_EXT");
  assert(Archolos::updateOptionRows(slots,IMenu::item_count));
  assert(items()==2+2*5);
  assert(option("MENUITEM_EXT_FFT","","ENGINE","zWaterAniEnabled")==1600);
  assert(option("MENUITEM_EXT_RADIALFOG","","RENDERER_D3D","zFogRadial")==4200);
  assert(option("MENUITEM_EXT_AMBIENTPFX","\xCE\xF0\xE5","VIDEO","fireHalo")==2900);
  fill("MENU_OPT_AUDIO");
  assert(Archolos::updateOptionRows(slots,IMenu::item_count));
  assert(items()==2+2*4);
  assert(option("MENUITEM_AUDIO_PROVIDER","","INTERNAL","soundProviderIndex")==3800);
  fill("MENU_OPT_GAME");
  assert(Archolos::updateOptionRows(slots,IMenu::item_count));
  assert(items()==3+2*3);
  fill("MENU_OPT_VIDEO");
  assert(Archolos::updateOptionRows(slots,IMenu::item_count));
  assert(items()==videoItems);
  fill("MENU_MAIN");
  assert(!Archolos::updateOptionRows(slots,IMenu::item_count));

  slots[0] = {"MENU_ITEM_TIME_TITLE", vm.init_instance<IMenuItem>("MENU_ITEM_TIME_TITLE")};
  slots[1] = {"MENU_ITEM_TIME",       vm.init_instance<IMenuItem>("MENU_ITEM_TIME")};
  Archolos::moveJournalTime(slots,2);
  assert(slots[1].handle->pos_x==2220);

  // the long Russian title makes room for its value, other texts stay
  const std::string_view mana = "\xC2\xEE\xF1\xF1\xF2\xE0\xED\xEE\xE2\xEB\xE5\xED\xE8\xE5" " " "\xEC\xE0\xED\xFB";
  assert(Archolos::statusTitle("MENU_ITEM_MANAREGEN_TITLE",mana).size()==11);
  assert(Archolos::statusTitle("MENU_ITEM_MANAREGEN_TITLE","Mana regeneration")=="Mana regeneration");
  assert(Archolos::statusTitle("MENU_ITEM_TALENT_5_TITLE",mana)==mana);
  return save && load && resume ? 0 : 2;
  }
