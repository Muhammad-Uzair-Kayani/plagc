#pragma once
#include "Contracts/RenderSystem/Light.h"
#include <cmath>
#include <initializer_list>
#include <stdexcept>
namespace plagc::RenderingValidation
{
    inline void Finite(std::initializer_list<float> values) { for(float v : values) if (!std::isfinite(v)) throw std::invalid_argument("Non-finite rendering parameter"); }
    inline void NonNegative(std::initializer_list<float> values) { Finite(values); for(float v : values) if (v < 0) throw std::invalid_argument("Negative rendering parameter"); }
    inline void Direction(float x,float y,float z) { Finite({x,y,z}); if (!(x*x+y*y+z*z>0) || !std::isfinite(x*x+y*y+z*z)) throw std::invalid_argument("Invalid direction"); }
    inline void Positive(std::initializer_list<float> values) { Finite(values); for(float v : values) if (!(v > 0)) throw std::invalid_argument("Expected positive parameter"); }
    inline void Clip(float n,float f,bool infinite) { Positive({n}); Finite({f}); if (!(f > n || (infinite && f==0))) throw std::invalid_argument("Invalid clip range"); }
    inline void Shadow(const LightShadowSettings& s) { NonNegative({s.FarDistance}); Finite({s.NearClip,s.FarClip}); if (!(s.NearClip == -1 || s.NearClip > 0) || !(s.FarClip == -1 || s.FarClip > 0) || (s.NearClip > 0 && s.FarClip > 0 && s.FarClip <= s.NearClip)) throw std::invalid_argument("Invalid shadow distances"); }
}
