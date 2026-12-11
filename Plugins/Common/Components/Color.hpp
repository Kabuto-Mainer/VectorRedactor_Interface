#pragma once

#include "Interfaces/IRenderer.hpp"
#include "AComponent.hpp"

namespace Common::Components
{

class Color : public AComponent
{
public:
    static constexpr AComponent::ID COID = 0xfff00b13f7c2cd74;

    virtual IRenderer::Color color() const                           = 0;
    virtual void             setColor(const IRenderer::Color& color) = 0;
};

}
