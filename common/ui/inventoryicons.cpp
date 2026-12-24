#include "inventoryicons.h"

#include <Tempest/Pixmap>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>

#include "game/constants.h"
#include "resources.h"

using namespace Tempest;

// Shapes are described on a 32x32 field.
namespace {
struct Pt { float x, y; };

bool poly(Pt p, std::initializer_list<Pt> v) {
  bool in = false;
  auto b  = std::prev(v.end());
  for(auto a=v.begin(); a!=v.end(); b=a++)
    if((a->y>p.y)!=(b->y>p.y) && p.x<(b->x-a->x)*(p.y-a->y)/(b->y-a->y)+a->x)
      in = !in;
  return in;
  }

bool circle(Pt p, float x, float y, float r) {
  return (p.x-x)*(p.x-x)+(p.y-y)*(p.y-y)<=r*r;
  }

bool ring(Pt p, float x, float y, float r, float inner) {
  return circle(p,x,y,r) && !circle(p,x,y,inner);
  }

bool rect(Pt p, float x0, float y0, float x1, float y1) {
  return x0<=p.x && p.x<=x1 && y0<=p.y && p.y<=y1;
  }

bool line(Pt p, Pt a, Pt b, float width) {
  const float dx = b.x-a.x, dy = b.y-a.y;
  const float t  = std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/(dx*dx+dy*dy),0.f,1.f);
  return circle(p,a.x+dx*t,a.y+dy*t,width*0.5f);
  }

bool shape(InventoryIcons::Icon icon, Pt p) {
  using I = InventoryIcons;
  switch(icon) {
    case I::All:
      return rect(p,5,5,14.5f,14.5f) || rect(p,17.5f,5,27,14.5f) || rect(p,5,17.5f,14.5f,27) || rect(p,17.5f,17.5f,27,27);
    case I::Combat:
      return poly(p,{{9.5f,19.5f},{23,5},{28,4},{27,9},{12.5f,22.5f}}) || line(p,{7,17},{15,25},2.6f) ||
             line(p,{5.5f,26.5f},{10,22},3.2f);
    case I::Armor:
      return poly(p,{{16,3},{25,8},{26,28},{18.5f,28},{18.5f,18},{22.5f,18},{22.5f,14},{9.5f,14},{9.5f,18},
                     {13.5f,18},{13.5f,28},{6,28},{7,8}});
    case I::Rune:
      return circle(p,22,10,5.5f) || poly(p,{{15,8},{17.5f,14},{5,27}}) || poly(p,{{18.5f,15.5f},{24,17},{9,28}});
    case I::Magic:
      return ring(p,16,20,9,6) || poly(p,{{16,2.5f},{21.5f,7.5f},{16,13},{10.5f,7.5f}});
    case I::Food:
      return circle(p,12.5f,19.5f,7.5f) || circle(p,19.5f,19.5f,7.5f) || line(p,{16,13},{17.5f,6},2) ||
             poly(p,{{18,8.5f},{21,4},{27,3.5f},{24,8.5f}});
    case I::Potion:
      return circle(p,16,20,8.5f) || rect(p,13,7.5f,19,14) || rect(p,11.5f,3.5f,20.5f,6);
    case I::Docs:
      return rect(p,7,4,25,28) && !rect(p,10.5f,9,21.5f,11) && !rect(p,10.5f,15,21.5f,17) && !rect(p,10.5f,21,18,23);
    case I::Other:
      return circle(p,16,20.5f,8.5f) || poly(p,{{10.5f,4},{21.5f,4},{18.5f,9},{13.5f,9}}) ||
             poly(p,{{13.5f,10.5f},{18.5f,10.5f},{24,18},{8,18}});
    case I::Strength:
      return rect(p,3,12,6,20) || rect(p,7,8,12,24) || rect(p,12,14.5f,20,17.5f) || rect(p,20,8,25,24) || rect(p,26,12,29,20);
    case I::Dexterity:
      return ring(p,16,16,13,10.8f) || ring(p,16,16,8,5.8f) || circle(p,16,16,2.8f);
    case I::Gold: {
      const float dx = (p.x-16)/11;
      if(std::abs(dx)>1)
        return false;
      const float edge = 4.5f*std::sqrt(1-dx*dx);
      if(std::abs(p.y-9)<=edge)
        return true;
      const float y = p.y-9-edge;
      return y>=0 && y<=17 && std::fmod(y,5.6f)>=1.5f;
      }
    case I::PadCross:
      return ring(p,16,16,14.5f,12.7f) || line(p,{11,11},{21,21},2.2f) || line(p,{21,11},{11,21},2.2f);
    case I::PadCircle:
      return ring(p,16,16,14.5f,12.7f) || ring(p,16,16,7,4.8f);
    case I::PadSquare:
      return ring(p,16,16,14.5f,12.7f) || (rect(p,10,10,22,22) && !rect(p,12,12,20,20));
    case I::PadTriangle:
      return ring(p,16,16,14.5f,12.7f) || line(p,{16,8.5f},{23,20},2) || line(p,{23,20},{9,20},2) || line(p,{9,20},{16,8.5f},2);
    case I::Count:
      break;
    }
  return false;
  }
}

InventoryIcons::Icon InventoryIcons::forCategory(int32_t flags) {
  if(flags==0)
    return All;
  auto has = [flags](uint32_t f) { return (uint32_t(flags)&f)!=0; };
  if(has(ITM_CAT_NF|ITM_CAT_FF|ITM_CAT_MUN))
    return Combat;
  if(has(ITM_CAT_ARMOR))
    return Armor;
  if(has(ITM_CAT_RUNE))
    return Rune;
  if(has(ITM_CAT_MAGIC))
    return Magic;
  if(has(ITM_CAT_FOOD))
    return Food;
  if(has(ITM_CAT_POTION))
    return Potion;
  if(has(ITM_CAT_DOCS))
    return Docs;
  return Other;
  }

void InventoryIcons::draw(Painter& p, Icon icon, const Rect& at, const Color& color) {
  if(icon>=Count)
    return;
  static constexpr uint32_t Size = 64, Sub = 4;
  auto& t = tex[icon];
  if(t.isEmpty()) {
    Pixmap pm(Size,Size,TextureFormat::RGBA8);
    auto*  px = reinterpret_cast<uint8_t*>(pm.data());
    for(uint32_t y=0; y<Size; ++y)
      for(uint32_t x=0; x<Size; ++x, px+=4) {
        uint32_t hit = 0;
        for(uint32_t i=0; i<Sub*Sub; ++i) {
          const Pt at = {(float(x)+(float(i%Sub)+0.5f)/Sub)*32.f/Size, (float(y)+(float(i/Sub)+0.5f)/Sub)*32.f/Size};
          hit += shape(icon,at) ? 1 : 0;
          }
        px[0] = px[1] = px[2] = 255;
        px[3] = uint8_t(hit*255/(Sub*Sub));
        }
    t = Resources::loadTexturePm(pm);
    }
  p.setBrush(Brush(t,color,PaintDevice::Alpha,ClampMode::ClampToEdge));
  p.drawRect(at.x,at.y,at.w,at.h, 0,0,t.w(),t.h());
  }
