#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 motionParams; // shutter fraction, maximum internal pixels, reversed depth, unused
uniform vec4 reproject0;
uniform vec4 reproject1;
uniform vec4 reproject2;
uniform vec4 reproject3;
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan_layout( ogre_t1 ) uniform texture2D tex1;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vulkan( layout( ogre_s1 ) uniform sampler samp1; )
vec4 colorAt(vec2 uv) { return texture(vkSampler2D(tex0,samp0),uv); }
float depthAt(vec2 uv) {
    float d=texture(vkSampler2D(tex1,samp1),uv).r;
    return motionParams.z>0.5?1.0-d:d;
}
void main() {
    vec2 uv=inPs.uv;
    vec4 center=colorAt(uv);
    fragColor=center;
    if(motionParams.x<=0.0 || motionParams.y<=0.0) return;
    float d=depthAt(uv);
    if(d>=1.0) return;
    vec4 clip=vec4(2.0*uv.x-1.0,1.0-2.0*uv.y,2.0*d-1.0,1.0);
    vec4 prev=vec4(dot(reproject0,clip),dot(reproject1,clip),dot(reproject2,clip),dot(reproject3,clip));
    if(prev.w<=1e-6) return;
    vec3 ndc=prev.xyz/prev.w;
    if(any(greaterThan(abs(ndc),vec3(1.0)))) return;
    vec2 prevUV=vec2(0.5+0.5*ndc.x,0.5-0.5*ndc.y);
    vec2 size=vec2(textureSize(vkSampler2D(tex0,samp0),0));
    vec2 velocity=(prevUV-uv)*size*motionParams.x;
    float speed=length(velocity);
    if(speed<0.5) return;
    velocity*=min(1.0,motionParams.y/speed);
    vec3 sum=center.rgb;
    float total=1.0;
    for(int i=1;i<=12;++i) {
        vec2 q=uv+velocity/size*(float(i)/12.0);
        if(any(lessThan(q,vec2(0.0)))||any(greaterThanEqual(q,vec2(1.0)))) continue;
        // Heuristic device-depth rejection, not object velocity or disocclusion reconstruction.
        float other=depthAt(q);
        float weight=(1.0-smoothstep(0.002,0.02,abs(other-d)))*(1.0-0.5*float(i)/12.0);
        sum+=colorAt(q).rgb*weight;
        total+=weight;
    }
    fragColor=vec4(sum/total,center.a);
}
