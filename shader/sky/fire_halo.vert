#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"
#include "common.glsl"

// Soft glow of the air around a flame, wide in the fog. One quad per flame.

struct Flame {
  vec3  pos;
  float size;  // of the flame, centimeters
  vec3  color;
  float phase;
  };

out gl_PerVertex {
  vec4 gl_Position;
  };

layout(push_constant, std430) uniform Push {
  vec2  origin;
  float cellInv;
  float ground;   // [0..1]
  ivec2 dim;
  float zone;     // extinction per centimeter
  float rain;     // [0..1]
  } push;

layout(binding = 0, std140) uniform UboScene {
  SceneDesc scene;
  };
layout(binding = 1) uniform sampler2D zbuffer;
layout(binding = 2, std430) readonly buffer Flames { Flame flames[]; };
layout(binding = 3, std430) readonly buffer Map    { vec2 cells[]; };
layout(binding = 4) uniform sampler2D cloudsNoise;

#include "sky/ground_fog_map.glsl"

layout(location = 0) out flat vec4 center; // w - radius
layout(location = 1) out flat vec4 color;  // w - size of the core

const vec2 quad[6] = {{-1,-1},{1,1},{1,-1}, {-1,-1},{-1,1},{1,1}};

// Part of the flame that is not hidden: without it the glow would come through the walls.
float visibility(vec3 pos, float size) {
  const vec4 clip = scene.viewProject*vec4(pos,1.0);
  if(clip.w<=1.0)
    return 0.0;
  const vec2  scr    = clip.xy/clip.w;
  const vec2  radius = vec2(scene.project[0][0], abs(scene.project[1][1]))*size/clip.w;
  const float margin = clip.w - (size+25.0);
  float sum = 0.0;
  for(int i=0; i<16; ++i) {
    const float a  = float(i)*2.39996;
    const vec2  p  = clamp(scr + vec2(cos(a),sin(a))*sqrt((float(i)+0.5)/16.0)*radius, vec2(-0.999), vec2(0.999));
    const float z  = texelFetch(zbuffer, ivec2((p*0.5+0.5)*vec2(textureSize(zbuffer,0))), 0).r;
    sum += linearDepth(z, scene.clipInfo) > margin ? 1.0 : 0.0;
    }
  // nothing is known about a flame behind the edge of the screen
  const vec2 edge = 1.0-smoothstep(vec2(1.0), vec2(1.35), abs(scr));
  return sum/16.0*edge.x*edge.y;
  }

void main() {
  gl_Position = vec4(0.0,0.0,-1.0,1.0);
  center      = vec4(0);
  color       = vec4(0);

  const Flame flame = flames[gl_InstanceIndex];
  const float vis   = visibility(flame.pos, flame.size*0.5);
  if(vis<=0.0)
    return;

  const float ext  = (push.ground>0.0 ? groundFogAt(flame.pos, push.origin, push.cellInv, push.dim)*push.ground*FogMax : 0.0) + push.zone;
  const float fog  = clamp(ext*2600.0 + push.rain*0.35, 0.0, 1.0);
  const float R    = flame.size*mix(3.6, 7.0, fog);

  const vec3  way  = flame.pos-scene.camPos;
  const float dist = length(way);
  const vec2  uv   = quad[gl_VertexIndex];
  if(dist<R*1.15) {
    gl_Position = vec4(uv,0.0,1.0);
    } else {
    const vec3  z = way/dist;
    const vec3  x = normalize(cross(z, abs(z.y)<0.99 ? vec3(0,1,0) : vec3(1,0,0)));
    const vec3  y = cross(x,z);
    const float r = R/sqrt(1.0-(R*R)/(dist*dist));
    gl_Position   = scene.viewProject*vec4(flame.pos + (x*uv.x + y*uv.y)*r, 1.0);
    }

  // By day a fire is pale. A slow breath, not a strobe.
  const float t      = float(scene.tickCount32%6283185u)*0.001;
  const float breath = 1.0 + 0.07*sin(t*5.0+flame.phase) + 0.05*sin(t*11.0+flame.phase*1.7);
  center = vec4(flame.pos, R);
  color  = vec4(flame.color*vis*breath*mix(0.09, 0.115, fog)*mix(0.5, 1.0, scene.isNight), flame.size*0.6);
  }
