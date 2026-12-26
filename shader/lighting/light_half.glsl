#ifndef LIGHT_HALF_GLSL
#define LIGHT_HALF_GLSL

// Half-resolution pixel is evaluated at top-left full-resolution pixel of 2x2 block
ivec2 halfToFull(ivec2 at, ivec2 fullSize) {
  return min(at*2, fullSize-ivec2(1));
  }

#endif
