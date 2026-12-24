#pragma once

#include <cstdint>
#include <cstring>
#include <span>

class GuestMemory {
  public:
    virtual ~GuestMemory() = default;

    static bool validRange(uint32_t address, size_t size) {
      return size!=0 && size-1<=UINT32_MAX-address;
      }

    // Views are valid only until the next access to guest memory.
    std::span<const uint8_t> read(uint32_t address, size_t size) {
      if(!validRange(address,size))
        return {};
      return readBytes(address,size);
      }

    bool readWord(uint32_t address, uint32_t& value) {
      auto bytes = read(address,sizeof(value));
      if(bytes.size()!=sizeof(value))
        return false;
      std::memcpy(&value,bytes.data(),sizeof(value));
      return true;
      }

    bool writeByte(uint32_t address, uint8_t value) {
      return writeBytes(address,{&value,1});
      }

    bool writeWord(uint32_t address, uint32_t value) {
      return validRange(address,sizeof(value)) && writeBytes(address,{reinterpret_cast<const uint8_t*>(&value),sizeof(value)});
      }

  private:
    virtual std::span<const uint8_t> readBytes(uint32_t address, size_t size) = 0;
    virtual bool writeBytes(uint32_t address, std::span<const uint8_t> bytes) = 0;
  };
