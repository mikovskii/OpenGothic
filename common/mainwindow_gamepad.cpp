#include "mainwindow.h"

#include <Tempest/Application>
#include <Tempest/Log>

#include "utils/fileutil.h"
#include "utils/gthfont.h"
#include "utils/inifile.h"
#include "utils/mousecapture.h"
#include "utils/string_frm.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/objects/npc.h"
#include "gothic.h"

using namespace Tempest;
using PadButton = Gamepad::Button;
using Gamepad::Command;
using Gamepad::Context;

namespace {
/// The same way in as for the keyboard, so modal dialogs and shortcuts work.
struct KeySender : SystemApi {
  static void send(Tempest::Window& w, Event::KeyType k, uint32_t id, bool down) {
    KeyEvent e(k, Event::M_NoModifier, down ? Event::KeyDown : Event::KeyUp);
    if(down)
      dispatchKeyDown(w,e,id); else
      dispatchKeyUp(w,e,id);
    }
  };

constexpr uint64_t RepeatDelay = 400, RepeatStep = 110;
}


void MainWindow::releaseLostModifiers() {
  // does nothing for a key, which isn't pressed for the game
  for(auto& i:MouseCapture::releasedModifiers())
    KeySender::send(*this,i.key,i.scancode,false);
  }

void MainWindow::setupGamepad() {
  if(Gothic::settingsGetI("GAMEPAD","enabled")==0)
    return;
  loadGamepadBindings();
  // Runs between events, never inside render(): a key may open a modal dialog.
  padTimer.timeout.bind(this,&MainWindow::pollGamepad);
  padTimer.start(8);
  }

void MainWindow::pollGamepad() {
  for(auto& c:Application::controllers()) {
    if(std::find(padDevices.begin(),padDevices.end(),c)==padDevices.end()) {
      Log::i("Gamepad: ",c.device().name);
      padDevices.push_back(c);
      if(padLight)
        c.setLight(1.f,0.f,0.f);
      }
    }

  for(size_t i=0; i<padDevices.size();) {
    auto dev  = padDevices[i];
    bool gone = false;
    // pull() must not be reentered, while a command can run a nested event loop: only collect here
    dev.pull([&](const GameController::Event& e) {
      using Type = GameController::Event::Type;
      switch(e.type) {
        case Type::ButtonDown:
          padCurrent = i;
          padEvents.push_back({e.button,true});
          break;
        case Type::ButtonUp:
          padEvents.push_back({e.button,false});
          break;
        case Type::Disconnected:
          gone = true;
          padEvents.push_back({PadButton::None,false});
          break;
        case Type::Reset:
          padEvents.push_back({PadButton::None,false});
          break;
        case Type::Connected:
          break;
        }
      });
    if(gone) {
      padDevices.erase(padDevices.begin()+int(i));
      padCurrent = 0;
      continue;
      }
    if(Gamepad::filter(dev.axis(GameController::Stick::Left), 0.5f)!=Vec2() ||
       Gamepad::filter(dev.axis(GameController::Stick::Right),0.5f)!=Vec2())
      padCurrent = i;
    ++i;
    }

  padStick[0] = Vec2();
  padStick[1] = Vec2();
  if(padCurrent<padDevices.size() && hasFocus()) {
    const float dead = std::clamp(Gothic::settingsGetF("GAMEPAD","deadZone"),0.05f,0.8f);
    padStick[0] = Gamepad::filter(padDevices[padCurrent].axis(GameController::Stick::Left), dead);
    padStick[1] = Gamepad::filter(padDevices[padCurrent].axis(GameController::Stick::Right),dead);
    }
  processGamepad();
  }

void MainWindow::processGamepad() {
  const PadButton first[2] = {Gamepad::LeftUp, Gamepad::RightUp};
  for(int i=0; i<2; ++i) {
    const PadButton dir = Gamepad::direction(padStick[i],padDir[i],first[i]);
    if(dir==padDir[i])
      continue;
    if(padDir[i]!=PadButton::None)
      padEvents.push_back({padDir[i],false});
    if(dir!=PadButton::None)
      padEvents.push_back({dir,true});
    padDir[i] = dir;
    }
  if(padStick[0]!=Vec2() || padStick[1]!=Vec2())
    padActive = true;

  while(!padEvents.empty()) {
    const auto e = padEvents.front();
    padEvents.pop_front();
    if(e.button==PadButton::None) {
      std::erase_if(padHeld,[](const PadHeld& h) { return h.holdAt!=0; });
      while(!padHeld.empty())
        padButtonUp(padHeld.back().button);
      padMask = PadButton::None;
      }
    else if(e.down)
      padButtonDown(e.button);
    else
      padButtonUp(e.button);
    }

  const uint64_t now = Application::tickCount();
  for(size_t i=0; i<padHeld.size(); ++i) {
    const auto h = padHeld[i];
    if(h.holdAt==0 || now<h.holdAt)
      continue;
    padHeld.erase(padHeld.begin()+int(i));
    if(gamepadContext()==h.context) {
      padRumble(0.2f,0.4f,60);
      padStart(h.button,h.hold);
      }
    break;
    }
  for(size_t i=0; i<padHeld.size(); ++i) {
    auto h = padHeld[i];
    if(!Gamepad::isRepeatable(h.command) || now<h.repeatAt)
      continue;
    padHeld[i].repeatAt = now+RepeatStep;
    padSendKey(h.key,h.id,true);
    break;
    }
  }

Context MainWindow::gamepadContext() const {
  if(Gothic::inst().checkLoading()!=Gothic::LoadState::Idle)
    return Context::None;
  if(video.isActive())
    return Context::Skip;
  if(rootMenu.isActive())
    return Context::Menu;
  if(chapter.isActive() || document.isActive())
    return Context::Skip;

  const auto inv = inventory.isOpen();
  if(inv==InventoryMenu::State::Equip)
    return padQuickEdit ? Context::QuickAccess : Context::Inventory;
  if(inv==InventoryMenu::State::Chest || inv==InventoryMenu::State::Trade || inv==InventoryMenu::State::Ransack)
    return Context::Loot;
  if(dialogs.isActive())
    return Context::Dialog;
  if(dialogs.canSkipScene())
    return Context::Skip;

  auto pl = Gothic::inst().player();
  if(pl==nullptr)
    return Context::None;
  if(auto i = pl->interactive(); i!=nullptr && i->needToLockpick(*pl) && !i->isCracked())
    return Context::Lock;
  switch(pl->weaponState()) {
    case WeaponState::NoWeapon:
      return Context::World;
    case WeaponState::Fist:
    case WeaponState::W1H:
    case WeaponState::W2H:
      return Context::Melee;
    case WeaponState::Bow:
    case WeaponState::CBow:
      return Context::Ranged;
    case WeaponState::Mage:
      return Context::Magic;
    }
  return Context::World;
  }

void MainWindow::padSendKey(Event::KeyType key, uint32_t id, bool down) {
  const bool prev = padSending;
  padSending = true;
  KeySender::send(*this,key,id,down);
  padSending = prev;
  }

void MainWindow::padButtonDown(PadButton b) {
  const auto ctx  = gamepadContext();
  const auto act  = padBindings.action(ctx,b,padMask,player.hasTargetLock());
  const auto hold = padBindings.hold  (ctx,b,padMask,player.hasTargetLock());
  padMask |= b;
  padActive = true;
  if(hold.command==Command::None) {
    padStart(b,act);
    return;
    }
  PadHeld h;
  h.button  = b;
  h.context = ctx;
  h.tap     = act;
  h.hold    = hold;
  h.holdAt  = Application::tickCount()+Gamepad::holdTime(hold.command);
  padHeld.push_back(h);
  }

void MainWindow::padStart(PadButton b, const Gamepad::Action& act) {
  const auto cmd = act.command;
  if(cmd==Command::None)
    return;

  auto bound = [this](KeyCodec::Action a, Event::KeyType def) {
    const auto k = keycodec.key(a);
    return k==Event::K_NoKey ? def : k;
    };
  const bool items = inventory.isActive();

  PadHeld h;
  h.button   = b;
  h.command  = cmd;
  h.repeatAt = Application::tickCount()+RepeatDelay;
  switch(cmd) {
    case Command::Up:         h.key = items ? bound(KeyCodec::Forward,Event::K_Up)    : Event::K_Up;    break;
    case Command::Down:       h.key = items ? bound(KeyCodec::Back,   Event::K_Down)  : Event::K_Down;  break;
    case Command::Left:       h.key = items ? bound(KeyCodec::RotateL,Event::K_Left)  : Event::K_Left;  break;
    case Command::Right:      h.key = items ? bound(KeyCodec::RotateR,Event::K_Right) : Event::K_Right; break;
    case Command::Accept:     h.key = Event::K_Return; break;
    case Command::Back:       h.key = Event::K_ESCAPE; break;
    case Command::Delete:     h.key = Event::K_Delete; break;
    case Command::DropItem:   h.key = Event::K_Space;  break;
    case Command::TakeStack:  h.key = bound(KeyCodec::Jump,  Event::K_NoKey); break;
    case Command::SwitchSide: h.key = bound(KeyCodec::Weapon,Event::K_NoKey); break;
    case Command::Key:        h.key = act.key; break;
    default:                  break;
    }

  if(h.key!=Event::K_NoKey) {
    // A fresh id for every press: a nested loop can swallow the release of the previous one.
    h.id = 0x10000 + (padKeyId++ & 0xffff);
    padHeld.push_back(h); // before sending, the release may come from a nested loop
    padSendKey(h.key,h.id,true);
    return;
    }
  padHeld.push_back(h);
  padCommand(cmd);
  }

void MainWindow::padButtonUp(PadButton b) {
  padMask &= ~b;
  for(size_t i=0; i<padHeld.size(); ++i) {
    if(padHeld[i].button!=b)
      continue;
    const auto h = padHeld[i];
    padHeld.erase(padHeld.begin()+int(i));
    if(h.holdAt!=0) {
      if(gamepadContext()!=h.context)
        return;
      padStart(b,h.tap);
      padButtonUp(b);
      return;
      }
    if(h.key!=Event::K_NoKey)
      padSendKey(h.key,h.id,false); else
      padCommandEnd(h.command);
    return;
    }
  }

void MainWindow::padCommand(Command cmd) {
  using Attack = PlayerControl::PadAttack;
  constexpr auto Primary = KeyCodec::Mapping::Primary;

  auto world = Gothic::inst().world();
  auto pl    = Gothic::inst().player();
  auto press = [this](KeyCodec::Action a) { player.onKeyPressed(a,Event::K_NoKey,Primary); };

  if(cmd==Command::PrevCategory || cmd==Command::NextCategory) {
    inventory.switchCategory(cmd==Command::PrevCategory ? -1 : 1);
    return;
    }
  if(cmd==Command::PrevEquipSet || cmd==Command::NextEquipSet) {
    inventory.switchEquipSet(cmd==Command::PrevEquipSet ? -1 : 1);
    return;
    }
  if(cmd==Command::TakeAll) {
    inventory.takeAll();
    return;
    }
  if(Command::Assign0<=cmd && cmd<=Command::Assign3) {
    assignQuickItem(int(cmd)-int(Command::Assign0),false);
    return;
    }
  if(Command::Remove0<=cmd && cmd<=Command::Remove3) {
    assignQuickItem(int(cmd)-int(Command::Remove0),true);
    return;
    }
  if(cmd==Command::QuickAccess) {
    padQuickEdit = !padQuickEdit && inventory.isOpen()==InventoryMenu::State::Equip;
    return;
    }
  if(cmd==Command::NextSet) {
    padQuickSet = (padQuickSet+1)%quickSets();
    return;
    }
  if(world==nullptr || pl==nullptr)
    return;

  switch(cmd) {
    case Command::Use:
    case Command::UseArmed:
    case Command::Cancel:
    case Command::OpenJournal:
    case Command::OpenMap:
    case Command::OpenMenu:
    case Command::OpenInventory:
      if(world->script().closeSpriteMap())
        return;
      break;
    default:
      break;
    }

  if(Command::OpenJournal<=cmd && cmd<=Command::QuickLoad && (padMask & PadButton::LeftShoulder)!=PadButton::None &&
     Gothic::settingsGetI("GAMEPAD","chordsTip")!=0) {
    Gothic::settingsSetI("GAMEPAD","chordsTip",0);
    Gothic::flushSettings();
    }

  switch(cmd) {
    case Command::Quick0:
    case Command::Quick1:
    case Command::Quick2:
    case Command::Quick3:      useQuickItem(int(cmd)-int(Command::Quick0)); break;

    case Command::Use:         press(KeyCodec::ActionGeneric); break;
    case Command::UseArmed:    player.onPadUseArmed();         break;
    case Command::Jump:        press(KeyCodec::Jump);          break;
    case Command::Attack:      player.onPadAttack(Attack::Forward,true); break;
    case Command::AttackLeft:  player.onPadAttack(Attack::Left,   true); break;
    case Command::AttackRight: player.onPadAttack(Attack::Right,  true); break;
    case Command::Block:       player.onPadAttack(Attack::Block,  true); break;
    case Command::Aim:         player.onPadAttack(Attack::Aim,    true); break;

    case Command::LockLeft:    press(KeyCodec::Left);  break;
    case Command::LockRight:   press(KeyCodec::Right); break;
    case Command::Cancel:
      if(auto i = pl->interactive()) {
        if(!i->isLadder())
          press(KeyCodec::Back);
        } else {
        // return to the human form
        player.onKeyPressed(KeyCodec::Idle,Event::K_Return,Primary);
        }
      break;
    case Command::Sneak:       press(KeyCodec::Sneak);      break;
    case Command::Weapon:      press(KeyCodec::Weapon);     break;
    case Command::DrawMelee:   press(KeyCodec::WeaponMele); break;
    case Command::DrawRanged:  press(KeyCodec::WeaponBow);  break;
    case Command::DrawMagic:   player.drawSpell(0);  break;
    case Command::PrevSpell:   player.drawSpell(-1); break;
    case Command::NextSpell:   player.drawSpell(1);  break;
    case Command::TargetLock:  player.toggleTargetLock();  break;
    case Command::PrevTarget:  player.switchTarget(false); break;
    case Command::NextTarget:  player.switchTarget(true);  break;
    case Command::ClosestTarget: player.closestTarget();   break;

    case Command::OpenMenu:      openScreen(KeyCodec::Escape);    break;
    case Command::OpenInventory: openScreen(KeyCodec::Inventory); break;
    case Command::OpenJournal:   openScreen(KeyCodec::Log);       break;
    case Command::OpenStatus:    openScreen(KeyCodec::Status);    break;
    case Command::OpenMap:       player.onKeyReleased(KeyCodec::Map,Primary); break;
    case Command::QuickSave: {
      bool canSave = true;
      if(Gothic::inst().isInGameAndAlive() && !Gothic::inst().isPause() &&
         world->script().isMenuEnabled(canSave) && canSave)
        Gothic::inst().quickSave();
      break;
      }
    case Command::QuickLoad:
      if(!Gothic::inst().isPause())
        Gothic::inst().quickLoad();
      break;
    default:
      break;
    }
  }

void MainWindow::padCommandEnd(Command cmd) {
  using Attack = PlayerControl::PadAttack;
  auto release = [this](KeyCodec::Action a) { player.onKeyReleased(a,KeyCodec::Mapping::Primary); };

  switch(cmd) {
    case Command::Use:         release(KeyCodec::ActionGeneric); break;
    case Command::Jump:        release(KeyCodec::Jump);          break;
    case Command::LockLeft:    release(KeyCodec::Left);          break;
    case Command::LockRight:   release(KeyCodec::Right);         break;
    case Command::Cancel:      release(KeyCodec::Back);          break;
    case Command::Attack:      player.onPadAttack(Attack::Forward,false); break;
    case Command::AttackLeft:  player.onPadAttack(Attack::Left,   false); break;
    case Command::AttackRight: player.onPadAttack(Attack::Right,  false); break;
    case Command::Block:       player.onPadAttack(Attack::Block,  false); break;
    case Command::Aim:         player.onPadAttack(Attack::Aim,    false); break;
    default:                   break;
    }
  }

int MainWindow::quickSets() const {
  return std::clamp(Gothic::settingsGetI("GAMEPAD","quickSets"),1,5);
  }

std::string MainWindow::quickItemKey(int slot) const {
  return quickItemKey(padQuickSet,slot);
  }

std::string MainWindow::quickItemKey(int set, int slot) {
  static const char* names[4] = {"Up","Right","Down","Left"};
  return "quick" + std::to_string(set+1) + names[slot];
  }

size_t MainWindow::quickItem(int slot) const {
  return quickItem(padQuickSet,slot);
  }

size_t MainWindow::quickItem(int set, int slot) {
  auto       world = Gothic::inst().world();
  const auto name  = Gothic::settingsGetS("GAMEPAD",quickItemKey(set,slot));
  if(world==nullptr || name.empty())
    return size_t(-1);
  auto* sym = world->script().getVm().find_symbol_by_name(name);
  return sym!=nullptr ? sym->index() : size_t(-1);
  }

void MainWindow::assignQuickItem(int slot, bool remove) {
  auto world = Gothic::inst().world();
  if(world==nullptr)
    return;
  std::string name;
  if(!remove) {
    const auto cls = inventory.selectedItem();
    auto*      sym = cls!=size_t(-1) ? world->script().getVm().find_symbol_by_index(uint32_t(cls)) : nullptr;
    if(sym==nullptr)
      return;
    name = sym->name();
    }
  Gothic::settingsSetS("GAMEPAD",quickItemKey(slot),name);
  Gothic::flushSettings();
  }

void MainWindow::useQuickItem(int slot) {
  auto world = Gothic::inst().world();
  auto pl    = Gothic::inst().player();
  if(world==nullptr || pl==nullptr || pl->isDown() || pl->interactive()!=nullptr || world->isCutsceneLock() ||
     !world->script().canOpenInventory())
    return;
  const auto cls  = quickItem(slot);
  auto*      item = cls!=size_t(-1) ? pl->getItem(cls) : nullptr;
  if(item==nullptr)
    return;
  if(!item->isSpellOrRune()) {
    pl->useItem(cls);
    return;
    }
  // ready the spell, put it to a free slot first if needed
  for(int i=0; i<2; ++i) {
    for(uint8_t s=0; s<8; ++s) {
      auto* spell = pl->inventory().currentSpell(s);
      if(spell!=nullptr && spell->clsId()==cls) {
        player.drawSpellSlot(s);
        return;
        }
      }
    if(i==0)
      pl->useItem(cls);
    }
  }

void MainWindow::drawPadHints(Painter& p) {
  if(!padActive)
    return;
  if(document.isActive()) {
    inventory.drawPadClose(p);
    return;
    }
  auto world = Gothic::inst().world();
  if(gamepadContext()!=Context::World || world==nullptr || Gothic::inst().isDesktop() ||
     !world->script().isStatusVisible() || world->script().isSpriteMapOpen())
    return;
  // a quick press belongs to a player who knows the chord
  if(padChordTime>=200) {
    std::vector<InventoryMenu::PadChord> chords;
    for(auto b:{PadButton::RightShoulder,PadButton::RightTrigger,PadButton::North,PadButton::West,PadButton::East,PadButton::South,
                PadButton::Menu,PadButton::View})
      if(const auto tap = padBindings.action(Context::World,b,PadButton::LeftShoulder,false).command; tap!=Command::None)
        chords.push_back({b,tap,false}); else
        chords.push_back({b,padBindings.hold(Context::World,b,PadButton::LeftShoulder,false).command,true});
    inventory.drawPadChords(p,chords);
    }
  else if(padChordTime==0 && Gothic::settingsGetI("GAMEPAD","chordsTip")!=0) {
    inventory.drawPadChordsTip(p);
    }
  }

void MainWindow::drawQuickPanel(Painter& p) {
  quickSlots.clear();
  quickCount.clear();

  auto world = Gothic::inst().world();
  auto pl    = Gothic::inst().player();
  if(inventory.isOpen()!=InventoryMenu::State::Equip)
    padQuickEdit = false;
  const bool sony   = padCurrent<padDevices.size() &&
                      padDevices[padCurrent].device().name.find("Dual")!=std::string::npos;
  const bool modern = InventoryMenu::isModern();
  inventory.setPad(padActive,sony,padQuickEdit);
  if(modern && inventory.isActive()) {
    std::vector<size_t> all;
    for(int set=0; set<quickSets(); ++set)
      for(int i=0; i<4; ++i)
        if(const auto cls = quickItem(set,i); cls!=size_t(-1))
          all.push_back(cls);
    inventory.setQuickItems(std::move(all));
    }
  drawPadHints(p);
  const int  mode = Gothic::settingsGetI("GAMEPAD","quickPanel");
  const bool hud  = mode==2 || (mode==1 && padActive);
  if(world==nullptr || pl==nullptr)
    return;
  if(!padQuickEdit && (!hud || inventory.isActive() || dialogs.isActive() || document.isActive() || pl->isDead() ||
                       Gothic::inst().isDesktop() || !world->script().isStatusVisible() || world->script().isSpriteMapOpen()))
    return;

  auto* back  = Resources::loadTexture("INV_SLOT.TGA");
  auto* front = Resources::loadTexture("INV_SLOT_HIGHLIGHTED.TGA");
  if(back==nullptr || front==nullptr)
    return;

  float scale = statusBarScale()*std::clamp(Gothic::settingsGetF("GAMEPAD","quickPanelScale"),0.5f,2.f);
  if(padQuickEdit && modern)
    scale = float(inventory.quickEditCell())/48.f;
  const int   cell  = int((padQuickEdit ? 48.f : 38.f)*scale);
  const int   step  = cell + int(3.f*scale);
  // above the health bar, or next to the hero's inventory
  int cx = std::max(10,margins().left)   + step + cell/2;
  int cy = h() - std::max(10,margins().bottom) - int(34.f*statusBarScale()) - step - cell/2;
  if(padQuickEdit && modern) {
    cx = inventory.quickEditCenter().x;
    cy = inventory.quickEditCenter().y;
    }
  else if(padQuickEdit) {
    cx = w()/2;
    cy = int(float(h())*0.42f);
    p.setBrush(Color(0,0,0,0.5f));
    p.drawRect(0,0,w(),h());
    }

  const Point dir[4] = {{0,-1},{1,0},{0,1},{-1,0}};
  for(int i=0; i<4; ++i) {
    const Rect r(cx+dir[i].x*step-cell/2, cy+dir[i].y*step-cell/2, cell, cell);
    p.setBrush(Color(0,0,0,padQuickEdit && modern ? 0.85f : 0.4f));
    p.drawRect(r);
    p.setBrush(*back);
    p.drawRect(r.x,r.y,r.w,r.h, 0,0,back->w(),back->h());

    const auto cls  = quickItem(i);
    auto*      item = cls!=size_t(-1) ? pl->getItem(cls) : nullptr;
    if(padQuickEdit && item!=nullptr && inventory.selectedItem()==cls) {
      p.setBrush(*front);
      p.drawRect(r.x,r.y,r.w,r.h, 0,0,front->w(),front->h());
      }
    if(item!=nullptr)
      inventory.addHudItem(*item,r);
    quickSlots.push_back(r);
    quickCount.push_back(cls!=size_t(-1) ? int(pl->itemCount(cls)) : -1);
    }

  // a cross of arrows with the number of the set
  const float a = 5.f*scale, d = float(cell)*0.5f-2.f*scale;
  p.setBrush(Color(0.75f,0.72f,0.63f,0.8f));
  for(auto& v:dir) {
    const float x = float(cx)+float(v.x)*d, y = float(cy)+float(v.y)*d;
    const float bx = x-float(v.x)*a, by = y-float(v.y)*a;
    p.drawTriangle(x,y,0,0, bx-float(v.y)*a,by+float(v.x)*a,0,0, bx+float(v.y)*a,by-float(v.x)*a,0,0);
    }
  if(quickSets()>1) {
    auto fnt = Resources::font(scale*0.8f);
    const string_frm num(padQuickSet+1);
    const auto sz = fnt.textSize(num);
    fnt.drawText(p,cx-sz.w/2,cy+sz.h/2,num);
    }

  if(!padQuickEdit || modern)
    return;

  // hints, the fonts of the Russian version use Windows-1251
  const std::string cross = "\xCA\xF0\xE5\xF1\xF2\xEE\xE2\xE8\xED\xE0";                                     // Крестовина
  const std::string l1    = sony ? "L1" : "LB", l3 = sony ? "L3" : "LS";
  const std::string back2 = sony ? "\xCA\xF0\xF3\xE3" : "B";                                                  // Круг
  const std::string hints[4] = {
    cross + ": \xED\xE0\xE7\xED\xE0\xF7\xE8\xF2\xFC",                                                         // назначить
    l1 + " + \xEA\xF0\xE5\xF1\xF2\xEE\xE2\xE8\xED\xE0: \xF3\xE1\xF0\xE0\xF2\xFC",                               // крестовина: убрать
    l3 + ": \xE4\xF0\xF3\xE3\xEE\xE9 \xED\xE0\xE1\xEE\xF0",                                                   // другой набор
    back2 + ": \xE7\xE0\xEA\xF0\xFB\xF2\xFC",                                                                 // закрыть
    };
  auto fnt = Resources::font(statusBarScale());
  int  y   = cy + step + cell/2 + int(24.f*statusBarScale());
  for(size_t i=0; i<4; ++i) {
    if(i==2 && quickSets()<2)
      continue;
    const auto sz = fnt.textSize(hints[i]);
    fnt.drawText(p,cx-sz.w/2,y,hints[i]);
    y += int(float(fnt.pixelSize())*1.3f);
    }
  }

void MainWindow::drawQuickCounters(PaintEvent& e) {
  if(quickSlots.empty())
    return;
  Painter p(e);
  const float scale = float(quickSlots[0].w)/(padQuickEdit && InventoryMenu::isModern() ? 80.f : 48.f);
  auto        fnt   = Resources::font(scale);
  for(size_t i=0; i<quickSlots.size(); ++i) {
    if(quickCount[i]<0 || quickCount[i]==1)
      continue;
    const auto&      r = quickSlots[i];
    const string_frm num(quickCount[i]);
    const auto       sz = fnt.textSize(num);
    fnt.drawText(p,r.x+r.w-sz.w-int(4.f*scale),r.y+r.h-int(3.f*scale),num);
    }
  }

void MainWindow::loadGamepadBindings() {
  if(!FileUtil::exists(u"Gamepad.ini")) {
    padBindings.load([](auto,auto) { return std::string_view(); },[](auto) {});
    return;
    }
  IniFile user(u"Gamepad.ini");
  padBindings.load([&](std::string_view sec, std::string_view name) { return user.getS(sec,name); },
                   [](std::string_view line) { Log::e("Gamepad.ini, ignored: ",line); });
  }

void MainWindow::padRumble(float low, float high, uint32_t durationMs) {
  const float k = std::clamp(Gothic::settingsGetF("GAMEPAD","rumble"),0.f,1.f);
  if(padActive && k>0.f && padCurrent<padDevices.size())
    padDevices[padCurrent].rumble(low*k,high*k,durationMs);
  }

void MainWindow::onFightFeedback(bool block) {
  if(block)
    padRumble(0.2f,0.6f,90); else
    padRumble(0.35f,0.35f,110);
  }

void MainWindow::tickPadFeedback() {
  auto       pl  = Gothic::inst().player();
  const auto hp  = pl!=nullptr ? pl->attribute(ATR_HITPOINTS)    : -1;
  const auto max = pl!=nullptr ? pl->attribute(ATR_HITPOINTSMAX) : 0;
  if(hp>=0 && padHealth>hp && max>0) {
    const float part = std::clamp(float(padHealth-hp)/float(max),0.f,1.f);
    padRumble(std::min(0.4f+part*2.f,1.f), std::min(0.2f+part,1.f), 160+uint32_t(part*400.f));
    }
  padHealth = hp;

  const bool low = hp>=0 && max>0 && hp*5<=max && Gothic::settingsGetI("GAMEPAD","light")!=0;
  if(low==padLight)
    return;
  padLight = low;
  for(auto& i:padDevices)
    if(low)
      i.setLight(1.f,0.f,0.f); else
      i.resetLight();
  }

void MainWindow::tickGamepad(uint64_t dt) {
  tickPadFeedback();
  padChordTime = (padMask & PadButton::LeftShoulder)!=PadButton::None ? padChordTime+uint32_t(dt) : 0;

  auto camera = Gothic::inst().camera();
  auto pl     = Gothic::inst().player();

  // walking by a half-tilted stick must not outlive the stick
  auto setWalk = [&](bool walk) {
    if(padWalk==walk || pl==nullptr || pl->isSwim() || pl->isDive() || pl->isInWater())
      return;
    const auto mode = pl->walkMode();
    if(walk && (mode & WalkBit::WM_Sneak)!=WalkBit::WM_Run)
      return;
    pl->setWalkMode(walk ? (mode | WalkBit::WM_Walk) : (mode & ~WalkBit::WM_Walk));
    padWalk = walk;
    };

  if(!padActive || pl==nullptr || camera==nullptr || camera->isCutscene() || camera->isFree() || pl->isDown() ||
     dialogs.isActive() || document.isActive() || inventory.isActive()) {
    player.setPadMove(0,0,std::nullopt);
    if(!padActive || pl==nullptr)
      padCamera = false;
    setWalk(false);
    return;
    }

  const Vec2  move   = padStick[0], look = padStick[1];
  const float dtF    = float(dt)/1000.f;
  const float amount = std::sqrt(move.x*move.x + move.y*move.y);

  // look around
  const float speed = 200.f*std::clamp(Gothic::settingsGetF("GAMEPAD","sensitivity"),0.1f,5.f)*dtF;
  const float inv   = Gothic::settingsGetI("GAME","camLookaroundInverse")!=0 ? -1.f : 1.f;
  const float tilt  = std::sqrt(look.x*look.x + look.y*look.y); // the curve keeps the direction
  const float yaw   = player.hasTargetLock() ? 0.f : look.x*tilt*speed;
  const float pitch = -look.y*tilt*speed*0.6f*inv;
  if(look!=Vec2())
    camera->onRotateMouse(PointF(pitch,-yaw));

  // The camera orbits the hero, and the stick sets the direction relative to it.
  const bool orbit = Gothic::settingsGetI("GAMEPAD","modernMovement")!=0 && !camera->isFirstPerson() &&
                     pl->interactive()==nullptr;
  const auto ws    = pl->weaponState();
  const bool melee = (ws==WeaponState::Fist || ws==WeaponState::W1H || ws==WeaponState::W2H);
  const bool run   = orbit && (ws==WeaponState::NoWeapon || (melee && !player.hasTargetLock()));
  const float view = camera->spin().y;
  player.setPadFree(run);
  if(orbit && pl->isDive()) {
    padCamera = true;
    float vertical = 0;
    for(auto& i:padHeld) {
      if(i.command==Command::Jump)
        vertical -= 1;
      if(i.command==Command::Use && player.focus().item==nullptr)
        vertical += 1;
      }
    player.setPadSwim(Gamepad::swimDirection(move,view,camera->spin().x,vertical));
    return;
    }
  if(run) {
    padCamera = true;
    padPace.update(amount,uint32_t(dt));
    if(!padPace.move) {
      player.setPadMove(0,0,std::nullopt);
      setWalk(false);
      } else {
      const float dir = std::atan2(move.x,move.y)*180.f/float(M_PI);
      player.setPadMove(1,0,view-dir);
      setWalk(padPace.walk);
      }
    return;
    }
  padPace = Gamepad::Pace();
  setWalk(false);

  // A drawn weapon: turn the hero to where the player looks, then let the camera follow again.
  if(padCamera) {
    if(orbit && !player.hasTargetLock() && player.focus().npc==nullptr && pl->isRotationAllowed() &&
       std::abs(Gamepad::angleDiff(view,pl->rotation()))>3.f) {
      player.setPadMove(0,0,view);
      return;
      }
    padCamera = false;
    }

  auto axis = [](float v) { return std::abs(v)>0.35f ? (v>0 ? 1.f : -1.f) : 0.f; };
  const bool side = std::abs(move.x)>std::abs(move.y);
  player.setPadMove(side ? 0 : axis(move.y), side ? axis(move.x) : 0, std::nullopt);
  if(look!=Vec2())
    player.onRotateMouse(-yaw,-pitch);
  }
