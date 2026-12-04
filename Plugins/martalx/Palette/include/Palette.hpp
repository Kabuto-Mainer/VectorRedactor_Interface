#pragma once

#include "Common/IPalette.hpp"
#include "Interfaces/IRenderer.hpp"
#include "UIFW/UIFW.hpp"

namespace MartAlx
{

class Palette final : public Common::IPalette
{
private:
    Palette();
    class Node;

    IRenderer::Color color_;

public:
    Palette(const Palette&)            = delete;
    Palette(Palette&&)                 = delete;
    Palette& operator=(const Palette&) = delete;
    Palette& operator=(Palette&&)      = delete;

    static Palette& instance();

    IRenderer::Color color() const override;
    void             setColor(const IRenderer::Color& color) override;
};

class Palette::Node final : public UIFW::FramedWindow
{
private:
    static void presetColorButtonAction(const IRenderer::Color& preset_color);
    static void customColorButtonAction();

public:
    Node();
};

} // namespace MartAlx
