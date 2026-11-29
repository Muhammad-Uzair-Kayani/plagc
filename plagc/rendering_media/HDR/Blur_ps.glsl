#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 hdrParams;
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
// Radius along horizontal or vertical axis, in bloom pixels.
void main() {
    vec2 stepUV=hdrParams.xy/vec2(textureSize(vkSampler2D(tex0,samp0),0));
    vec3 sum=texture(vkSampler2D(tex0,samp0),inPs.uv).rgb*0.227027;
    sum+=(texture(vkSampler2D(tex0,samp0),inPs.uv+stepUV*1.384615).rgb+
          texture(vkSampler2D(tex0,samp0),inPs.uv-stepUV*1.384615).rgb)*0.316216;
    sum+=(texture(vkSampler2D(tex0,samp0),inPs.uv+stepUV*3.230769).rgb+
          texture(vkSampler2D(tex0,samp0),inPs.uv-stepUV*3.230769).rgb)*0.070270;
    fragColor=vec4(sum,1.0);
}
