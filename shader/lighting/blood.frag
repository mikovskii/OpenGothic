#version 460
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"
#include "common.glsl"

// A stain of blood on the color of the surface, see BloodFx.

layout(location = 0) out vec4 outColor;

layout(push_constant, std430) uniform Push {
  vec3  pos;
  float size;
  vec3  axis;
  float alpha;
  vec3  normal;
  float height;
  float kind; // BloodFx::Kind
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D  zbuffer;
layout(binding = 2) uniform usampler2D gbufNormal;
layout(binding = 3) uniform sampler2D  stain;

void main() {
  const ivec2 frag = ivec2(gl_FragCoord.xy);
  const float z    = texelFetch(zbuffer, frag, 0).r;
  if(z==1.0)
    discard;

  const vec4  pos4 = scene.viewProjectInv*vec4((gl_FragCoord.xy*scene.screenResInv)*2.0-1.0, z, 1.0);
  const vec3  d    = pos4.xyz/pos4.w - push.pos;
  const vec2  uv   = vec2(dot(d,push.axis), dot(d,cross(push.normal,push.axis)))/push.size + 0.5;
  const float h    = abs(dot(d,push.normal))/push.height;
  if(h>=1.0 || any(lessThan(uv,vec2(0))) || any(greaterThan(uv,vec2(1))))
    discard;

  const float side = dot(normalFetch(gbufNormal, frag), push.normal);

  // neighbour pixels can be on other surfaces, so the level is from the distance
  const float dist  = length(pos4.xyz/pos4.w - scene.camPos);
  const float texel = push.size/float(textureSize(stain,0).x);
  const float lod   = log2(max(dist*scene.screenResInv.y*1.2/texel, 1.0));

  vec4 t = textureLod(stain, uv, lod);
  t.a *= push.alpha*smoothstep(0.3,0.6,side)*(1.0-smoothstep(0.6,1.0,h));
  if(push.kind==1.0)
    t.a = push.alpha*smoothstep(0.3,0.6,side)*(1.0-smoothstep(0.6,1.0,h));
  if(t.a<=0.004)
    discard;

  if(push.kind!=0.0) {
#if defined(MASK)
    outColor = vec4(mix(vec3(1), push.kind==1.0 ? t.rgb : vec3(0), t.a), 1.0);
#else
    outColor = vec4(t.rgb*t.a, 0.0);
#endif
    return;
    }

  // Blood soaks into the ground: stones and gaps between them stay visible, otherwise it looks like a sticker
  // over the ground. Gray pieces of golems lie on top.
  const float hi   = max(max(t.r,t.g),max(t.b,0.01));
  const float lo   = min(min(t.r,t.g),t.b);
  const float soak = smoothstep(0.35, 0.65, (hi-lo)/hi);
#if defined(MASK)
  const vec3 tint = mix(vec3(0), 0.10+0.28*t.rgb/hi, soak);
  outColor = vec4(mix(vec3(1), tint, t.a), 1.0);
#else
  outColor = vec4(t.rgb*mix(0.6, 0.10, soak)*t.a, 0.0);
#endif
  }
