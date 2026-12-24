#pragma once

#include "guestmemory.h"
#include "mem32instances.h"

#include <optional>
#include <string>

namespace Compatibility {
inline std::optional<std::string> readStringArgument(GuestMemory& memory, uint32_t address) {
  auto header = memory.read(address,sizeof(zString));
  if(header.size()!=sizeof(zString))
    return std::nullopt;
  zString str;
  std::memcpy(&str,header.data(),sizeof(str));
  if(str.len<0)
    return std::nullopt;
  if(str.len==0)
    return std::string();
  auto text = memory.read(str.ptr,size_t(str.len));
  if(text.size()!=size_t(str.len))
    return std::nullopt;
  return std::string(reinterpret_cast<const char*>(text.data()),text.size());
  }
}
