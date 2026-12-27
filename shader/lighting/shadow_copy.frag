#version 460
#extension GL_EXT_samplerless_texture_functions : enable

// Starts a shadow map from the saved map of everything that doesn't move

layout(binding = 0) uniform texture2D depth;

void main() {
  gl_FragDepth = texelFetch(depth, ivec2(gl_FragCoord.xy), 0).x;
  }
