#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "sky_common.glsl"
#include "scene.glsl"

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D transLUT;
layout(binding = 2) uniform sampler2D skyLUT;
layout(binding = 3) uniform sampler2D cloudsNoise;

#include "clouds_painted.glsl"

layout(push_constant, std140) uniform Push {
  vec2 sizeInv;
  } push;

layout(location = 0) out vec4 outColor;

void main() {
  const vec2 inPos = 2.0*gl_FragCoord.xy*push.sizeInv - 1.0;
  const vec4 pos   = scene.viewProjectLwcInv*vec4(inPos,1.0,1.0);
  const vec3 view  = normalize(pos.xyz/pos.w);
  const vec3 plPos = vec3(0, RPlanet+max(scene.plPosY,0.0), 0);

  const vec4 cld = cloudsPainted(plPos, view);
  outColor = vec4(cld.rgb*scene.GSunIntensity*scene.exposure, cld.a);
  }
