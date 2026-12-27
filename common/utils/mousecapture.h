#pragma once

#include <Tempest/Event>
#include <Tempest/Point>
#include <Tempest/SystemApi>

#include <cstdint>
#include <vector>

// Relative mouse: the system cursor is hidden and stays in place, only movement is reported.
// Implemented for macOS; other systems keep moving the cursor back to the center of the window.
namespace MouseCapture {
  bool           isSupported();
  bool           isFocused  (Tempest::SystemApi::Window* w);
  bool           isInside   (Tempest::SystemApi::Window* w);
  // Cmd+Shift starts a screenshot, the cursor is required for it
  bool           isFreeRequested();

  void           set(bool captured);
  bool           isCaptured();
  // movement of the event in processing, in pixels
  Tempest::Point eventDelta(Tempest::SystemApi::Window* w);

  struct ModifierKey {
    Tempest::Event::KeyType key;
    uint32_t                scancode;
    };
  // Shift, Ctrl, Alt and Cmd, which are not pressed right now. The system keeps some releases
  // to itself, for example of Cmd+Shift+4, and the key would stay pressed for the game.
  std::vector<ModifierKey> releasedModifiers();
  }
