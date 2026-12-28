#version 450

#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable
#extension GL_EXT_control_flow_attributes : enable

#include "common.glsl"
#include "upscale/lanczos.glsl"

layout(binding = 0) uniform sampler2D src;
#if !defined(LANCZOS)
layout(binding = 1) uniform sampler2D upscaled;
#endif

layout(location = 0) in  vec2 uv;
layout(location = 0) out vec4 outColor;

void main() {
#if defined(LANCZOS)
  outColor = vec4(clamp(lanczosUpscale(src, uv), vec3(0), vec3(1)), 1.0);
#else
  // MetalFX sharpens the image: good for the edges, but plaster and stone turn into grain.
  // Fine texture is softened to the look of the full resolution, edges are kept.
  const vec3  base   = textureLod(src, uv, 0).rgb;
  const vec3  detail = texelFetch(upscaled, ivec2(gl_FragCoord.xy), 0).rgb - base;
  const float edge   = smoothstep(0.04, 0.16, max(abs(detail.r), max(abs(detail.g), abs(detail.b))));
  outColor = vec4(base + detail*mix(0.45, 1.0, edge), 1.0);
#endif
  }
