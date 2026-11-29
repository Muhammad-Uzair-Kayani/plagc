#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 aoParams;
uniform vec4 depthParams;
uniform vec4 projectionParams;
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vulkan_layout( ogre_t1 ) uniform texture2D tex1;
vulkan( layout( ogre_s1 ) uniform sampler samp1; )
vulkan_layout( ogre_t2 ) uniform texture2D tex2;
vulkan( layout( ogre_s2 ) uniform sampler samp2; )
bool depthAt(vec2 uv,out float z) {
    z=0.0;
    float d=texture(vkSampler2D(tex1,samp1),uv).r;
    if(projectionParams.z>0.5) d=1.0-d;
    if(d>=1.0) return false;
    float ndcZ=2.0*d-1.0;
    float denom=ndcZ*depthParams.z-depthParams.x;
    if(abs(denom)<1e-8) return false;
    z=(depthParams.y-ndcZ*depthParams.w)/denom;
    return z<0.0;
}
void main() {
    vec2 uv=inPs.uv;
    vec4 color=texture(vkSampler2D(tex0,samp0),uv);
    fragColor=color;
    if(projectionParams.w<0.5 || aoParams.y<=0.0) return;
    float centerZ;
    if(!depthAt(uv,centerZ)) return;
    vec2 size=vec2(textureSize(vkSampler2D(tex2,samp2),0));
    vec2 base=floor(uv*size);
    float total=0.0, weightSum=0.0;
    for(int y=-1;y<=1;++y) for(int x=-1;x<=1;++x) {
        vec2 index=base+vec2(float(x),float(y));
        if(any(lessThan(index,vec2(0.0))) || any(greaterThanEqual(index,size))) continue;
        vec2 sampleUV=(index+0.5)/size;
        float z;
        if(!depthAt(sampleUV,z)) continue;
        float dz=abs(z-centerZ);
        vec2 offset=index+0.5-uv*size;
        float w=exp(-dz/max(aoParams.x*0.1,0.001))*exp(-0.75*dot(offset,offset));
        total+=texture(vkSampler2D(tex2,samp2),sampleUV).r*w;
        weightSum+=w;
    }
    float ao=weightSum>1e-5?total/weightSum:1.0;
    fragColor=vec4(color.rgb*ao,color.a);
}
