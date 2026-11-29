#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 gradeParams; // saturation, contrast, brightness offset, temperature
uniform vec4 lensParams; // vignette, grain, chromatic shift (pixels), radial distortion
uniform vec4 lutParams; // strength, edge size
uniform vec4 finishParams; // tint, sharpen, bounded grain seed, unused
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vulkan_layout( ogre_t1 ) uniform texture2D tex1;
vulkan( layout( ogre_s1 ) uniform sampler samp1; )
vec3 lutAt(ivec3 i, int n) { return texelFetch(vkSampler2D(tex1,samp1),ivec2(i.x+i.z*n,i.y),0).rgb; }
vec3 gradeLUT(vec3 c) {
    int n=int(lutParams.y+0.5);
    vec3 p=clamp(c,0.0,1.0)*float(n-1);
    ivec3 lo=ivec3(floor(p)), hi=min(lo+ivec3(1),ivec3(n-1));
    vec3 f=fract(p);
    vec3 a=mix(mix(lutAt(ivec3(lo.x,lo.y,lo.z),n),lutAt(ivec3(hi.x,lo.y,lo.z),n),f.x),
               mix(lutAt(ivec3(lo.x,hi.y,lo.z),n),lutAt(ivec3(hi.x,hi.y,lo.z),n),f.x),f.y);
    vec3 b=mix(mix(lutAt(ivec3(lo.x,lo.y,hi.z),n),lutAt(ivec3(hi.x,lo.y,hi.z),n),f.x),
               mix(lutAt(ivec3(lo.x,hi.y,hi.z),n),lutAt(ivec3(hi.x,hi.y,hi.z),n),f.x),f.y);
    return mix(a,b,f.z);
}
vec3 colorAt(vec2 uv) { return texture(vkSampler2D(tex0,samp0),uv).rgb; }
float noiseAt(vec2 p) {
    vec3 h=fract(vec3(p.xyx)*0.1031+finishParams.z*0.001);
    h+=dot(h,h.yzx+33.33);
    return fract((h.x+h.y)*h.z);
}
void main() {
    vec2 uv=inPs.uv;
    if (all(equal(gradeParams,vec4(1.0,1.0,0.0,0.0))) &&
        all(equal(lensParams,vec4(0.0))) && finishParams.x==0.0 && finishParams.y==0.0 && lutParams.x==0.0) {
        fragColor=texture(vkSampler2D(tex0,samp0),uv);
        return;
    }
    vec2 pixel=1.0/vec2(textureSize(vkSampler2D(tex0,samp0),0));
    vec2 radial=uv*2.0-1.0;
    float r2=dot(radial,radial);
    vec2 q=0.5+0.5*radial*(1.0+lensParams.w*r2);
    vec3 c=colorAt(q);
    if(lensParams.z>0.0) {
        vec2 shift=radial*lensParams.z*pixel;
        c.r=colorAt(q+shift).r;
        c.b=colorAt(q-shift).b;
    }
    if(finishParams.y>0.0) {
        vec3 avg=0.25*(colorAt(q+vec2(pixel.x,0))+colorAt(q-vec2(pixel.x,0))+
                       colorAt(q+vec2(0,pixel.y))+colorAt(q-vec2(0,pixel.y)));
        c+=finishParams.y*(colorAt(q)-avg);
    }
    float l=dot(c,vec3(0.2126,0.7152,0.0722));
    c=mix(vec3(l),c,gradeParams.x);
    c=(c-0.5)*gradeParams.y+0.5+gradeParams.z;
    c*=vec3(1.0+0.25*gradeParams.w,1.0+0.15*finishParams.x,1.0-0.25*gradeParams.w);
    if(lutParams.x>0.0) c=mix(c,gradeLUT(c),lutParams.x);
    c*=1.0-lensParams.x*smoothstep(0.2,2.0,r2);
    if(lensParams.y>0.0) c+=(noiseAt(floor(uv/pixel))-0.5)*lensParams.y*0.12;
    fragColor=vec4(clamp(c,0.0,1.0),1.0);
}
