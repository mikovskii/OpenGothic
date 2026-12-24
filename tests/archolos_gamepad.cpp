// Button layout, stick filtering and directions of the gamepad.
#include "../common/utils/gamepad.h"

#include <cassert>
#include <cstdio>

using namespace Gamepad;

int main() {
  const auto none = Button::None;
  const auto l1   = Button::LeftShoulder;

  // L1 is a modifier only without a weapon
  assert(command(Context::World,Button::RightShoulder,none,false)==Command::DrawMagic);
  assert(command(Context::World,Button::RightShoulder,l1,  false)==Command::OpenJournal);
  assert(command(Context::World,Button::RightTrigger, l1,  false)==Command::OpenStatus);
  assert(command(Context::World,Button::Menu,         l1,  false)==Command::QuickSave);
  assert(command(Context::Melee,Button::Menu,         l1,  false)==Command::OpenMenu);
  assert(command(Context::Melee,Button::RightShoulder,l1,  false)==Command::AttackRight);
  assert(command(Context::World,l1,none,false)==Command::None);

  // shoulders choose a spell until a target is locked
  assert(command(Context::Magic, l1,none,false)==Command::PrevSpell);
  assert(command(Context::Magic, l1,none,true )==Command::PrevTarget);
  assert(command(Context::Ranged,l1,none,false)==Command::PrevTarget);
  assert(command(Context::Melee,RightRight,none,false)==Command::None);
  assert(command(Context::Melee,RightRight,none,true )==Command::NextTarget);

  // screens
  assert(command(Context::Inventory,Button::DpadUp,none,false)==Command::Up);
  assert(command(Context::Inventory,Button::DpadUp,Button::LeftTrigger,false)==Command::Assign0);
  assert(command(Context::Loot,Button::DpadUp,Button::LeftTrigger,false)==Command::Up);
  assert(command(Context::Inventory,Button::West,none,false)==Command::None); // no accidental drop of a stack
  assert(command(Context::Loot,Button::West,none,false)==Command::TakeStack);
  assert(command(Context::Lock,LeftLeft,none,false)==Command::LockLeft);
  for(uint32_t i=0; i<28; ++i)
    assert(command(Context::None,Button(1u<<i),none,false)==Command::None);
  assert(isRepeatable(Command::Up) && isRepeatable(Command::Right) && !isRepeatable(Command::Accept));

  // dead zone
  assert(filter({0.1f,0.1f},0.2f)==Tempest::Vec2());
  assert(std::abs(filter({0,1.f},0.2f).y-1.f)<0.001f);
  assert(filter({0,0.21f},0.2f).y<0.05f);

  // directions, with a gap between press and release
  assert(direction({0,0.5f}, none,   LeftUp)==none);
  assert(direction({0,0.7f}, none,   LeftUp)==LeftUp);
  assert(direction({0,0.5f}, LeftUp, LeftUp)==LeftUp);
  assert(direction({0,0.3f}, LeftUp, LeftUp)==none);
  assert(direction({0.7f,0.6f},LeftUp,LeftUp)==LeftUp);
  assert(direction({0.9f,0.3f},LeftUp,LeftUp)==LeftRight);
  assert(direction({-0.9f,0},none,RightUp)==RightLeft);
  assert(direction({0,-0.9f},none,RightUp)==RightDown);

  assert(std::abs(angleDiff(170,-170)+20)<0.01f);
  assert(std::abs(angleDiff(-540,10)-170)<0.01f);
  std::puts("gamepad ok");
  return 0;
  }
