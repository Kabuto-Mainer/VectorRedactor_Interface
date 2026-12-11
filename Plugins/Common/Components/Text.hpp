#pragma once

#include "Interfaces/IRenderer.hpp"
#include "AComponent.hpp"

namespace Common::Components
{

class Text : public AComponent
{
public:
    static constexpr const AComponent::ID COID = 0xfff00b13f6e44c06;

    Text()           = default;
    ~Text() override = default;

    const IRenderer::TextFormat& getFormat() const;
    void                         setFormat(const IRenderer::TextFormat& format);

protected:
    IRenderer::TextFormat format_{};
};

}
