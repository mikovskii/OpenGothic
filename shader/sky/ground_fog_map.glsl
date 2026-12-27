#ifndef GROUND_FOG_MAP_GLSL
#define GROUND_FOG_MAP_GLSL

// Fog above the low ground. Needs: scene, cells (height and density of the map), cloudsNoise.

const float FogHeight = 360.0;
const float FogMax    = 1.0/2600.0; // extinction per centimeter in the thickest place

vec2 fogCell(ivec2 p, ivec2 dim) {
  p = clamp(p, ivec2(0), dim-1);
  return cells[p.y*dim.x + p.x];
  }

float groundFogAt(vec3 pos, vec2 origin, float cellInv, ivec2 dim) {
  const vec2  p = (pos.xz-origin)*cellInv - 0.5;
  const ivec2 i = ivec2(floor(p));
  if(any(lessThan(i,ivec2(0))) || any(greaterThanEqual(i,dim-1)))
    return 0;
  const vec2 f = p-vec2(i);
  const vec2 a = fogCell(i,dim), b = fogCell(i+ivec2(1,0),dim), c = fogCell(i+ivec2(0,1),dim), d = fogCell(i+ivec2(1,1),dim);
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

#endif
