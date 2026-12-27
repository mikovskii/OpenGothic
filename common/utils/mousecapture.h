#pragma once

#include <Tempest/Point>
#include <Tempest/SystemApi>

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
  }
