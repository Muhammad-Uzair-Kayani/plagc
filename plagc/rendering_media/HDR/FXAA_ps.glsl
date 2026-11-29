#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 aaParams;
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vec3 sampleColor(vec2 uv) { return texture(vkSampler2D(tex0,samp0),uv).rgb; }
// Compact FXAA-style directional filter; use perceptual luma for edge detection,
// but keep the filtered color scene-linear for correct output encoding.
float luma(vec3 c) { return sqrt(max(dot(c,vec3(0.2126,0.7152,0.0722)),0.0)); }
void main() {
    vec2 uv=inPs.uv;
    vec3 center=sampleColor(uv);
    if (aaParams.x<0.5) { fragColor=vec4(center,1.0); return; }
    vec2 px=1.0/vec2(textureSize(vkSampler2D(tex0,samp0),0));
    float m=luma(center);
    float nw=luma(sampleColor(uv+px*vec2(-1,-1)));
    float ne=luma(sampleColor(uv+px*vec2(1,-1)));
    float sw=luma(sampleColor(uv+px*vec2(-1,1)));
    float se=luma(sampleColor(uv+px*vec2(1,1)));
    float lo=min(m,min(min(nw,ne),min(sw,se)));
    float hi=max(m,max(max(nw,ne),max(sw,se)));
    if (hi-lo<max(aaParams.z,hi*aaParams.y)) { fragColor=vec4(center,1.0); return; }
    vec2 dir=vec2(-((nw+ne)-(sw+se)),(nw+sw)-(ne+se));
    float reduce=max((nw+ne+sw+se)*0.03125,0.0078125);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),vec2(-8),vec2(8))*px;
    vec3 a=0.5*(sampleColor(uv-dir/6.0)+sampleColor(uv+dir/6.0));
    vec3 b=0.5*a+0.25*(sampleColor(uv-dir*0.5)+sampleColor(uv+dir*0.5));
    float lb=luma(b);
    fragColor=vec4(clamp(lb<lo||lb>hi?a:b,0.0,1.0),1.0);
}
