#include "mainwindow.h"

#include <Tempest/Application>
#include <Tempest/Log>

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


void MainWindow::setupGamepad() {
  if(Gothic::settingsGetI("GAMEPAD","enabled")==0)
    return;
  // Runs between events, never inside render(): a key may open a modal dialog.
  padTimer.timeout.bind(this,&MainWindow::pollGamepad);
  padTimer.start(8);
  }

void MainWindow::pollGamepad() {
  for(auto& c:Application::controllers()) {
    if(std::find(padDevices.begin(),padDevices.end(),c)==padDevices.end()) {
      Log::i("Gamepad: ",c.device().name);
      padDevices.push_back(c);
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
    return Context::Inventory;
  if(inv==InventoryMenu::State::Chest || inv==InventoryMenu::State::Trade || inv==InventoryMenu::State::Ransack)
    return Context::Loot;
  if(dialogs.isActive())
    return Context::Dialog;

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
  const auto cmd = Gamepad::command(gamepadContext(),b,padMask,player.hasTargetLock());
  padMask |= b;
  padActive = true;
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
  if(Command::Assign0<=cmd && cmd<=Command::Assign3) {
    assignQuickItem(int(cmd)-int(Command::Assign0));
    return;
    }
  if(world==nullptr || pl==nullptr)
    return;

  switch(cmd) {
    case Command::Use:
    case Command::Cancel:
    case Command::OpenMap:
    case Command::OpenMenu:
    case Command::OpenInventory:
      if(world->script().closeSpriteMap())
        return;
      break;
    default:
      break;
    }

  switch(cmd) {
    case Command::Quick0:
    case Command::Quick1:
    case Command::Quick2:
    case Command::Quick3:      useQuickItem(int(cmd)-int(Command::Quick0)); break;

    case Command::Use:         press(KeyCodec::ActionGeneric); break;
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

void MainWindow::assignQuickItem(int slot) {
  auto       world = Gothic::inst().world();
  auto       pl    = Gothic::inst().player();
  const auto cls   = inventory.selectedItem();
  if(world==nullptr || pl==nullptr || cls==size_t(-1))
    return;
  auto* sym  = world->script().getVm().find_symbol_by_index(uint32_t(cls));
  auto* item = pl->getItem(cls);
  if(sym==nullptr || item==nullptr)
    return;

  const string_frm key("quickItem",slot);
  const bool       clear = Gothic::settingsGetS("GAMEPAD",key)==sym->name();
  Gothic::settingsSetS("GAMEPAD",key,clear ? "" : sym->name());
  Gothic::flushSettings();

  static const char* names[4] = {"Up","Right","Down","Left"};
  if(clear)
    Gothic::inst().onPrint(string_frm("D-pad ",names[slot],": -")); else
    Gothic::inst().onPrint(string_frm("D-pad ",names[slot],": ",item->displayName()));
  }

void MainWindow::useQuickItem(int slot) {
  auto world = Gothic::inst().world();
  auto pl    = Gothic::inst().player();
  if(world==nullptr || pl==nullptr || pl->isDown() || pl->interactive()!=nullptr || world->isCutsceneLock())
    return;
  const auto name = Gothic::settingsGetS("GAMEPAD",string_frm("quickItem",slot));
  if(name.empty())
    return;
  auto* sym = world->script().getVm().find_symbol_by_name(name);
  if(sym==nullptr || pl->itemCount(sym->index())==0)
    return;
  pl->useItem(sym->index());
  }

void MainWindow::tickGamepad(uint64_t dt) {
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
  const float speed = 180.f*std::clamp(Gothic::settingsGetF("GAMEPAD","sensitivity"),0.1f,5.f)*dtF;
  const float inv   = Gothic::settingsGetI("GAME","camLookaroundInverse")!=0 ? -1.f : 1.f;
  const float yaw   = player.hasTargetLock() ? 0.f : look.x*std::abs(look.x)*speed;
  const float pitch = -look.y*std::abs(look.y)*speed*0.6f*inv;
  if(look!=Vec2())
    camera->onRotateMouse(PointF(pitch,-yaw));

  // The camera orbits the hero, and the stick sets the direction relative to it.
  const bool orbit = Gothic::settingsGetI("GAMEPAD","modernMovement")!=0 && !camera->isFirstPerson() &&
                     !pl->isDive() && pl->interactive()==nullptr;
  const float view = camera->spin().y;
  if(orbit && pl->weaponState()==WeaponState::NoWeapon) {
    padCamera = true;
    if(amount<=0.f) {
      player.setPadMove(0,0,std::nullopt);
      setWalk(false);
      } else {
      const float dir = std::atan2(move.x,move.y)*180.f/float(M_PI);
      player.setPadMove(1,0,view-dir);
      if(amount<0.55f)
        setWalk(true);
      else if(amount>0.65f)
        setWalk(false);
      }
    return;
    }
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
