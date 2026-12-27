// Button layout, stick filtering and directions of the gamepad.
#include "../common/utils/gamepadbindings.h"

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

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
  assert(command(Context::Melee,RightDown, none,false)==Command::None);
  assert(command(Context::Melee,RightDown, none,true )==Command::ClosestTarget);

  // screens
  assert(command(Context::Inventory,Button::DpadUp,none,false)==Command::Up);
  assert(command(Context::Inventory,Button::LeftThumb,none,false)==Command::QuickAccess);
  assert(command(Context::QuickAccess,Button::DpadUp,none,false)==Command::Assign0);
  assert(command(Context::QuickAccess,Button::DpadUp,l1,  false)==Command::Remove0);
  assert(command(Context::QuickAccess,LeftUp,none,false)==Command::Up);
  assert(command(Context::World,Button::Touchpad,none,false)==Command::OpenJournal);
  assert(command(Context::Melee,Button::Touchpad,none,false)==Command::OpenJournal);
  assert(command(Context::Melee, Button::South,none,false)==Command::UseArmed);
  assert(command(Context::Magic, Button::South,none,true )==Command::UseArmed);
  assert(command(Context::World, Button::South,none,false)==Command::Use);

  // held buttons
  assert(command(Context::World,Button::View,l1,false)==Command::None);
  assert(holdCommand(Context::World,Button::View,l1)==Command::QuickLoad);
  assert(holdCommand(Context::World,Button::View,none)==Command::None);
  assert(holdCommand(Context::Melee,Button::View,l1)==Command::None);
  assert(holdCommand(Context::Melee,Button::Menu,none)==Command::QuickSave);
  assert(holdCommand(Context::World,Button::Menu,l1)==Command::None);
  assert(holdCommand(Context::Magic,Button::Touchpad,none)==Command::OpenMap);
  assert(holdCommand(Context::Inventory,Button::Menu,none)==Command::None);
  assert(holdCommand(Context::Lock,Button::Menu,none)==Command::None);
  assert(holdTime(Command::QuickLoad)>holdTime(Command::QuickSave));
  assert(command(Context::Loot,Button::DpadUp,Button::LeftTrigger,false)==Command::Up);
  assert(command(Context::Inventory,Button::West,none,false)==Command::None); // no accidental drop of a stack
  assert(command(Context::Loot,Button::West,none,false)==Command::TakeStack);
  assert(command(Context::Loot,Button::North,none,false)==Command::TakeAll);
  assert(command(Context::Inventory,Button::North,none,false)==Command::DropItem);
  assert(command(Context::Inventory,Button::LeftTrigger,none,false)==Command::PrevEquipSet);
  assert(command(Context::Inventory,Button::RightTrigger,none,false)==Command::NextEquipSet);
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

  // a full tilt runs at once, a small one walks after a short pause
  {
  Pace p;
  p.update(0.3f,16); assert(!p.move);
  p.update(0.9f,16); assert(p.move && !p.walk);
  p.update(0.4f,16); assert(p.move && !p.walk);   // on the way back
  p.update(0,16);    assert(!p.move);
  for(int i=0;i<5;++i) p.update(0.3f,16);
  assert(p.move && p.walk);
  p.update(0.6f,16); assert(p.walk);
  p.update(0.7f,16); assert(!p.walk);
  for(int i=0;i<8;++i) p.update(0.3f,16);
  assert(p.walk);
  }
  assert(isStep("T_RUNL_2_RUN") && isStep("T_1HRUNL_2_1HRUN") && isStep("T_RUN_2_WALKL") && isStep("T_WALK_2_WALKL"));
  assert(!isStep("T_RUN_2_1H") && !isStep("T_1H_2_1HRUN") && !isStep("T_RUN_2_1HRUN") && !isStep("S_RUNL") && !isStep("T_JUMPB_2_RUN"));

  // under water the stick follows the camera, buttons add the vertical part
  {
  auto near = [](float a, float b) { return std::abs(angleDiff(a,b))<0.1f; };
  auto s = swimDirection({0,1},40,0,0);
  assert(s.move && s.turn && near(s.yaw,40) && near(s.pitch,0));
  s = swimDirection({0,1},40,30,0);    // looks down
  assert(near(s.yaw,40) && near(s.pitch,-30));
  s = swimDirection({0,-1},40,30,0);   // backs off, away from the bottom
  assert(near(s.yaw,220) && near(s.pitch,30));
  s = swimDirection({1,0},40,30,0);
  assert(near(s.yaw,-50) && near(s.pitch,0));
  s = swimDirection({0,1},40,0,1);
  assert(near(s.yaw,40) && near(s.pitch,45));
  s = swimDirection({0,0},40,30,-1);   // straight down keeps the heading
  assert(s.move && !s.turn && near(s.pitch,-90));
  assert(!swimDirection({0,0},40,30,0).move);
  }

  // an attack goes to the enemy at the stick, not to the closest one
  assert(attackScore(300,10,true)<attackScore(150,60,true));
  assert(attackScore(150,120,true)<0);
  assert(attackScore(150,120,false)>=0 && attackScore(150,120,false)<attackScore(450,0,false));
  assert(attackScore(600,0,false)<0);
  assert(std::abs(angleDiff(-540,10)-170)<0.01f);
  // layout of the player
  std::map<std::pair<std::string,std::string>,std::string> ini = {
    {{"Exploration","L1+FaceLeft"},"Key: T"},
    {{"Exploration","r1"},         "Journal"},   // names in the file are matched by the ini reader
    {{"Exploration","R1"},         "Sneak"},
    {{"Fight",      "R2"},         "Block"},
    {{"Magic",      "R2"},         "Attack"},
    {{"Melee",      "L1"},         "None"},
    {{"Melee",      "R3"},         "Accept"},    // not a command of the fight
    {{"Inventory",  "RT"},         "TakeStack"},
    {{"Fight",      "Touchpad"},   "Map"},
    {{"Exploration","Hold+L3"},    "Character"},
    {{"Exploration","Hold+L1+Create"},"None"},
    };
  std::vector<std::string> errors;
  Bindings b;
  b.load([&](std::string_view s, std::string_view n) {
    auto i = ini.find({std::string(s),std::string(n)});
    return i==ini.end() ? std::string_view() : std::string_view(i->second);
    }, [&](std::string_view e) { errors.emplace_back(e); });
  assert(errors.size()==1 && errors[0]=="[Melee] R3=Accept");
  assert((b.action(Context::World,Button::West,l1,false)==Action{Command::Key,Tempest::Event::K_T}));
  assert(b.action(Context::World,Button::West,none,false).command==Command::Jump);
  assert(b.action(Context::World,Button::RightShoulder,none,false).command==Command::Sneak);
  assert(b.action(Context::World,Button::RightShoulder,l1,  false).command==Command::OpenJournal);
  assert(b.action(Context::Melee, Button::RightTrigger,none,false).command==Command::Block);
  assert(b.action(Context::Ranged,Button::RightTrigger,none,false).command==Command::Block);
  assert(b.action(Context::Magic, Button::RightTrigger,none,false).command==Command::Attack);
  assert(b.action(Context::Melee, l1,none,false).command==Command::None);
  assert(b.action(Context::Melee, Button::RightThumb,none,false).command==Command::TargetLock);
  assert(b.action(Context::Inventory,Button::RightTrigger,none,false).command==Command::TakeStack);
  // an own line without Hold acts at once
  assert(b.hold(Context::Melee,Button::Touchpad,none,false).command==Command::None);
  assert(b.action(Context::Melee,Button::Touchpad,none,false).command==Command::OpenMap);
  assert(b.hold(Context::World,Button::Touchpad,none,false).command==Command::OpenMap);
  assert(b.hold(Context::World,Button::LeftThumb,none,false).command==Command::OpenStatus);
  assert(b.action(Context::World,Button::LeftThumb,none,false).command==Command::NextSet);
  assert(b.hold(Context::World,Button::View,l1,false).command==Command::None);
  assert(b.hold(Context::World,Button::Menu,none,false).command==Command::QuickSave);

  // the direction of an attack must not survive a loaded save, where the clock is behind
  Aim aim;
  aim.set(90.f,1000);
  aim.update(false,1100);
  assert(aim.dir==90.f);
  aim.update(true,5000);
  assert(aim.dir==90.f);
  aim.update(false,1250);
  assert(!aim.dir);
  aim.set(90.f,600000);
  aim.update(false,1000);
  assert(!aim.dir);
  std::puts("gamepad ok");
  return 0;
  }
