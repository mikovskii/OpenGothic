#ifndef WET_COMMON_GLSL
#define WET_COMMON_GLSL

// Expects: push.roofCenter, push.roofSize, push.roofDepth, roofMap and scene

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

// Rings of rain drops: slope of the water along x and z, and the crest of the ring.
vec3 rippleLayer(vec2 p, float time, float seed) {
  const vec2  cell   = floor(p);
  const float shift  = hash(cell+seed);
  const float phase  = fract(time+shift);
  const float turn   = floor(time+shift);
  const vec2  center = 0.5 + (vec2(hash(cell+seed+turn*0.37), hash(cell-seed+turn*0.71))-0.5)*0.4;

  const vec2  d    = fract(p) - center;
  const float dist = length(d);
  const float ring = (dist - phase*0.27)/0.035;
  const float fade = (1.0-phase)*smoothstep(0.0, 0.1, phase);
  const float hill = exp(-ring*ring)*fade;
  return vec3(d/max(dist,0.001) * ring*hill, hill);
  }

vec3 ripples(vec3 pos, float up) {
  const float near = up*scene.overcast*smoothstep(2000.0, 500.0, length(pos-scene.camPos));
  if(near<=0.0)
    return vec3(0);
  const float time = float(scene.tickCount32 & 0xFFFFF)*0.0016;
  return near*(rippleLayer(pos.xz/45.0, time, 1.0) + rippleLayer(pos.xz/31.0+17.3, time*1.2, 5.0));
  }

// Relief from the texture, dark parts are lower: surface gradient of Mikkelsen.
// dx, dy - offsets between the neighbour pixels, hx, hy - differences of the brightness.
vec3 reliefNormal(vec3 normal, vec3 dx, vec3 dy, float hx, float hy) {
  const vec3  r1   = cross(dy, normal);
  const vec3  r2   = cross(normal, dx);
  const float det  = dot(dx, r1);
  vec3        grad = (hx*r1 + hy*r2)*2.0*sign(det)/max(abs(det), 0.0001);
  grad *= min(1.0, 0.3/max(length(grad), 0.0001)); // steep steps of the texture are not walls
  return normalize(normal - grad);
  }

#endif
