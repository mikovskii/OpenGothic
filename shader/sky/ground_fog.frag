#version 460
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable
#extension GL_EXT_samplerless_texture_functions : enable

#include "scene.glsl"
#include "common.glsl"

// Fog above the low ground and fog of the zones, in 1/3 of the resolution. Shadows of trees make the sun shafts.
// GROUND_FOG_BLUR removes the noise of the ray march, GROUND_FOG_APPLY spreads the result over the full resolution.

layout(location = 0) out vec4 outColor;

const int FogScale = 3; // same as in Renderer::drawGroundFog

#if defined(GROUND_FOG_BLUR)
layout(binding = 0) uniform sampler2D fogHalf;
layout(binding = 1) uniform sampler2D fogDepth;

void main() {
  const ivec2 at   = ivec2(gl_FragCoord.xy);
  const ivec2 size = textureSize(fogHalf,0);
  const float z    = texelFetch(fogDepth,at,0).r;

  // 4x4 pixels: the noise repeats with this step
  vec4  sum = vec4(0);
  float w   = 0;
  for(int i=0; i<16; ++i) {
    const ivec2 p  = clamp(at+ivec2(i&3,i>>2)-ivec2(2), ivec2(0), size-1);
    const float zi = texelFetch(fogDepth,p,0).r;
    const float wi = 1.0/(0.01 + abs(zi-z)/min(z,zi));
    sum += texelFetch(fogHalf,p,0)*wi;
    w   += wi;
    }
  outColor = sum/w;
  }
#elif defined(GROUND_FOG_APPLY)
layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D zbuffer;
layout(binding = 2) uniform sampler2D fogHalf;
layout(binding = 3) uniform sampler2D fogDepth;

void main() {
  const ivec2 at   = ivec2(gl_FragCoord.xy);
  const ivec2 size = textureSize(fogHalf,0);
  const float z    = linearDepth(texelFetch(zbuffer,at,0).r, scene.clipInfo);
  const vec2  f    = vec2(at%FogScale)/float(FogScale);

  vec4  sum = vec4(0);
  float w   = 0;
  for(int i=0; i<4; ++i) {
    const ivec2 d  = ivec2(i&1,i>>1);
    const ivec2 p  = min(at/FogScale + d, size-1);
    const vec2  k  = mix(1.0-f, f, vec2(d));
    const float zi = texelFetch(fogDepth,p,0).r;
    const float wi = (k.x*k.y+0.001)/(0.001 + abs(zi-z)/min(z,zi));
    sum += texelFetch(fogHalf,p,0)*wi;
    w   += wi;
    }
  outColor = sum/w;
  }
#else
layout(location = 1) out float outDepth;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D zbuffer;

layout(push_constant, std430) uniform Push {
  vec3  zoneColor;
  float zone;     // extinction per centimeter
  vec2  origin;
  float cellInv;
  float ground;   // [0..1]
  ivec2 dim;
  float zoneTint;
  float zoneSky;
  } push;

layout(binding = 2) uniform sampler2D textureSm1;
layout(binding = 3, std430) readonly buffer Map { vec2 cells[]; };
layout(binding = 4) uniform texture2D irradiance;
layout(binding = 5) uniform sampler2D cloudsNoise; // g - pattern, which repeats without seams

const float FogHeight = 360.0;
const float FogDist   = 30000.0;
const float FogMax    = 1.0/2600.0; // extinction per centimeter in the thickest place
const float Albedo    = 2.5;        // white is brighter than one, see textureAlbedo

vec2 cellAt(ivec2 p) {
  p = clamp(p, ivec2(0), push.dim-1);
  return cells[p.y*push.dim.x + p.x];
  }

float groundFog(vec3 pos) {
  const vec2  p = (pos.xz-push.origin)*push.cellInv - 0.5;
  const ivec2 i = ivec2(floor(p));
  if(any(lessThan(i,ivec2(0))) || any(greaterThanEqual(i,push.dim-1)))
    return 0;
  const vec2 f = p-vec2(i);
  const vec2 a = cellAt(i), b = cellAt(i+ivec2(1,0)), c = cellAt(i+ivec2(0,1)), d = cellAt(i+ivec2(1,1));
  // cells without the ground have no height to mix with
  const vec4 w = vec4((1.0-f.x)*(1.0-f.y), f.x*(1.0-f.y), (1.0-f.x)*f.y, f.x*f.y) * step(0.0001, vec4(a.y,b.y,c.y,d.y));
  const float ws = w.x+w.y+w.z+w.w;
  if(ws<=0.0)
    return 0;
  const vec2  cell = a*w.x + b*w.y + c*w.z + d*w.w;
  const float h    = pos.y - cell.x/ws;
  // nothing in caves and cellars
  const float v    = exp(-max(h,0.0)/FogHeight) * smoothstep(-700.0, -300.0, h);
  if(v<0.01)
    return 0;
  const vec2  wind = vec2(1.0,0.6)*float(scene.tickCount32%6000000u)*0.024;
  // skewed by the height, so one layer of the pattern is enough
  const float n    = textureLod(cloudsNoise, (pos.xz - wind + pos.y*vec2(0.9,0.5))/15600.0, 0).g;
  return cell.y*v*smoothstep(0.25, 0.72, n)*1.3;
  }

float sunVisibility(vec3 pos) {
  const vec4 p  = scene.viewShadow[1]*vec4(pos,1);
  const vec3 sh = p.xyz/p.w;
  if(abs(sh.x)>=1.0 || abs(sh.y)>=1.0)
    return 1.0;
  return textureLod(textureSm1, sh.xy*0.5+0.5, 0).r<sh.z ? 1.0 : 0.0;
  }

vec3 grey(vec3 c, float k) {
  return mix(c, vec3(dot(c, vec3(0.2125, 0.7154, 0.0721))), k);
  }

float phase(float c, float g) {
  return (1.0-g*g)/(4.0*M_PI*pow(max(1.0+g*g-2.0*g*c, 0.001), 1.5));
  }

void main() {
  const ivec2 full  = textureSize(zbuffer,0);
  const ivec2 at    = min(ivec2(gl_FragCoord.xy)*FogScale, full-1);
  const float depth = texelFetch(zbuffer,at,0).r;
  const vec2  ndc   = (vec2(at)+0.5)/vec2(full)*2.0-1.0;

  vec4 far = scene.viewProjectInv*vec4(ndc, min(depth,0.99999), 1.0);
  far.xyz /= far.w;
  const vec3  view  = normalize(far.xyz-scene.camPos);
  const bool  isSky = depth>=1.0;
  const float dist  = isSky ? FogDist*4.0 : length(far.xyz-scene.camPos);

  // 4x4 pattern, see GROUND_FOG_BLUR
  const ivec2 px     = ivec2(gl_FragCoord.xy)&3;
  const int   bx     = px.x^px.y;
  const float jitter = (float(((bx&1)<<3) | ((px.y&1)<<2) | (bx&2) | ((px.y&2)>>1))+0.5)/16.0;

  const float cosSun   = dot(view, scene.sunDir);
  // The sun only lifts the fog a little: a bright white wall does not fit to the gloomy game.
  const vec3  sun      = grey(scene.sunColor, 0.4)*(phase(cosSun,0.45)*0.35 + phase(cosSun,0.0)*0.25) * (1.0-0.8*scene.overcast);
  // light of the sky from all sides
  vec3 skyLight = vec3(0);
  for(int i=0; i<6; ++i)
    skyLight += texelFetch(irradiance, ivec2(i%3,i/3), 0).rgb/6.0;
  const vec3  ambient  = grey(scene.ambient + skyLight*0.8, 0.4) + NightAmbient*Fd_Lambert*0.35;
  const vec3  zoneTint = mix(vec3(1), grey(push.zoneColor, 0.25), push.zoneTint);
  // without fadeOutSky the zone hides only the horizon
  const float zoneExt  = push.zone * (isSky ? max(push.zoneSky, 1.0-smoothstep(0.0,0.35,view.y)) : 1.0);

  const int steps = 10;
  const float len = min(dist,FogDist);

  vec3  light = vec3(0);
  float tr    = 1.0;
  float prev  = 0.0;
  for(int i=0; i<steps; ++i) {
    // denser near the camera
    const float t0 = float(i+1)/float(steps);
    const float t1 = (float(i)+jitter)/float(steps);
    const float to = len*t0*t0;
    const float dt = to-prev;
    const vec3  p  = scene.camPos + view*len*t1*t1;
    prev = to;

    const float g   = push.ground>0.0 ? groundFog(p)*push.ground*FogMax : 0.0;
    const float ext = g + zoneExt;
    if(ext<=0.0)
      continue;
    const vec3  tint = (vec3(g) + zoneTint*zoneExt)/ext;
    const float s    = exp(-ext*dt);
    light += tr*(1.0-s)*tint*(sun*sunVisibility(p) + ambient);
    tr    *= s;
    }

  if(zoneExt>0.0 && dist>FogDist) {
    const float s = exp(-zoneExt*(dist-FogDist));
    light += tr*(1.0-s)*zoneTint*(sun*0.5 + ambient);
    tr    *= s;
    }

  outDepth = linearDepth(depth, scene.clipInfo);
  outColor = vec4(light*Albedo*scene.exposure, 1.0-tr);
  }
#endif
