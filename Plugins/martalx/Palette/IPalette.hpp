#pragma once

#include "Interfaces/IID.hpp"
#include "Interfaces/IRenderer.hpp"

inline constexpr IID IID_PALETTE = 249;

class IPalette
{
public:
    virtual ~IPalette() = default;

    virtual IRenderer::Color color() const                           = 0;
    virtual void             setColor(const IRenderer::Color& color) = 0;
};
