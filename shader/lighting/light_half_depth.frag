#version 460
#extension GL_GOOGLE_include_directive          : enable
#extension GL_EXT_samplerless_texture_functions : enable

#include "lighting/light_half.glsl"

// Depth of the pixel, that represents 2x2 block in half-resolution lighting

layout(location = 0) out vec4 outColor;

layout(binding = 0) uniform texture2D depth;

void main() {
  outColor     = vec4(0);
  gl_FragDepth = texelFetch(depth, halfToFull(ivec2(gl_FragCoord.xy), textureSize(depth,0)), 0).x;
  }
