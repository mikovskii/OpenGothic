#ifndef CLOUDS_PAINTED_GLSL
#define CLOUDS_PAINTED_GLSL

// Soft grey clouds under the layers of the original game. They are flat and half transparent on purpose:
// realistic heaps do not fit to the painted textures of the game.
// Needs sky_common.glsl, scene.glsl and samplers: cloudsNoise (clouds_noise.frag), skyLUT, transLUT

const float CloudHeight = 1800.0;
const float CloudTile   = 40960.0; // cloudsNoise repeats after this distance, in meters

float cloudCover(vec2 p) {
  const float mass   = textureLod(cloudsNoise, p/CloudTile, 0).r;
  const float ragged = textureLod(cloudsNoise, p/7300.0, 0).g;
  return mass + (ragged-0.5)*1.3;
  }

// rgb - light of the clouds in units of GSunIntensity, a - visibility of the sky behind
vec4 cloudsPainted(vec3 plPos, vec3 view) {
  if(view.y<=0.005)
    return vec4(0,0,0,1);

  const vec3  sunDir = scene.sunDir;
  const float t      = rayIntersect(plPos, view, RPlanet+CloudHeight);
  const vec2  p      = (plPos + view*t).xz + vec2(9.0, 3.5)*scene.cloudTime;

  const float c = cloudCover(p);
  const float a = smoothstep(-0.25, 1.1, c)*0.72*exp(-t/26000.0);
  if(a<=0.0)
    return vec4(0,0,0,1);

  // thin edges at the side of the sun are lighter
  const vec2  side  = sunDir.xz/max(length(sunDir.xz), 0.001);
  const float edge  = clamp(0.5 + (c - cloudCover(p+side*450.0))*0.7, 0.0, 1.0);
  const float thick = smoothstep(0.1, 1.5, c);
  const float lit   = mix(0.30, 0.75, edge)*(1.0-0.55*thick);

  const vec3 sun    = textureLUT(transLUT, vec3(0,RPlanet+CloudHeight,0), sunDir)*smoothstep(-0.08, 0.02, sunDir.y);
  const vec3 moon   = vec3(0.85,0.93,1.0)*(GMoonIntensity*scene.isNight*0.06/scene.GSunIntensity);
  const vec3 zenith = textureSkyLUT(skyLUT, plPos, vec3(0,1,0), sunDir);
  const vec3 low    = textureSkyLUT(skyLUT, plPos, normalize(vec3(-view.x, 0.15, -view.z)), sunDir);
  vec3       amb    = mix(zenith, low, 0.5);
  amb = mix(amb, vec3(dot(amb, vec3(0.2125, 0.7154, 0.0721))), 0.5*(1.0-scene.isNight));

  const vec3 lum    = (sun/M_PI + moon)*lit + amb*0.6;
  return vec4(lum*a, 1.0-a);
  }

#endif
