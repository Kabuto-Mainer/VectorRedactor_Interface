#pragma once

#include "Core/ApplicationCore.hpp"
#include "UIFramework/UIFramework.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace Yasha
{

inline constexpr IID IID_PALETTE = 6;

class IPalette
{
public:
    virtual ~IPalette()                            = default;
    virtual IRenderer::Color selectedColor() const = 0;
}; // class IPalette

class Palette final : public TWidget
{
public:
    Palette(const Vec2F& position, std::vector<IRenderer::Color> colors);

    bool processEvent(const IInputPump::Event& event) override;
    void render() override;

    IRenderer::Color selectedColor() const;

private:
    class SelectColorCommand;
    class SwatchButton;

    void selectColor(std::size_t index);

    std::vector<std::unique_ptr<ACommand>> commands_;
    UI::ButtonPool                         pool_;
    std::vector<IRenderer::Color>          colors_;
    std::size_t                            selected_index_ = 0;
};

class CPalette final : public IPalette
{
public:
    explicit CPalette(Palette& palette) : palette_(palette)
    {
    }

    IRenderer::Color selectedColor() const override
    {
        return palette_.selectedColor();
    }

private:
    Palette& palette_;
};

ApplicationCore::Error initializePalette(const Vec2F& position, std::vector<IRenderer::Color> colors);

} // namespace Yasha
