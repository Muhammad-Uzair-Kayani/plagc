#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
void main() {
    fragColor=vec4(texture(vkSampler2D(tex0,samp0),inPs.uv).r,0.0,0.0,1.0);
}
