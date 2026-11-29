#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 dofParams; // enabled, focus distance, focal range, max blur radius in internal pixels
uniform vec4 depthParams;
uniform vec4 dofDepthMode;
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan_layout( ogre_t1 ) uniform texture2D tex1;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vulkan( layout( ogre_s1 ) uniform sampler samp1; )
vec4 colorAt(vec2 uv) { return texture(vkSampler2D(tex0,samp0),uv); }
float depthAt(vec2 uv) {
    float d=texture(vkSampler2D(tex1,samp1),uv).r;
    if(dofDepthMode.x>0.5) d=1.0-d;
    if(d>=1.0) return 1e8;
    float z=2.0*d-1.0;
    float denom=z*depthParams.z-depthParams.x;
    if(abs(denom)<1e-8) return 1e8;
    return max(0.0,-(depthParams.y-z*depthParams.w)/denom);
}
float coc(float depth) {
    return clamp(abs(depth-dofParams.y)/dofParams.z,0.0,1.0);
}
void main() {
    vec2 uv=inPs.uv;
    vec4 center=colorAt(uv);
    fragColor=center;
    if(dofParams.x<0.5 || dofParams.w<=0.0) return;
    float depth=depthAt(uv);
    float blur=coc(depth);
    float radius=blur*dofParams.w;
    if(radius<0.5) return;
    vec2 pixel=1.0/vec2(textureSize(vkSampler2D(tex0,samp0),0));
    vec3 sum=center.rgb;
    float total=1.0;
    for(int i=0;i<24;++i) {
        float a=float(i)*2.39996323;
        float t=sqrt((float(i)+0.5)/24.0);
        vec2 q=clamp(uv+vec2(cos(a),sin(a))*t*radius*pixel,0.5*pixel,1.0-0.5*pixel);
        float other=depthAt(q);
        // Reject substantially nearer occluders and in-focus samples to limit edge bleeding.
        float visibility=smoothstep(-max(0.01,0.02*depth),0.0,other-depth);
        float weight=visibility*coc(other)*(1.0-0.5*t);
        sum+=colorAt(q).rgb*weight;
        total+=weight;
    }
    fragColor=vec4(mix(center.rgb,sum/total,blur),center.a);
}
