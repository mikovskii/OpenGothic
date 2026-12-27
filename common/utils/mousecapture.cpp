#include "mousecapture.h"

#include <Tempest/Platform>

// macOS: mousecapture.mm
#if !defined(__OSX__)
using namespace Tempest;

bool  MouseCapture::isSupported()                { return false; }
bool  MouseCapture::isFocused(SystemApi::Window*) { return true; }
bool  MouseCapture::isInside(SystemApi::Window*)  { return true; }
bool  MouseCapture::isFreeRequested()            { return false; }
void  MouseCapture::set(bool)                   {}
bool  MouseCapture::isCaptured()                 { return false; }
Point MouseCapture::eventDelta(SystemApi::Window*) { return Point(); }
std::vector<MouseCapture::ModifierKey> MouseCapture::releasedModifiers() { return {}; }
#endif
