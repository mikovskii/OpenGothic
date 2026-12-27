#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"
#include "common.glsl"

layout(location = 0) in flat vec4 center; // w - radius
layout(location = 1) in flat vec4 color;  // w - size of the core
layout(location = 0) out vec4 outColor;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D zbuffer;

void main() {
  const ivec2 at  = ivec2(gl_FragCoord.xy);
  const vec2  ndc = (vec2(at)+0.5)/vec2(textureSize(zbuffer,0))*2.0-1.0;
  vec4 far = scene.viewProjectInv*vec4(ndc, min(texelFetch(zbuffer,at,0).r,0.99999), 1.0);
  far.xyz /= far.w;

  const vec3  ray  = far.xyz-scene.camPos;
  const float dist = length(ray);
  const vec3  view = ray/dist;

  const vec3  way  = center.xyz-scene.camPos;
  const float mid  = dot(way,view);
  const float h2   = max(dot(way,way)-mid*mid, 0.0);
  const float R2   = center.w*center.w;
  if(h2>=R2)
    discard;

  // light of the flame along the way through the ball of air: integral of 1/(d*d)
  const float chord = sqrt(R2-h2);
  const float t0    = max(-chord, -mid);
  const float t1    = min( chord, dist-mid);
  if(t1<=t0)
    discard;
  const float k     = sqrt(h2 + color.w*color.w);
  const float air   = (atan(t1/k)-atan(t0/k))*color.w/k;
  const float edge  = 1.0-h2/R2;
  outColor = vec4(color.rgb*air*edge*edge*max(1.0,scene.exposure), 0.0);
  }
