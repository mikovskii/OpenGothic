#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Archolos {

// What the game scripts have changed in an item of the open menu.
struct MenuItemState {
  std::optional<std::string> text;
  std::optional<std::string> image;
  std::optional<bool>        visible;
  std::optional<bool>        disabled;
  uint32_t                   color     = 0xFFFFFFFF; // ARGB
  bool                       scrollTop = false;

  bool                       isList    = false;
  std::vector<std::string>   topics;
  std::string                viewer;                 // item that shows the selected topic
  int32_t                    current   = 0;

  uint32_t                   address   = 0;          // zCMenuItem in the script memory
  };

using MenuState = std::unordered_map<std::string,MenuItemState>;

}
