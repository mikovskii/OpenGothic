#pragma once

#include <zenkit/addon/daedalus.hh>

#include <cstdint>
#include <string>

struct DialogChoice final {
  std::string      title;
  int32_t          sort     = 0;
  uint32_t         scriptFn = 0;
  bool             isTrade  = false;
  bool             isAnswer = false; // added by Info_AddChoice
  zenkit::IInfo*   handle   = nullptr;
  };
