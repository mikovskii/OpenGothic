#include "inventorymenu.h"
#include "safearea.h"

#include <Tempest/Painter>
#include <Tempest/SoundEffect>

#include "utils/string_frm.h"
#include "world/objects/npc.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/world.h"
#include "utils/gthfont.h"
#include "utils/keycodec.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

static constexpr int headerTop     = 70;
static constexpr int headerSpacing = 30;

size_t InventoryMenu::Page::size() const {
  if(is(nullptr))
    return 0;
  size_t ret = 0;
  for(auto it=iterator(); it.isValid(); ++it)
    ret++;
  return ret;
  }

Inventory::Iterator InventoryMenu::Page::get(size_t id) const {
  auto it = iterator();
  for(size_t i=0; i<id && it.isValid(); ++i)
    ++it;
  return it;
  }

Inventory::Iterator InventoryMenu::Page::iterator() const {
  throw std::runtime_error("index out of range");
  }

struct InventoryMenu::InvPage : InventoryMenu::Page {
  InvPage(const Inventory& i):inv(i){}

  bool                is(const Inventory* i) const override { return &inv==i; }
  Inventory::Iterator iterator() const override {
    return inv.iterator(Inventory::T_Inventory,category);
    }

  const Inventory& inv;
  };

struct InventoryMenu::TradePage : InventoryMenu::Page {
  TradePage(const Inventory& i):inv(i){}

  bool                is(const Inventory* i) const override { return &inv==i; }
  Inventory::Iterator iterator() const override {
    return inv.iterator(Inventory::T_Trade,category);
    }

  const Inventory& inv;
  };

struct InventoryMenu::RansackPage : InventoryMenu::Page {
  RansackPage(const Inventory& i):inv(i){}

  bool                is(const Inventory* i) const override { return &inv==i; }
  Inventory::Iterator iterator() const override {
    return inv.iterator(Inventory::T_Ransack,category);
    }

  const Inventory& inv;
  };

InventoryMenu::InventoryMenu(const KeyCodec& key)
  :keycodec(key) {
  slot = Resources::loadTexture("INV_SLOT.TGA");
  selT = Resources::loadTexture("INV_SLOT_HIGHLIGHTED.TGA");
  selU = Resources::loadTexture("INV_SLOT_EQUIPPED.TGA");
  tex  = Resources::loadTexture("INV_BACK.TGA"); // INV_TITEL.TGA
  unread = Resources::loadTexture("READ_DOCS_LABEL.TGA");

  int invMaxColumns = Gothic::settingsGetI("GAME","invMaxColumns");
  if(invMaxColumns>0)
    columsCount = size_t(invMaxColumns); else
    columsCount = 5;

  setFocusPolicy(NoFocus);
  setCursorShape(CursorShape::Hidden);
  takeTimer.timeout.bind(this,&InventoryMenu::onTakeStuff);
  }

InventoryMenu::~InventoryMenu() {
  }

void InventoryMenu::close() {
  if(state!=State::Closed) {
    if(state==State::Trade)
      Gothic::inst().emitGlobalSound("TRADE_CLOSE"); else
      Gothic::inst().emitGlobalSound("INV_CLOSE");
    }
  renderer.reset(true);
  scriptItems = false;
  takeTimer.stop();
  state  = State::Closed;
  }

void InventoryMenu::open(Npc &pl) {
  if(pl.isDown() || pl.isMonster() || pl.isInAir() || pl.isSlide() || (pl.interactive()!=nullptr))
    return;
  if(pl.bodyStateMasked()==BS_UNCONSCIOUS || pl.bodyStateMasked()==BS_LIE)
    return;
  if(pl.weaponState()!=WeaponState::NoWeapon) {
    pl.stopAnim("");
    pl.closeWeapon(false);
    }
  state  = State::Equip;
  player = &pl;
  trader = nullptr;
  chest  = nullptr;
  page   = 0;
  pagePl .reset(new InvPage  (pl.inventory()));
  pageOth.reset();
  setupCategories();
  adjustScroll();
  update();

  Gothic::inst().emitGlobalSound("INV_OPEN");
  //Gothic::inst().emitGlobalSound("INV_CHANGE");
  }

void InventoryMenu::trade(Npc &pl, Npc &tr) {
  if(pl.isDown())
    return;
  state  = State::Trade;
  player = &pl;
  trader = &tr;
  chest  = nullptr;
  page   = 0;
  pagePl .reset(new InvPage  (pl.inventory()));
  pageOth.reset(new TradePage(tr.inventory()));
  setupCategories();
  adjustScroll();
  update();
  Gothic::inst().emitGlobalSound("TRADE_OPEN");
  }

bool InventoryMenu::ransack(Npc &pl, Npc &tr) {
  if(pl.isDown())
    return false;
  auto it = tr.inventory().iterator(Inventory::T_Ransack);
  if(!it.isValid())
    return false;
  state  = State::Ransack;
  player = &pl;
  trader = &tr;
  chest  = nullptr;
  page   = 0;
  pagePl .reset(new InvPage    (pl.inventory()));
  pageOth.reset(new RansackPage(tr.inventory()));
  setupCategories();
  adjustScroll();
  update();
  Gothic::inst().emitGlobalSound("INV_OPEN");
  return true;
  }

void InventoryMenu::open(Npc &pl, Interactive &ch) {
  if(pl.isDown())
    return;
  const bool needToPicklock = ch.needToLockpick(pl);
  if(!pl.setInteraction(&ch))
    return;

  if(needToPicklock && !ch.isCracked()) {
    state = State::LockPicking;
    } else {
    state = State::Chest;
    }

  player = &pl;
  trader = nullptr;
  chest  = &ch;
  page   = 0;
  pagePl .reset(new InvPage(pl.inventory()));
  pageOth.reset(new InvPage(ch.inventory()));
  setupCategories();
  adjustScroll();
  update();
  }

InventoryMenu::State InventoryMenu::isOpen() const {
  return state;
  }

bool InventoryMenu::isActive() const {
  return state!=State::Closed;
  }

void InventoryMenu::onWorldChanged() {
  close();
  player = nullptr;
  trader = nullptr;
  chest  = nullptr;
  }

void InventoryMenu::tick(uint64_t /*dt*/) {
  if(player!=nullptr && (player->isDown() || player->bodyStateMasked()==BS_UNCONSCIOUS)) {
    close();
    return;
    }

  if(state==State::LockPicking) {
    if(chest->isCracked()) {
      state = State::Chest;
      return;
      }
    }

  if(state==State::Ransack) {
    if(trader==nullptr){
      close();
      return;
      }

    if(!trader->isDown()) {
      close();
      return;
      }

    auto it = trader->inventory().iterator(Inventory::T_Ransack);
    if(!it.isValid())
      close();
    }

  if(state==State::Closed) {
    if(player!=nullptr){
      if(!player->setInteraction(nullptr))
         return;
      player = nullptr;
      chest  = nullptr;
      }

    page = 0;
    renderer.reset();
    pagePl .reset();
    pageOth.reset();
    update();
    }
  }

void InventoryMenu::setupCategories() {
  categories.clear();
  if(auto* world = Gothic::inst().world())
    categories = world->script().inventoryCategories();
  showUnread     = Gothic::settingsGetI("GAME","showUnreadDocsIndicator")!=0;
  categoryG1     = Gothic::settingsGetI("GAME","invCatG1Mode")!=0;
  categoryOnLast = Gothic::settingsGetI("GAME","invCatChangeOnLast")!=0;
  infoItem       = nullptr;
  focus          = Focus::Grid;

  if(!categoryG1)
    category = 0; else
    category = std::max<size_t>(category,1);
  if(category>=categories.size())
    category = 0;
  applyCategory();
  }

void InventoryMenu::applyCategory() {
  const int32_t flags = category<categories.size() ? categories[category].flags : 0;
  if(pagePl!=nullptr)
    pagePl->category = flags;
  if(pageOth!=nullptr)
    pageOth->category = categoryG1 ? 0 : flags;
  }

bool InventoryMenu::setCategory(int pos) {
  pos = std::clamp(pos, categoryG1 ? 1 : 0, int(categories.size())-1);
  if(size_t(pos)==category)
    return false;
  category = size_t(pos);
  applyCategory();
  for(size_t i=(categoryG1 ? 1 : 0); i<2; ++i) {
    pageLocal[i].sel   -= std::min(pageLocal[i].sel, pageLocal[i].scroll*columns());
    pageLocal[i].scroll = 0;
    }
  return true;
  }

bool InventoryMenu::shiftCategory(int dir, bool force) {
  if(categories.size()<2 || (categoryG1 && state!=State::Equip && state!=State::Chest))
    return false;
  if(force) {
    setCategory(int(category)+dir);
    return true;
    }
  if(!categoryOnLast)
    return false;

  auto& sel = activePageSel();
  if(dir<0)
    return sel.sel%columns()==0 && setCategory(int(category)-1);
  if((sel.sel+1)%columns()!=0 && sel.sel+1<activePage().size())
    return false;
  if((categoryG1 && !isPlayerPage()) || !setCategory(int(category)+1))
    return false;
  // stay at the right edge, so the same key goes on to the next category
  sel.sel += columns()-1-sel.sel%columns();
  return true;
  }

void InventoryMenu::switchCategory(int dir) {
  if(state==State::Closed || state==State::LockPicking)
    return;
  focus = Focus::Grid;
  shiftCategory(dir,true);
  adjustScroll();
  update();
  }

size_t InventoryMenu::selectedItem() {
  if(state==State::Closed || state==State::LockPicking)
    return size_t(-1);
  auto* it = infoTarget();
  return it!=nullptr ? it->clsId() : size_t(-1);
  }

bool InventoryMenu::processCategoryKey(const KeyEvent& e) {
  if(categories.size()<2)
    return false;
  if(e.key==KeyEvent::K_Home || e.key==KeyEvent::K_End) {
    const bool end = e.key==KeyEvent::K_End;
    if((e.modifier&Event::M_Shift)==Event::M_Shift) {
      if(!categoryG1 || state==State::Equip || state==State::Chest)
        setCategory(end ? int(categories.size())-1 : 0);
      } else {
      const size_t size = activePage().size();
      activePageSel().sel = (end && size>0) ? size-1 : 0;
      }
    return true;
    }
  if((state==State::Chest || state==State::Trade) && keycodec.tr(e)==KeyCodec::Weapon) {
    page = page==0 ? 1 : 0;
    return true;
    }
  return false;
  }

void InventoryMenu::processMove(KeyEvent& e) {
  auto       key   = keycodec.tr(e);
  const bool left  = key==KeyCodec::Left  || key==KeyCodec::RotateL;
  const bool right = key==KeyCodec::Right || key==KeyCodec::RotateR;
  if(isModern() && state==State::Equip &&
     moveModern(right ? 1 : (left ? -1 : 0), key==KeyCodec::Back ? 1 : (key==KeyCodec::Forward ? -1 : 0)))
    return;
  if((left || right) && shiftCategory(left ? -1 : 1, (e.modifier&Event::M_Shift)==Event::M_Shift))
    return;

  if(key==KeyCodec::Forward)
    moveUp();
  else if(key==KeyCodec::Back)
    moveDown();
  else if(key==KeyCodec::Left || key==KeyCodec::RotateL)
    moveLeft(true);
  else if(key==KeyCodec::Right || key==KeyCodec::RotateR)
    moveRight(true);
  }

void InventoryMenu::moveLeft(bool usePage) {
  auto& sel = activePageSel();

  if(usePage && sel.sel%columns()==0 && page>0)
    page--;
  else if(sel.sel>0)
    sel.sel--;
  }

void InventoryMenu::moveRight(bool usePage) {
  auto&        pg     = activePage();
  auto&        sel    = activePageSel();
  const size_t pCount = pagesCount();

  if(usePage && ((sel.sel+1u)%columns()==0 || sel.sel+1u==pg.size() || pg.size()==0) && page+1u<pCount)
    page++;
  else if(sel.sel+1<pg.size())
    sel.sel++;
  }

void InventoryMenu::moveUp() {
  auto& sel = activePageSel();

  if(sel.sel>=columns())
    sel.sel -= columns();
  else
    moveLeft(false);
  }

void InventoryMenu::moveDown() {
  auto& pg  = activePage();
  auto& sel = activePageSel();

  if(sel.sel+columns()<pg.size())
    sel.sel += columns();
  else
    moveRight(false);
  }

void InventoryMenu::keyDownEvent(KeyEvent &e) {
  if(state==State::Closed || state==State::LockPicking){
    e.ignore();
    return;
    }

  infoItem = nullptr; // the action may change what is known about the item
  if(isModern() && keyModern(e)) {
    update();
    return;
    }
  processMove(e);

  if(processCategoryKey(e)) {
    // selection only
    }
  else if(keycodec.tr(e)==KeyCodec::Jump) {
    lootMode = LootMode::Stack;
    takeTimer.start(200);
    onTakeStuff();
    }
  else if (keycodec.tr(e)==KeyCodec::ActionGeneric || e.key==KeyEvent::K_Return) {
    onItemAction(Item::NSLOT);
    }
  else if((KeyEvent::K_3<=e.key && e.key<=KeyEvent::K_9) || e.key==KeyEvent::K_0) {
    uint8_t slot = 10;
    if((KeyEvent::K_3<=e.key && e.key<=KeyEvent::K_9))
      slot = uint8_t(e.key-KeyEvent::K_0);
    onItemAction(slot);
    }
  else if(e.key==KeyEvent::K_ESCAPE || keycodec.tr(e)==KeyCodec::Inventory){
    close();
    }
  else if(e.key==KeyEvent::K_Space) {
    lootMode = LootMode::Normal;
    takeTimer.start(200);
    onTakeStuff();
    }
  else if(e.key==KeyEvent::K_Z) {
    lootMode = LootMode::Ten;
    takeTimer.start(200);
    onTakeStuff();
    }
  else if(e.key==KeyEvent::K_X) {
    lootMode = LootMode::Hundred;
    takeTimer.start(200);
    onTakeStuff();
    }

  adjustScroll();
  update();
  }

void InventoryMenu::keyRepeatEvent(KeyEvent& e) {
  if(state==State::LockPicking || state==State::Closed)
    return;
  processMove(e);
  adjustScroll();
  update();
  }

void InventoryMenu::keyUpEvent(KeyEvent&) {
  takeTimer.stop();
  lootMode = LootMode::Normal;
  }

void InventoryMenu::mouseDownEvent(MouseEvent &e) {
  if(player==nullptr || state==State::Closed) {
    e.ignore();
    return;
    }

  if(state==State::LockPicking)
    return;

  if (e.button==MouseEvent::ButtonLeft && focus==Focus::Replace)
    acceptReplacement();
  else if (e.button==MouseEvent::ButtonLeft && focus==Focus::Grid)
    onItemAction(Item::NSLOT);
  else if (e.button==MouseEvent::ButtonRight)
    close();

  adjustScroll();
  }

void InventoryMenu::mouseUpEvent(MouseEvent&) {
  takeTimer.stop();
  takeCount=0;
  }

void InventoryMenu::mouseWheelEvent(MouseEvent &e) {
  if(state==State::Closed) {
    e.ignore();
    return;
    }

  if(state==State::LockPicking)
    return;

  scrollDelta += e.delta;
  if(scrollDelta>0) {
    for(int i=0;i<scrollDelta/120;++i)
      if(!moveModern(0,-1))
        moveUp();
    scrollDelta %= 120;
    } else {
    for(int i=0;i<-scrollDelta/120;++i)
      if(!moveModern(0,1))
        moveDown();
    scrollDelta %= 120;
    }
  adjustScroll();
  }

size_t InventoryMenu::columns() const {
  if(isModern())
    return state==State::Ransack ? 3 : 5;
  return columsCount;
  }

size_t InventoryMenu::rowsCount() const {
  if(isModern()) {
    if(state!=State::Ransack || pageOth==nullptr)
      return 5;
    return std::clamp<size_t>((pageOth->size()+2)/3,1,3);
    }
  const int iy=std::max(headerTop,margins().top)+headerHeight()+headerSpacing;
  return size_t((h()-iy-infoHeight()-std::max(20,margins().bottom))/slotSize().h);
  }

int InventoryMenu::headerHeight() const {
  return int(34*Gothic::interfaceScale(this));
  }

void InventoryMenu::paintEvent(PaintEvent &e) {
  if(player==nullptr || state==State::Closed)
    return;
  renderer.reset();
  drawHudItems();
  if(covered)
    return;

  Painter p(e);
  drawAll(p,*player,DrawPass::Back);
  }

void InventoryMenu::setScriptItems(const std::vector<ScriptItem>& items) {
  if(state!=State::Closed) {
    scriptItems = false; // the inventory fills the renderer itself
    return;
    }
  const bool any = !items.empty() || !hudItems.empty();
  if(!any && !scriptItems)
    return;
  renderer.reset();
  for(auto& i:items)
    renderer.drawItem(i.x,i.y,i.w,i.h,*i.item);
  drawHudItems();
  scriptItems = any;
  }

void InventoryMenu::addHudItem(const Item& item, const Rect& at) {
  hudItems.push_back({&item,at});
  }

void InventoryMenu::drawHudItems() {
  for(auto& i:hudItems)
    renderer.drawItem(i.at.x,i.at.y,i.at.w,i.at.h,*i.item);
  hudItems.clear();
  }

void InventoryMenu::paintNumOverlay(PaintEvent& e) {
  if(player==nullptr || state==State::Closed || covered)
    return;

  Painter p(e);
  drawAll(p,*player,DrawPass::Front);
  }

Size InventoryMenu::slotSize() const {
  const float scale = Gothic::interfaceScale(this);
  const float cell  = float(Gothic::options().inventoryCellSize);
  return Size(int(cell*scale),int(cell*scale));
  }

int InventoryMenu::infoHeight() const {
  const float scale = Gothic::interfaceScale(this);
  return (Item::MAX_UI_ROWS+2)*int(float(Resources::font(scale).pixelSize()))+int(scale*10)/*padding bottom*/;
  }

size_t InventoryMenu::pagesCount() const {
  if(state==State::Chest || state==State::Trade)
    return 2;
  return 1;
  }

const InventoryMenu::Page &InventoryMenu::activePage() {
  if(pageOth!=nullptr)
    return *(page==0 ? pageOth : pagePl);
  if(pagePl)
    return *pagePl;

  static Page n;
  return n;
  }

InventoryMenu::PageLocal &InventoryMenu::activePageSel() {
  if(pageOth!=nullptr)
    return (page==0 ? pageLocal[0] : pageLocal[1]);
  return pageLocal[1];
  }
  
void InventoryMenu::onItemAction(uint8_t slotHint) {
  auto& page = activePage();
  auto& sel  = activePageSel();

  auto it = page.get(sel.sel);
  if(!it.isValid())
    return;

  if(state==State::Equip) {
    const size_t clsId = it->clsId();
    if(it.isEquipped() && slotHint==Item::NSLOT) {
      player->unequipItem(clsId);
      } else {
      player->useItem(clsId,slotHint,false);
      auto it2 = page.get(sel.sel);
      if((!it2.isValid() || it2->clsId()!=clsId) && sel.sel>0)
        --sel.sel;
      }
    }
  else if(state==State::Chest || state==State::Trade || state==State::Ransack) {
    lootMode = LootMode::Normal;
    takeTimer.start(200);
    onTakeStuff();
    }
  }

void InventoryMenu::onTakeStuff() { 
  size_t itemCount = 0;
  auto& page = activePage();
  auto& sel  = activePageSel();
  if(sel.sel >= page.size())
    return;
  auto it = page.get(sel.sel);
  if(lootMode==LootMode::Normal) {
    ++takeCount;
    itemCount = uint32_t(std::pow(10,takeCount / 10));
    if(it.count() <= itemCount) {
      itemCount = uint32_t(it.count());
      takeCount = 0;
      }
    }
  else if(lootMode==LootMode::Stack) {
    itemCount = it.count();
    }
  else if(lootMode==LootMode::Ten) {
    itemCount = 10;
    }
  else if(lootMode==LootMode::Hundred) {
    itemCount = 100;
    }

  if(it.count() < itemCount) {
    itemCount = it.count();
    }

  if(state==State::Chest) {
    if(page.is(&player->inventory())) {
      player->moveItem(it->clsId(),*chest,itemCount);
      } else {
      player->addItem (it->clsId(),*chest,itemCount);
      }
    }
  else if(state==State::Trade) {
    if(page.is(&player->inventory())) {
      player->sellItem(it->clsId(),*trader,itemCount);
      } else {
      player->buyItem (it->clsId(),*trader,itemCount);
      }
    }
  else if(state==State::Ransack) {
    if(page.is(&trader->inventory())) {
      player->addItem(it->clsId(),*trader,itemCount);
      }
    }
  else if(state==State::Equip) {
    player->dropItem(it->clsId(),itemCount);
    }
  adjustScroll();
  }

void InventoryMenu::takeAll() {
  if(player==nullptr || pageOth==nullptr || (state!=State::Chest && state!=State::Ransack))
    return;
  for(int i=0; i<1000; ++i) {
    auto it = pageOth->get(0);
    if(!it.isValid())
      break;
    const size_t cls = it->clsId(), size = pageOth->size();
    if(state==State::Chest)
      player->addItem(cls,*chest,it.count()); else
      player->addItem(cls,*trader,it.count());
    if(pageOth->size()>=size)
      break;
    }
  infoItem = nullptr;
  adjustScroll();
  update();
  }

void InventoryMenu::adjustScroll() {
  auto& page = activePage();
  auto& sel  = activePageSel();
  sel.sel = std::min(sel.sel, std::max<size_t>(page.size(),1)-1);
  while(sel.sel<sel.scroll*columns()) {
    if(sel.scroll<=1){
      sel.scroll=0;
      return;
      }
    sel.scroll-=1;
    }

  const size_t hcount=rowsCount();
  while(sel.sel>=(sel.scroll+hcount)*columns()) {
    sel.scroll+=1;
    }
  }

void InventoryMenu::drawAll(Painter &p, Npc &player, DrawPass pass) {
  const int padd = 43;

  const int top   = std::max(headerTop,margins().top);
  const int left  = std::max(padd,margins().left);
  const int right = w() - std::max(padd,margins().right);
  const int iy    = top + headerHeight() + headerSpacing;

  if(state==State::LockPicking)
    return;

  if(isModern()) {
    drawModern(p,pass);
    return;
    }

  const int wcount = int(columsCount);
  const int hcount = int(rowsCount());

  if(chest!=nullptr){
    if(pass==DrawPass::Back)
      drawHeader(p,chest->displayName(),left,top);
    if(pass==DrawPass::Back)
      drawCategory(p,left+headerWidth(chest->displayName()),top,false);
    drawItems(p,pass,*pageOth,pageLocal[0],left,iy,wcount,hcount);
    }

  if(trader!=nullptr) {
    if(pass==DrawPass::Back)
      drawHeader(p,trader->displayName(),left,top);
    if(pass==DrawPass::Back)
      drawCategory(p,left+headerWidth(trader->displayName()),top,false);
    drawItems(p,pass,*pageOth,pageLocal[0],left,iy,wcount,hcount);
    }

  if(state!=State::Ransack) {
    if(pass==DrawPass::Back)
      drawGold (p,player,right-2*slotSize().w,top);
    if(pass==DrawPass::Back)
      drawCategory(p,right-2*slotSize().w,top,true);
    drawItems(p,pass,*pagePl,pageLocal[1],right-wcount*slotSize().w,iy,wcount,hcount);
    }

  if(pass==DrawPass::Back)
    drawInfo(p);
  }

void InventoryMenu::drawItems(Painter &p, DrawPass pass,
                              const Page &inv, const PageLocal& sel, int x0, int y, int wcount, int hcount) {
  if(state==State::LockPicking)
    return;

  if(tex!=nullptr && pass==DrawPass::Back) {
    p.setBrush(*tex);
    p.drawRect(x0,y,slotSize().w*wcount,slotSize().h*hcount,
               0,0,tex->w(),tex->h());
    }

  auto   it = inv.iterator();
  size_t id = 0;
  for(size_t i=0; it.isValid() && i<sel.scroll*size_t(wcount); ++i) {
    ++it;
    ++id;
    }
  for(int i=0;i<hcount;++i) {
    for(int r=0;r<wcount;++r) {
      const int x = x0 + r*slotSize().w;
      if(pass==DrawPass::Back) {
        p.setBrush(*slot);
        p.drawRect(x,y,slotSize().w,slotSize().h,
                   0,0,slot->w(),slot->h());
        }
      if(it.isValid()) {
        drawSlot(p,pass, it,inv,sel, x,y, id);
        ++it;
        ++id;
        }
      }
    y += slotSize().h;
    }
  }

void InventoryMenu::drawSlot(Painter &p, DrawPass pass, const Inventory::Iterator &it,
                             const Page& page, const PageLocal &sel,
                             int x, int y, size_t id) {
  if(!slot)
    return;

  auto& active = activePage();
  const float scale = Gothic::interfaceScale(this);

  if(pass==DrawPass::Back) {
    if((!it.isValid() && id==0) || (id==sel.sel && &page==&active)){
      p.setBrush(*selT);
      p.drawRect(x,y,slotSize().w,slotSize().h,
                 0,0,selT->w(),selT->h());
      }

    if(it.isEquipped() && selU!=nullptr) {
      p.setBrush(*selU);
      p.drawRect(x,y,slotSize().w,slotSize().h,
                 0,0,selU->w(),selU->h());
      }

    const int dsz = (id==sel.sel ? 5 : 0);
    renderer.drawItem(x-dsz, y-dsz, slotSize().w+2*dsz, slotSize().h+2*dsz, *it);
    } else {
    auto  fnt   = Resources::font(scale);
    auto* world = Gothic::inst().world();

    if(showUnread && unread!=nullptr && world!=nullptr && world->script().isUnreadDocument(*it)) {
      // part of the virtual 8192 cell
      p.setBrush(*unread);
      p.drawRect(x+slotSize().w*250/8192, y+slotSize().h*250/8192, slotSize().w*2000/8192, slotSize().h*2000/8192,
                 0,0,unread->w(),unread->h());
      }

    if(it.count()>1) {
      string_frm vint(int(it.count()));
      auto sz = fnt.textSize(vint);
      fnt.drawText(p,x+slotSize().w-sz.w-10,
                   y+slotSize().h-10,
                   vint);
      }

    if(it.slot()!=Item::NSLOT) {
      fnt = Resources::font(Resources::FontType::Red, scale);

      string_frm vint(int(it.slot()));
      auto sz = fnt.textSize(vint);
      fnt.drawText(p,x+10,
                   y+slotSize().h/2+sz.h/2,
                   vint);
      }
    }
  }

void InventoryMenu::drawGold(Painter &p, Npc &player, int x, int y) {
  if(!slot)
    return;
  auto           w    = Gothic::inst().world();
  auto           txt  = w ? w->script().currencyName() : "";
  const size_t   gold = player.inventory().goldCount();
  if(txt.empty())
    txt="Gold";

  string_frm vint(txt," : ",int(gold));
  drawHeader(p,vint,x,y);
  }

int InventoryMenu::headerWidth(std::string_view title) const {
  const float scale = Gothic::interfaceScale(this);
  return std::max(slotSize().w*2, Resources::font(scale).textSize(title).w+2*int(8*scale));
  }

void InventoryMenu::drawCategory(Painter &p, int x, int y, bool playerSide) {
  if(category==0 || category>=categories.size() || (categoryG1 && !playerSide))
    return;
  // next to the title of the list, on the inner side
  auto&     name = categories[category].name;
  const int gap  = int(8*Gothic::interfaceScale(this));
  drawHeader(p, name, playerSide ? x-gap-headerWidth(name) : x+gap, y);
  }

void InventoryMenu::drawHeader(Painter &p, std::string_view title, int x, int y) {
  const float scale = Gothic::interfaceScale(this);
  auto&       fnt   = Resources::font(scale);

  const int   tw    = fnt.textSize(title).w;
  const int   th    = fnt.textSize(title).h;
  const int   dw    = headerWidth(title);
  const int   dh    = headerHeight();

  if(tex) {
    p.setBrush(*tex);
    p.drawRect(x,y,dw,dh, 0,0,tex->w(),tex->h());
    }
  if(slot) {
    p.setBrush(*slot);
    p.drawRect(x,y,dw,dh, 0,0,slot->w(),slot->h());
    }

  fnt.drawText(p,x+(dw-tw)/2,y+dh/2+th/2,title);
  }

void InventoryMenu::refreshInfo(const Item& r) {
  auto* world = Gothic::inst().world();
  if(world==nullptr)
    return;
  world->script().updateDescription(r);
  if(infoItem!=&r) {
    infoItem = &r;
    world->script().onItemInfo(r);
    }
  }

void InventoryMenu::drawInfo(Painter &p) {
  const float scale = Gothic::interfaceScale(this);
  const auto  area  = clientRect();
  const int   dw    = std::min(area.w, int(720*scale));
  const int   dh    = infoHeight();
  const int   x     = SafeArea::center(w(),dw,margins().left,margins().right);
  const int   y     = h()-dh-std::max(20,margins().bottom);

  auto& pg  = activePage();
  auto& sel = activePageSel();

  auto it = pg.get(sel.sel);
  if(!it.isValid())
    return;

  auto& r = *pg.get(sel.sel);
  refreshInfo(r);
  if(tex) {
    p.setBrush(*tex);
    p.drawRect(x,y,dw,dh,
               0,0,tex->w(),tex->h());
    }

  auto& fnt = Resources::font(scale);
  auto  desc = r.description();
  int   tw   = fnt.textSize(desc).w;

  fnt.drawText(p,x+(dw-tw)/2,y+int(fnt.pixelSize()),desc);

  for(size_t i=0;i<Item::MAX_UI_ROWS;++i){
    auto    txt = r.uiText(i);
    int32_t val = r.uiValue(i);

    if(txt.empty())
      continue;

    if(i+1==Item::MAX_UI_ROWS && state==State::Trade && player!=nullptr && pg.is(&player->inventory())){
      val = r.sellCost();
      }

    string_frm vint(val);
    int tw = fnt.textSize(vint).w;

    fnt.drawText(p, x+20,  y+int(i+2)*fnt.pixelSize(), txt);
    if(val!=0)
      fnt.drawText(p,x+dw-tw-20,y+int(i+2)*fnt.pixelSize(),vint);
    }

  const int sz = dh;
  renderer.drawItem(x+dw-sz-sz/2,y,sz,sz,r);
  }

void InventoryMenu::draw(Tempest::Encoder<CommandBuffer>& cmd) {
  renderer.draw(cmd);
  }
