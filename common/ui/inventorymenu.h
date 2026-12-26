#pragma once

#include <Tempest/Widget>
#include <Tempest/Texture2d>
#include <Tempest/Timer>

#include "utils/gamepad.h"
#include "graphics/inventoryrenderer.h"
#include "ui/inventoryicons.h"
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
    void  takeAll();
    /// Next or previous of the three equipment sets.
    void  switchEquipSet(int dir);

    /// Panels in the style of Modern Input, see modernInventory in Gothic.ini.
    static bool    isModern();
    void           setPad(bool active, bool sony, bool quickEdit);
    /// Hides the open inventory while a document or a map is read.
    void           setCovered(bool c) { covered = c; }
    /// Strip of hints for the gamepad at the bottom of the screen.
    struct PadChord {
      Gamepad::Button  button;
      Gamepad::Command command;
      bool             hold;
      };
    void           drawPadChords(Tempest::Painter& p, const std::vector<PadChord>& chords);
    void           drawPadChordsTip(Tempest::Painter& p);
    void           drawPadClose(Tempest::Painter& p);
    void           setQuickItems(std::vector<size_t>&& items) { quickItems = std::move(items); }
    /// Middle and cell size of the quick item cross.
    Tempest::Point quickEditCenter() const;
    int            quickEditCell() const;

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
    struct Page {
      Page()=default;
      Page(const Page&)=delete;
      virtual ~Page()=default;

      size_t                      size() const;
      Inventory::Iterator         get(size_t id) const;

      virtual bool                is(const Inventory* i) const { return i==nullptr; }
      virtual Inventory::Iterator iterator() const;

      int32_t                     category = 0;
      };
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

    // modern look
    enum class Focus : uint8_t {
      Grid,
      Equip,   // worn armor, belt, amulet and rings
      Replace, // choice of an item for the slot
      };
    struct Layout {
      float k = 1; // pixels per unit, the screen is at least 2560x1440 units
      int   x = 0, y = 0;
      int   px(float v) const { return int(v*k); }
      Tempest::Rect rect(float rx, float ry, float rw, float rh) const {
        return Tempest::Rect(x+px(rx),y+px(ry),px(rw),px(rh));
        }
      };
    struct Hint {
      InventoryIcons::Icon icon;
      std::string_view     button; // instead of the icon
      std::string_view     text;
      };
    InventoryIcons            icons;
    bool                      covered    = false;
    Focus                     focus      = Focus::Grid;
    size_t                    equipSel   = 0;
    size_t                    replaceSel = 0;
    std::vector<size_t>       quickItems;
    bool                      padActive  = false;
    bool                      padSony    = false;
    bool                      padEdit    = false;

    size_t                    columsCount = 5;
    int32_t                   scrollDelta = 0;

    size_t                    columns() const;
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
    void          refreshInfo(const Item& r);

    Layout        layout() const;
    const Item*   infoTarget();
    std::vector<const Item*> replacements() const;
    bool          moveModern(int dx, int dy);
    bool          keyModern(const Tempest::KeyEvent& e);
    void          selectEquipSet(int id);
    int           equipSet() const;
    void          acceptReplacement();
    std::vector<Hint> hints() const;
    Hint          padHint(InventoryIcons::Icon i, std::string_view text) const;

    void          drawModern    (Tempest::Painter& p, DrawPass pass);
    void          drawPanel     (Tempest::Painter& p, const Tempest::Rect& r);
    void          drawFrame     (Tempest::Painter& p, const Tempest::Rect& r, const Tempest::Color& c, int width);
    void          drawCell      (Tempest::Painter& p, const Tempest::Rect& r, bool selected);
    void          drawDivider   (Tempest::Painter& p, int x0, int x1, int y, bool arrow);
    int           drawLabel     (Tempest::Painter& p, int x, int cy, std::string_view text, const Tempest::Color& c,
                                 float size, Tempest::AlignFlag align = Tempest::NoAlign);
    void          drawMark      (Tempest::Painter& p, const Tempest::Rect& cell, std::string_view text, int row);
    void          drawTitle     (Tempest::Painter& p, const Tempest::Rect& panel, std::string_view text);
    void          drawGrid      (Tempest::Painter& p, DrawPass pass, const Page& page, const PageLocal& sel, int x, int y, size_t rows);
    void          drawStats     (Tempest::Painter& p, int x0, int x1, int cy);
    void          drawTabs      (Tempest::Painter& p, int x, int y);
    void          drawEquipment (Tempest::Painter& p, DrawPass pass, const Tempest::Rect& panel);
    void          drawCard      (Tempest::Painter& p, int x, int y);
    void          drawHints     (Tempest::Painter& p, const std::vector<Hint>& list);
    std::string   panelTitle() const;
  };
