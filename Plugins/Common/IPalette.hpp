#pragma once

#include "Interfaces/IID.hpp"
#include "Interfaces/IRenderer.hpp"


namespace Common
{

constexpr static const IID IID_IPALETTE = 0xFF'FC'FE'30'66'71'5F'E6;

class IPalette
{
public:
    using Color = IRenderer::Color;

    IPalette()          = default;
    virtual ~IPalette() = default;

    IPalette(const IPalette&)            = delete;
    IPalette(IPalette&&)                 = delete;
    IPalette& operator=(const IPalette&) = delete;
    IPalette& operator=(IPalette&&)      = delete;

    virtual Color color() const                    = 0;
    virtual void  setColor(const Color& new_color) = 0;
}; // class IPalette

}; // namespace Common
