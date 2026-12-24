#pragma once

#include <Tempest/Widget>
#include <Tempest/Texture2d>
#include <Tempest/Timer>

#include "graphics/inventoryrenderer.h"
#include "game/inventory.h"
#include "game/gamescript.h"
#include "game/scriptitem.h"

class Npc;
class Item;
class Inventory;
class Interactive;
class World;
class KeyCodec;

class InventoryMenu : public Tempest::Widget {
  public:
    InventoryMenu(const KeyCodec& key);
    ~InventoryMenu();

    enum class State:uint8_t {
      Closed=0,
      Equip,
      Chest,
      Trade,
      Ransack,
      LockPicking
      };

    enum class LootMode:uint8_t {
      Normal=0,
      Stack,
      Ten,
      Hundred
      };

    enum class DrawPass:uint8_t {
      Back,
      Front
      };

    void  close();
    void  open(Npc& pl);
    void  trade(Npc& pl,Npc& tr);
    bool  ransack(Npc& pl,Npc& tr);
    void  open(Npc& pl,Interactive& chest);
    State isOpen() const;
    bool  isActive() const;
    void  onWorldChanged();

    void  switchCategory(int dir);
    /// @return Class of the selected item, or size_t(-1).
    size_t selectedItem();

    void  tick(uint64_t dt);
    void  draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd);
    void  setScriptItems(const std::vector<ScriptItem>& items);
    /// Adds a model drawn together with the items of this frame.
    void  addHudItem(const Item& item, const Tempest::Rect& at);
    bool  hasScriptItems() const { return scriptItems; }
    void  paintNumOverlay(Tempest::PaintEvent& e);

    void  keyDownEvent  (Tempest::KeyEvent&   e) override;
    void  keyRepeatEvent(Tempest::KeyEvent&   e) override;
    void  keyUpEvent    (Tempest::KeyEvent&   e) override;

  protected:
    void  paintEvent     (Tempest::PaintEvent& e) override;

    void  mouseDownEvent (Tempest::MouseEvent& event) override;
    void  mouseUpEvent   (Tempest::MouseEvent& event) override;
    void  mouseWheelEvent(Tempest::MouseEvent& event) override;

  private:
    struct Page;
    struct InvPage;
    struct TradePage;
    struct RansackPage;

    struct PageLocal final {
      size_t                  sel    = 0;
      size_t                  scroll = 0;
      };

    const KeyCodec&           keycodec;

    // Archolos item categories, the first one shows all items
    std::vector<GameScript::InventoryCategory> categories;
    size_t                    category         = 0;
    bool                      categoryG1       = false; // no common list, only for the player's side
    bool                      categoryOnLast   = false; // switch at the edge of the page
    bool                      showUnread       = false;
    const Item*               infoItem         = nullptr;

    const Tempest::Texture2d* tex =nullptr;
    const Tempest::Texture2d* slot=nullptr;
    const Tempest::Texture2d* selT=nullptr;
    const Tempest::Texture2d* selU=nullptr;
    const Tempest::Texture2d* unread=nullptr;

    State                     state      =State::Closed;
    Npc*                      player     =nullptr;
    Npc*                      trader     =nullptr;
    Interactive*              chest      =nullptr;

    std::unique_ptr<Page>     pageOth, pagePl;
    PageLocal                 pageLocal[2];

    uint8_t                   page       =0;
    Tempest::Timer            takeTimer;
    size_t                    takeCount  =0;
    LootMode                  lootMode   =LootMode::Normal;
    InventoryRenderer         renderer;
    struct HudItem {
      const Item*   item = nullptr;
      Tempest::Rect at;
      };
    std::vector<HudItem>      hudItems;
    bool                      scriptItems = false; // the renderer holds items drawn by a script

    size_t                    columsCount = 5;
    int32_t                   scrollDelta = 0;

    size_t                    rowsCount() const;

    Tempest::Size             slotSize() const;
    int                       headerHeight() const;
    int                       infoHeight() const;
    size_t                    pagesCount() const;

    const Page&               activePage();
    PageLocal&                activePageSel();

    void          drawHudItems();
    void          processMove(Tempest::KeyEvent& e);
    void          setupCategories();
    void          applyCategory();
    bool          setCategory(int pos);
    bool          shiftCategory(int dir, bool force);
    bool          processCategoryKey(const Tempest::KeyEvent& e);
    bool          isPlayerPage() const { return pageOth==nullptr || page==1; }
    void          moveLeft(bool usePage);
    void          moveRight(bool usePage);
    void          moveUp();
    void          moveDown();

    void          onItemAction(uint8_t slotHint);
    void          onTakeStuff();
    void          adjustScroll();
    void          drawAll   (Tempest::Painter& p, Npc& player, DrawPass pass);
    void          drawItems (Tempest::Painter& p, DrawPass pass, const Page &inv, const PageLocal &sel, int x, int y, int wcount, int hcount);
    void          drawSlot  (Tempest::Painter& p, DrawPass pass, const Inventory::Iterator& it,
                             const Page& page, const PageLocal &sel, int x, int y, size_t id);
    void          drawGold  (Tempest::Painter& p, Npc &player, int x, int y);
    int           headerWidth(std::string_view title) const;
    void          drawCategory(Tempest::Painter& p, int x, int y, bool playerSide);
    void          drawHeader(Tempest::Painter& p, std::string_view title, int x, int y);
    void          drawInfo  (Tempest::Painter& p);
  };
