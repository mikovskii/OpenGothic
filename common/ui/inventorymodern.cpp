// Panels in the style of the Modern Input mod for Gothic 2, laid out for a gamepad.
#include "inventorymenu.h"

#include <Tempest/Painter>

#include <algorithm>
#include <iterator>

#include "utils/string_frm.h"
#include "utils/gthfont.h"
#include "utils/keycodec.h"
#include "world/objects/npc.h"
#include "world/objects/interactive.h"
#include "world/objects/item.h"
#include "world/world.h"
#include "gothic.h"
#include "resources.h"

using namespace Tempest;

static const Color Back    (0.075f,0.076f,0.080f,0.95f);
static const Color Strip   (0.110f,0.118f,0.130f,0.80f);
static const Color Line    (0.42f, 0.42f, 0.42f, 1.f);
static const Color CellLine(0.27f, 0.27f, 0.27f, 1.f);
static const Color Cream   (0.93f, 0.86f, 0.68f, 1.f);
static const Color Gold    (0.80f, 0.69f, 0.44f, 1.f);
static const Color Text    (0.78f, 0.76f, 0.72f, 1.f);

// sizes in units, see Layout
static constexpr float PanelW   = 912,  PanelH = 1242;
static constexpr float CompactH = 1090;
static constexpr float CellSize = 147,  CellStep = 160, GridX = 63;
static constexpr float EquipX   = 137,  EquipY = 118, EquipSize = 112, EquipStep = 132;
static constexpr float CardW    = 439;
static constexpr float TabSize  = 65,   TabStep = 80;
static constexpr float LootW    = 587;

static const char* const slotNames[Inventory::EquipSlots] = {"Armor","Belt","Amulet","RingL","RingR"};

// The fonts of the Russian version use Windows-1251.
static std::string ru(std::string_view utf8) {
  std::string ret;
  for(size_t i=0; i<utf8.size(); ++i) {
    const uint8_t c = uint8_t(utf8[i]);
    if((c==0xD0 || c==0xD1) && i+1<utf8.size()) {
      const uint32_t code = uint32_t(c&0x1F)<<6 | uint32_t(uint8_t(utf8[++i])&0x3F);
      ret.push_back(char(code==0x451 ? 0xB8 : (code==0x401 ? 0xA8 : code-0x410+0xC0)));
      } else {
      ret.push_back(char(c));
      }
    }
  return ret;
  }

/// A property has a value of its own, everything else is a piece of the description.
static bool isProperty(std::string_view text, int32_t value) {
  return value!=0 || text.find_first_of(":|")!=std::string_view::npos;
  }

static bool startsLower(std::string_view text) {
  const uint8_t c = text.empty() ? 0 : uint8_t(text[0]);
  return ('a'<=c && c<='z') || c>=0xE0 || c==0xB8; // Windows-1251
  }

static std::string equipKey(int set, size_t slot) {
  return "equip" + std::to_string(set+1) + slotNames[slot];
  }

bool InventoryMenu::isModern() {
  return Gothic::settingsGetI("GAME","modernInventory")!=0;
  }

void InventoryMenu::setPad(bool active, bool sony, bool quickEdit) {
  padActive = active;
  padSony   = sony;
  padEdit   = quickEdit;
  }

InventoryMenu::Layout InventoryMenu::layout() const {
  const int aw = w()-margins().left-margins().right;
  const int ah = h()-margins().top-margins().bottom;
  Layout l;
  l.k = std::min(float(aw)/2560.f,float(ah)/1440.f);
  l.x = margins().left;
  l.y = margins().top + (ah-l.px(1440))/2;
  if(state!=State::Equip)
    l.x += (aw-l.px(2560))/2;
  return l;
  }

Point InventoryMenu::quickEditCenter() const {
  const auto r = layout().rect(1300,700,0,0);
  return r.pos();
  }

int InventoryMenu::quickEditCell() const {
  return layout().px(112);
  }

// ---- state

const Item* InventoryMenu::infoTarget() {
  if(player!=nullptr && state==State::Equip && focus==Focus::Equip)
    return player->inventory().equipped(Inventory::EquipSlot(equipSel));
  if(player!=nullptr && state==State::Equip && focus==Focus::Replace) {
    const auto list = replacements();
    return replaceSel<list.size() ? list[replaceSel] : nullptr;
    }
  auto it = activePage().get(activePageSel().sel);
  return it.isValid() ? &*it : nullptr;
  }

/// The first one is empty, then the worn item and everything that fits the slot.
std::vector<const Item*> InventoryMenu::replacements() const {
  std::vector<const Item*> ret(1);
  if(player==nullptr)
    return ret;
  const auto  slot = Inventory::EquipSlot(equipSel);
  auto&       inv  = player->inventory();
  if(auto* worn = inv.equipped(slot))
    ret.push_back(worn);
  for(auto it=inv.iterator(Inventory::T_Inventory); it.isValid(); ++it)
    if(!it.isEquipped() && Inventory::fits(*it,slot))
      ret.push_back(&*it);
  return ret;
  }

bool InventoryMenu::moveModern(int dx, int dy) {
  if(!isModern() || state!=State::Equip || (dx==0 && dy==0))
    return false;
  if(focus==Focus::Grid) {
    auto& sel = activePageSel();
    if(dy>=0 || sel.sel>=columns())
      return false;
    focus    = Focus::Equip;
    equipSel = std::min<size_t>(sel.sel,Inventory::EquipSlots-1);
    return true;
    }
  if(focus==Focus::Equip) {
    if(dy>0)
      focus = Focus::Grid;
    equipSel = size_t(std::clamp(int(equipSel)+dx,0,int(Inventory::EquipSlots)-1));
    return true;
    }
  if(dx<0)
    focus = Focus::Equip;
  replaceSel = size_t(std::clamp(int(replaceSel)+dy,0,int(replacements().size())-1));
  return true;
  }

bool InventoryMenu::keyModern(const KeyEvent& e) {
  if(state==State::Chest || state==State::Ransack) {
    if(e.key!=KeyEvent::K_R)
      return false;
    takeAll();
    return true;
    }
  if(state!=State::Equip || focus==Focus::Grid)
    return false;

  const auto key = keycodec.tr(e);
  if(e.key==KeyEvent::K_ESCAPE && focus==Focus::Replace) {
    focus = Focus::Equip;
    return true;
    }
  if(e.key==KeyEvent::K_ESCAPE || key==KeyCodec::Inventory)
    return false;
  if(KeyEvent::K_1<=e.key && e.key<=KeyEvent::K_3) {
    selectEquipSet(int(e.key)-int(KeyEvent::K_1));
    return true;
    }
  if(key==KeyCodec::ActionGeneric || e.key==KeyEvent::K_Return) {
    if(focus==Focus::Replace) {
      acceptReplacement();
      return true;
      }
    focus      = Focus::Replace;
    replaceSel = replacements().size()>1 ? 1 : 0;
    return true;
    }
  if(e.key==KeyEvent::K_Home || e.key==KeyEvent::K_End) {
    focus = Focus::Grid;
    return false;
    }
  processMove(const_cast<KeyEvent&>(e));
  return true; // the other keys act on the list of items
  }

void InventoryMenu::acceptReplacement() {
  const auto list = replacements();
  const auto slot = Inventory::EquipSlot(equipSel);
  focus    = Focus::Equip;
  infoItem = nullptr;
  if(replaceSel>=list.size())
    return;
  auto* it = list[replaceSel];
  if(it==player->inventory().equipped(slot) && it!=nullptr)
    return;
  player->equipAt(slot,it==nullptr ? size_t(-1) : it->clsId());
  }

int InventoryMenu::equipSet() const {
  return std::clamp(Gothic::settingsGetI("GAME","equipSet"),0,2);
  }

void InventoryMenu::switchEquipSet(int dir) {
  if(!isModern() || state!=State::Equip)
    return;
  selectEquipSet((equipSet()+dir+3)%3);
  }

void InventoryMenu::selectEquipSet(int id) {
  auto* world = Gothic::inst().world();
  if(world==nullptr || player==nullptr || id==equipSet())
    return;
  auto& vm  = world->script().getVm();
  auto& inv = player->inventory();

  size_t worn[Inventory::EquipSlots] = {}, next[Inventory::EquipSlots] = {};
  for(size_t i=0; i<Inventory::EquipSlots; ++i) {
    auto* it   = inv.equipped(Inventory::EquipSlot(i));
    worn[i]    = it!=nullptr ? it->clsId() : size_t(-1);
    auto* sym  = it!=nullptr ? vm.find_symbol_by_index(uint32_t(worn[i])) : nullptr;
    Gothic::settingsSetS("GAME",equipKey(equipSet(),i),sym!=nullptr ? std::string_view(sym->name()) : "-");

    // An unknown or lost item leaves the slot as it is, a new set starts as a copy.
    const auto name = std::string(Gothic::settingsGetS("GAME",equipKey(id,i)));
    next[i] = worn[i];
    if(name=="-")
      next[i] = size_t(-1);
    else if(auto* s = name.empty() ? nullptr : vm.find_symbol_by_name(name); s!=nullptr && inv.itemCount(s->index())>0)
      next[i] = s->index();
    }

  // free all changed slots first, the rings may trade places
  for(size_t i=0; i<Inventory::EquipSlots; ++i)
    if(next[i]!=worn[i] && worn[i]!=size_t(-1))
      player->equipAt(Inventory::EquipSlot(i),size_t(-1));
  for(size_t i=0; i<Inventory::EquipSlots; ++i)
    if(next[i]!=worn[i] && next[i]!=size_t(-1) && !player->equipAt(Inventory::EquipSlot(i),next[i]))
      player->equipAt(Inventory::EquipSlot(i),worn[i]);

  Gothic::settingsSetI("GAME","equipSet",id);
  Gothic::flushSettings();
  infoItem = nullptr;
  if(focus==Focus::Replace)
    focus = Focus::Equip;
  Gothic::inst().emitGlobalSound("INV_CHANGE");
  update();
  }

// ---- drawing

void InventoryMenu::drawFrame(Painter& p, const Rect& r, const Color& c, int width) {
  p.setBrush(c);
  p.drawRect(r.x,r.y,r.w,width);
  p.drawRect(r.x,r.y+r.h-width,r.w,width);
  p.drawRect(r.x,r.y+width,width,r.h-2*width);
  p.drawRect(r.x+r.w-width,r.y+width,width,r.h-2*width);
  }

void InventoryMenu::drawPanel(Painter& p, const Rect& r) {
  p.setBrush(Back);
  p.drawRect(r);
  drawFrame(p,r,Line,std::max(1,layout().px(1.5f)));
  }

void InventoryMenu::drawCell(Painter& p, const Rect& r, bool selected) {
  const auto l = layout();
  p.setBrush(selected ? Color(0.14f,0.15f,0.16f,1.f) : Color(0.075f,0.076f,0.080f,1.f));
  p.drawRect(r);
  drawFrame(p,r,selected ? Cream : CellLine,std::max(selected ? 2 : 1,l.px(selected ? 4.f : 2.5f)));
  }

void InventoryMenu::drawDivider(Painter& p, int x0, int x1, int y, bool arrow) {
  const auto  l = layout();
  const int   t = std::max(1,l.px(2));
  const int   c = (x0+x1)/2;
  const float d = std::max(3.f,8.f*l.k);
  p.setBrush(Line);
  p.drawRect(x0,y,x1-x0,t);
  auto diamond = [&](float x, float y, float r) {
    p.drawTriangle(x-r,y,0,0, x,y-r,0,0, x+r,y,0,0);
    p.drawTriangle(x-r,y,0,0, x+r,y,0,0, x,y+r,0,0);
    };
  const float cy = float(y)+float(t)*0.5f;
  if(arrow) {
    diamond(float(x0),cy,d*0.8f);
    diamond(float(x1),cy,d*0.8f);
    }
  p.setBrush(Cream);
  diamond(float(c),cy,d);
  }

int InventoryMenu::drawLabel(Painter& p, int x, int cy, std::string_view text, const Color& c, float size, AlignFlag align) {
  const auto  l    = layout();
  const float unit = float(Resources::font(1.f).pixelSize());
  auto&       fnt  = Resources::font(size*l.k/std::max(1.f,unit));
  // GthFont needs zero-terminated text
  const std::string str(text);
  const auto        sz = fnt.textSize(str);
  if(align==AlignHCenter)
    x -= sz.w/2;
  else if(align==AlignRight)
    x -= sz.w;
  fnt.drawText(p,x,cy+fnt.pixelSize()/2,str,c);
  return sz.w;
  }

void InventoryMenu::drawTitle(Painter& p, const Rect& panel, std::string_view text) {
  const auto l = layout();
  const int  c = panel.x+panel.w/2;
  drawLabel(p,c,panel.y+l.px(50),text,Gold,36,AlignHCenter);
  const int half = std::min(l.px(242),panel.w/2-l.px(45));
  drawDivider(p,c-half,c+half,panel.y+l.px(81),true);
  }

void InventoryMenu::drawMark(Painter& p, const Rect& cell, std::string_view text, int row) {
  const auto l = layout();
  const int  s = l.px(32);
  const Rect r(cell.x+cell.w-s-l.px(6), cell.y+l.px(6)+row*(s+l.px(4)), s, s);
  p.setBrush(Color(0.16f,0.14f,0.09f,0.95f));
  p.drawRect(r);
  drawFrame(p,r,Gold,std::max(1,l.px(2)));
  drawLabel(p,r.x+r.w/2,r.y+r.h/2,text,Cream,26,AlignHCenter);
  }

void InventoryMenu::drawGrid(Painter& p, DrawPass pass, const Page& page, const PageLocal& sel, int x, int y, size_t rows) {
  const auto   l     = layout();
  auto*        world = Gothic::inst().world();
  const bool   act   = &page==&activePage() && focus==Focus::Grid;
  const size_t cols  = columns();
  size_t       id    = sel.scroll*cols;
  auto         it    = page.get(id);

  for(size_t i=0; i<rows*cols; ++i, ++id) {
    const Rect r(x+l.px(CellStep*float(i%cols)), y+l.px(CellStep*float(i/cols)), l.px(CellSize), l.px(CellSize));
    if(pass==DrawPass::Back)
      drawCell(p,r,act && id==sel.sel);
    if(!it.isValid())
      continue;
    if(pass==DrawPass::Back) {
      const int in = l.px(8);
      renderer.drawItem(r.x+in,r.y+in,r.w-2*in,r.h-2*in,*it);
      } else {
      if(it.count()>1) {
        const string_frm num("x",int(it.count()));
        drawLabel(p,r.x+r.w-l.px(12),r.y+r.h-l.px(20),num,Text,28,AlignRight);
        }
      int row = 0;
      if(it.isEquipped()) {
        if(it.slot()!=Item::NSLOT && it->isSpellOrRune()) {
          const string_frm num(int(it.slot()));
          drawMark(p,r,num,row++);
          } else {
          drawMark(p,r,"E",row++);
          }
        }
      if(state==State::Equip && std::find(quickItems.begin(),quickItems.end(),it->clsId())!=quickItems.end())
        drawMark(p,r,"Q",row++);
      if(showUnread && unread!=nullptr && world!=nullptr && world->script().isUnreadDocument(*it)) {
        p.setBrush(*unread);
        p.drawRect(r.x+l.px(6),r.y+l.px(6),l.px(36),l.px(36), 0,0,unread->w(),unread->h());
        }
      }
    ++it;
    }

  // position in a long list
  const size_t total = (page.size()+cols-1)/cols;
  if(pass==DrawPass::Back && total>rows) {
    const int  height = l.px(CellStep*float(rows-1)+CellSize);
    const Rect bar(x+l.px(CellStep*float(cols-1)+CellSize)+l.px(16),y,std::max(2,l.px(5)),height);
    p.setBrush(CellLine);
    p.drawRect(bar);
    p.setBrush(Gold);
    p.drawRect(bar.x, y+int(size_t(height)*sel.scroll/total), bar.w, std::max(4,int(size_t(height)*rows/total)));
    }
  }

void InventoryMenu::drawStats(Painter& p, int x0, int x1, int cy) {
  const auto l  = layout();
  const int  sz = l.px(34);
  auto stat = [&](int x, InventoryIcons::Icon icon, int32_t val) {
    icons.draw(p,icon,Rect(x,cy-sz/2,sz,sz),Text);
    return x+sz+l.px(10)+drawLabel(p,x+sz+l.px(10),cy,string_frm(val),Text,32)+l.px(28);
    };
  const int x = stat(x0,InventoryIcons::Strength,player->attribute(ATR_STRENGTH));
  stat(x,InventoryIcons::Dexterity,player->attribute(ATR_DEXTERITY));
  const string_frm gold(int(player->inventory().goldCount()));
  const int tw = drawLabel(p,x1,cy,gold,Text,32,AlignRight);
  icons.draw(p,InventoryIcons::Gold,Rect(x1-tw-l.px(12)-sz,cy-sz/2,sz,sz),Text);
  }

void InventoryMenu::drawTabs(Painter& p, int x, int y) {
  const auto   l     = layout();
  const size_t first = categoryG1 ? 1 : 0;
  for(size_t i=first; i<categories.size(); ++i) {
    Rect r(x,y+l.px(TabStep*float(i-first)),l.px(TabSize),l.px(TabSize));
    const bool sel = i==category;
    if(sel)
      r = Rect(r.x-l.px(4),r.y-l.px(4),r.w+l.px(8),r.h+l.px(8));
    p.setBrush(sel ? Cream : Back);
    p.drawRect(r);
    drawFrame(p,r,sel ? Cream : Line,std::max(1,l.px(2.5f)));
    const int in = l.px(9);
    icons.draw(p,InventoryIcons::forCategory(categories[i].flags),Rect(r.x+in,r.y+in,r.w-2*in,r.h-2*in),
               sel ? Color(0.15f,0.14f,0.12f,1.f) : Color(0.52f,0.52f,0.52f,1.f));
    }
  }

void InventoryMenu::drawEquipment(Painter& p, DrawPass pass, const Rect& panel) {
  const auto l     = layout();
  const auto list  = focus==Focus::Replace ? replacements() : std::vector<const Item*>();
  const int  cell  = l.px(EquipSize), in = l.px(8);
  const int  top   = panel.y+l.px(EquipY);
  const size_t vis = 8, from = replaceSel>=vis ? replaceSel-vis+1 : 0;
  auto item = [&](const Rect& r, const Item* it) {
    if(it!=nullptr)
      renderer.drawItem(r.x+in,r.y+in,r.w-2*in,r.h-2*in,*it);
    };

  if(pass==DrawPass::Front) {
    if(focus!=Focus::Replace)
      return;
    // the list of items steps back, their models too
    p.setBrush(Color(Back.r(),Back.g(),Back.b(),0.85f));
    p.drawRect(panel.x+l.px(3),panel.y+l.px(273),panel.w-l.px(6),l.px(905));
    return;
    }

  for(size_t i=0; i<Inventory::EquipSlots; ++i) {
    const Rect r(panel.x+l.px(EquipX+EquipStep*float(i)),top,cell,cell);
    drawCell(p,r,focus!=Focus::Grid && i==equipSel);
    item(r,player->inventory().equipped(Inventory::EquipSlot(i)));
    }
  for(int i=0; i<3; ++i) {
    const Rect r(panel.x+l.px(797),top+l.px(41.5f*float(i)),l.px(29),l.px(29));
    const bool sel = i==equipSet();
    p.setBrush(sel ? Color(0.16f,0.16f,0.16f,1.f) : Color(0.15f,0.15f,0.15f,1.f));
    p.drawRect(r);
    drawFrame(p,r,sel ? Cream : CellLine,std::max(1,l.px(2.5f)));
    drawLabel(p,r.x+r.w/2,r.y+r.h/2,string_frm(i+1),sel ? Cream : Color(0.5f,0.5f,0.5f,1.f),24,AlignHCenter);
    }

  for(size_t i=from; i<list.size() && i<from+vis; ++i) {
    const Rect r(panel.x+panel.w+l.px(19),top+l.px(125*float(i-from)),cell,cell);
    drawCell(p,r,i==replaceSel);
    item(r,list[i]);
    }
  }

void InventoryMenu::drawCard(Painter& p, int x, int y) {
  auto* it = infoTarget();
  if(it==nullptr)
    return;
  refreshInfo(*it);

  const auto  l     = layout();
  const float unit  = float(std::max(1,Resources::font(1.f).pixelSize()));
  auto        title = Resources::font(35.f*l.k/unit);
  auto&       fnt   = Resources::font(31.f*l.k/unit);
  const int   width = l.px(CardW), pad = l.px(24), textX = x+l.px(54);
  const int   line  = fnt.pixelSize(), gap = l.px(9);
  title.setColor(Gold);

  struct Row { std::string text, value; int w = 0, h = 0; };
  std::vector<Row> rows;
  bool open = false; // the last row is a description, the scripts cut it into several lines
  for(size_t i=0; i<Item::MAX_UI_ROWS; ++i) {
    Row r;
    r.text = std::string(it->uiText(i));
    if(r.text.empty()) {
      open = false;
      continue;
      }
    int32_t val = it->uiValue(i);
    if(i+1==Item::MAX_UI_ROWS && state==State::Trade && player!=nullptr && activePage().is(&player->inventory()))
      val = it->sellCost();
    if(val!=0)
      r.value = std::to_string(val);
    const bool prop = isProperty(r.text,val);
    if(open && (!prop || startsLower(r.text))) {
      r.text = rows.back().text + " " + r.text;
      rows.pop_back();
      }
    open = !prop;
    r.w = x+width-pad-textX - (r.value.empty() ? 0 : fnt.textSize(r.value).w+l.px(12));
    r.h = std::max(line,fnt.textSize(r.w,r.text).h);
    rows.push_back(std::move(r));
    }

  const std::string name(it->description());
  const int nameH = std::max(title.pixelSize(),title.textSize(width-2*pad,name).h);
  const int divY  = y+l.px(26)+nameH+l.px(20);
  const int picY  = divY+l.px(31), pic = l.px(234);
  int       rowY  = picY+pic+l.px(31);
  int       height = rowY-y+l.px(26);
  for(auto& r:rows)
    height += r.h+gap;
  height += l.px(22);

  drawPanel(p,Rect(x,y,width,height));
  p.setBrush(Strip);
  p.drawRect(x+l.px(2),divY,width-l.px(4),rowY-divY);
  title.drawText(p,x+pad,y+l.px(26)+title.pixelSize(),width-2*pad,0,name,AlignHCenter);
  drawDivider(p,x+l.px(86),x+width-l.px(86),divY,false);

  const Rect picture(x+(width-pic)/2,picY,pic,pic);
  p.setBrush(Color(Back.r(),Back.g(),Back.b(),1.f));
  p.drawRect(picture);
  drawFrame(p,picture,Color(0.62f,0.62f,0.60f,1.f),std::max(1,l.px(2)));
  const int in = l.px(10);
  renderer.drawItem(picture.x+in,picture.y+in,pic-2*in,pic-2*in,*it);

  p.setBrush(Line);
  p.drawRect(x+l.px(63),rowY,width-l.px(126),std::max(1,l.px(2)));
  rowY += l.px(26);
  for(auto& r:rows) {
    const int cy = rowY+line/2, d = l.px(9);
    p.setBrush(Color(0.6f,0.6f,0.58f,1.f));
    const int dx = x+l.px(31);
    p.drawTriangle(dx-d,cy,0.f,0.f, dx,cy-d,0.f,0.f, dx+d,cy,0.f,0.f);
    p.drawTriangle(dx-d,cy,0.f,0.f, dx+d,cy,0.f,0.f, dx,cy+d,0.f,0.f);
    auto body = fnt;
    body.setColor(Text);
    body.drawText(p,textX,rowY+line,r.w,0,r.text,NoAlign);
    if(!r.value.empty())
      fnt.drawText(p,x+width-pad-fnt.textSize(r.value).w,rowY+line,r.value,Gold);
    rowY += r.h+gap;
    }
  }

std::string InventoryMenu::panelTitle() const {
  static const std::string inv = ru("Инвентарь");
  if(category==0 || category>=categories.size())
    return inv;
  return inv + " - " + categories[category].name;
  }

InventoryMenu::Hint InventoryMenu::padHint(InventoryIcons::Icon i, std::string_view text) const {
  static const char* xbox[] = {"A","B","X","Y"};
  return Hint{i, padSony ? "" : xbox[int(i)-int(InventoryIcons::PadCross)], text};
  }

void InventoryMenu::drawPadChords(Painter& p, const std::vector<PadChord>& chords) {
  using Gamepad::Command;
  using B = Gamepad::Button;
  using I = InventoryIcons;
  static const std::string journal=ru("Журнал"), status=ru("Персонаж"), map=ru("Карта"), save=ru("Сохранить"), load=ru("Загрузить"),
      loadHold=ru("Загрузить (держать)");
  std::vector<Hint> list;
  for(auto& [b,cmd,hold]:chords) {
    std::string_view text;
    switch(cmd) {
      case Command::OpenJournal: text = journal; break;
      case Command::OpenStatus:  text = status;  break;
      case Command::OpenMap:     text = map;     break;
      case Command::QuickSave:   text = save;    break;
      case Command::QuickLoad:   text = hold ? loadHold : load; break;
      default:                   continue;
      }
    switch(b) {
      case B::South:         list.push_back(padHint(I::PadCross,   text)); break;
      case B::East:          list.push_back(padHint(I::PadCircle,  text)); break;
      case B::West:          list.push_back(padHint(I::PadSquare,  text)); break;
      case B::North:         list.push_back(padHint(I::PadTriangle,text)); break;
      case B::RightShoulder: list.push_back({I::Count, padSony ? "R1"      : "RB",   text}); break;
      case B::RightTrigger:  list.push_back({I::Count, padSony ? "R2"      : "RT",   text}); break;
      case B::Menu:          list.push_back({I::Count, padSony ? "Options" : "Menu", text}); break;
      case B::View:          list.push_back({I::Count, padSony ? "Create"  : "View", text}); break;
      default:                    break;
      }
    }
  if(!list.empty())
    drawHints(p,list);
  }

void InventoryMenu::drawPadChordsTip(Painter& p) {
  static const std::string tip = ru("Держать: журнал, персонаж, карта, сохранение");
  drawHints(p,{{InventoryIcons::Count, padSony ? "L1" : "LB", tip}});
  }

void InventoryMenu::drawPadClose(Painter& p) {
  static const std::string close = ru("Закрыть");
  drawHints(p,{padHint(InventoryIcons::PadCircle,close)});
  }

std::vector<InventoryMenu::Hint> InventoryMenu::hints() const {
  using I = InventoryIcons;
  static const std::string use=ru("Применить"), drop=ru("Выбросить"), cat=ru("Раздел"), set=ru("Набор"), quick=ru("Быстрые предметы"),
      close=ru("Закрыть"), change=ru("Сменить"), wear=ru("Надеть"), back=ru("Назад"), assign=ru("Назначить"), remove=ru("Убрать"),
      cross=ru("Крестовина"), take=ru("Взять"), give=ru("Отдать"), stack=ru("Всё сразу"), all=ru("Забрать всё"), side=ru("Сторона"),
      buy=ru("Купить"), sell=ru("Продать"), l1cross = (padSony ? "L1 + " : "LB + ")+cross, l1crossX = "LB + "+cross;
  const std::string_view l1r1 = padSony ? "L1/R1" : "LB/RB", l2r2 = padSony ? "L2/R2" : "LT/RT", l3 = padSony ? "L3" : "LS";
  auto pad = [this](I::Icon i, const std::string& t) { return padHint(i,t); };
  auto key = [](std::string_view k, const std::string& t) { return Hint{I::Count,k,t}; };

  if(state==State::Equip) {
    if(padEdit)
      return {key(cross,assign), key(padSony ? l1cross : l1crossX,remove), key(l3,set), pad(I::PadCircle,close)};
    if(focus==Focus::Replace)
      return {pad(I::PadCross,wear), pad(I::PadCircle,back)};
    if(focus==Focus::Equip)
      return {pad(I::PadCross,change), key(l2r2,set), pad(I::PadCircle,close)};
    return {pad(I::PadCross,use), pad(I::PadTriangle,drop), key(l1r1,cat), key(l2r2,set), key(l3,quick), pad(I::PadCircle,close)};
    }
  if(state==State::Ransack)
    return {pad(I::PadCross,take), pad(I::PadSquare,stack), pad(I::PadCircle,close)};
  const bool mine = isPlayerPage();
  std::vector<Hint> ret = {pad(I::PadCross, state==State::Trade ? (mine ? sell : buy) : (mine ? give : take)), pad(I::PadSquare,stack)};
  if(state==State::Chest)
    ret.push_back(pad(I::PadTriangle,all));
  ret.push_back(key(l2r2,side));
  ret.push_back(key(l1r1,cat));
  ret.push_back(pad(I::PadCircle,close));
  return ret;
  }

void InventoryMenu::drawHints(Painter& p, const std::vector<Hint>& list) {
  if(!padActive)
    return;
  const auto  l    = layout();
  const float unit = float(std::max(1,Resources::font(1.f).pixelSize()));
  auto&       fnt  = Resources::font(28.f*l.k/unit);
  const int   sz   = l.px(38), gap = l.px(10), step = l.px(34);
  auto        size = [&](std::string_view button) {
    return button.empty() ? sz : std::max(sz,fnt.textSize(button).w+l.px(16));
    };
  // between the bars, the game writes its messages at the top
  int total = -step;
  for(auto& h:list)
    total += fnt.textSize(h.text).w+gap+size(h.button)+step;
  int       x  = margins().left+(w()-margins().left-margins().right+total)/2;
  const int cy = h()-margins().bottom-l.px(48);
  p.setBrush(Color(Back.r(),Back.g(),Back.b(),0.7f));
  p.drawRect(x-total-l.px(20),cy-l.px(30),total+l.px(40),l.px(60));
  for(auto h=list.rbegin(); h!=list.rend(); ++h) {
    const std::string text(h->text), button(h->button);
    x -= fnt.textSize(text).w;
    drawLabel(p,x,cy,text,Text,28);
    x -= gap;
    if(button.empty()) {
      x -= sz;
      icons.draw(p,h->icon,Rect(x,cy-sz/2,sz,sz),Text);
      } else {
      const int bw = size(button);
      x -= bw;
      drawFrame(p,Rect(x,cy-sz/2,bw,sz),Text,std::max(1,l.px(2)));
      drawLabel(p,x+bw/2,cy,button,Cream,28,AlignHCenter);
      }
    x -= step;
    }
  }

void InventoryMenu::drawModern(Painter& p, DrawPass pass) {
  if(pagePl==nullptr)
    return;
  const auto l    = layout();
  const bool back = pass==DrawPass::Back;

  if(back)
    drawHints(p,hints());

  if(state==State::Equip) {
    const Rect panel = l.rect(129,71,PanelW,PanelH);
    if(back) {
      drawPanel(p,panel);
      p.setBrush(Strip);
      p.drawRect(panel.x+l.px(2),panel.y+l.px(269),panel.w-l.px(4),l.px(912));
      drawTitle(p,panel,panelTitle());
      p.setBrush(Line);
      p.drawRect(panel.x+l.px(81),panel.y+l.px(269),panel.w-l.px(162),std::max(1,l.px(2)));
      drawStats(p,panel.x+l.px(93),panel.x+l.px(820),panel.y+l.px(309));
      drawTabs(p,panel.x-l.px(82),panel.y+l.px(274));
      drawDivider(p,panel.x+l.px(81),panel.x+panel.w-l.px(81),panel.y+l.px(1181),false);
      }
    drawGrid(p,pass,*pagePl,pageLocal[1],panel.x+l.px(GridX),panel.y+l.px(349),5);
    drawEquipment(p,pass,panel);
    if(back && !padEdit)
      drawCard(p,panel.x+l.px(949)+(focus==Focus::Replace ? l.px(137) : 0),panel.y+l.px(273));
    return;
    }

  if(pageOth==nullptr)
    return;
  const auto name = chest!=nullptr ? chest->displayName() : (trader!=nullptr ? trader->displayName() : std::string_view());
  auto counter = [&](const Page& page, const PageLocal& sel, int x, int cy) {
    const size_t size = page.size();
    drawLabel(p,x,cy,string_frm(int(size==0 ? 0 : std::min(sel.sel,size-1)+1),"/",int(size)),Text,32);
    };

  if(state==State::Ransack) {
    const size_t rows  = rowsCount();
    const Rect   panel = l.rect(1814,268,LootW,431+CellStep*float(rows-1));
    if(back) {
      drawPanel(p,panel);
      drawTitle(p,panel,name);
      counter(*pageOth,pageLocal[0],panel.x+l.px(60),panel.y+l.px(110));
      const int y = panel.y+l.px(135+CellStep*float(rows)+22);
      drawDivider(p,panel.x+l.px(133),panel.x+panel.w-l.px(133),y,false);
      static const std::string all = ru("Забрать всё"), r = "R", y2 = "Y";
      const int cy = y+l.px(60), sz = l.px(38);
      const int tw = drawLabel(p,panel.x+panel.w/2+sz/2,cy,all,Text,32,AlignHCenter);
      const int bx = panel.x+panel.w/2+sz/2-tw/2-l.px(12)-sz;
      if(padActive && padSony) {
        icons.draw(p,InventoryIcons::PadTriangle,Rect(bx,cy-sz/2,sz,sz),Text);
        } else {
        drawFrame(p,Rect(bx,cy-sz/2,sz,sz),Text,std::max(1,l.px(2)));
        drawLabel(p,bx+sz/2,cy,padActive ? y2 : r,Cream,28,AlignHCenter);
        }
      }
    drawGrid(p,pass,*pageOth,pageLocal[0],panel.x+l.px(60),panel.y+l.px(135),rows);
    if(back)
      drawCard(p,panel.x-l.px(CardW+35),panel.y);
    return;
    }

  // chest or trade
  const Rect left = l.rect(70,150,PanelW,CompactH), right = l.rect(1578,150,PanelW,CompactH);
  for(int i=0; i<2; ++i) {
    const Rect& panel = i==0 ? left : right;
    auto&       page  = i==0 ? *pageOth : *pagePl;
    if(back) {
      drawPanel(p,panel);
      p.setBrush(Strip);
      p.drawRect(panel.x+l.px(2),panel.y+l.px(110),panel.w-l.px(4),l.px(920));
      drawTitle(p,panel,i==0 ? std::string(name) : panelTitle());
      if(i==0)
        counter(page,pageLocal[0],panel.x+l.px(93),panel.y+l.px(148)); else
        drawStats(p,panel.x+l.px(93),panel.x+l.px(820),panel.y+l.px(148));
      drawDivider(p,panel.x+l.px(81),panel.x+panel.w-l.px(81),panel.y+l.px(1030),false);
      }
    drawGrid(p,pass,page,pageLocal[i],panel.x+l.px(GridX),panel.y+l.px(190),5);
    }
  if(back) {
    drawTabs(p,right.x-l.px(TabSize+17),right.y+l.px(114));
    drawCard(p,left.x+left.w+l.px(28),left.y);
    }
  }
