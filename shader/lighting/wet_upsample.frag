#version 460
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "lighting/light_half.glsl"
#include "scene.glsl"
#include "common.glsl"

// Upsampling of half-resolution reflections of wet_surface.frag, same way as in light_upsample.frag.
// The texture is applied here, in full resolution.

layout(location = 0) out vec4 outColor;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding  = 1) uniform texture2D  gbufDiffuse;
layout(binding  = 2) uniform utexture2D gbufNormal;
layout(binding  = 3) uniform texture2D  depth;
layout(binding  = 4) uniform texture2D  wetHalf;

vec3 positionLwc(ivec2 at, float z, ivec2 size) {
  const vec2 scr = ((vec2(at)+0.5)/vec2(size))*2.0-1.0;
  const vec4 pos = scene.viewProjectLwcInv*vec4(scr,z,1.0);
  return pos.xyz/pos.w;
  }

void main() {
  const ivec2 frag     = ivec2(gl_FragCoord.xy);
  const ivec2 fullSize = textureSize(depth,0);
  const ivec2 halfSize = textureSize(wetHalf,0);
  const float z        = texelFetch(depth, frag, 0).x;
  if(z==1.0)
    discard;

  const ivec2 base   = frag/2;

  vec4 any = vec4(0);
  for(int i=0; i<4; ++i)
    any = max(any, texelFetch(wetHalf, min(base+ivec2(i&1, i>>1), halfSize-ivec2(1)), 0));
  if(max(any.r,max(any.g,any.b))<=0.0)
    discard;

  const vec4 diff = texelFetch(gbufDiffuse, frag, 0);
  if((int(diff.a*255.0+0.5) & ((1 << 2) | (1 << 4)))!=0)
    discard; // same as in wet_surface.frag

  const vec2  f      = vec2(frag & 1)*0.5;
  const vec3  normal = normalFetch(gbufNormal, frag);
  const vec3  pos    = positionLwc(frag, z, fullSize);
  // surface tolerance, in centimeters: grows with distance along with size of a pixel
  const float tol    = 2.0 + 0.004*length(pos);

  vec4  sum       = vec4(0);
  float sumW      = 0;
  vec4  best      = vec4(0);
  float bestError = 1e30;

  for(int i=0; i<4; ++i) {
    const ivec2 off  = ivec2(i&1, i>>1);
    const ivec2 at   = min(base+off, halfSize-ivec2(1));
    const ivec2 src  = halfToFull(at, fullSize);
    const vec4  smpl = texelFetch(wetHalf, at, 0);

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

  const vec4  wet   = sumW>0.01 ? sum/sumW : best;
  // bright and dark places of the texture stay visible in the glint
  const float lum   = dot(diff.rgb, vec3(0.2125, 0.7154, 0.0721));
  const vec3  paint = diff.rgb/max(lum,0.02) * mix(0.35, 1.5, smoothstep(0.02, 0.35, lum));
  outColor = vec4(wet.rgb*mix(vec3(1), paint, mix(0.75, 0.2, wet.a)), 0.0); // murky water hides the ground
  }
