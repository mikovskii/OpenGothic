#pragma once

#include <zenkit/addon/daedalus.hh>

#include <memory>

// Item model drawn over the interface by a script, in pixels.
struct ScriptItem final {
  std::shared_ptr<zenkit::IItem> item;
  int x = 0, y = 0, w = 0, h = 0;
  };
