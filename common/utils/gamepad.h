#pragma once

#include <optional>
#include <Tempest/GameController>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

/// Button layout and stick filtering, free of any game state.
namespace Gamepad {

using Button = Tempest::GameController::Button;

// Stick directions act as extra buttons next to the native ones.
constexpr uint32_t FirstStickBit = 20;
constexpr Button LeftUp     = Button(1u << 20);
constexpr Button LeftDown   = Button(1u << 21);
constexpr Button LeftLeft   = Button(1u << 22);
constexpr Button LeftRight  = Button(1u << 23);
constexpr Button RightUp    = Button(1u << 24);
constexpr Button RightDown  = Button(1u << 25);
constexpr Button RightLeft  = Button(1u << 26);
constexpr Button RightRight = Button(1u << 27);

enum class Context : uint8_t {
  None,      // loading, no input
  Skip,      // video, chapter screen, document: any button closes
  Menu,
  Dialog,
  Inventory, // items of the hero
  QuickAccess, // inventory, assigning quick items
  Loot,      // chest, body, trade
  Lock,
  World,
  Melee,
  Ranged,
  Magic,
  };

enum class Command : uint8_t {
  None,
  // keys for the ui, repeat while held
  Up, Down, Left, Right,
  // keys for the ui
  Accept, Back, Delete, DropItem, TakeStack, SwitchSide,
  PrevCategory, NextCategory, TakeAll, PrevEquipSet, NextEquipSet,
  // quick items: up, right, down, left
  QuickAccess, NextSet,
  Assign0, Assign1, Assign2, Assign3,
  Remove0, Remove1, Remove2, Remove3,
  Quick0,  Quick1,  Quick2,  Quick3,
  // held in the world
  Use, UseArmed, Jump, Attack, AttackLeft, AttackRight, Block, Aim,
  // one shot
  LockLeft, LockRight,
  Cancel, Sneak, Weapon, DrawMelee, DrawRanged, DrawMagic, PrevSpell, NextSpell,
  TargetLock, PrevTarget, NextTarget, ClosestTarget,
  OpenMenu, OpenInventory, OpenJournal, OpenStatus, OpenMap, QuickSave, QuickLoad,
  // a key of the keyboard, assigned by the player
  Key,
  };

inline bool has(Button mask, Button b) { return (mask & b)!=Button::None; }

/// Chooses between walk and run. The way of the stick through its middle is not a choice.
struct Pace {
  bool     move = false;
  bool     walk = false;
  uint32_t slow = 0; // milliseconds in the slow half

  void update(float tilt, uint32_t dt) {
    if(tilt<=0.f) {
      *this = Pace();
      return;
      }
    if(tilt>0.65f) {
      move = true;
      walk = false;
      slow = 0;
      return;
      }
    if(tilt>=0.55f && move)
      return;
    slow += dt;
    if(slow>=(move ? 120u : 70u))
      move = walk = true;
    }
  };

/// First or last step, e.g. T_RUNL_2_RUN. Not a change of the weapon.
inline bool isStep(std::string_view ani) {
  const auto mid = ani.find("_2_");
  if(!ani.starts_with("T_") || mid==std::string_view::npos)
    return false;
  auto stem = [](std::string_view v) -> std::string_view {
    if(v.ends_with("L"))
      v.remove_suffix(1);
    if(v.ends_with("RUN"))
      return v.substr(0,v.size()-2);
    if(v.ends_with("WALK"))
      return v.substr(0,v.size()-3);
    return {};
    };
  const auto from = stem(ani.substr(2,mid-2)), to = stem(ani.substr(mid+3));
  return !from.empty() && !to.empty() && from.substr(0,from.size()-1)==to.substr(0,to.size()-1);
  }

/// Direction under water, in degrees.
struct Swim {
  bool  move  = false;
  bool  turn  = false; // yaw is valid: the hero doesn't go straight up or down
  float yaw   = 0;
  float pitch = 0;     // up is positive
  };

/// @param viewPitch elevation of the camera, positive if it looks down
/// @param vertical  1 to rise, -1 to go down
inline Swim swimDirection(Tempest::Vec2 stick, float viewYaw, float viewPitch, float vertical) {
  constexpr float toDeg = 180.f/float(M_PI);
  const float ahead = stick.y*std::cos(viewPitch/toDeg);
  const float up    = vertical - stick.y*std::sin(viewPitch/toDeg);
  const float flat  = std::sqrt(ahead*ahead + stick.x*stick.x);
  Swim ret;
  ret.move = flat>0.01f || std::abs(up)>0.01f;
  ret.turn = flat>0.1f;
  if(ret.turn)
    ret.yaw = viewYaw - std::atan2(stick.x,ahead)*toDeg;
  if(ret.move)
    ret.pitch = std::atan2(up,flat)*toDeg;
  return ret;
  }

/// How well an enemy fits an attack, the lowest is the best. Negative if it doesn't.
/// @param angle between the enemy and the stick, or the hero if the stick is released
inline float attackScore(float distance, float angle, bool stick) {
  constexpr float range = 500;
  angle = std::abs(angle);
  if(distance>range || (stick && angle>70.f))
    return -1;
  return distance/range + angle/180.f*(stick ? 2.f : 0.5f);
  }

/// How far an enemy can be locked, and where the lock ends.
constexpr float LockRange = 1500.f, LockHoldRange = 2000.f;

/// An enemy so close keeps the weapon in the hands of the hero.
inline bool isThreatNear(float distance, float height) { return distance<1500.f && std::abs(height)<500.f; }

inline bool isRepeatable(Command c) { return Command::Up<=c && c<=Command::Right; }

/// @param held   Buttons that were already down.
/// @param locked The hero keeps a locked target.
inline Command command(Context ctx, Button b, Button held, bool locked) {
  const bool l1 = has(held,Button::LeftShoulder);

  if(ctx==Context::None)
    return Command::None;

  if(ctx==Context::Skip) {
    switch(b) {
      case Button::South: case Button::East: case Button::Menu: case Button::View:
        return Command::Back;
      default:
        return Command::None;
      }
    }

  if(ctx==Context::Lock) {
    switch(b) {
      case Button::DpadLeft:  case LeftLeft:  return Command::LockLeft;
      case Button::DpadRight: case LeftRight: return Command::LockRight;
      case Button::East:                      return Command::Cancel;
      case Button::Menu:                      return Command::OpenMenu;
      default:                                return Command::None;
      }
    }

  if(ctx==Context::QuickAccess) {
    switch(b) {
      case Button::DpadUp:    return l1 ? Command::Remove0 : Command::Assign0;
      case Button::DpadRight: return l1 ? Command::Remove1 : Command::Assign1;
      case Button::DpadDown:  return l1 ? Command::Remove2 : Command::Assign2;
      case Button::DpadLeft:  return l1 ? Command::Remove3 : Command::Assign3;
      case LeftUp:            return Command::Up;
      case LeftDown:          return Command::Down;
      case LeftLeft:          return Command::Left;
      case LeftRight:         return Command::Right;
      case Button::LeftThumb: return Command::NextSet;
      case Button::RightShoulder:
        return Command::NextCategory;
      case Button::East: case Button::South: case Button::Menu: case Button::View:
        return Command::QuickAccess;
      default:
        return Command::None;
      }
    }

  if(ctx==Context::Menu || ctx==Context::Dialog || ctx==Context::Inventory || ctx==Context::Loot) {
    switch(b) {
      case Button::DpadUp:    case LeftUp:    return Command::Up;
      case Button::DpadDown:  case LeftDown:  return Command::Down;
      case Button::DpadLeft:  case LeftLeft:  return Command::Left;
      case Button::DpadRight: case LeftRight: return Command::Right;
      case Button::South:                     return Command::Accept;
      case Button::East:                      return Command::Back;
      default:                                break;
      }
    if(ctx==Context::Dialog)
      return Command::None;
    if(b==Button::Menu || b==Button::View)
      return Command::Back;
    if(ctx==Context::Menu)
      return b==Button::West ? Command::Delete : Command::None;
    if(b==Button::LeftShoulder)
      return Command::PrevCategory;
    if(b==Button::RightShoulder)
      return Command::NextCategory;
    if(ctx==Context::Inventory) {
      if(b==Button::LeftThumb)
        return Command::QuickAccess;
      if(b==Button::LeftTrigger)
        return Command::PrevEquipSet;
      if(b==Button::RightTrigger)
        return Command::NextEquipSet;
      return b==Button::North ? Command::DropItem : Command::None;
      }
    if(b==Button::North)
      return Command::TakeAll;
    if(b==Button::West)
      return Command::TakeStack;
    if(b==Button::LeftTrigger || b==Button::RightTrigger)
      return Command::SwitchSide;
    return Command::None;
    }

  // L1 is a modifier only while no weapon is drawn
  if(ctx==Context::World && l1) {
    switch(b) {
      case Button::Menu:          return Command::QuickSave;
      case Button::View:          return Command::None; // see holdCommand
      case Button::RightShoulder: return Command::OpenJournal;
      case Button::RightTrigger:  return Command::OpenStatus;
      case Button::North:         return Command::OpenMap;
      default:                    break;
      }
    }

  switch(b) {
    case Button::DpadUp:    return Command::Quick0;
    case Button::DpadRight: return Command::Quick1;
    case Button::DpadDown:  return Command::Quick2;
    case Button::DpadLeft:  return Command::Quick3;
    case Button::Menu:      return Command::OpenMenu;
    case Button::View:      return Command::OpenInventory;
    case Button::West:      return Command::Jump;
    case Button::North:     return Command::Weapon;
    case Button::East:      return Command::Cancel;
    case Button::LeftThumb: return Command::NextSet;
    case Button::Touchpad:  return Command::OpenJournal;
    default:                break;
    }

  if(ctx==Context::World) {
    switch(b) {
      case Button::South:         return Command::Use;
      case Button::RightThumb:    return Command::Sneak;
      case Button::RightShoulder: return Command::DrawMagic;
      case Button::RightTrigger:  return Command::DrawMelee;
      case Button::LeftTrigger:   return Command::DrawRanged;
      default:                    return Command::None;
      }
    }

  if(b==Button::South)
    return Command::UseArmed;
  if(b==Button::RightThumb)
    return Command::TargetLock;
  if(b==Button::RightTrigger)
    return Command::Attack;
  if(locked && b==RightLeft)
    return Command::PrevTarget;
  if(locked && b==RightRight)
    return Command::NextTarget;
  if(locked && b==RightDown)
    return Command::ClosestTarget;

  if(ctx==Context::Melee) {
    switch(b) {
      case Button::LeftShoulder:  return Command::AttackLeft;
      case Button::RightShoulder: return Command::AttackRight;
      case Button::LeftTrigger:   return Command::Block;
      default:                    return Command::None;
      }
    }

  const bool spell = ctx==Context::Magic && !locked;
  switch(b) {
    case Button::LeftTrigger:   return Command::Aim;
    case Button::LeftShoulder:  return spell ? Command::PrevSpell : Command::PrevTarget;
    case Button::RightShoulder: return spell ? Command::NextSpell : Command::NextTarget;
    default:                    return Command::None;
    }
  }

/// What a button does when it is held. Its usual command then waits for a quick release.
inline Command holdCommand(Context ctx, Button b, Button held) {
  if(ctx!=Context::World && ctx!=Context::Melee && ctx!=Context::Ranged && ctx!=Context::Magic)
    return Command::None;
  const bool l1 = ctx==Context::World && has(held,Button::LeftShoulder);
  switch(b) {
    case Button::Touchpad: return Command::OpenMap;
    case Button::Menu:     return l1 ? Command::None : Command::QuickSave;
    case Button::View:     return l1 ? Command::QuickLoad : Command::None; // a slip must not cost the progress
    default:               return Command::None;
    }
  }

/// Milliseconds.
inline uint32_t holdTime(Command c) { return c==Command::QuickLoad ? 1000 : 500; }

/// Radial dead zone; the rest of the travel is stretched back to [0..1].
inline Tempest::Vec2 filter(Tempest::Vec2 v, float deadZone) {
  const float len = std::sqrt(v.x*v.x + v.y*v.y);
  if(!(len>deadZone))
    return {};
  const float out = std::min((len-deadZone)/(0.95f-deadZone), 1.f);
  return {v.x*out/len, v.y*out/len};
  }

/// Turns a stick into one of four buttons, with a gap between press and release.
/// @param first Button of the "up" direction.
inline Button direction(Tempest::Vec2 v, Button prev, Button first) {
  const uint32_t base = uint32_t(first);
  const float    ax   = std::abs(v.x), ay = std::abs(v.y);
  const float    held = has(prev,Button(base | base<<1)) ? ay : ax;
  const float    lim  = prev==Button::None ? 0.6f : 0.4f;
  if(std::max(ax,ay)<lim)
    return Button::None;
  // keep the axis until the other one clearly wins
  if(prev!=Button::None && held>=lim && std::max(ax,ay)<held*1.3f) {
    const bool vert = held==ay;
    return Button(vert ? (v.y>0 ? base : base<<1) : (v.x<0 ? base<<2 : base<<3));
    }
  if(ay>=ax)
    return Button(v.y>0 ? base : base<<1);
  return Button(v.x<0 ? base<<2 : base<<3);
  }

/// Direction of an attack, held while it runs. The time is of the world: it goes back when a save is loaded.
struct Aim {
  static constexpr uint64_t Hold = 250;

  void set(float d, uint64_t now) { dir = d; since = now; }
  void reset() { dir = std::nullopt; }
  /// @param attack the attack is still running
  void update(bool attack, uint64_t now) {
    if(now<since || (!attack && now>=since+Hold))
      dir = std::nullopt;
    }

  std::optional<float> dir;
  uint64_t             since = 0;
  };

/// Difference of two angles in degrees, [-180..180].
inline float angleDiff(float to, float from) {
  return std::remainder(to-from, 360.f);
  }

}
