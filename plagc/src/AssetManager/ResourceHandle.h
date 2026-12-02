#pragma once
#include <cstdint>
namespace plagc
{
    using ResourceHandle = std::uint64_t;
    constexpr ResourceHandle InvalidResource = 0;

    enum class TextureUsage
    {
        ColorSRGB,
        Linear,
        Normal
    };

    class MeshHandle final
    {
    public:
        MeshHandle() = default;
        explicit operator bool() const noexcept { return m_Value != InvalidResource; }
        bool operator==(const MeshHandle&) const = default;
        ResourceHandle AsResource() const noexcept { return m_Value; }
    private:
        friend class ResourceManager;
        explicit MeshHandle(ResourceHandle value) : m_Value(value) {}
        ResourceHandle m_Value = InvalidResource;
    };
    class TextureHandle final
    {
    public:
        TextureHandle() = default;
        explicit operator bool() const noexcept { return m_Value != InvalidResource; }
        bool operator==(const TextureHandle&) const = default;
        ResourceHandle AsResource() const noexcept { return m_Value; }
    private:
        friend class ResourceManager;
        explicit TextureHandle(ResourceHandle value) : m_Value(value) {}
        ResourceHandle m_Value = InvalidResource;
    };
}
