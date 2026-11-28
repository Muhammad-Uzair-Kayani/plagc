#pragma once
#include <string>

namespace plagc
{
    class Texture
    {
    public:
        virtual ~Texture() = default;
        virtual const std::string& GetName() const = 0;
    };
}
