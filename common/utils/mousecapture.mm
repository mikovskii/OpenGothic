#include "mousecapture.h"

#include <Tempest/Platform>

#if defined(__OSX__)
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include <cmath>

using namespace Tempest;

static bool   captured = false;
static int    hideCount = 0;
static double restX = 0, restY = 0;

static bool isCursorVisible() {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  return CGCursorIsVisible();
#pragma clang diagnostic pop
  }

static void release() {
  if(!captured)
    return;
  captured = false;
  CGAssociateMouseAndMouseCursorPosition(true);
  for(; hideCount>0; --hideCount)
    CGDisplayShowCursor(kCGNullDirectDisplay);
  }

static void watchFocus() {
  // The game isn't ticked, while its window is covered: give the mouse back at once
  static dispatch_once_t once;
  dispatch_once(&once, ^{
    auto* center = [NSNotificationCenter defaultCenter];
    for(NSNotificationName i in @[NSApplicationDidResignActiveNotification, NSApplicationWillTerminateNotification,
                                  NSWindowDidResignKeyNotification])
      [center addObserverForName:i object:nil queue:nil usingBlock:^(NSNotification*) { release(); }];
    });
  }

bool MouseCapture::isSupported() {
  return true;
  }

bool MouseCapture::isFocused(SystemApi::Window* w) {
  NSWindow* wnd = reinterpret_cast<NSWindow*>(w);
  return [NSApp isActive] && [wnd isKeyWindow];
  }

bool MouseCapture::isInside(SystemApi::Window* w) {
  NSWindow* wnd  = reinterpret_cast<NSWindow*>(w);
  NSView*   view = [wnd contentView];
  return NSPointInRect([view convertPoint:[wnd mouseLocationOutsideOfEventStream] fromView:nil], [view bounds]);
  }

bool MouseCapture::isFreeRequested() {
  const NSEventModifierFlags mask = NSEventModifierFlagCommand | NSEventModifierFlagShift;
  return ([NSEvent modifierFlags] & mask)==mask;
  }

void MouseCapture::set(bool c) {
  if(!c) {
    release();
    return;
    }

  if(!captured) {
    watchFocus();
    captured = true;
    restX    = 0;
    restY    = 0;
    CGAssociateMouseAndMouseCursorPosition(false);
    }
  // The system can show the cursor again, for example after a change of the window mode
  if(isCursorVisible() && hideCount<16) {
    CGDisplayHideCursor(kCGNullDirectDisplay);
    ++hideCount;
    }
  }

bool MouseCapture::isCaptured() {
  return captured;
  }

Tempest::Point MouseCapture::eventDelta(SystemApi::Window* w) {
  NSEvent* e = [NSApp currentEvent];
  if(!captured || e==nil)
    return Tempest::Point();
  switch([e type]) {
    case NSEventTypeMouseMoved:
    case NSEventTypeLeftMouseDragged:
    case NSEventTypeRightMouseDragged:
    case NSEventTypeOtherMouseDragged:
      break;
    default:
      return Tempest::Point();
    }
  const double scale = [reinterpret_cast<NSWindow*>(w) backingScaleFactor];
  restX += [e deltaX]*scale;
  restY += [e deltaY]*scale;
  const Tempest::Point ret(int(std::trunc(restX)), int(std::trunc(restY)));
  restX -= ret.x;
  restY -= ret.y;
  return ret;
  }

std::vector<MouseCapture::ModifierKey> MouseCapture::releasedModifiers() {
  static const struct { NSEventModifierFlags flag; ModifierKey left, right; } keys[] = {
    {NSEventModifierFlagShift,   {Event::K_LShift,  kVK_Shift},  {Event::K_RShift,  kVK_RightShift}},
    {NSEventModifierFlagControl, {Event::K_LControl,kVK_Control},{Event::K_RControl,kVK_RightControl}},
    {NSEventModifierFlagOption,  {Event::K_LAlt,    kVK_Option}, {Event::K_RAlt,    kVK_RightOption}},
    {NSEventModifierFlagCommand, {Event::K_LCommand,kVK_Command},{Event::K_RCommand,kVK_RightCommand}},
    };
  const auto flags = [NSEvent modifierFlags];
  std::vector<ModifierKey> ret;
  for(auto& i:keys)
    if((flags & i.flag)==0) {
      ret.push_back(i.left);
      ret.push_back(i.right);
      }
  return ret;
  }
#endif
