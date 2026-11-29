#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 aoParams;          // radius, intensity, bias, sample count
uniform vec4 depthParams;       // P22, P23, P32, P33 (canonical projection)
uniform vec4 projectionParams;  // P00, P11, reversed depth, enabled
uniform vec4 projectionOffset;  // P02, P12, P03, P13
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
bool positionAt(vec2 uv, out vec3 pos) {
    pos=vec3(0.0);
    if(any(lessThan(uv,vec2(0.0))) || any(greaterThanEqual(uv,vec2(1.0)))) return false;
    float d=texture(vkSampler2D(tex0,samp0),uv).r;
    if(projectionParams.z>0.5) d=1.0-d;
    if(d>=1.0) return false;
    float ndcZ=2.0*d-1.0;
    float denom=ndcZ*depthParams.z-depthParams.x;
    if(abs(denom)<1e-8) return false;
    float z=(depthParams.y-ndcZ*depthParams.w)/denom;
    float w=depthParams.z*z+depthParams.w;
    vec2 ndc=vec2(2.0*uv.x-1.0,1.0-2.0*uv.y);
    vec2 xy=(ndc*w-projectionOffset.xy*z-projectionOffset.zw)/projectionParams.xy;
    pos=vec3(xy,z);
    return z<0.0 && w>0.0;
}
void main() {
    fragColor=vec4(1.0);
    if(projectionParams.w<0.5 || aoParams.y<=0.0) return;
    vec2 pixel=1.0/vec2(textureSize(vkSampler2D(tex0,samp0),0));
    vec2 uv=(floor(inPs.uv/pixel)+0.5)*pixel;
    vec3 p,l,r,u,d;
    if(!positionAt(uv,p)) return;
    bool vl=positionAt(uv-vec2(pixel.x,0),l);
    bool vr=positionAt(uv+vec2(pixel.x,0),r);
    bool vu=positionAt(uv-vec2(0,pixel.y),u);
    bool vd=positionAt(uv+vec2(0,pixel.y),d);
    if((!vl&&!vr)||(!vu&&!vd)) return;
    vec3 dx=vl&&(!vr||abs(l.z-p.z)<abs(r.z-p.z))?p-l:r-p;
    vec3 dy=vu&&(!vd||abs(u.z-p.z)<abs(d.z-p.z))?p-u:d-p;
    vec3 n=cross(dx,dy);
    float len=length(n);
    if(len<1e-10) return;
    n/=len;
    if(n.z<0.0) n=-n;
    float radius=aoParams.x;
    float clipW=depthParams.z*p.z+depthParams.w;
    vec2 projected=min(max(0.5*radius*abs(projectionParams.xy)/max(clipW,1e-6),pixel),vec2(0.5));
    float rotation=6.2831853*fract(sin(dot(floor(uv/pixel),vec2(12.9898,78.233)))*43758.5453);
    int count=int(aoParams.w+0.5);
    float sum=0.0;
    for(int i=0;i<32;++i) {
        if(i>=count) break;
        float angle=rotation+2.39996323*float(i);
        float t=sqrt((float(i)+0.5)/float(count));
        vec2 sampleUV=uv+vec2(cos(angle),sin(angle))*projected*t;
        sampleUV=(floor(sampleUV/pixel)+0.5)*pixel;
        vec3 q;
        if(!positionAt(sampleUV,q)) continue;
        vec3 v=q-p;
        float dist=length(v);
        if(dist<1e-6 || dist>=radius) continue;
        float contribution=max(dot(n,v)-aoParams.z,0.0)/dist;
        sum+=contribution*(1.0-dist/radius);
    }
    float ao=clamp(1.0-aoParams.y*2.0*sum/float(count),0.0,1.0);
    fragColor=vec4(ao,ao,ao,1.0);
}
