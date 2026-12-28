#version 460
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive    : enable

#include "scene.glsl"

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

out gl_PerVertex {
  vec4 gl_Position;
  };

const ivec3 cube[36] = {
  {0,0,0},{0,1,0},{1,1,0},  {0,0,0},{1,1,0},{1,0,0},
  {0,0,1},{1,1,1},{0,1,1},  {0,0,1},{1,0,1},{1,1,1},
  {0,0,0},{0,0,1},{0,1,1},  {0,0,0},{0,1,1},{0,1,0},
  {1,0,0},{1,1,1},{1,0,1},  {1,0,0},{1,1,0},{1,1,1},
  {0,0,0},{1,0,1},{0,0,1},  {0,0,0},{1,0,0},{1,0,1},
  {0,1,0},{0,1,1},{1,1,1},  {0,1,0},{1,1,1},{1,1,0}
  };

void main() {
  const vec3 at = vec3(cube[gl_VertexIndex])*2.0 - 1.0;
  const vec3 bt = cross(push.normal, push.axis);
  const vec3 p  = push.pos + (push.axis*at.x + bt*at.y)*push.size*0.5 + push.normal*at.z*push.height;
  gl_Position   = scene.viewProject*vec4(p,1.0);
  }
