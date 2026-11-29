#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 presentParams;
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vec3 sampleColor(vec2 uv) { return texture(vkSampler2D(tex0,samp0),uv).rgb; }
// Catmull-Rom cubic reconstruction, clamped at image boundaries.
float weight(float x) {
    x=abs(x);
    if (x<=1.0) return (1.5*x-2.5)*x*x+1.0;
    if (x<2.0) return ((-0.5*x+2.5)*x-4.0)*x+2.0;
    return 0.0;
}
void main() {
    if (presentParams.x<0.5) { fragColor=vec4(sampleColor(inPs.uv),1.0); return; }
    vec2 size=vec2(textureSize(vkSampler2D(tex0,samp0),0));
    vec2 p=inPs.uv*size-0.5;
    vec2 base=floor(p), fraction=p-base;
    vec3 c=vec3(0.0);
    for (int y=-1;y<=2;++y) for (int x=-1;x<=2;++x) {
        vec2 offset=vec2(x,y);
        c+=sampleColor((base+offset+0.5)/size)*weight(offset.x-fraction.x)*weight(offset.y-fraction.y);
    }
    if (presentParams.x>1.5 && presentParams.y>0.0) {
        vec2 texel=1.0/size;
        vec3 l=sampleColor(inPs.uv-vec2(texel.x,0.0));
        vec3 r=sampleColor(inPs.uv+vec2(texel.x,0.0));
        vec3 u=sampleColor(inPs.uv-vec2(0.0,texel.y));
        vec3 d=sampleColor(inPs.uv+vec2(0.0,texel.y));
        vec3 center=sampleColor(inPs.uv);
        vec3 low=min(center,min(min(l,r),min(u,d)));
        vec3 high=max(center,max(max(l,r),max(u,d)));
        c=clamp(c+presentParams.y*(center-(l+r+u+d)*0.25),low,high);
    }
    fragColor=vec4(clamp(c,0.0,1.0),1.0);
}
