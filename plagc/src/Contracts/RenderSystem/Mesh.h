#pragma once
#include <string>

namespace plagc
{
    class Mesh
    {
    public:
        virtual ~Mesh() = default;
        virtual const std::string& GetName() const = 0;
    };
}
