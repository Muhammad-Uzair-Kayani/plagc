#version ogre_glsl_ver_330
#extension GL_EXT_samplerless_texture_functions : require
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan_layout( ogre_t0 ) uniform texture2DMS tex0;
// Preserve one real sample, including clear depth and reverse-Z.
void main() {
    ivec2 size = textureSize(tex0);
    ivec2 pixel = clamp(ivec2(inPs.uv * vec2(size)), ivec2(0), size-ivec2(1));
    float depth = texelFetch(tex0, pixel, 0).r;
    fragColor = vec4(depth, 0.0, 0.0, 1.0);
}
