#pragma once

#include <cstdint>
#include <vector>

// Enlarge an RGBA8 glyph atlas `scale` times and rebuild smooth letter outlines.
// Bitmap fonts of the game are drawn for 800x600 and blur when Retina stretches them.
// `sigma` is the blur in source pixels: it has to hide pixel steps, but keep thin strokes.
std::vector<uint8_t> upscaleFontAtlas(const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t scale, float sigma);
