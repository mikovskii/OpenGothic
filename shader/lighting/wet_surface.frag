#version 460
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"
#include "common.glsl"

// Wet surfaces in the rain. First pass darkens the albedo, second one (GLOSS) adds the reflection of the sky.
// The roof map is a depth map rendered straight from above: it keeps floors dry under roofs
// and tells, if a reflected ray hits a building instead of the sky.

layout(location = 0) out vec4 outColor;

layout(push_constant, std430) uniform Push {
  vec3  roofCenter;
  float roofSize;    // half of the width
  float roofDepth;
  float wetness;
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D  zbuffer;
layout(binding = 2) uniform usampler2D gbufNormal;
layout(binding = 3) uniform sampler2D  roofMap;
#if defined(GLOSS)
layout(binding = 4) uniform sampler2D  gbufDiffuse;
layout(binding = 5) uniform sampler2D  skyLUT;
#endif

vec3 roofPos(vec3 pos) {
  const vec3 d = pos - push.roofCenter;
  return vec3(vec2(d.x,d.z)/push.roofSize*0.5+0.5, d.y/push.roofDepth+0.5);
  }

// Part of the sky above the point, that is not covered: 1 is open air.
float openSky(vec3 pos, vec3 normal) {
  const float bias  = 30.0/push.roofDepth;
  // walls are looked up in front of them: a wall is always under its own top
  const vec3  p     = roofPos(pos + vec3(normal.x,0,normal.z)*35.0);
  const vec2  edge  = abs(p.xy-0.5)*2.0;
  const float fade  = smoothstep(0.85, 0.98, max(edge.x,edge.y));
  if(fade>=1.0)
    return 1.0;

  const vec2  texel = 1.0/vec2(textureSize(roofMap,0));
  float open = 0;
  for(int i=0; i<4; ++i) {
    const vec2 uv = p.xy + (vec2(i&1,i>>1)*3.0-1.5)*texel;
    const vec2 m  = fract(uv/texel - 0.5);
    const vec4 s  = step(textureGather(roofMap,uv), vec4(p.z+bias));
    const vec2 r  = mix(s.wz, s.xy, m.y);
    open += mix(r.x, r.y, m.x);
    }
  return mix(open/4.0, 1.0, fade);
  }

float hash(vec2 p) {
  return fract(sin(dot(p, vec2(12.9898,78.233)))*43758.5453);
  }

float noise(vec2 p) {
  const vec2 i = floor(p);
  const vec2 f = smoothstep(0.0, 1.0, fract(p));
  return mix(mix(hash(i),           hash(i+vec2(1,0)), f.x),
             mix(hash(i+vec2(0,1)), hash(i+vec2(1,1)), f.x), f.y);
  }

#if defined(GLOSS)
// Same map as a height field: 1, if the ray reaches the sky.
float rayToSky(vec3 pos, vec3 dir, float jitter) {
  float len = 60.0*(1.0+jitter);
  float vis = 1.0;
  for(int i=0; i<10; ++i) {
    const vec3 p = roofPos(pos + dir*len);
    if(any(lessThan(p,vec3(0))) || any(greaterThan(p,vec3(1))))
      break;
    const float top = textureLod(roofMap,p.xy,0).r;
    vis = min(vis, 1.0 - smoothstep(0.0, 0.15*len/push.roofDepth, top-p.z));
    len *= 1.6;
    }
  return vis;
  }
#endif

void main() {
  const ivec2 frag = ivec2(gl_FragCoord.xy);
  const float z    = texelFetch(zbuffer, frag, 0).r;
  if(z==1.0)
    discard;

  const vec3 normal = normalFetch(gbufNormal, frag);
  const vec4 pos4   = scene.viewProjectInv*vec4((gl_FragCoord.xy*scene.screenResInv)*2.0-1.0, z, 1.0);
  const vec3 pos    = pos4.xyz/pos4.w;

  const float up  = smoothstep(-0.2, 0.7, normal.y);
  float       wet = push.wetness*mix(0.35, 1.0, up);
  wet *= openSky(pos, normal);
  if(wet<=0.002)
    discard;

  // some places are wet sooner and dry later
  const float spots = noise(pos.xz*0.006)*0.65 + noise(pos.xz*0.021)*0.35;

#if defined(GLOSS)
  const vec4 diff = texelFetch(gbufDiffuse, frag, 0);
  if((int(diff.a*255.0+0.5) & ((1 << 2) | (1 << 4)))!=0)
    discard; // leaves and grass have no plain surface, people should not shine

  const vec3 view = normalize(pos - scene.camPos);
  vec3       refl = reflect(view, normal);
  refl.y = max(refl.y, 0.02);
  refl   = normalize(refl);

  const float cosV    = clamp(-dot(view,normal), 0.0, 1.0);
  const float film    = smoothstep(0.35, 0.95, wet + (spots-0.5)*0.5);
  const float fresnel = 0.03 + 0.97*pow(1.0-cosV, 4.0);
  const float vis     = rayToSky(pos + normal*10.0, refl, interleavedGradientNoise(gl_FragCoord.xy));

  vec3 sky = textureSkyLUT(skyLUT, vec3(0,RPlanet,0), refl, scene.sunDir) * scene.GSunIntensity * scene.exposure;
  sky *= mix(0.12, 1.0, vis) * (1.0+scene.overcast); // under clouds the reflection is all the light there is

  // keeps the pattern of the ground visible under the reflection
  const float detail = 0.4 + 1.2*dot(diff.rgb, vec3(0.2125, 0.7154, 0.0721));
  outColor = vec4(sky*fresnel*film*up*detail, 0.0);
#else
  const float dark = clamp(wet*(0.8+0.4*spots), 0.0, 1.0);
  outColor = vec4(vec3(mix(1.0, 0.68, dark)), 1.0);
#endif
  }
