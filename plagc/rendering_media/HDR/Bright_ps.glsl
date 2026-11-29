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
// Threshold, fractional soft knee, enabled.
void main() {
    if (hdrParams.z < 0.5) { fragColor=vec4(0.0); return; }
    float exposure=texture(vkSampler2D(tex1,samp1),vec2(0.5)).r;
    vec2 delta=0.5/vec2(textureSize(vkSampler2D(tex0,samp0),0));
    vec3 sum=vec3(0.0);
    for(int y=-1;y<=1;y+=2) for(int x=-1;x<=1;x+=2) {
        vec3 c=clamp(texture(vkSampler2D(tex0,samp0),inPs.uv+vec2(float(x),float(y))*delta).rgb*exposure,vec3(0.0),vec3(60000.0));
        float b=max(c.r,max(c.g,c.b));
        float knee=max(hdrParams.x*hdrParams.y,0.00001);
        float soft=clamp(b-hdrParams.x+knee,0.0,2.0*knee);
        soft=soft*soft/(4.0*knee);
        sum+=c*(max(b-hdrParams.x,soft)/max(b,0.00001));
    }
    fragColor=vec4(sum*0.25,1.0);
}
