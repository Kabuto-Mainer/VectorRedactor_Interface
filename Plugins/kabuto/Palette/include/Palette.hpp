#pragma once

#include "Common/IPalette.hpp"
#include "Interfaces/Package.hpp"
#include "kabuto/UIFW/export/IUIFramework.hpp"

#include <memory>
#include <string>
#include <vector>

extern "C" InitPackageFunc INIT_PACKAGE_FUNC_NAME;

namespace Kabuto
{

namespace Palette
{

inline constexpr IRenderer::Color DEFAULT_COLOR{0, 122, 255, 255};

std::vector<IRenderer::Color> defaultSwatches();

struct PaletteConfig
{
    float                         left          = 16.0F;
    float                         top           = 948.0F;
    float                         width         = 1'888.0F;
    float                         height        = 116.0F;
    float                         padding       = 8.0F;
    float                         swatch_size   = 32.0F;
    float                         gap           = 6.0F;
    int                           rows          = 2;
    int                           columns       = 16;
    std::string                   label         = "Палитра";
    IRenderer::Color              default_color = DEFAULT_COLOR;
    std::vector<IRenderer::Color> swatches      = defaultSwatches();
};

class CPalette final : public Common::IPalette
{
public:
    CPalette(const CPalette&)            = delete;
    CPalette(CPalette&&)                 = delete;
    CPalette& operator=(const CPalette&) = delete;
    CPalette& operator=(CPalette&&)      = delete;

    static CPalette& instance();

    Color color() const override;
    void  setColor(const Color& new_color) override;

private:
    CPalette();
    ~CPalette() override = default;

    Color color_;
}; // class CPalette

std::unique_ptr<IUIFramework::WindowMenu> createPaletteWindow(IUIFramework& framework, Common::IPalette& palette,
                                                              const PaletteConfig& config);

} // namespace Palette

} // namespace Kabuto
