#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 ssrParams;        // distance, thickness, intensity, surface bias
uniform vec4 ssrQuality;       // steps, edge fade
uniform vec4 depthParams;      // canonical P22, P23, P32, P33
uniform vec4 projectionParams; // P00, P11, reverse depth, enabled
uniform vec4 projectionOffset; // P02, P12, P03, P13
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vulkan_layout( ogre_t1 ) uniform texture2D tex1;
vulkan( layout( ogre_s1 ) uniform sampler samp1; )
bool inside(vec2 uv) {
    return all(greaterThanEqual(uv,vec2(0.0))) && all(lessThan(uv,vec2(1.0)));
}
bool positionAt(vec2 uv,out vec3 pos) {
    pos=vec3(0.0);
    if(!inside(uv)) return false;
    float d=texture(vkSampler2D(tex1,samp1),uv).r;
    if(projectionParams.z>0.5) d=1.0-d;
    if(d>=1.0) return false;
    float ndcZ=2.0*d-1.0;
    float denom=ndcZ*depthParams.z-depthParams.x;
    if(abs(denom)<1e-8) return false;
    float z=(depthParams.y-ndcZ*depthParams.w)/denom;
    float w=depthParams.z*z+depthParams.w;
    vec2 ndc=vec2(2.0*uv.x-1.0,1.0-2.0*uv.y);
    pos=vec3((ndc*w-projectionOffset.xy*z-projectionOffset.zw)/projectionParams.xy,z);
    return z<0.0 && w>0.0;
}
bool projectAt(vec3 p,out vec2 uv) {
    uv=vec2(0.0);
    float w=depthParams.z*p.z+depthParams.w;
    if(p.z>=0.0 || w<=1e-6) return false;
    float z=(depthParams.x*p.z+depthParams.y)/w;
    if(z< -1.0 || z>1.0) return false;
    vec2 ndc=(projectionParams.xy*p.xy+projectionOffset.xy*p.z+projectionOffset.zw)/w;
    uv=vec2(ndc.x*0.5+0.5,0.5-ndc.y*0.5);
    return inside(uv);
}
// Positive gap means the ray is in front of the visible surface.
bool gapAt(vec3 p,out vec2 uv,out float gap) {
    gap=0.0;
    if(!projectAt(p,uv)) return false;
    vec3 scene;
    if(!positionAt(uv,scene)) return false;
    gap=p.z-scene.z;
    return true;
}
void main() {
    vec2 uv=inPs.uv;
    vec4 base=texture(vkSampler2D(tex0,samp0),uv);
    fragColor=base;
    if(projectionParams.w<0.5 || ssrParams.z<=0.0) return;
    vec2 pixel=1.0/vec2(textureSize(vkSampler2D(tex1,samp1),0));
    uv=(floor(uv/pixel)+0.5)*pixel;
    vec3 p,l,r,u,d;
    if(!positionAt(uv,p)) return;
    bool vl=positionAt(uv-vec2(pixel.x,0),l);
    bool vr=positionAt(uv+vec2(pixel.x,0),r);
    bool vu=positionAt(uv-vec2(0,pixel.y),u);
    bool vd=positionAt(uv+vec2(0,pixel.y),d);
    if((!vl&&!vr)||(!vu&&!vd)) return;
    vec3 dx=vl&&(!vr||abs(l.z-p.z)<abs(r.z-p.z))?p-l:r-p;
    vec3 dy=vu&&(!vd||abs(u.z-p.z)<abs(d.z-p.z))?p-u:d-p;
    vec3 normal=cross(dx,dy);
    float len=length(normal);
    if(len<1e-10) return;
    normal/=len;
    vec3 incident=abs(depthParams.z)>0.5?normalize(p):vec3(0,0,-1);
    if(dot(normal,incident)>0.0) normal=-normal;
    vec3 direction=reflect(incident,normal);
    vec3 origin=p+normal*ssrParams.w;
    int count=int(ssrQuality.x+0.5);
    float stepSize=(ssrParams.x-ssrParams.w)/float(count);
    float prevT=0.0;
    bool inFront=false;
    for(int i=0;i<96;++i) {
        if(i>=count) break;
        float t=ssrParams.w+stepSize*float(i+1);
        vec3 ray=origin+direction*t;
        vec2 hitUV;
        if(!projectAt(ray,hitUV)) break;
        float gap;
        if(!gapAt(ray,hitUV,gap)) { inFront=false; continue; }
        if(gap>0.0) { inFront=true; prevT=t; continue; }
        if(!inFront) continue;
        // A front-to-back crossing brackets a possible visible surface.
        float lo=prevT,hi=t;
        bool valid=true;
        for(int j=0;j<5;++j) {
            float mid=(lo+hi)*0.5;
            vec2 midUV; float midGap;
            if(!gapAt(origin+direction*mid,midUV,midGap)) { valid=false; break; }
            if(midGap>0.0) lo=mid; else hi=mid;
        }
        inFront=false;
        if(!valid || !gapAt(origin+direction*hi,hitUV,gap)) continue;
        if(gap>0.0 || gap< -ssrParams.y || length((hitUV-uv)/pixel)<2.0) continue;
        float edge=min(min(hitUV.x,1.0-hitUV.x),min(hitUV.y,1.0-hitUV.y));
        float fade=smoothstep(0.0,ssrQuality.y,edge)*(1.0-smoothstep(0.7,1.0,hi/ssrParams.x));
        float grazing=pow(1.0-clamp(dot(-incident,normal),0.0,1.0),5.0);
        float strength=ssrParams.z*fade*(0.04+0.96*grazing);
        vec3 reflected=texture(vkSampler2D(tex0,samp0),hitUV).rgb;
        // Approximate additive contribution; a miss leaves existing PBS/probe lighting intact.
        fragColor=vec4(min(base.rgb+reflected*strength,vec3(65504.0)),base.a);
        return;
    }
}
