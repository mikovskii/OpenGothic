#pragma once

#include <Tempest/Event>

#include <functional>
#include <map>
#include <string_view>
#include <tuple>

#include "gamepad.h"

namespace Gamepad {

struct Action {
  Command                 command = Command::None;
  Tempest::Event::KeyType key    = Tempest::Event::K_NoKey; // for Command::Key
  bool operator==(const Action&) const = default;
  };

/// Button layout of the player on top of the default one, see docs/archolos-native/GAMEPAD.md
class Bindings final {
  public:
    using Lookup = std::function<std::string_view(std::string_view section, std::string_view name)>;

    /// @param value Text assigned to a name in a section, empty if there is none.
    /// @param error Receives a readable description of every ignored line.
    void   load(const Lookup& value, const std::function<void(std::string_view)>& error);
    Action action(Context ctx, Button b, Button held, bool locked) const;
    size_t size() const { return data.size(); }

  private:
    // context, modifier, button
    std::map<std::tuple<Context,uint32_t,uint32_t>,Action> data;
  };

}
