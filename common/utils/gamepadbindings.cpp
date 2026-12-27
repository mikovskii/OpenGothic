#include "gamepadbindings.h"

#include <algorithm>
#include <optional>
#include <string>

using namespace Gamepad;
using Tempest::Event;

namespace {
struct ButtonName { std::string_view name, alias; Button button; };
constexpr ButtonName buttonNames[] = {
  {"FaceDown",        "",        Button::South},
  {"FaceRight",       "",        Button::East},
  {"FaceLeft",        "",        Button::West},
  {"FaceUp",          "",        Button::North},
  {"DPadUp",          "",        Button::DpadUp},
  {"DPadDown",        "",        Button::DpadDown},
  {"DPadLeft",        "",        Button::DpadLeft},
  {"DPadRight",       "",        Button::DpadRight},
  {"L1",              "LB",      Button::LeftShoulder},
  {"R1",              "RB",      Button::RightShoulder},
  {"L2",              "LT",      Button::LeftTrigger},
  {"R2",              "RT",      Button::RightTrigger},
  {"L3",              "LS",      Button::LeftThumb},
  {"R3",              "RS",      Button::RightThumb},
  {"Start",           "Options", Button::Menu},
  {"Select",          "Create",  Button::View},
  {"Touchpad",        "",        Button::Touchpad},
  {"RightStickUp",    "",        RightUp},
  {"RightStickDown",  "",        RightDown},
  {"RightStickLeft",  "",        RightLeft},
  {"RightStickRight", "",        RightRight},
  };
constexpr Button modifiers[] = {
  Button::LeftShoulder, Button::RightShoulder, Button::LeftTrigger, Button::RightTrigger,
  };

struct CommandName { std::string_view name; Command command; };
constexpr CommandName worldCommands[] = {
  {"Interact",Command::Use}, {"PutAwayAndInteract",Command::UseArmed}, {"Jump",Command::Jump}, {"Sneak",Command::Sneak}, {"CancelInteraction",Command::Cancel},
  {"Weapon",Command::Weapon}, {"DrawMelee",Command::DrawMelee}, {"DrawRanged",Command::DrawRanged}, {"DrawMagic",Command::DrawMagic},
  {"PrevSpell",Command::PrevSpell}, {"NextSpell",Command::NextSpell},
  {"Attack",Command::Attack}, {"AttackLeft",Command::AttackLeft}, {"AttackRight",Command::AttackRight},
  {"Block",Command::Block}, {"Aim",Command::Aim},
  {"ToggleTargetLock",Command::TargetLock}, {"PrevTarget",Command::PrevTarget}, {"NextTarget",Command::NextTarget}, {"ClosestTarget",Command::ClosestTarget},
  {"QuickUp",Command::Quick0}, {"QuickRight",Command::Quick1}, {"QuickDown",Command::Quick2}, {"QuickLeft",Command::Quick3},
  {"NextQuickSet",Command::NextSet},
  {"Menu",Command::OpenMenu}, {"Inventory",Command::OpenInventory}, {"Journal",Command::OpenJournal},
  {"Character",Command::OpenStatus}, {"Map",Command::OpenMap}, {"QuickSave",Command::QuickSave}, {"QuickLoad",Command::QuickLoad},
  };
constexpr CommandName itemCommands[] = {
  {"Up",Command::Up}, {"Down",Command::Down}, {"Left",Command::Left}, {"Right",Command::Right},
  {"Accept",Command::Accept}, {"Back",Command::Back}, {"DropItem",Command::DropItem}, {"TakeStack",Command::TakeStack},
  {"SwitchSide",Command::SwitchSide}, {"PrevCategory",Command::PrevCategory}, {"NextCategory",Command::NextCategory},
  {"TakeAll",Command::TakeAll}, {"PrevEquipSet",Command::PrevEquipSet}, {"NextEquipSet",Command::NextEquipSet},
  {"QuickAccess",Command::QuickAccess},
  };

struct Section { std::string_view name; std::initializer_list<Context> contexts; };
// a group first, so that a single context overrides it
const Section sections[] = {
  {"Fight",       {Context::Melee, Context::Ranged, Context::Magic}},
  {"Exploration", {Context::World}},
  {"Melee",       {Context::Melee}},
  {"Ranged",      {Context::Ranged}},
  {"Magic",       {Context::Magic}},
  {"Inventory",   {Context::Inventory}},
  {"Loot",        {Context::Loot}},
  };

bool equal(std::string_view a, std::string_view b) {
  auto low = [](char c) { return 'A'<=c && c<='Z' ? char(c-'A'+'a') : c; };
  if(a.size()!=b.size())
    return false;
  for(size_t i=0; i<a.size(); ++i)
    if(low(a[i])!=low(b[i]))
      return false;
  return true;
  }

Event::KeyType keyByName(std::string_view k) {
  if(k.size()==1) {
    const char c = char(std::toupper(uint8_t(k[0])));
    if('A'<=c && c<='Z')
      return Event::KeyType(Event::K_A+(c-'A'));
    if('0'<=c && c<='9')
      return Event::KeyType(Event::K_0+(c-'0'));
    }
  static constexpr std::pair<std::string_view,Event::KeyType> names[] = {
    {"Escape",Event::K_ESCAPE}, {"Enter",Event::K_Return}, {"Space",Event::K_Space}, {"Tab",Event::K_Tab},
    {"Backspace",Event::K_Back}, {"Delete",Event::K_Delete}, {"Insert",Event::K_Insert},
    {"Home",Event::K_Home}, {"End",Event::K_End}, {"PageUp",Event::K_PageUp}, {"PageDown",Event::K_PageDown},
    {"Up",Event::K_Up}, {"Down",Event::K_Down}, {"Left",Event::K_Left}, {"Right",Event::K_Right},
    {"Grave",Event::K_Grave}, {"Backslash",Event::K_Backslash}, {"Comma",Event::K_Comma},
    {"F1",Event::K_F1}, {"F2",Event::K_F2}, {"F3",Event::K_F3}, {"F4",Event::K_F4},   {"F5",Event::K_F5},   {"F6",Event::K_F6},
    {"F7",Event::K_F7}, {"F8",Event::K_F8}, {"F9",Event::K_F9}, {"F10",Event::K_F10}, {"F11",Event::K_F11}, {"F12",Event::K_F12},
    };
  for(auto& i:names)
    if(equal(i.first,k))
      return i.second;
  return Event::K_NoKey;
  }

std::optional<Action> parse(std::string_view text, bool items) {
  if(equal(text,"None"))
    return Action{};
  if(text.size()>4 && equal(text.substr(0,4),"Key:")) {
    text.remove_prefix(4);
    while(!text.empty() && text.front()==' ')
      text.remove_prefix(1);
    const auto key = keyByName(text);
    if(key==Event::K_NoKey)
      return std::nullopt;
    return Action{Command::Key,key};
    }
  if(items) {
    for(auto& i:itemCommands)
      if(equal(i.name,text))
        return Action{i.command};
    } else {
    for(auto& i:worldCommands)
      if(equal(i.name,text))
        return Action{i.command};
    }
  return std::nullopt;
  }
}

void Bindings::load(const Lookup& value, const std::function<void(std::string_view)>& error) {
  data.clear();
  for(auto& sec:sections) {
    const bool items = equal(sec.name,"Inventory") || equal(sec.name,"Loot");

    auto readAs = [&](const std::string& name, uint32_t mod, Button b) {
      const auto text = value(sec.name,name);
      if(text.empty())
        return;
      const auto act = parse(text,items);
      if(!act) {
        error("["+std::string(sec.name)+"] "+name+"="+std::string(text));
        return;
        }
      for(auto ctx:sec.contexts)
        data[{ctx,mod,uint32_t(b)}] = *act;
      };
    auto read = [&](const std::string& name, Button mod, Button b) {
      readAs(name,uint32_t(mod),b);
      if(!items)
        readAs("Hold+"+name,uint32_t(mod)|HoldBit,b);
      };

    for(auto& b:buttonNames)
      for(auto name:{b.name,b.alias}) {
        if(name.empty())
          continue;
        read(std::string(name),Button::None,b.button);
        for(auto& m:buttonNames) {
          if(std::find(std::begin(modifiers),std::end(modifiers),m.button)==std::end(modifiers) || m.button==b.button)
            continue;
          for(auto mod:{m.name,m.alias})
            read(std::string(mod)+"+"+std::string(name),m.button,b.button);
          }
        }
    }
  }

Action Bindings::action(Context ctx, Button b, Button held, bool locked) const {
  for(auto mod:modifiers) {
    if(!has(held,mod))
      continue;
    if(auto i = data.find({ctx,uint32_t(mod),uint32_t(b)}); i!=data.end())
      return i->second;
    }
  // a chord of the default layout wins over a reassigned single button
  const auto def = command(ctx,b,held,locked);
  if(def==command(ctx,b,Button::None,locked))
    if(auto i = data.find({ctx,0,uint32_t(b)}); i!=data.end())
      return i->second;
  return Action{def};
  }

Action Bindings::hold(Context ctx, Button b, Button held, bool locked) const {
  // an own line for the held button, or an own line for the button alone: that one acts at once
  auto own = [&](uint32_t mod) -> std::optional<Action> {
    if(auto i = data.find({ctx,mod|HoldBit,uint32_t(b)}); i!=data.end())
      return i->second;
    if(data.find({ctx,mod,uint32_t(b)})!=data.end())
      return Action{};
    return std::nullopt;
    };
  for(auto mod:modifiers)
    if(has(held,mod))
      if(auto a = own(uint32_t(mod)))
        return *a;
  if(command(ctx,b,held,locked)==command(ctx,b,Button::None,locked))
    if(auto a = own(0))
      return *a;
  return Action{holdCommand(ctx,b,held)};
  }
