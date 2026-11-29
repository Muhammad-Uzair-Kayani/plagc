#version ogre_glsl_ver_330
vulkan_layout( location = 0 ) in VertexData { vec2 uv; } inPs;
vulkan_layout( location = 0 ) out vec4 fragColor;
vulkan( layout( ogre_P0 ) uniform Params { )
uniform vec4 hdrParams;
uniform vec4 adaptParams;
vulkan( }; )
vulkan_layout( ogre_t0 ) uniform texture2D tex0;
vulkan( layout( ogre_s0 ) uniform sampler samp0; )
vulkan_layout( ogre_t1 ) uniform texture2D tex1;
vulkan( layout( ogre_s1 ) uniform sampler samp1; )
// hdrParams: compensation, min/max automatic EV, auto enabled.
// adaptParams: temporal enabled, EV rise/fall rates, delta seconds.
void main() {
    float ev = hdrParams.x;
    if (hdrParams.w > 0.5) {
        float sumLog = 0.0;
        for (int y=0; y<16; ++y) for (int x=0; x<16; ++x) {
            vec2 uv = (vec2(float(x),float(y))+vec2(0.5))/16.0;
            vec3 c = max(texture(vkSampler2D(tex0,samp0),uv).rgb,vec3(0.0));
            sumLog += log2(max(dot(c,vec3(0.2126,0.7152,0.0722)),0.0001));
        }
        ev += clamp(log2(0.18)-sumLog/256.0,hdrParams.y,hdrParams.z);
    }
    if (hdrParams.w > 0.5 && adaptParams.x > 0.5) {
        float previous = texture(vkSampler2D(tex1,samp1),vec2(0.5)).r;
        if (previous > 0.0 && !isnan(previous) && !isinf(previous)) {
            float oldEV = log2(previous);
            float rate = ev > oldEV ? adaptParams.y : adaptParams.z;
            ev = mix(oldEV,ev,1.0-exp(-rate*adaptParams.w));
        }
    }
    fragColor = vec4(exp2(ev),0.0,0.0,1.0);
}
