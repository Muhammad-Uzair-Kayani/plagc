#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 hdrParams;
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vulkan_layout( ogre_t1 ) uniform texture2D tex1;
vulkan( layout( ogre_s1 ) uniform sampler samp1; )
vulkan_layout( ogre_t2 ) uniform texture2D tex2;
vulkan( layout( ogre_s2 ) uniform sampler samp2; )
// Bloom intensity and tone-mapping operator.
void main() {
    float exposure=texture(vkSampler2D(tex1,samp1),vec2(0.5)).r;
    vec3 c=max(texture(vkSampler2D(tex0,samp0),inPs.uv).rgb,vec3(0.0))*exposure;
    c=clamp(c+texture(vkSampler2D(tex2,samp2),inPs.uv).rgb*hdrParams.x,vec3(0.0),vec3(60000.0));
    vec3 mapped;
    if(hdrParams.y<0.5) mapped=clamp(c,0.0,1.0);
    else if(hdrParams.y<1.5) mapped=c/(vec3(1.0)+c);
    else mapped=clamp((c*(2.51*c+0.03))/(c*(2.43*c+0.59)+0.14),0.0,1.0);
    // Linear output. An sRGB target applies its hardware encoding.
    fragColor=vec4(mapped,1.0);
}
