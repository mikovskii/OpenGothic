#version 450
#extension GL_ARB_separate_shader_objects : enable

// Pattern of the clouds, drawn once. It repeats without seams.
// r - thickness of the clouds, less than zero in the clear sky; g - small detail of the edges

layout(push_constant, std140) uniform Push {
  vec2 sizeInv;
  } push;

layout(location = 0) out vec4 outColor;

float hash(ivec2 p, int seed) {
  uvec3 q = uvec3(p,seed)*uvec3(1597334673u, 3812015801u, 2798796415u);
  uint  n = (q.x^q.y^q.z)*1597334673u;
  n ^= n >> 15;
  n *= 2246822519u;
  n ^= n >> 13;
  return float(n & 0xFFFFFFu)/float(0xFFFFFF);
  }

float noise(vec2 uv, int period, int seed) {
  const vec2  p  = uv*float(period);
  const ivec2 i0 = ivec2(floor(p));
  vec2 f = p-vec2(i0);
  f = f*f*f*(f*(f*6.0-15.0)+10.0);
  const ivec2 a = ((i0%period)+period)%period;
  const ivec2 b = (a+1)%period;
  return mix(mix(hash(a,seed),              hash(ivec2(b.x,a.y),seed), f.x),
             mix(hash(ivec2(a.x,b.y),seed), hash(b,seed),              f.x), f.y);
  }

void main() {
  const vec2  uv    = gl_FragCoord.xy*push.sizeInv;
  const float cover = noise(uv, 4, 1); // crowded and empty regions

  const vec2  at = uv + (vec2(noise(uv,45,2), noise(uv,45,3))-0.5)*0.018; // rounds the grid of the noise
  float v = noise(at, 17,4)*0.50 + noise(at, 37,5)*0.26 + noise(at,79,6)*0.15 + noise(at,163,7)*0.09;
  v = (v - mix(0.66, 0.46, cover))*4.5;

  const float d = noise(uv,26,8)*0.5 + noise(uv,57,9)*0.3 + noise(uv,121,10)*0.2;
  outColor = vec4(v, d, 0, 0);
  }
