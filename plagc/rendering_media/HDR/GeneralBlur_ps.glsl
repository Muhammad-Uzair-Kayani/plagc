#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 blurParams; // Gaussian sample radius in pixels, radial fraction
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vec4 colorAt(vec2 uv) { return texture(vkSampler2D(tex0,samp0),uv); }
vec3 gaussianAt(vec2 uv,vec2 stepUV) {
    vec3 sum=vec3(0.0); float total=0.0;
    for(int y=-2;y<=2;++y) for(int x=-2;x<=2;++x) {
        float w=exp(-0.5*float(x*x+y*y));
        sum+=colorAt(uv+vec2(float(x),float(y))*stepUV).rgb*w;
        total+=w;
    }
    return sum/total;
}
void main() {
    vec2 uv=inPs.uv;
    vec4 center=colorAt(uv);
    fragColor=center;
    if(blurParams.x<=0.0 && blurParams.y<=0.0) return;
    vec2 pixel=1.0/vec2(textureSize(vkSampler2D(tex0,samp0),0));
    vec3 c=blurParams.x>0.0?gaussianAt(uv,pixel*blurParams.x*0.5):center.rgb;
    if(blurParams.y>0.0) {
        vec3 radial=center.rgb;
        for(int i=1;i<=12;++i)
            radial+=colorAt(mix(uv,vec2(0.5),blurParams.y*float(i)/12.0)).rgb;
        radial/=13.0;
        // Combine independently filtered colors rather than a costly nested convolution.
        c=blurParams.x>0.0?mix(c,radial,0.5):radial;
    }
    fragColor=vec4(c,center.a);
}
