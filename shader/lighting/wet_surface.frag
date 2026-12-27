#version 460
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "lighting/rt/rt_common.glsl"
#include "scene.glsl"
#include "common.glsl"

// Wet surfaces in the rain. First pass darkens the albedo, second one (GLOSS) adds the reflections
// of the sky and of the lamps.
// The roof map is a depth map rendered straight from above: it keeps floors dry under roofs
// and tells, if a reflected ray hits a building instead of the sky.

layout(location = 0) out vec4 outColor;

layout(push_constant, std430) uniform Push {
  vec3  roofCenter;
  float roofSize;    // half of the width
  float roofDepth;
  float wetness;
  uint  numLights;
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
layout(binding = 12, std430) readonly buffer SsboLighting {
  LightSource lights[]; // the nearest ones
  };
#endif

#include "lighting/wet_common.glsl"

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

#if defined(GLOSS)
// A lamp behind a wall or a roof has no reflection.
bool isHidden(vec3 pos, vec3 dir, float dist) {
#if defined(RAY_QUERY)
  const float rayDistance = dist*0.97 - 10.0; // the light can be inside of the lamp
  if(rayDistance<=0)
    return false;
  rayQueryEXT rayQuery;
  rayQueryInitializeEXT(rayQuery, topLevelAS, RayFlagsShadow, CM_ShadowCaster, pos, 0.0, dir, rayDistance);
  rayQueryProceedShadow(rayQuery);
  return rayQueryGetIntersectionTypeEXT(rayQuery, true)!=gl_RayQueryCommittedIntersectionNoneEXT;
#else
  const float r = 30.0/(2.0*push.roofSize);
  for(int i=1; i<=8; ++i) {
    const float t = dist*float(i)/9.0;
    if(dist-t<150.0)
      break; // lamps hang under eaves
    // the map has no gap under masts, ropes and beams: only things wider than half a meter count
    const vec3 p = roofPos(pos+dir*t);
    float top = textureLod(roofMap,p.xy,0).r;
    for(int c=0; c<4; ++c)
      top = min(top, textureLod(roofMap, p.xy+vec2((c&1)*2-1, (c&2)-1)*r, 0).r);
    if(top > p.z+20.0/push.roofDepth)
      return true;
    }
  return false;
#endif
  }

// GGX, alpha is the roughness of a thin film of water
vec3 lampReflections(vec3 pos, vec3 normal, vec3 bump, vec3 view) {
  const float alpha = 0.11;
  const float a2    = alpha*alpha;
  const float NdotV = max(dot(bump,view), 0.05);
  // the reflection is closer to the viewer, than the ground lit by the lamp
  const float reach = 1.8;

  vec3 ret = vec3(0);
  for(uint i=0; i<push.numLights; ++i) {
    const LightSource light = lights[i];
    const vec3  l     = light.pos - pos;
    const float dist2 = dot(l,l);
    const float edge2 = dist2/(light.range*light.range*reach*reach);
    if(edge2>=1.0 || dot(l,normal)<=0.0)
      continue;

    const float dist  = sqrt(dist2);
    const vec3  ldir  = l/dist;
    const vec3  h     = normalize(ldir+view);
    const float NdotL = dot(bump,ldir);
    const float NdotH = dot(bump,h);
    if(NdotL<=0.0 || NdotH<0.8)
      continue;

    const float d       = NdotH*NdotH*(a2-1.0)+1.0;
    const float D       = a2/(M_PI*d*d);
    const float V       = 0.5/max(mix(2.0*NdotL*NdotV, NdotL+NdotV, alpha), 0.001);
    const float fresnel = 0.03 + 0.97*pow(1.0-max(dot(h,view),0.0), 5.0);
    const float fade    = 1.0-edge2*edge2;
    const float factor  = max(edge2*reach*reach, 0.05);

    const vec3 clr = light.color * (NdotL*D*V*fresnel*fade*fade/factor) * max(1.0,scene.exposure) * 0.7;
    if(max(clr.r,max(clr.g,clr.b))<0.002 || isHidden(pos+2.0*normal, ldir, dist))
      continue;
    ret += clr;
    }
  return ret;
  }

vec3 wetPos(ivec2 at) {
  const float z = texelFetch(zbuffer, at, 0).r;
  const vec4  p = scene.viewProjectInv*vec4(((vec2(at)+0.5)*scene.screenResInv)*2.0-1.0, z, 1.0);
  return p.xyz/p.w;
  }

float wetHeight(ivec2 at) {
  return dot(texelFetch(gbufDiffuse, at, 0).rgb, vec3(0.2125, 0.7154, 0.0721));
  }

vec3 relief(ivec2 frag, vec3 pos, vec3 normal) {
  // about a centimeter of the ground: steps of 8-bit colors are visible as a grid in a single pixel
  const float dist = length(pos-scene.camPos);
  const int   k    = clamp(int(1000.0/max(dist,1.0)+0.5), 1, 5);
  const ivec2 mx   = textureSize(zbuffer,0)-ivec2(1);
  const ivec2 x0   = max(frag-ivec2(k,0), ivec2(0)), x1 = min(frag+ivec2(k,0), mx);
  const ivec2 y0   = max(frag-ivec2(0,k), ivec2(0)), y1 = min(frag+ivec2(0,k), mx);
  const vec3  dx   = wetPos(x1)-wetPos(x0);
  const vec3  dy   = wetPos(y1)-wetPos(y0);
  if(max(length(dx),length(dy))>0.04*dist+4.0)
    return normal; // edge of an object
  const float far = smoothstep(3500.0, 1000.0, dist); // smaller than a pixel: only noise is left
  return reliefNormal(normal, dx, dy, (wetHeight(x1)-wetHeight(x0))*far, (wetHeight(y1)-wetHeight(y0))*far);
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
  const vec3 ring = ripples(pos, up);
  vec3       bump = relief(frag, pos, normal);
  bump.xz += ring.xy;
  bump     = normalize(bump);
  vec3       refl = reflect(view, bump);
  refl.y = max(refl.y, 0.02);
  refl   = normalize(refl);

  const float cosV    = clamp(-dot(view,bump), 0.0, 1.0);
  const float film    = smoothstep(0.35, 0.95, wet + (spots-0.5)*0.5);
  // rough ground is not a mirror even at grazing angles
  const float fresnel = 0.02 + 0.65*pow(1.0-cosV, 4.5);
  // water stays in patches and in the dark hollows of the texture, the rest is only darker
  const float lum     = dot(diff.rgb, vec3(0.2125, 0.7154, 0.0721));
  const float patches = noise(pos.xz*0.013)*0.6 + noise(pos.xz*0.05)*0.4;
  const float water   = smoothstep(0.35, 0.7, patches + (0.25-lum)*0.5);
  const float vis     = rayToSky(pos + normal*10.0, refl, 0.5);

  vec3 sky = textureSkyLUT(skyLUT, vec3(0,RPlanet,0), refl, scene.sunDir) * scene.GSunIntensity * scene.exposure;
  sky *= mix(0.12, 1.0, vis) * (1.0+scene.overcast); // under clouds the reflection is all the light there is

  vec3 ret = sky*(fresnel*mix(0.15, 1.0, water) + 0.25*ring.z); // crests of the rings catch the light
  if(film*up>0.01)
    ret += lampReflections(pos, normal, bump, -view)*mix(0.45, 1.0, water);
  outColor = vec4(ret*film*up, 0.0);
#else
  const float dark = clamp(wet*(0.8+0.4*spots), 0.0, 1.0);
  outColor = vec4(vec3(mix(1.0, 0.7, dark)), 1.0);
#endif
  }
