#version 460
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "lighting/light_half.glsl"
#include "lighting/tonemapping.glsl"
#include "scene.glsl"
#include "common.glsl"

// Upsampling of half-resolution point lights: only samples of the same surface are used,
// so light doesn't leak over silhouettes.

layout(location = 0) out vec4 outColor;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding  = 1) uniform texture2D  gbufDiffuse;
layout(binding  = 2) uniform utexture2D gbufNormal;
layout(binding  = 3) uniform texture2D  depth;
layout(binding  = 4) uniform texture2D  lightHalf;

vec3 positionLwc(ivec2 at, float z, ivec2 size) {
  const vec2 scr = ((vec2(at)+0.5)/vec2(size))*2.0-1.0;
  const vec4 pos = scene.viewProjectLwcInv*vec4(scr,z,1.0);
  return pos.xyz/pos.w;
  }

void main() {
  const ivec2 frag     = ivec2(gl_FragCoord.xy);
  const ivec2 fullSize = textureSize(depth,0);
  const ivec2 halfSize = textureSize(lightHalf,0);
  const float z        = texelFetch(depth, frag, 0).x;
  if(z==1.0)
    discard;

  const ivec2 base   = frag/2;
  const vec2  f      = vec2(frag & 1)*0.5;
  const vec3  normal = normalFetch(gbufNormal, frag);
  const vec3  pos    = positionLwc(frag, z, fullSize);
  // surface tolerance, in centimeters: grows with distance along with size of a pixel
  const float tol    = 2.0 + 0.004*length(pos);

  vec3  sum       = vec3(0);
  float sumW      = 0;
  vec3  best      = vec3(0);
  float bestError = 1e30;

  for(int i=0; i<4; ++i) {
    const ivec2 off  = ivec2(i&1, i>>1);
    const ivec2 at   = min(base+off, halfSize-ivec2(1));
    const ivec2 src  = halfToFull(at, fullSize);
    const vec3  smpl = texelFetch(lightHalf, at, 0).rgb;

    const vec3  n     = normalFetch(gbufNormal, src);
    const vec3  p     = positionLwc(src, texelFetch(depth, src, 0).x, fullSize);
    const float plane = abs(dot(p-pos, normal))/tol;
    const float slope = max(1.0-dot(n,normal), 0.0);

    const vec2  bl = mix(vec2(1)-f, f, vec2(off));
    const float w  = bl.x*bl.y*max(1.0-plane, 0.0)*max(1.0-2.0*slope, 0.0);
    sum  += smpl*w;
    sumW += w;

    const float error = plane + 4.0*slope;
    if(error<bestError) {
      bestError = error;
      best      = smpl;
      }
    }

  const vec3 light  = sumW>0.01 ? sum/sumW : best;
  const vec3 linear = textureAlbedo(texelFetch(gbufDiffuse, frag, 0).rgb);
  outColor = vec4(linear*light, 0.0);
  }
