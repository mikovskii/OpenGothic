#pragma once

#include <Tempest/Painter>
#include <Tempest/Texture2d>

#include <cstdint>

/// Flat one-color symbols of the inventory, drawn by code once.
class InventoryIcons final {
  public:
    enum Icon : uint8_t {
      All,
      Combat,
      Armor,
      Rune,
      Magic,
      Food,
      Potion,
      Docs,
      Other,
      Strength,
      Dexterity,
      Gold,
      PadCross,
      PadCircle,
      PadSquare,
      PadTriangle,
      Count
      };

    /// @param flags main item flags of a category, zero for all items
    static Icon forCategory(int32_t flags);
    void        draw(Tempest::Painter& p, Icon icon, const Tempest::Rect& at, const Tempest::Color& color);

  private:
    Tempest::Texture2d tex[Count];
  };
