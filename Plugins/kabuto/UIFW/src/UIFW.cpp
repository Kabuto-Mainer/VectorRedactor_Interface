#include "Common/IRendererEx1.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/Package.hpp"
#include "Utils/ACommand.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/TObject.hpp"
#include "Utils/Vec2F.hpp"
#include "export/IUIFramework.hpp"
#include "kabuto/JSON/export/IJSON.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace Kabuto
{

namespace UI
{

namespace
{

constexpr uint8_t OPAQUE_ALPHA      = 255;
constexpr float   CHANNEL_MAX       = 255.0F;
constexpr float   NO_ANGLE          = 0.0F;
constexpr char    CONFIG_FILENAME[] = "UIFW.json";

constexpr float SCROLLBAR_BUTTON_STEP     = 0.1F;
constexpr float SCROLLBAR_MIN_BUTTON_SIDE = 4.0F;
constexpr auto  SCROLLBAR_REPEAT_DELAY    = std::chrono::milliseconds(400);
constexpr auto  SCROLLBAR_REPEAT_INTERVAL = std::chrono::milliseconds(60);

constexpr char DEFAULT_THEME_NAME[] = "default";

struct PaletteStyle
{
    float lightness_threshold = 0.5F;
    float secondary_tint      = 0.15F;
    float canvas_tint         = 0.04F;
    float hover_mix           = 0.08F;
    float pressed_mix         = 0.16F;
    float border_mix          = 0.20F;
    float dark_surface_lift   = 0.08F;
    float light_surface_lift  = 0.50F;
};

struct Style
{
    int          font_size           = 16;
    float        text_width_factor   = 0.6F;
    float        padding             = 4.0F;
    float        header_height       = 28.0F;
    float        accent_line_height  = 2.0F;
    float        close_button_size   = 20.0F;
    float        menu_item_width     = 120.0F;
    float        menu_item_height    = 28.0F;
    float        pool_gap            = 4.0F;
    float        pool_drag_edge      = 2.0F;
    float        scrollbar_width     = 12.0F;
    float        scrollbar_min_thumb = 24.0F;
    float        scroll_step         = 24.0F;
    float        focus_border_width  = 2.0F;
    float        caret_width         = 2.0F;
    PaletteStyle palette;
};

struct ThemeDescription
{
    std::string      name;
    IRenderer::Color primary;
    IRenderer::Color secondary;
    IRenderer::Color neutral;
    IRenderer::Color accent;
    IRenderer::Color unical;
};

struct Settings
{
    Style                         style;
    std::string                   default_theme = DEFAULT_THEME_NAME;
    std::vector<ThemeDescription> themes;
    std::vector<std::string>      fonts;
};

IRenderer::Color makeColor(uint8_t r, uint8_t g, uint8_t b)
{
    return IRenderer::Color{r, g, b, OPAQUE_ALPHA};
}

std::vector<ThemeDescription> defaultThemes()
{
    return {
        {DEFAULT_THEME_NAME, makeColor(53, 132, 228), makeColor(222, 221, 218), makeColor(246, 245, 244),
         makeColor(28, 113, 216),makeColor(224,  27,  36)        },
        {            "dark", makeColor(53, 132, 228),  makeColor(61,  61,  61),  makeColor(36,  36,  36), makeColor(98, 160, 234),
         makeColor(255, 123, 107)},
    };
}

std::vector<std::string> defaultFonts()
{
    return {
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
    };
}

Settings defaultSettings()
{
    Settings settings;
    settings.themes = defaultThemes();
    settings.fonts  = defaultFonts();
    return settings;
}

struct Palette
{
    IRenderer::Color base;
    IRenderer::Color hover;
    IRenderer::Color pressed;
    IRenderer::Color text;
    IRenderer::Color border;
    IRenderer::Color surface;
    IRenderer::Color surface_text;
    IRenderer::Color canvas;
};

IRenderer::Color mix(const IRenderer::Color& from, const IRenderer::Color& to, float ratio)
{
    const auto channel = [ratio](uint8_t from_value, uint8_t to_value)
    {
        return static_cast<uint8_t>(static_cast<float>(from_value) +
                                    (static_cast<float>(to_value) - static_cast<float>(from_value)) * ratio);
    };
    return IRenderer::Color{channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b), OPAQUE_ALPHA};
}

float luminance(const IRenderer::Color& color)
{
    return (0.2126F * color.r + 0.7152F * color.g + 0.0722F * color.b) / CHANNEL_MAX;
}

IRenderer::Color contrastOf(const IRenderer::Color& color, float lightness_threshold)
{
    if (luminance(color) < lightness_threshold)
    {
        return IRenderer::Color{255, 255, 255, OPAQUE_ALPHA};
    }
    return IRenderer::Color{0, 0, 0, OPAQUE_ALPHA};
}

Palette derive(const IRenderer::Color& base, const IRenderer::Color& surface, const IRenderer::Color& canvas,
               const PaletteStyle& style)
{
    const IRenderer::Color text   = contrastOf(base, style.lightness_threshold);
    const IRenderer::Color panel  = mix(surface, base, style.secondary_tint);
    const IRenderer::Color tinted = mix(canvas, base, style.canvas_tint);
    return Palette{base,
                   mix(base, text, style.hover_mix),
                   mix(base, text, style.pressed_mix),
                   text,
                   mix(base, text, style.border_mix),
                   panel,
                   contrastOf(panel, style.lightness_threshold),
                   tinted};
}

struct Theme
{
    IRenderer::Color                                                       canvas;
    IRenderer::Color                                                       surface;
    IRenderer::Color                                                       accent;
    std::array<Palette, static_cast<std::size_t>(IUIFramework::Role::MAX)> palettes;

    Palette palette(IUIFramework::Role role) const;
};

inline Palette Theme::palette(IUIFramework::Role role) const
{
    return palettes[static_cast<std::size_t>(role)];
}

Theme makeTheme(const ThemeDescription& description, const PaletteStyle& style)
{
    const bool             dark = luminance(description.neutral) < style.lightness_threshold;
    const IRenderer::Color white{255, 255, 255, OPAQUE_ALPHA};
    const IRenderer::Color surface =
        mix(description.neutral, white, dark ? style.dark_surface_lift : style.light_surface_lift);
    const IRenderer::Color button = mix(description.neutral, description.secondary, style.secondary_tint);

    const std::array<IRenderer::Color, static_cast<std::size_t>(IUIFramework::Role::MAX)> role_bases{
        button, description.primary, description.unical
    };

    std::array<Palette, static_cast<std::size_t>(IUIFramework::Role::MAX)> palettes{};
    for (std::size_t index = 0; index < role_bases.size(); ++index)
    {
        palettes[index] = derive(role_bases[index], surface, description.neutral, style);
    }

    return Theme{description.neutral, surface, description.accent, palettes};
}

struct RenderContext
{
    const Theme*                     theme = nullptr;
    const Style*                     style = nullptr;
    std::optional<IRenderer::FontID> font;
    mutable IRenderer*               renderer = nullptr;
    mutable Common::IRendererEx1*    clip     = nullptr;
};

BoxF makeBox(const Vec2F& pos, const Vec2F& size)
{
    return BoxF(pos, pos + size);
}

struct TextMetrics
{
    float width;
    float height;
};

TextMetrics measureText(const std::string& text, const Style& style)
{
    std::size_t max_line = 0;
    std::size_t line     = 0;
    std::size_t lines    = 1;

    for (const unsigned char character : text)
    {
        if (character == '\n')
        {
            max_line = std::max(max_line, line);
            line     = 0;
            ++lines;
            continue;
        }
        /* Count UTF-8 code points, not continuation bytes. */
        if ((character & 0xC0U) != 0x80U)
        {
            ++line;
        }
    }
    max_line = std::max(max_line, line);

    return TextMetrics{static_cast<float>(max_line) * static_cast<float>(style.font_size) * style.text_width_factor,
                       static_cast<float>(lines) * static_cast<float>(style.font_size)};
}

BoxF ensureMinSize(const BoxF& box, float min_width, float min_height)
{
    const Vec2F size   = box.size();
    const Vec2F origin = box.topLeft();
    return makeBox(origin, Vec2F(std::max(size.x(), min_width), std::max(size.y(), min_height)));
}

BoxF fitToText(const BoxF& box, const std::optional<std::string>& text, bool has_icon, const Style& style)
{
    if (!text || text->empty())
    {
        return box;
    }

    const TextMetrics metrics    = measureText(*text, style);
    const float       icon_width = has_icon ? static_cast<float>(style.font_size) + style.padding : 0.0F;
    const float       min_width  = metrics.width + 2.0F * style.padding + icon_width;
    const float       min_height = metrics.height + 2.0F * style.padding;
    return ensureMinSize(box, min_width, min_height);
}

BoxF fitWindowBox(const BoxF& box, const std::optional<std::string>& label, float close_width, const Style& style)
{
    const TextMetrics metrics   = (label && !label->empty()) ? measureText(*label, style) : TextMetrics{0.0F, 0.0F};
    const float       reserved  = close_width > 0.0F ? close_width + 2.0F * style.padding : 0.0F;
    const float       min_width = metrics.width + 2.0F * style.padding + reserved;
    return ensureMinSize(box, min_width, style.header_height);
}

} // namespace

class UIWi final : public IUIFramework
{
public:
    UIWi(const UIWi&)            = delete;
    UIWi& operator=(const UIWi&) = delete;

    static UIWi& instance();

    std::unique_ptr<Button>       create(ButtonDescription& description) override;
    std::unique_ptr<Switcher>     create(SwitcherDescription& description) override;
    std::unique_ptr<ContextMenu>  create(ContextMenuDescription& description) override;
    std::unique_ptr<ButtonPool>   create(ButtonPoolDescription& description) override;
    std::unique_ptr<SwitcherPool> create(SwitcherPoolDescription& description) override;
    std::unique_ptr<WindowMenu>   create(WindowMenuDescription& description) override;

    std::unique_ptr<Label>       create(LabelDescription& description) override;
    std::unique_ptr<TextField>   create(TextFieldDescription& description) override;
    std::unique_ptr<TextArea>    create(TextAreaDescription& description) override;
    std::unique_ptr<ScrollView>  create(ScrollViewDescription& description) override;
    std::unique_ptr<ScrollBar>   create(ScrollBarDescription& description) override;
    std::unique_ptr<Slider>      create(SliderDescription& description) override;
    std::unique_ptr<Checkbox>    create(CheckboxDescription& description) override;
    std::unique_ptr<ProgressBar> create(ProgressBarDescription& description) override;

    void registryTheme(const std::string& name, const IRenderer::Color& primary, const IRenderer::Color& secondary,
                       const IRenderer::Color& neutral, const IRenderer::Color& accent,
                       const IRenderer::Color& unical) override;

    bool setTheme(const std::string& name) override;

    bool setFont(const std::string& path) override;

private:
    UIWi();
    ~UIWi() override = default;

    void loadFonts();

    Settings                               settings_;
    RenderContext                          context_;
    std::unordered_map<std::string, Theme> themes_;
};

namespace
{

std::filesystem::path executableDirectory()
{
    std::error_code             error;
    const std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error && !self.empty())
    {
        return self.parent_path();
    }

    return std::filesystem::current_path(error);
}

std::filesystem::path configFilePath()
{
    return executableDirectory() / "config" / CONFIG_FILENAME;
}

int hexDigit(char value)
{
    if (value >= '0' && value <= '9')
    {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f')
    {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F')
    {
        return value - 'A' + 10;
    }
    return -1;
}

std::optional<uint8_t> parseByte(const std::string& text, std::size_t index)
{
    const int high = hexDigit(text[index]);
    const int low  = hexDigit(text[index + 1]);
    if (high < 0 || low < 0)
    {
        return std::nullopt;
    }
    return static_cast<uint8_t>(high * 16 + low);
}

std::optional<IRenderer::Color> parseColor(const std::string& text)
{
    if ((text.size() != 7 && text.size() != 9) || text.front() != '#')
    {
        return std::nullopt;
    }

    const std::optional<uint8_t> red   = parseByte(text, 1);
    const std::optional<uint8_t> green = parseByte(text, 3);
    const std::optional<uint8_t> blue  = parseByte(text, 5);
    if (!red || !green || !blue)
    {
        return std::nullopt;
    }

    uint8_t alpha = OPAQUE_ALPHA;
    if (text.size() == 9)
    {
        const std::optional<uint8_t> parsed = parseByte(text, 7);
        if (!parsed)
        {
            return std::nullopt;
        }
        alpha = *parsed;
    }

    return IRenderer::Color{*red, *green, *blue, alpha};
}

std::optional<IRenderer::Color> parseColorField(const Kabuto::IJSON::Value& object, const char* field)
{
    const auto value = object.get<Kabuto::IJSON::TypeValue::STRING>(field);
    if (!value)
    {
        return std::nullopt;
    }
    return parseColor(value->getValue());
}

void readIntField(const Kabuto::IJSON::Value& object, const char* field, int& target, int minimum)
{
    const auto value = object.get<Kabuto::IJSON::TypeValue::INT>(field);
    if (value && value->getValue() >= minimum)
    {
        target = value->getValue();
    }
}

void readFloatField(const Kabuto::IJSON::Value& object, const char* field, float& target, float minimum, float maximum)
{
    const auto value = object.get<Kabuto::IJSON::TypeValue::FLOAT>(field);
    if (!value)
    {
        return;
    }

    const float parsed = value->getValue();
    if (parsed >= minimum && parsed <= maximum)
    {
        target = parsed;
    }
}

std::optional<Kabuto::IJSON::Value> objectField(const Kabuto::IJSON::Value& root, const char* field)
{
    const auto value = root.get<Kabuto::IJSON::TypeValue::OBJECT>(field);
    if (!value)
    {
        return std::nullopt;
    }
    return value->getValue();
}

void readFontConfig(const Kabuto::IJSON::Value& root, Style& style)
{
    const auto font = objectField(root, "font");
    if (!font)
    {
        return;
    }

    readIntField(*font, "size", style.font_size, 1);
    readFloatField(*font, "width_factor", style.text_width_factor, 0.0F, 10.0F);
}

void readLayoutConfig(const Kabuto::IJSON::Value& root, Style& style)
{
    const auto layout = objectField(root, "layout");
    if (!layout)
    {
        return;
    }

    readFloatField(*layout, "padding", style.padding, 0.0F, 10'000.0F);
    readFloatField(*layout, "header_height", style.header_height, 0.0F, 10'000.0F);
    readFloatField(*layout, "accent_line_height", style.accent_line_height, 0.0F, 10'000.0F);
    readFloatField(*layout, "close_button_size", style.close_button_size, 0.0F, 10'000.0F);
    readFloatField(*layout, "menu_item_width", style.menu_item_width, 0.0F, 10'000.0F);
    readFloatField(*layout, "menu_item_height", style.menu_item_height, 0.0F, 10'000.0F);
    readFloatField(*layout, "pool_gap", style.pool_gap, 0.0F, 10'000.0F);
    readFloatField(*layout, "pool_drag_edge", style.pool_drag_edge, 0.0F, 10'000.0F);
    readFloatField(*layout, "scrollbar_width", style.scrollbar_width, 0.0F, 10'000.0F);
    readFloatField(*layout, "scrollbar_min_thumb", style.scrollbar_min_thumb, 0.0F, 10'000.0F);
    readFloatField(*layout, "scroll_step", style.scroll_step, 0.0F, 10'000.0F);
    readFloatField(*layout, "focus_border_width", style.focus_border_width, 0.0F, 10'000.0F);
    readFloatField(*layout, "caret_width", style.caret_width, 0.0F, 10'000.0F);
}

void readPaletteConfig(const Kabuto::IJSON::Value& root, PaletteStyle& palette)
{
    const auto value = objectField(root, "palette");
    if (!value)
    {
        return;
    }

    readFloatField(*value, "lightness_threshold", palette.lightness_threshold, 0.0F, 1.0F);
    readFloatField(*value, "secondary_tint", palette.secondary_tint, 0.0F, 1.0F);
    readFloatField(*value, "canvas_tint", palette.canvas_tint, 0.0F, 1.0F);
    readFloatField(*value, "hover_mix", palette.hover_mix, 0.0F, 1.0F);
    readFloatField(*value, "pressed_mix", palette.pressed_mix, 0.0F, 1.0F);
    readFloatField(*value, "border_mix", palette.border_mix, 0.0F, 1.0F);
    readFloatField(*value, "dark_surface_lift", palette.dark_surface_lift, 0.0F, 1.0F);
    readFloatField(*value, "light_surface_lift", palette.light_surface_lift, 0.0F, 1.0F);
}

void readThemesConfig(const Kabuto::IJSON::Value& root, std::vector<ThemeDescription>& themes)
{
    const auto value = root.get<Kabuto::IJSON::TypeValue::ARRAY>("themes");
    if (!value)
    {
        return;
    }

    const Kabuto::IJSON::Value array = value->getValue();

    std::vector<ThemeDescription> parsed;
    for (std::size_t index = 0; index < array.size(); ++index)
    {
        const auto item = array[index];
        if (!item)
        {
            continue;
        }

        const auto name = item->get<Kabuto::IJSON::TypeValue::STRING>("name");
        if (!name || name->getValue().empty())
        {
            continue;
        }

        const std::optional<IRenderer::Color> primary   = parseColorField(*item, "primary");
        const std::optional<IRenderer::Color> secondary = parseColorField(*item, "secondary");
        const std::optional<IRenderer::Color> neutral   = parseColorField(*item, "neutral");
        const std::optional<IRenderer::Color> accent    = parseColorField(*item, "accent");
        const std::optional<IRenderer::Color> unical    = parseColorField(*item, "unical");
        if (!primary || !secondary || !neutral || !accent || !unical)
        {
            continue;
        }

        parsed.push_back(ThemeDescription{name->getValue(), *primary, *secondary, *neutral, *accent, *unical});
    }

    if (!parsed.empty())
    {
        themes = std::move(parsed);
    }
}

void readFontsConfig(const Kabuto::IJSON::Value& root, std::vector<std::string>& fonts)
{
    const auto value = root.get<Kabuto::IJSON::TypeValue::ARRAY>("fonts");
    if (!value)
    {
        return;
    }

    const Kabuto::IJSON::Value array = value->getValue();

    std::vector<std::string> parsed;
    for (std::size_t index = 0; index < array.size(); ++index)
    {
        const auto item = array[index];
        if (!item)
        {
            continue;
        }

        const auto text = item->get<Kabuto::IJSON::TypeValue::STRING>();
        if (text && !text->getValue().empty())
        {
            parsed.push_back(text->getValue());
        }
    }

    if (!parsed.empty())
    {
        fonts = std::move(parsed);
    }
}

Kabuto::IJSON* queryJSON()
{
    Kabuto::IJSON* json = nullptr;
    if (ApplicationCore::instance().queryInterface(Kabuto::IID_JSON, reinterpret_cast<void**>(&json)) !=
        ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }
    return json;
}

Settings loadSettings(const std::filesystem::path& path)
{
    Settings settings = defaultSettings();

    Kabuto::IJSON* json = queryJSON();
    if (json == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "UI config '%s': IJSON is not available, using defaults", path.string().c_str());
        return settings;
    }

    const std::optional<Kabuto::IJSON::Value> root = json->parse(path.string());
    if (!root)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "UI config '%s' not found or invalid, using defaults",
                             path.string().c_str());
        return settings;
    }

    if (const auto default_theme = root->get<Kabuto::IJSON::TypeValue::STRING>("default_theme"))
    {
        if (!default_theme->getValue().empty())
        {
            settings.default_theme = default_theme->getValue();
        }
    }

    readFontsConfig(*root, settings.fonts);
    readThemesConfig(*root, settings.themes);
    readFontConfig(*root, settings.style);
    readLayoutConfig(*root, settings.style);
    readPaletteConfig(*root, settings.style.palette);

    return settings;
}

IRenderer* queryRenderer()
{
    IRenderer* renderer = nullptr;
    if (ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer)) !=
        ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }
    return renderer;
}

IRenderer* acquireRenderer(const RenderContext& context)
{
    if (context.renderer == nullptr)
    {
        context.renderer = queryRenderer();
    }
    return context.renderer;
}

Common::IRendererEx1* queryRendererClip()
{
    Common::IRendererEx1* clip = nullptr;
    if (ApplicationCore::instance().queryInterface(Common::IID_RENDERER_EX1, reinterpret_cast<void**>(&clip)) !=
        ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }
    return clip;
}

Common::IRendererEx1* acquireClip(const RenderContext& context)
{
    if (context.clip == nullptr)
    {
        context.clip = queryRendererClip();
    }
    return context.clip;
}

const IInputPump::EventMouse* asMouse(const IInputPump::Event& event)
{
    return std::get_if<IInputPump::EventMouse>(&event);
}

const IInputPump::EventKeyboard* asKeyboard(const IInputPump::Event& event)
{
    return std::get_if<IInputPump::EventKeyboard>(&event);
}

bool hasShift(const IInputPump::EventKeyboard& key)
{
    using Modifier = IInputPump::EventKeyboard::Modifier;
    auto& key_ref  = const_cast<IInputPump::EventKeyboard&>(key);
    return key_ref.hasModifiers(Modifier::LEFT_SHIFT) || key_ref.hasModifiers(Modifier::RIGHT_SHIFT);
}

/* Клавиша -> ASCII-символ. В IInputPump нет символьного ввода, поэтому текст
 * набирается по кодам клавиш и модификатору Shift (только ASCII/раскладка US). */
std::optional<char> keyToChar(IInputPump::EventKeyboard::Key key, bool shift)
{
    using Key      = IInputPump::EventKeyboard::Key;
    const int code = static_cast<int>(key);

    if (code >= static_cast<int>(Key::A) && code <= static_cast<int>(Key::Z))
    {
        const char base = shift ? 'A' : 'a';
        return static_cast<char>(base + (code - static_cast<int>(Key::A)));
    }
    if (code >= static_cast<int>(Key::NUM_1) && code <= static_cast<int>(Key::NUM_0))
    {
        static constexpr char LOWER[] = "1234567890";
        static constexpr char UPPER[] = "!@#$%^&*()";
        const int             index   = code - static_cast<int>(Key::NUM_1);
        return shift ? UPPER[index] : LOWER[index];
    }

    switch (key)
    {
        case Key::SPACE:
            return ' ';
        case Key::MINUS:
            return shift ? '_' : '-';
        case Key::EQUALS:
            return shift ? '+' : '=';
        case Key::LEFTBRACKET:
            return shift ? '{' : '[';
        case Key::RIGHTBRACKET:
            return shift ? '}' : ']';
        case Key::BACKSLASH:
            return shift ? '|' : '\\';
        case Key::NONUSHASH:
            return shift ? '~' : '#';
        case Key::SEMICOLON:
            return shift ? ':' : ';';
        case Key::APOSTROPHE:
            return shift ? '"' : '\'';
        case Key::COMMA:
            return shift ? '<' : ',';
        case Key::PERIOD:
            return shift ? '>' : '.';
        case Key::SLASH:
            return shift ? '?' : '/';
        default:
            return std::nullopt;
    }
}

/* Перемещение по UTF-8 кодовым точкам (ввод ASCII, но исходный текст может
 * быть произвольным UTF-8). */
std::size_t nextCodepoint(const std::string& text, std::size_t index)
{
    if (index >= text.size())
    {
        return text.size();
    }
    std::size_t cursor = index + 1;
    while (cursor < text.size() && (static_cast<unsigned char>(text[cursor]) & 0xC0U) == 0x80U)
    {
        ++cursor;
    }
    return cursor;
}

std::size_t prevCodepoint(const std::string& text, std::size_t index)
{
    if (index == 0)
    {
        return 0;
    }
    std::size_t cursor = index - 1;
    while (cursor > 0 && (static_cast<unsigned char>(text[cursor]) & 0xC0U) == 0x80U)
    {
        --cursor;
    }
    return cursor;
}

std::size_t codepointCount(const std::string& text)
{
    std::size_t count = 0;
    for (const unsigned char character : text)
    {
        if ((character & 0xC0U) != 0x80U)
        {
            ++count;
        }
    }
    return count;
}

std::size_t codepointToByteIndex(const std::string& text, std::size_t codepoint)
{
    std::size_t index = 0;
    for (std::size_t count = 0; count < codepoint && index < text.size(); ++count)
    {
        index = nextCodepoint(text, index);
    }
    return index;
}

std::optional<IRenderer::TextureID> loadIcon(const std::optional<IUIFramework::Icon>& icon)
{
    if (!icon)
    {
        return std::nullopt;
    }

    if (const auto* texture = std::get_if<IRenderer::TextureID>(&*icon))
    {
        return *texture;
    }

    IRenderer* renderer = queryRenderer();
    if (!renderer)
    {
        return std::nullopt;
    }
    return renderer->loadTexture(std::get<std::string>(*icon));
}

void drawPanel(IRenderer* renderer, const IRenderer::Color& fill, const IRenderer::Color& border, const BoxF& box)
{
    renderer->renderRect(fill, box, NO_ANGLE);
    renderer->renderRectLines(border, box, NO_ANGLE);
}

void drawText(IRenderer* renderer, const RenderContext& context, const std::string& text, const IRenderer::Color& color,
              const BoxF& box)
{
    if (!context.font)
    {
        return;
    }
    renderer->renderText(color, box, text,
                         IRenderer::TextFormat{.font            = *context.font,
                                               .font_size       = context.style->font_size,
                                               .overflow_action = IRenderer::TextOverflowAction::TAILREPLACE,
                                               .h_align         = IRenderer::TextHAlign::LEFT,
                                               .w_align         = IRenderer::TextWAlign::CENTER,
                                               .padding         = context.style->padding,
                                               .line_spacing    = 0.0F,
                                               .wrap            = false});
}

BoxF insetBox(const BoxF& box, float inset)
{
    return makeBox(box.topLeft() + Vec2F(inset, inset), box.size() - Vec2F(2.0F * inset));
}

BoxF squareBoxCentered(const BoxF& box)
{
    const float side = std::min(box.size().x(), box.size().y());
    BoxF        square(Vec2F(side, side));
    square.setCenter(box.center());
    return square;
}

BoxF leftSquareBox(const BoxF& box)
{
    const float side = std::min(box.size().x(), box.size().y());
    const float top  = box.center().y() - side / 2.0F;
    return makeBox(Vec2F(box.left(), top), Vec2F(side, side));
}

float contentPadding(const BoxF& box, const Style& style)
{
    const float side = std::min(box.size().x(), box.size().y());
    return std::min(style.padding, std::max(0.0F, (side - static_cast<float>(style.font_size) - style.padding) / 2.0F));
}

void drawControlText(IRenderer* renderer, const RenderContext& context, const std::string& text,
                     const IRenderer::Color& color, const BoxF& box)
{
    if (!context.font)
    {
        return;
    }
    renderer->renderText(color, box, text,
                         IRenderer::TextFormat{.font            = *context.font,
                                               .font_size       = context.style->font_size,
                                               .overflow_action = IRenderer::TextOverflowAction::TAILREPLACE,
                                               .h_align         = IRenderer::TextHAlign::CENTER,
                                               .w_align         = IRenderer::TextWAlign::CENTER,
                                               .padding         = contentPadding(box, *context.style),
                                               .line_spacing    = 0.0F,
                                               .wrap            = false});
}

void drawControlContent(IRenderer* renderer, const RenderContext& context,
                        const std::optional<IRenderer::TextureID>& icon, const std::optional<std::string>& text,
                        const IRenderer::Color& color, const BoxF& box)
{
    const BoxF inner = insetBox(box, contentPadding(box, *context.style));

    if (icon && text)
    {
        const BoxF icon_box = leftSquareBox(inner);
        renderer->renderTexture(*icon, icon_box, NO_ANGLE);

        const BoxF text_box =
            makeBox(Vec2F(icon_box.right(), box.top()), Vec2F(box.right() - icon_box.right(), box.size().y()));
        drawControlText(renderer, context, *text, color, text_box);
        return;
    }

    if (icon)
    {
        renderer->renderTexture(*icon, squareBoxCentered(inner), NO_ANGLE);
        return;
    }

    if (text)
    {
        drawControlText(renderer, context, *text, color, box);
    }
}

void drawTextAligned(IRenderer* renderer, const RenderContext& context, const std::string& text,
                     const IRenderer::Color& color, const BoxF& box, IRenderer::TextHAlign h_align,
                     IRenderer::TextWAlign w_align, bool wrap,
                     IRenderer::TextOverflowAction overflow = IRenderer::TextOverflowAction::TAILREPLACE)
{
    if (!context.font || text.empty())
    {
        return;
    }
    renderer->renderText(color, box, text,
                         IRenderer::TextFormat{.font            = *context.font,
                                               .font_size       = context.style->font_size,
                                               .overflow_action = overflow,
                                               .h_align         = h_align,
                                               .w_align         = w_align,
                                               .padding         = context.style->padding,
                                               .line_spacing    = 0.0F,
                                               .wrap            = wrap});
}

BoxF layoutPool(std::list<std::unique_ptr<TObject>>& children, const BoxF& bounds, IUIFramework::Direction direction,
                float gap)
{
    /* Children keep their current main-axis size and are stretched across the
     * pool. When they do not fit, the pool grows forward along its direction. */
    const bool  vertical = direction == IUIFramework::Direction::VERTICAL;
    const Vec2F origin   = bounds.topLeft();
    const Vec2F current  = bounds.size();

    std::vector<float> main_sizes;
    main_sizes.reserve(children.size());

    float total     = 0.0F;
    float max_cross = 0.0F;
    for (const auto& child : children)
    {
        const Vec2F child_size  = static_cast<const TWidget&>(*child).box().size();
        const float main        = std::max(vertical ? child_size.y() : child_size.x(), 0.0F);
        const float child_cross = vertical ? child_size.x() : child_size.y();
        main_sizes.push_back(main);
        total += main;
        max_cross = std::max(max_cross, child_cross);
    }

    if (!main_sizes.empty())
    {
        total += gap * static_cast<float>(main_sizes.size() - 1);
    }

    const float cross = std::max(vertical ? current.x() : current.y(), max_cross);
    Vec2F       size  = current;
    if (vertical)
    {
        size.setX(cross);
        size.setY(std::max(current.y(), total));
    }
    else
    {
        size.setY(cross);
        size.setX(std::max(current.x(), total));
    }

    float       offset = 0.0F;
    std::size_t index  = 0;
    for (auto& child : children)
    {
        const float main       = main_sizes[index++];
        const Vec2F position   = vertical ? Vec2F(0.0F, offset) : Vec2F(offset, 0.0F);
        const Vec2F child_size = vertical ? Vec2F(cross, main) : Vec2F(main, cross);
        static_cast<TWidget&>(*child).setBox(makeBox(position, child_size));
        offset += main + gap;
    }

    return makeBox(origin, size);
}

enum class PressResult
{
    IGNORED,
    CONSUMED,
    CLICKED,
};

class PressTracker
{
public:
    PressTracker()                               = default;
    PressTracker(const PressTracker&)            = delete;
    PressTracker& operator=(const PressTracker&) = delete;
    ~PressTracker();

    PressResult process(const BoxF& bounds, const IInputPump::Event& event);

    bool isActive() const;
    void reset();

    IRenderer::Color background(const IRenderer::Color& idle, const Palette& palette) const;

private:
    inline static PressTracker* active_ = nullptr;

    bool hovered_ = false;
    bool pressed_ = false;
};

inline PressTracker::~PressTracker()
{
    if (active_ == this)
    {
        active_ = nullptr;
    }
}

inline bool PressTracker::isActive() const
{
    return active_ == this;
}

inline void PressTracker::reset()
{
    if (active_ == this)
    {
        active_ = nullptr;
    }
    hovered_ = false;
    pressed_ = false;
}

inline PressResult PressTracker::process(const BoxF& bounds, const IInputPump::Event& event)
{
    const IInputPump::EventMouse* mouse = asMouse(event);
    if (!mouse)
    {
        return PressResult::IGNORED;
    }

    const bool inside = bounds.contains(mouse->cursorPos());
    hovered_          = inside;

    switch (mouse->type())
    {
        case IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING:
            if (!inside)
            {
                if (active_ == this)
                {
                    active_  = nullptr;
                    pressed_ = false;
                }
                return PressResult::IGNORED;
            }

            if (active_ != nullptr && active_ != this)
            {
                /* A new press means the previous button was released. Do not
                 * let a lost release keep the whole UI captured forever. */
                active_->reset();
            }

            active_  = this;
            pressed_ = true;
            return PressResult::CONSUMED;

        case IInputPump::EventMouse::Type::LEFT_BUTTON_RELEASING:
            if (active_ != this)
            {
                pressed_ = false;
                return PressResult::IGNORED;
            }

            active_ = nullptr;
            if (!pressed_)
            {
                return PressResult::IGNORED;
            }
            pressed_ = false;
            return inside ? PressResult::CLICKED : PressResult::CONSUMED;

        default:
            return PressResult::IGNORED;
    }
}

inline IRenderer::Color PressTracker::background(const IRenderer::Color& idle, const Palette& palette) const
{
    if (pressed_)
    {
        return palette.pressed;
    }
    if (hovered_)
    {
        return palette.hover;
    }
    return idle;
}

void runAction(const IUIFramework::Action& action)
{
    /* Copy the callbacks first: a callback may destroy the widget that owns
     * the action (for example, a window close callback). */
    const std::vector<std::function<void(void)>> callbacks = action.callbacks;
    for (const auto& callback : callbacks)
    {
        callback();
    }
}

Vec2F globalCenter(const TWidget& widget)
{
    return widget.mapLocalToGlobal(widget.box().size() / 2.0F);
}

BoxF globalBounds(const TWidget& widget)
{
    BoxF bounds(widget.box().size());
    bounds.setCenter(globalCenter(widget));
    return bounds;
}

struct DragState
{
    bool  dragging = false;
    Vec2F offset;
};

bool isOnEdge(const BoxF& box, const Vec2F& point, float thickness)
{
    if (!box.contains(point))
    {
        return false;
    }

    return (point.x() - box.left() <= thickness) ||
           (box.right() - point.x() <= thickness) ||
           (point.y() - box.top() <= thickness) ||
           (box.bottom() - point.y() <= thickness);
}

bool startDrag(TWidget& widget, DragState& state, const IInputPump::Event& event, const BoxF& area,
               float edge_thickness = 0.0F)
{
    const IInputPump::EventMouse* mouse = asMouse(event);
    if (!mouse ||
        mouse->type() != IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING ||
        !area.contains(mouse->cursorPos()))
    {
        return false;
    }

    if (edge_thickness > 0.0F && !isOnEdge(area, mouse->cursorPos(), edge_thickness))
    {
        return false;
    }

    state.dragging = true;
    state.offset   = mouse->cursorPos() - globalBounds(widget).topLeft();
    return true;
}

bool processDrag(TWidget& widget, DragState& state, const IInputPump::Event& event)
{
    const IInputPump::EventMouse* mouse = asMouse(event);
    if (!mouse || !state.dragging)
    {
        return false;
    }

    switch (mouse->type())
    {
        case IInputPump::EventMouse::Type::MOTION:
        {
            const Vec2F parent_origin =
                widget.parent() != nullptr ? widget.parent()->mapLocalToGlobal(Vec2F(0.0F, 0.0F)) : Vec2F(0.0F, 0.0F);
            const Vec2F new_top_left = mouse->cursorPos() - state.offset - parent_origin;
            widget.setBox(makeBox(new_top_left, widget.box().size()));
            return true;
        }

        case IInputPump::EventMouse::Type::LEFT_BUTTON_RELEASING:
            state.dragging = false;
            return true;

        default:
            return true;
    }
}

/* Управление фокусом клавиатуры.
 *
 * События клавиатуры не имеют координат и распространяются по дереву виджетов,
 * поэтому фокус хранится глобально внутри UIFW. Фокусируемые виджеты
 * регистрируют себя в порядке создания — это же задаёт порядок обхода по Tab. */
class FocusManager
{
public:
    static void     focus(TWidget* widget);
    static void     clear();
    static TWidget* focused();

    static void registerWidget(TWidget* widget);
    static void unregisterWidget(TWidget* widget);

    static void cycle(bool backward);

private:
    static TWidget*              focused_;
    static std::vector<TWidget*> order_;
};

bool isFocusableEnabled(const TWidget& widget);

class ButtonObject final : public IUIFramework::Button
{
public:
    ButtonObject(const RenderContext& context, const BoxF& bounds, std::optional<std::string> text,
                 std::optional<IRenderer::TextureID> icon, IUIFramework::Role role, IUIFramework::Action on_press);

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

private:
    const RenderContext&                context_;
    std::optional<std::string>          text_;
    std::optional<IRenderer::TextureID> icon_;
    IUIFramework::Role                  role_;
    IUIFramework::Action                on_press_;
    PressTracker                        press_;
    TObject*                            parent_ = nullptr;
};

inline ButtonObject::ButtonObject(const RenderContext& context, const BoxF& bounds, std::optional<std::string> text,
                                  std::optional<IRenderer::TextureID> icon, IUIFramework::Role role,
                                  IUIFramework::Action on_press) :
    context_(context), text_(std::move(text)), icon_(icon), role_(role), on_press_(std::move(on_press))
{
    setBox(fitToText(bounds, text_, icon_.has_value(), *context_.style));
    parent_ = parent();
}

inline bool ButtonObject::processEvent(const IInputPump::Event& event)
{
    if (parent() != parent_)
    {
        parent_ = parent();
        press_.reset();
    }

    switch (press_.process(globalBounds(*this), event))
    {
        case PressResult::CLICKED:
            FocusManager::clear();
            runAction(on_press_);
            return true;
        case PressResult::CONSUMED:
            FocusManager::clear();
            return true;
        default:
            return false;
    }
}

inline void ButtonObject::render()
{
    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette = context_.theme->palette(role_);
    const BoxF    bounds  = globalBounds(*this);
    drawPanel(renderer, press_.background(palette.base, palette), palette.border, bounds);
    drawControlContent(renderer, context_, icon_, text_, palette.text, bounds);
}

class SwitcherObject final : public IUIFramework::Switcher
{
public:
    SwitcherObject(const RenderContext& context, const BoxF& bounds, std::optional<std::string> text,
                   std::optional<IRenderer::TextureID> icon, std::optional<IRenderer::Color> fill,
                   IUIFramework::Role role, IUIFramework::Action on_active, IUIFramework::Action on_deactive);

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

    bool isActive() const override;
    void setActive(bool active) override;
    void deactivate() override;

private:
    void activate();

    const RenderContext&                context_;
    std::optional<std::string>          text_;
    std::optional<IRenderer::TextureID> icon_;
    std::optional<IRenderer::Color>     fill_;
    IUIFramework::Role                  role_;
    IUIFramework::Action                on_active_;
    IUIFramework::Action                on_deactive_;
    PressTracker                        press_;
    bool                                active_ = false;
    TObject*                            parent_ = nullptr;
};

class SwitcherPoolObject final : public IUIFramework::SwitcherPool
{
public:
    SwitcherPoolObject(const RenderContext& context, const Vec2F& min_point, const Vec2F& size,
                       IUIFramework::Direction direction, IUIFramework::Role role, float gap, bool fixed);

    void add(std::unique_ptr<IUIFramework::Switcher> switcher) override;

    void setFixed(bool fixed) override;
    bool isFixed() const override;

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

    void select(SwitcherObject& target);

private:
    void relayout();

    const RenderContext&    context_;
    IUIFramework::Direction direction_;
    IUIFramework::Role      role_;
    float                   gap_;
    bool                    fixed_;
    DragState               drag_;
};

inline SwitcherObject::SwitcherObject(const RenderContext& context, const BoxF& bounds, std::optional<std::string> text,
                                      std::optional<IRenderer::TextureID> icon, std::optional<IRenderer::Color> fill,
                                      IUIFramework::Role role, IUIFramework::Action on_active,
                                      IUIFramework::Action on_deactive) :
    context_(context), text_(std::move(text)), icon_(icon), fill_(fill), role_(role), on_active_(std::move(on_active)),
    on_deactive_(std::move(on_deactive))
{
    setBox(fitToText(bounds, text_, icon_.has_value(), *context_.style));
    parent_ = parent();
}

inline bool SwitcherObject::processEvent(const IInputPump::Event& event)
{
    if (parent() != parent_)
    {
        parent_ = parent();
        press_.reset();
    }

    switch (press_.process(globalBounds(*this), event))
    {
        case PressResult::CLICKED:
            FocusManager::clear();
            if (auto* pool = dynamic_cast<SwitcherPoolObject*>(parent()))
            {
                pool->select(*this);
            }
            else if (active_)
            {
                deactivate();
            }
            else
            {
                activate();
            }
            return true;
        case PressResult::CONSUMED:
            FocusManager::clear();
            return true;
        default:
            return false;
    }
}

inline void SwitcherObject::render()
{
    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette          palette = context_.theme->palette(role_);
    const BoxF             bounds  = globalBounds(*this);
    const IRenderer::Color idle    = active_ ? palette.base : palette.surface;
    const IRenderer::Color text    = active_ ? palette.text : palette.surface_text;
    const IRenderer::Color border  = active_ ? context_.theme->accent : palette.border;

    if (fill_)
    {
        drawPanel(renderer, *fill_, border, bounds);
        drawControlContent(renderer, context_, icon_, text_,
                           contrastOf(*fill_, context_.style->palette.lightness_threshold), bounds);
        return;
    }

    drawPanel(renderer, press_.background(idle, palette), border, bounds);
    drawControlContent(renderer, context_, icon_, text_, text, bounds);
}

inline bool SwitcherObject::isActive() const
{
    return active_;
}

inline void SwitcherObject::setActive(bool active)
{
    if (active)
    {
        activate();
        return;
    }

    deactivate();
}

inline void SwitcherObject::activate()
{
    if (active_)
    {
        return;
    }
    active_ = true;
    runAction(on_active_);
}

inline void SwitcherObject::deactivate()
{
    if (!active_)
    {
        return;
    }
    active_ = false;
    runAction(on_deactive_);
}

inline SwitcherPoolObject::SwitcherPoolObject(const RenderContext& context, const Vec2F& min_point, const Vec2F& size,
                                              IUIFramework::Direction direction, IUIFramework::Role role, float gap,
                                              bool fixed) :
    context_(context), direction_(direction), role_(role), gap_(gap), fixed_(fixed)
{
    setBox(makeBox(min_point, size));
}

inline void SwitcherPoolObject::add(std::unique_ptr<IUIFramework::Switcher> switcher)
{
    addChild(std::move(switcher));
    relayout();
}

inline void SwitcherPoolObject::setFixed(bool fixed)
{
    fixed_ = fixed;
    if (fixed_)
    {
        drag_.dragging = false;
    }
}

inline bool SwitcherPoolObject::isFixed() const
{
    return fixed_;
}

inline void SwitcherPoolObject::relayout()
{
    setBox(layoutPool(children(), box(), direction_, gap_));
}

inline bool SwitcherPoolObject::processEvent(const IInputPump::Event& event)
{
    if (!fixed_ && processDrag(*this, drag_, event))
    {
        return true;
    }

    relayout();

    const BoxF bounds = globalBounds(*this);
    if (!fixed_ && startDrag(*this, drag_, event, bounds, context_.style->pool_drag_edge))
    {
        return true;
    }

    if (processEventChildren(event))
    {
        return true;
    }

    return !fixed_ && startDrag(*this, drag_, event, bounds);
}

inline void SwitcherPoolObject::render()
{
    relayout();

    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette = context_.theme->palette(role_);
    drawPanel(renderer, palette.surface, palette.border, globalBounds(*this));
    renderChildren();
}

inline void SwitcherPoolObject::select(SwitcherObject& target)
{
    if (target.isActive())
    {
        return;
    }

    for (auto& child : children())
    {
        auto* switcher = dynamic_cast<SwitcherObject*>(child.get());
        if (switcher != nullptr && switcher->isActive())
        {
            switcher->deactivate();
        }
    }
    target.setActive(true);
}

class ButtonPoolObject final : public IUIFramework::ButtonPool
{
public:
    ButtonPoolObject(const RenderContext& context, const Vec2F& min_point, const Vec2F& size,
                     IUIFramework::Direction direction, IUIFramework::Role role, float gap, bool fixed);

    void add(std::unique_ptr<IUIFramework::Button> button) override;

    void setFixed(bool fixed) override;
    bool isFixed() const override;

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

private:
    void relayout();

    const RenderContext&    context_;
    IUIFramework::Direction direction_;
    IUIFramework::Role      role_;
    float                   gap_;
    bool                    fixed_;
    DragState               drag_;
};

inline ButtonPoolObject::ButtonPoolObject(const RenderContext& context, const Vec2F& min_point, const Vec2F& size,
                                          IUIFramework::Direction direction, IUIFramework::Role role, float gap,
                                          bool fixed) :
    context_(context), direction_(direction), role_(role), gap_(gap), fixed_(fixed)
{
    setBox(makeBox(min_point, size));
}

inline void ButtonPoolObject::add(std::unique_ptr<IUIFramework::Button> button)
{
    addChild(std::move(button));
    relayout();
}

inline void ButtonPoolObject::setFixed(bool fixed)
{
    fixed_ = fixed;
    if (fixed_)
    {
        drag_.dragging = false;
    }
}

inline bool ButtonPoolObject::isFixed() const
{
    return fixed_;
}

inline void ButtonPoolObject::relayout()
{
    setBox(layoutPool(children(), box(), direction_, gap_));
}

inline bool ButtonPoolObject::processEvent(const IInputPump::Event& event)
{
    if (!fixed_ && processDrag(*this, drag_, event))
    {
        return true;
    }

    relayout();

    const BoxF bounds = globalBounds(*this);
    if (!fixed_ && startDrag(*this, drag_, event, bounds, context_.style->pool_drag_edge))
    {
        return true;
    }

    if (processEventChildren(event))
    {
        return true;
    }

    return !fixed_ && startDrag(*this, drag_, event, bounds);
}

inline void ButtonPoolObject::render()
{
    relayout();

    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette = context_.theme->palette(role_);
    drawPanel(renderer, palette.surface, palette.border, globalBounds(*this));
    renderChildren();
}

class RemoveObjectCommand final : public ACommand
{
public:
    explicit RemoveObjectCommand(TObject::ID object_id) : object_id_(object_id)
    {
    }

    void execute() const override
    {
        if (ApplicationCore::instance().findObject(object_id_) != nullptr)
        {
            ApplicationCore::instance().removeObject(object_id_);
        }
    }

private:
    TObject::ID object_id_;
};

void destroyAfterEvent(TObject::ID object_id)
{
    if (ApplicationCore::instance().findObject(object_id) == nullptr)
    {
        return;
    }
    ApplicationCore::instance().pushCommand(std::make_unique<RemoveObjectCommand>(object_id));
}

void destroyAfterEvent(const TObject& object)
{
    destroyAfterEvent(object.id());
}

class ContextMenuObject final : public IUIFramework::ContextMenu
{
public:
    ContextMenuObject(const RenderContext& context, const Vec2F& min_point, IUIFramework::Direction direction,
                      IUIFramework::Role role, std::optional<IUIFramework::EventHandler> on_event);

    void add(std::unique_ptr<IUIFramework::Button> button) override;
    void add(std::unique_ptr<IUIFramework::Switcher> switcher) override;

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

private:
    void relayout();

    bool isPressOutside(const IInputPump::Event& event) const;

    const RenderContext&                      context_;
    IUIFramework::Direction                   direction_;
    IUIFramework::Role                        role_;
    std::optional<IUIFramework::EventHandler> on_event_;
    bool                                      visible_ = true;
};

inline ContextMenuObject::ContextMenuObject(const RenderContext& context, const Vec2F& min_point,
                                            IUIFramework::Direction direction, IUIFramework::Role role,
                                            std::optional<IUIFramework::EventHandler> on_event) :
    context_(context), direction_(direction), role_(role), on_event_(std::move(on_event))
{
    setBox(makeBox(min_point, Vec2F(0.0F, 0.0F)));
    relayout();
}

inline void ContextMenuObject::add(std::unique_ptr<IUIFramework::Button> button)
{
    addChild(std::move(button));
    relayout();
}

inline void ContextMenuObject::add(std::unique_ptr<IUIFramework::Switcher> switcher)
{
    addChild(std::move(switcher));
    relayout();
}

inline void ContextMenuObject::relayout()
{
    const bool vertical = direction_ == IUIFramework::Direction::VERTICAL;

    /* Use the largest child as the uniform item size, but keep the default menu
     * metrics as the lower bound so small items do not shrink the menu. */
    float item_width  = context_.style->menu_item_width;
    float item_height = context_.style->menu_item_height;
    for (const auto& child : children())
    {
        const Vec2F child_size = static_cast<const TWidget&>(*child).box().size();
        item_width             = std::max(item_width, child_size.x());
        item_height            = std::max(item_height, child_size.y());
    }

    const auto  count     = static_cast<float>(children().size());
    const Vec2F menu_size = vertical ? Vec2F(item_width, item_height * count) : Vec2F(item_width * count, item_height);
    setBox(makeBox(box().topLeft(), menu_size));

    float offset = 0.0F;
    for (auto& child : children())
    {
        const Vec2F position = vertical ? Vec2F(0.0F, offset) : Vec2F(offset, 0.0F);
        static_cast<TWidget&>(*child).setBox(makeBox(position, Vec2F(item_width, item_height)));
        offset += vertical ? item_height : item_width;
    }
}

inline bool ContextMenuObject::processEvent(const IInputPump::Event& event)
{
    if (!visible_)
    {
        return false;
    }

    relayout();

    if (on_event_)
    {
        if ((*on_event_)(event))
        {
            return true;
        }
    }
    else if (isPressOutside(event))
    {
        visible_ = false;
        destroyAfterEvent(*this);
    }
    return processEventChildren(event);
}

inline void ContextMenuObject::render()
{
    if (!visible_)
    {
        return;
    }

    relayout();

    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette = context_.theme->palette(role_);
    drawPanel(renderer, palette.surface, palette.border, globalBounds(*this));
    renderChildren();
}

inline bool ContextMenuObject::isPressOutside(const IInputPump::Event& event) const
{
    const IInputPump::EventMouse* mouse = asMouse(event);
    return mouse &&
           mouse->type() == IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING &&
           !globalBounds(*this).contains(mouse->cursorPos());
}

class WindowMenuObject final : public IUIFramework::WindowMenu
{
public:
    WindowMenuObject(const RenderContext& context, const BoxF& bounds, std::optional<std::string> label,
                     IUIFramework::Role role, std::optional<IUIFramework::EventHandler> on_event,
                     std::optional<IUIFramework::Action> on_close, bool fixed);

    void add(std::unique_ptr<IUIFramework::Button> button) override;
    void add(std::unique_ptr<IUIFramework::Switcher> switcher) override;
    void add(std::unique_ptr<IUIFramework::ContextMenu> menu) override;
    void add(std::unique_ptr<IUIFramework::ButtonPool> pool) override;
    void add(std::unique_ptr<IUIFramework::SwitcherPool> pool) override;
    void add(std::unique_ptr<TWidget> widget) override;

    void setLabel(const std::string& label) override;
    BoxF contentBox() const override;

    void setFixed(bool fixed) override;
    bool isFixed() const override;

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

private:
    void relayout();

    const RenderContext&                      context_;
    std::optional<std::string>                label_;
    IUIFramework::Role                        role_;
    std::optional<IUIFramework::EventHandler> on_event_;
    ButtonObject*                             close_button_ = nullptr;
    Vec2F                                     close_size_;
    bool                                      fixed_;
    DragState                                 drag_;
};

inline WindowMenuObject::WindowMenuObject(const RenderContext& context, const BoxF& bounds,
                                          std::optional<std::string> label, IUIFramework::Role role,
                                          std::optional<IUIFramework::EventHandler> on_event,
                                          std::optional<IUIFramework::Action> on_close, bool fixed) :
    context_(context), label_(std::move(label)), role_(role), on_event_(std::move(on_event)), fixed_(fixed)
{
    setBox(bounds);

    if (on_close)
    {
        IUIFramework::Action close_action = std::move(*on_close);
        const TObject::ID    window_id    = id();
        close_action.callbacks.emplace_back([window_id]() { destroyAfterEvent(window_id); });

        const float close_side = context_.style->close_button_size;
        auto        close      = std::make_unique<ButtonObject>(context_, BoxF(Vec2F(close_side, close_side)),
                                                                std::optional<std::string>("X"), std::nullopt, role_,
                                                                std::move(close_action));
        close_size_            = close->box().size();
        close_button_          = close.get();
        addChild(std::move(close));
    }

    const float close_width = close_button_ != nullptr ? close_size_.x() : 0.0F;
    setBox(fitWindowBox(bounds, label_, close_width, *context_.style));
    relayout();
}

inline void WindowMenuObject::relayout()
{
    if (close_button_ == nullptr)
    {
        return;
    }

    const Vec2F size      = box().size();
    const Vec2F close_pos = Vec2F(size.x() - close_size_.x() - context_.style->padding,
                                  (context_.style->header_height - close_size_.y()) / 2.0F);
    close_button_->setBox(makeBox(close_pos, close_size_));
}

inline void WindowMenuObject::add(std::unique_ptr<IUIFramework::Button> button)
{
    addChild(std::move(button));
}

inline void WindowMenuObject::add(std::unique_ptr<IUIFramework::Switcher> switcher)
{
    addChild(std::move(switcher));
}

inline void WindowMenuObject::add(std::unique_ptr<IUIFramework::ContextMenu> menu)
{
    addChild(std::move(menu));
}

inline void WindowMenuObject::add(std::unique_ptr<IUIFramework::ButtonPool> pool)
{
    addChild(std::move(pool));
}

inline void WindowMenuObject::add(std::unique_ptr<IUIFramework::SwitcherPool> pool)
{
    addChild(std::move(pool));
}

inline void WindowMenuObject::add(std::unique_ptr<TWidget> widget)
{
    addChild(std::move(widget));
}

inline void WindowMenuObject::setLabel(const std::string& label)
{
    label_ = label;
}

inline BoxF WindowMenuObject::contentBox() const
{
    const Vec2F size = box().size();
    return makeBox(Vec2F(0.0F, context_.style->header_height),
                   Vec2F(size.x(), std::max(0.0F, size.y() - context_.style->header_height)));
}

inline void WindowMenuObject::setFixed(bool fixed)
{
    fixed_ = fixed;
    if (fixed_)
    {
        drag_.dragging = false;
    }
}

inline bool WindowMenuObject::isFixed() const
{
    return fixed_;
}

inline bool WindowMenuObject::processEvent(const IInputPump::Event& event)
{
    if (!fixed_ && processDrag(*this, drag_, event))
    {
        return true;
    }

    relayout();

    if (on_event_ && (*on_event_)(event))
    {
        return true;
    }

    if (processEventChildren(event))
    {
        return true;
    }

    if (fixed_)
    {
        return false;
    }

    const BoxF window = globalBounds(*this);
    const BoxF header = makeBox(window.topLeft(), Vec2F(window.size().x(), context_.style->header_height));
    return startDrag(*this, drag_, event, header);
}

inline void WindowMenuObject::render()
{
    relayout();

    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette       = context_.theme->palette(role_);
    const BoxF    bounds        = globalBounds(*this);
    const Vec2F   origin        = bounds.topLeft();
    const float   header_height = context_.style->header_height;
    const BoxF    header_box    = makeBox(origin, Vec2F(bounds.size().x(), header_height));

    drawPanel(renderer, palette.canvas, palette.border, bounds);
    drawPanel(renderer, palette.base, palette.border, header_box);
    renderer->renderRect(context_.theme->accent,
                         makeBox(Vec2F(origin.x(), origin.y() + header_height - context_.style->accent_line_height),
                                 Vec2F(bounds.size().x(), context_.style->accent_line_height)),
                         NO_ANGLE);

    if (label_)
    {
        const float reserved  = close_button_ != nullptr ? close_size_.x() + 2.0F * context_.style->padding : 0.0F;
        const BoxF  label_box = makeBox(header_box.topLeft(), Vec2F(header_box.size().x() - reserved, header_height));
        drawText(renderer, context_, *label_, palette.text, label_box);
    }

    renderChildren();
}

/* ===================== Новые виджеты ===================== */

class LabelObject final : public IUIFramework::Label
{
public:
    LabelObject(const RenderContext& context, const BoxF& bounds, std::string text, IUIFramework::Role role,
                bool wrap) : context_(context), text_(std::move(text)), role_(role), wrap_(wrap)
    {
        setBox(bounds);
    }

    bool processEvent(const IInputPump::Event& event) override
    {
        (void)event;
        return false;
    }

    void render() override
    {
        IRenderer* renderer = acquireRenderer(context_);
        if (!renderer)
        {
            return;
        }
        const Palette palette = context_.theme->palette(role_);
        drawTextAligned(renderer, context_, text_, palette.text, globalBounds(*this), IRenderer::TextHAlign::LEFT,
                        IRenderer::TextWAlign::CENTER, wrap_);
    }

    void setText(const std::string& text) override
    {
        text_ = text;
    }

private:
    const RenderContext& context_;
    std::string          text_;
    IUIFramework::Role   role_;
    bool                 wrap_;
};

class TextFieldObject final : public IUIFramework::TextField
{
public:
    TextFieldObject(const RenderContext& context, const BoxF& bounds, std::string text, std::string placeholder,
                    IUIFramework::Role role, std::size_t max_length, std::function<void(const std::string&)> on_change,
                    std::function<void(const std::string&)> on_submit) :
        context_(context), text_(std::move(text)), placeholder_(std::move(placeholder)), role_(role),
        max_length_(max_length), on_change_(std::move(on_change)), on_submit_(std::move(on_submit))
    {
        setBox(bounds);
        caret_ = text_.size();
        FocusManager::registerWidget(this);
        parent_ = parent();
    }

    ~TextFieldObject() override
    {
        FocusManager::unregisterWidget(this);
    }

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

    const std::string& text() const override
    {
        return text_;
    }

    void setText(const std::string& text) override
    {
        text_  = text;
        caret_ = std::min(caret_, text_.size());
        if (on_change_)
        {
            on_change_(text_);
        }
    }

    void setEnabled(bool enabled) override
    {
        if (!enabled)
        {
            if (FocusManager::focused() == this)
            {
                FocusManager::clear();
            }
            press_.reset();
        }
        enabled_ = enabled;
    }

    bool isEnabled() const override
    {
        return enabled_;
    }

private:
    std::size_t caretForCursor(float cursor_x) const;

    const RenderContext&                    context_;
    std::string                             text_;
    std::string                             placeholder_;
    IUIFramework::Role                      role_;
    std::size_t                             max_length_;
    std::function<void(const std::string&)> on_change_;
    std::function<void(const std::string&)> on_submit_;
    PressTracker                            press_;
    bool                                    enabled_ = true;
    std::size_t                             caret_   = 0;
    TObject*                                parent_  = nullptr;
};

inline std::size_t TextFieldObject::caretForCursor(float cursor_x) const
{
    const BoxF  bounds     = globalBounds(*this);
    const float pad        = context_.style->padding;
    const float char_width = static_cast<float>(context_.style->font_size) * context_.style->text_width_factor;
    const float dx         = cursor_x - (bounds.left() + pad);

    std::size_t codepoints = 0;
    if (char_width > 0.0F)
    {
        codepoints = static_cast<std::size_t>(std::max(0.0F, std::round(dx / char_width)));
    }
    codepoints = std::min(codepoints, codepointCount(text_));
    return codepointToByteIndex(text_, codepoints);
}

inline bool TextFieldObject::processEvent(const IInputPump::Event& event)
{
    if (parent() != parent_)
    {
        parent_ = parent();
        press_.reset();
    }
    if (!enabled_)
    {
        return false;
    }

    if (const IInputPump::EventMouse* mouse = asMouse(event))
    {
        const BoxF bounds = globalBounds(*this);
        switch (press_.process(bounds, event))
        {
            case PressResult::CONSUMED:
                FocusManager::focus(this);
                caret_ = caretForCursor(mouse->cursorPos().x());
                return true;
            case PressResult::CLICKED:
                return true;
            default:
                if (mouse->type() == IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING &&
                    FocusManager::focused() == this)
                {
                    FocusManager::clear();
                }
                return false;
        }
    }

    const IInputPump::EventKeyboard* key = asKeyboard(event);
    if (key == nullptr || key->type() != IInputPump::EventKeyboard::Type::KEY_DOWN)
    {
        return false;
    }
    if (FocusManager::focused() != this)
    {
        return false;
    }

    using Key         = IInputPump::EventKeyboard::Key;
    const auto notify = [this]()
    {
        if (on_change_)
        {
            on_change_(text_);
        }
    };

    switch (key->key())
    {
        case Key::TAB:
            FocusManager::cycle(hasShift(*key));
            return true;
        case Key::BACKSPACE:
            if (caret_ > 0)
            {
                const std::size_t start = prevCodepoint(text_, caret_);
                text_.erase(start, caret_ - start);
                caret_ = start;
                notify();
            }
            return true;
        case Key::DEL:
            if (caret_ < text_.size())
            {
                text_.erase(caret_, nextCodepoint(text_, caret_) - caret_);
                notify();
            }
            return true;
        case Key::HOME:
            caret_ = 0;
            return true;
        case Key::END:
            caret_ = text_.size();
            return true;
        case Key::LEFT:
            caret_ = prevCodepoint(text_, caret_);
            return true;
        case Key::RIGHT:
            caret_ = nextCodepoint(text_, caret_);
            return true;
        case Key::ENTER:
            if (on_submit_)
            {
                on_submit_(text_);
            }
            return true;
        case Key::ESC:
            FocusManager::clear();
            return true;
        default:
            break;
    }

    const std::optional<char> character = keyToChar(key->key(), hasShift(*key));
    if (!character)
    {
        return false;
    }
    if (max_length_ != 0 && text_.size() >= max_length_)
    {
        return true;
    }
    text_.insert(caret_, 1, *character);
    ++caret_;
    notify();
    return true;
}

inline void TextFieldObject::render()
{
    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette = context_.theme->palette(role_);
    const BoxF    bounds  = globalBounds(*this);
    const bool    focused = FocusManager::focused() == this;
    const float   pad     = context_.style->padding;

    drawPanel(renderer, press_.background(palette.surface, palette), palette.border, bounds);

    const IRenderer::Color text_color = enabled_ ? palette.text : palette.border;
    if (!text_.empty())
    {
        drawTextAligned(renderer, context_, text_, text_color, bounds, IRenderer::TextHAlign::LEFT,
                        IRenderer::TextWAlign::CENTER, false);
    }
    else if (!placeholder_.empty())
    {
        drawTextAligned(renderer, context_, placeholder_, palette.border, bounds, IRenderer::TextHAlign::LEFT,
                        IRenderer::TextWAlign::CENTER, false);
    }

    if (focused && enabled_)
    {
        const float char_width      = static_cast<float>(context_.style->font_size) * context_.style->text_width_factor;
        const std::size_t cp_before = codepointCount(text_.substr(0, caret_));
        const float       caret_x   = bounds.left() + pad + static_cast<float>(cp_before) * char_width;
        const float       caret_w   = std::max(1.0F, context_.style->caret_width);
        if (caret_x + caret_w <= bounds.right() - pad)
        {
            const BoxF caret_box =
                makeBox(Vec2F(caret_x, bounds.top() + pad), Vec2F(caret_w, bounds.size().y() - 2.0F * pad));
            renderer->renderRect(palette.text, caret_box, NO_ANGLE);
        }
    }

    if (focused)
    {
        renderer->renderRectLines(context_.theme->accent, insetBox(bounds, -context_.style->focus_border_width),
                                  NO_ANGLE);
    }
}

void moveCaretLine(const std::string& text, std::size_t& caret, int delta)
{
    std::size_t line_start = 0;
    std::size_t line_end   = text.size();

    for (std::size_t i = 0; i < caret; ++i)
    {
        if (text[i] == '\n')
        {
            line_start = i + 1;
        }
    }
    const std::size_t newline = text.find('\n', line_start);
    if (newline != std::string::npos)
    {
        line_end = newline;
    }
    const std::size_t column = codepointCount(text.substr(line_start, caret - line_start));

    if (delta < 0)
    {
        if (line_start == 0)
        {
            caret = 0;
            return;
        }
        const std::size_t prev_end = line_start - 1;
        if (prev_end == 0)
        {
            caret = 0;
            return;
        }
        const std::size_t pos        = text.rfind('\n', prev_end - 1);
        const std::size_t prev_start = (pos == std::string::npos) ? 0 : pos + 1;
        const std::string line       = text.substr(prev_start, prev_end - prev_start);
        caret                        = prev_start + codepointToByteIndex(line, std::min(column, codepointCount(line)));
    }
    else
    {
        if (line_end >= text.size())
        {
            caret = text.size();
            return;
        }
        const std::size_t next_start   = line_end + 1;
        const std::size_t next_newline = text.find('\n', next_start);
        const std::size_t next_end     = (next_newline == std::string::npos) ? text.size() : next_newline;
        const std::string line         = text.substr(next_start, next_end - next_start);
        caret = next_start + codepointToByteIndex(line, std::min(column, codepointCount(line)));
    }
}

class TextAreaObject final : public IUIFramework::TextArea
{
public:
    TextAreaObject(const RenderContext& context, const BoxF& bounds, std::string text, std::string placeholder,
                   IUIFramework::Role role, std::function<void(const std::string&)> on_change) :
        context_(context), text_(std::move(text)), placeholder_(std::move(placeholder)), role_(role),
        on_change_(std::move(on_change))
    {
        setBox(bounds);
        caret_ = text_.size();
        FocusManager::registerWidget(this);
        parent_ = parent();
    }

    ~TextAreaObject() override
    {
        FocusManager::unregisterWidget(this);
    }

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

    const std::string& text() const override
    {
        return text_;
    }

    void setText(const std::string& text) override
    {
        text_  = text;
        caret_ = std::min(caret_, text_.size());
        clampScroll();
        if (on_change_)
        {
            on_change_(text_);
        }
    }

    void setEnabled(bool enabled) override
    {
        if (!enabled && FocusManager::focused() == this)
        {
            FocusManager::clear();
        }
        enabled_ = enabled;
    }

    bool isEnabled() const override
    {
        return enabled_;
    }

private:
    float contentHeight() const;
    void  clampScroll();
    void  ensureCaretVisible();

    const RenderContext&                    context_;
    std::string                             text_;
    std::string                             placeholder_;
    IUIFramework::Role                      role_;
    std::function<void(const std::string&)> on_change_;
    PressTracker                            press_;
    bool                                    enabled_       = true;
    std::size_t                             caret_         = 0;
    float                                   scroll_offset_ = 0.0F;
    TObject*                                parent_        = nullptr;
};

inline float TextAreaObject::contentHeight() const
{
    std::size_t lines = 1;
    for (const char character : text_)
    {
        if (character == '\n')
        {
            ++lines;
        }
    }
    return static_cast<float>(lines) * static_cast<float>(context_.style->font_size);
}

inline void TextAreaObject::clampScroll()
{
    const float inner_height = std::max(0.0F, globalBounds(*this).size().y() - 2.0F * context_.style->padding);
    scroll_offset_           = std::clamp(scroll_offset_, 0.0F, std::max(0.0F, contentHeight() - inner_height));
}

inline void TextAreaObject::ensureCaretVisible()
{
    std::size_t line = 0;
    for (std::size_t i = 0; i < caret_; ++i)
    {
        if (text_[i] == '\n')
        {
            ++line;
        }
    }
    const BoxF  bounds       = globalBounds(*this);
    const float pad          = context_.style->padding;
    const float line_h       = static_cast<float>(context_.style->font_size);
    const float inner_top    = bounds.top() + pad;
    const float inner_bottom = bounds.bottom() - pad;
    const float caret_y      = inner_top - scroll_offset_ + static_cast<float>(line) * line_h;

    if (caret_y < inner_top)
    {
        scroll_offset_ -= inner_top - caret_y;
    }
    if (caret_y + line_h > inner_bottom)
    {
        scroll_offset_ += caret_y + line_h - inner_bottom;
    }
    clampScroll();
}

inline bool TextAreaObject::processEvent(const IInputPump::Event& event)
{
    if (parent() != parent_)
    {
        parent_ = parent();
        press_.reset();
    }
    if (!enabled_)
    {
        return false;
    }

    if (const IInputPump::EventMouse* mouse = asMouse(event))
    {
        const BoxF bounds = globalBounds(*this);

        if (mouse->type() == IInputPump::EventMouse::Type::WHEEL_FORWARD ||
            mouse->type() == IInputPump::EventMouse::Type::WHEEL_BACKWARD)
        {
            if (!bounds.contains(mouse->cursorPos()))
            {
                return false;
            }
            const float step = context_.style->scroll_step;
            scroll_offset_ += mouse->type() == IInputPump::EventMouse::Type::WHEEL_FORWARD ? -step : step;
            clampScroll();
            return true;
        }

        switch (press_.process(bounds, event))
        {
            case PressResult::CONSUMED:
                FocusManager::focus(this);
                return true;
            case PressResult::CLICKED:
                return true;
            default:
                if (mouse->type() == IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING &&
                    FocusManager::focused() == this)
                {
                    FocusManager::clear();
                }
                return false;
        }
    }

    const IInputPump::EventKeyboard* key = asKeyboard(event);
    if (key == nullptr || key->type() != IInputPump::EventKeyboard::Type::KEY_DOWN)
    {
        return false;
    }
    if (FocusManager::focused() != this)
    {
        return false;
    }

    using Key         = IInputPump::EventKeyboard::Key;
    const auto notify = [this]()
    {
        if (on_change_)
        {
            on_change_(text_);
        }
    };

    switch (key->key())
    {
        case Key::TAB:
            FocusManager::cycle(hasShift(*key));
            return true;
        case Key::BACKSPACE:
            if (caret_ > 0)
            {
                const std::size_t start = prevCodepoint(text_, caret_);
                text_.erase(start, caret_ - start);
                caret_ = start;
                notify();
                clampScroll();
            }
            return true;
        case Key::DEL:
            if (caret_ < text_.size())
            {
                text_.erase(caret_, nextCodepoint(text_, caret_) - caret_);
                notify();
            }
            return true;
        case Key::ENTER:
            text_.insert(caret_, 1, '\n');
            ++caret_;
            notify();
            ensureCaretVisible();
            return true;
        case Key::HOME:
        {
            const std::size_t newline = text_.rfind('\n', caret_ > 0 ? caret_ - 1 : std::string::npos);
            caret_                    = (newline == std::string::npos) ? 0 : newline + 1;
            return true;
        }
        case Key::END:
        {
            const std::size_t newline = text_.find('\n', caret_);
            caret_                    = (newline == std::string::npos) ? text_.size() : newline;
            return true;
        }
        case Key::LEFT:
            caret_ = prevCodepoint(text_, caret_);
            return true;
        case Key::RIGHT:
            caret_ = nextCodepoint(text_, caret_);
            return true;
        case Key::UP:
            moveCaretLine(text_, caret_, -1);
            ensureCaretVisible();
            return true;
        case Key::DOWN:
            moveCaretLine(text_, caret_, +1);
            ensureCaretVisible();
            return true;
        case Key::ESC:
            FocusManager::clear();
            return true;
        default:
            break;
    }

    const std::optional<char> character = keyToChar(key->key(), hasShift(*key));
    if (!character)
    {
        return false;
    }
    text_.insert(caret_, 1, *character);
    ++caret_;
    notify();
    ensureCaretVisible();
    return true;
}

inline void TextAreaObject::render()
{
    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette = context_.theme->palette(role_);
    const BoxF    bounds  = globalBounds(*this);
    const bool    focused = FocusManager::focused() == this;
    const float   pad     = context_.style->padding;

    drawPanel(renderer, press_.background(palette.surface, palette), palette.border, bounds);

    const BoxF            inner = insetBox(bounds, pad);
    Common::IRendererEx1* clip  = acquireClip(context_);

    const IRenderer::Color text_color = enabled_ ? palette.text : palette.border;
    if (!text_.empty())
    {
        const BoxF text_box = makeBox(Vec2F(inner.left(), inner.top() - scroll_offset_), inner.size());
        if (clip)
        {
            clip->pushClip(inner);
            drawTextAligned(renderer, context_, text_, text_color, text_box, IRenderer::TextHAlign::LEFT,
                            IRenderer::TextWAlign::TOP, false, IRenderer::TextOverflowAction::CUTBYBOX);
            clip->popClip();
        }
        else
        {
            drawTextAligned(renderer, context_, text_, text_color, inner, IRenderer::TextHAlign::LEFT,
                            IRenderer::TextWAlign::TOP, false, IRenderer::TextOverflowAction::CUTBYBOX);
        }
    }
    else if (!placeholder_.empty())
    {
        drawTextAligned(renderer, context_, placeholder_, palette.border, inner, IRenderer::TextHAlign::LEFT,
                        IRenderer::TextWAlign::TOP, false);
    }

    if (focused && enabled_)
    {
        std::size_t line = 0;
        for (std::size_t i = 0; i < caret_; ++i)
        {
            if (text_[i] == '\n')
            {
                ++line;
            }
        }
        const std::size_t line_start = [&]()
        {
            const std::size_t newline = text_.rfind('\n', caret_ > 0 ? caret_ - 1 : std::string::npos);
            return (newline == std::string::npos) ? 0 : newline + 1;
        }();
        const std::size_t column = codepointCount(text_.substr(line_start, caret_ - line_start));

        const float char_width = static_cast<float>(context_.style->font_size) * context_.style->text_width_factor;
        const float line_h     = static_cast<float>(context_.style->font_size);
        const float caret_x    = inner.left() + pad + static_cast<float>(column) * char_width;
        const float caret_y    = inner.top() - scroll_offset_ + static_cast<float>(line) * line_h + pad;
        const float caret_w    = std::max(1.0F, context_.style->caret_width);

        if (caret_y >= inner.top() && caret_y + line_h <= inner.bottom() && caret_x + caret_w <= inner.right())
        {
            const BoxF caret_box = makeBox(Vec2F(caret_x, caret_y), Vec2F(caret_w, line_h));
            renderer->renderRect(palette.text, caret_box, NO_ANGLE);
        }
    }

    if (focused)
    {
        renderer->renderRectLines(context_.theme->accent, insetBox(bounds, -context_.style->focus_border_width),
                                  NO_ANGLE);
    }
}

class ScrollBarObject final : public IUIFramework::ScrollBar
{
public:
    ScrollBarObject(const RenderContext& context, const BoxF& bounds, IUIFramework::Direction direction, float value,
                    float visible_range, IUIFramework::Role role, std::function<void(float)> on_change) :
        context_(context), direction_(direction), role_(role), on_change_(std::move(on_change))
    {
        setBox(bounds);
        value_         = std::clamp(value, 0.0F, 1.0F);
        visible_range_ = std::clamp(visible_range, 0.0F, 1.0F);
        parent_        = parent();
    }

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

    float value() const override
    {
        return value_;
    }

    void setValue(float value) override
    {
        const float clamped = std::clamp(value, 0.0F, 1.0F);
        if (value_ == clamped)
        {
            return;
        }
        value_ = clamped;
        if (on_change_)
        {
            on_change_(value_);
        }
    }

    void setVisibleRange(float range) override
    {
        visible_range_ = std::clamp(range, 0.0F, 1.0F);
    }

    void setEnabled(bool enabled) override
    {
        if (!enabled)
        {
            drag_.dragging = false;
            press_.reset();
            start_press_.reset();
            end_press_.reset();
            stopHold();
        }
        enabled_ = enabled;
    }

    bool isEnabled() const override
    {
        return enabled_;
    }

private:
    bool  showButtons() const;
    float buttonSide() const;
    BoxF  trackBox() const;
    BoxF  startButtonBox() const;
    BoxF  endButtonBox() const;

    float thumbTravel() const;
    bool  canStepBackward() const;
    bool  canStepForward() const;
    void  beginHold(bool forward);
    void  stopHold();
    void  tickHold();

    void renderChevron(IRenderer* renderer, const BoxF& box, const IRenderer::Color& color, bool forward) const;

    BoxF thumbBox() const;
    void setValueFromCursor(const Vec2F& cursor);
    void setThumbFromCursor(const Vec2F& cursor);

    const RenderContext&                  context_;
    IUIFramework::Direction               direction_;
    float                                 value_         = 0.0F;
    float                                 visible_range_ = 1.0F;
    IUIFramework::Role                    role_;
    std::function<void(float)>            on_change_;
    PressTracker                          press_;
    PressTracker                          start_press_;
    PressTracker                          end_press_;
    DragState                             drag_;
    Vec2F                                 drag_offset_;
    bool                                  start_held_ = false;
    bool                                  end_held_   = false;
    std::chrono::steady_clock::time_point next_repeat_{};
    bool                                  enabled_ = true;
    TObject*                              parent_  = nullptr;
};

inline float ScrollBarObject::buttonSide() const
{
    const BoxF  bounds   = globalBounds(*this);
    const bool  vertical = direction_ == IUIFramework::Direction::VERTICAL;
    const float main     = vertical ? bounds.size().y() : bounds.size().x();
    const float cross    = vertical ? bounds.size().x() : bounds.size().y();
    if (main <= 0.0F || cross <= 0.0F)
    {
        return 0.0F;
    }
    return std::min(cross, main / 3.0F);
}

inline bool ScrollBarObject::showButtons() const
{
    return buttonSide() >= SCROLLBAR_MIN_BUTTON_SIDE;
}

inline BoxF ScrollBarObject::trackBox() const
{
    const BoxF bounds = globalBounds(*this);
    if (!showButtons())
    {
        return bounds;
    }

    const float side = buttonSide();
    if (direction_ == IUIFramework::Direction::VERTICAL)
    {
        return BoxF(bounds.left(), bounds.top() + side, bounds.right(), bounds.bottom() - side);
    }
    return BoxF(bounds.left() + side, bounds.top(), bounds.right() - side, bounds.bottom());
}

inline BoxF ScrollBarObject::startButtonBox() const
{
    const BoxF  bounds = globalBounds(*this);
    const float side   = buttonSide();
    if (direction_ == IUIFramework::Direction::VERTICAL)
    {
        return BoxF(bounds.left(), bounds.top(), bounds.right(), bounds.top() + side);
    }
    return BoxF(bounds.left(), bounds.top(), bounds.left() + side, bounds.bottom());
}

inline BoxF ScrollBarObject::endButtonBox() const
{
    const BoxF  bounds = globalBounds(*this);
    const float side   = buttonSide();
    if (direction_ == IUIFramework::Direction::VERTICAL)
    {
        return BoxF(bounds.left(), bounds.bottom() - side, bounds.right(), bounds.bottom());
    }
    return BoxF(bounds.right() - side, bounds.top(), bounds.right(), bounds.bottom());
}

inline BoxF ScrollBarObject::thumbBox() const
{
    const BoxF  track     = trackBox();
    const bool  vertical  = direction_ == IUIFramework::Direction::VERTICAL;
    const float track_len = vertical ? track.size().y() : track.size().x();
    const float min_thumb = context_.style->scrollbar_min_thumb;
    const float thumb_len = std::clamp(track_len * visible_range_, std::min(min_thumb, track_len), track_len);
    const float travel    = track_len - thumb_len;
    const float offset    = value_ * travel;

    if (vertical)
    {
        return makeBox(Vec2F(track.left(), track.top() + offset), Vec2F(track.size().x(), thumb_len));
    }
    return makeBox(Vec2F(track.left() + offset, track.top()), Vec2F(thumb_len, track.size().y()));
}

inline float ScrollBarObject::thumbTravel() const
{
    const BoxF  track     = trackBox();
    const bool  vertical  = direction_ == IUIFramework::Direction::VERTICAL;
    const float track_len = vertical ? track.size().y() : track.size().x();
    const BoxF  thumb     = thumbBox();
    const float thumb_len = vertical ? thumb.size().y() : thumb.size().x();
    return std::max(0.0F, track_len - thumb_len);
}

inline bool ScrollBarObject::canStepBackward() const
{
    return enabled_ && value_ > 0.0F && thumbTravel() > 0.0F;
}

inline bool ScrollBarObject::canStepForward() const
{
    return enabled_ && value_ < 1.0F && thumbTravel() > 0.0F;
}

inline void ScrollBarObject::beginHold(bool forward)
{
    start_held_  = !forward;
    end_held_    = forward;
    next_repeat_ = std::chrono::steady_clock::now() + SCROLLBAR_REPEAT_DELAY;

    if (forward)
    {
        if (canStepForward())
        {
            setValue(value_ + SCROLLBAR_BUTTON_STEP);
        }
        return;
    }

    if (canStepBackward())
    {
        setValue(value_ - SCROLLBAR_BUTTON_STEP);
    }
}

inline void ScrollBarObject::stopHold()
{
    start_held_ = false;
    end_held_   = false;
}

inline void ScrollBarObject::tickHold()
{
    if (!enabled_ || (!start_held_ && !end_held_))
    {
        return;
    }
    if (!showButtons())
    {
        stopHold();
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (now < next_repeat_)
    {
        return;
    }
    next_repeat_ = now + SCROLLBAR_REPEAT_INTERVAL;

    if (start_held_)
    {
        if (canStepBackward())
        {
            setValue(value_ - SCROLLBAR_BUTTON_STEP);
        }
    }
    else if (canStepForward())
    {
        setValue(value_ + SCROLLBAR_BUTTON_STEP);
    }
}

inline void ScrollBarObject::setValueFromCursor(const Vec2F& cursor)
{
    const BoxF  track     = trackBox();
    const bool  vertical  = direction_ == IUIFramework::Direction::VERTICAL;
    const float track_len = vertical ? track.size().y() : track.size().x();
    if (track_len <= 0.0F)
    {
        return;
    }

    const BoxF  thumb     = thumbBox();
    const float thumb_len = vertical ? thumb.size().y() : thumb.size().x();
    const float travel    = track_len - thumb_len;
    const float position  = vertical ? (cursor.y() - track.top()) : (cursor.x() - track.left());
    if (travel <= 0.0F)
    {
        return;
    }

    setValue((position - thumb_len / 2.0F) / travel);
}

inline void ScrollBarObject::setThumbFromCursor(const Vec2F& cursor)
{
    const BoxF  track     = trackBox();
    const bool  vertical  = direction_ == IUIFramework::Direction::VERTICAL;
    const float track_len = vertical ? track.size().y() : track.size().x();

    const BoxF  thumb     = thumbBox();
    const float thumb_len = vertical ? thumb.size().y() : thumb.size().x();
    const float travel    = track_len - thumb_len;
    if (travel <= 0.0F)
    {
        return;
    }

    const float position = vertical ? (cursor.y() - track.top()) : (cursor.x() - track.left());
    setValue(position / travel);
}

inline bool ScrollBarObject::processEvent(const IInputPump::Event& event)
{
    if (parent() != parent_)
    {
        parent_ = parent();
        press_.reset();
        start_press_.reset();
        end_press_.reset();
        stopHold();
    }

    tickHold();

    if (!enabled_ && !drag_.dragging)
    {
        stopHold();
        return false;
    }

    if (const IInputPump::EventKeyboard* key = asKeyboard(event))
    {
        if (key->type() == IInputPump::EventKeyboard::Type::KEY_DOWN &&
            key->key() == IInputPump::EventKeyboard::Key::ESC)
        {
            if (!drag_.dragging && !start_held_ && !end_held_)
            {
                return false;
            }
            drag_.dragging = false;
            press_.reset();
            start_press_.reset();
            end_press_.reset();
            stopHold();
            return true;
        }
        return false;
    }

    const IInputPump::EventMouse* mouse = asMouse(event);
    if (mouse == nullptr)
    {
        return false;
    }

    const BoxF bounds = globalBounds(*this);
    const BoxF track  = trackBox();
    const bool show   = showButtons();
    const BoxF start  = show ? startButtonBox() : BoxF();
    const BoxF end    = show ? endButtonBox() : BoxF();

    press_.process(track, event);
    if (show)
    {
        start_press_.process(start, event);
        end_press_.process(end, event);
    }

    switch (mouse->type())
    {
        case IInputPump::EventMouse::Type::WHEEL_FORWARD:
        case IInputPump::EventMouse::Type::WHEEL_BACKWARD:
            if (!bounds.contains(mouse->cursorPos()))
            {
                return false;
            }
            setValue(value_ + (mouse->type() == IInputPump::EventMouse::Type::WHEEL_FORWARD ? -0.1F : 0.1F));
            return true;

        case IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING:
            if (show && start.contains(mouse->cursorPos()))
            {
                beginHold(false);
                return true;
            }
            if (show && end.contains(mouse->cursorPos()))
            {
                beginHold(true);
                return true;
            }
            if (track.contains(mouse->cursorPos()))
            {
                const BoxF thumb = thumbBox();
                if (thumb.contains(mouse->cursorPos()))
                {
                    drag_offset_ = mouse->cursorPos() - thumb.topLeft();
                }
                else
                {
                    setValueFromCursor(mouse->cursorPos());
                    drag_offset_ = mouse->cursorPos() - thumbBox().topLeft();
                }

                drag_.dragging = true;
                return true;
            }
            return false;

        case IInputPump::EventMouse::Type::MOTION:
            if (drag_.dragging && !press_.isActive())
            {
                drag_.dragging = false;
            }
            if (drag_.dragging)
            {
                setThumbFromCursor(mouse->cursorPos() - drag_offset_);
                return true;
            }
            return false;

        case IInputPump::EventMouse::Type::LEFT_BUTTON_RELEASING:
            stopHold();
            if (!drag_.dragging)
            {
                return false;
            }
            drag_.dragging = false;
            return true;

        case IInputPump::EventMouse::Type::RIGHT_BUTTON_PRESSING:
        case IInputPump::EventMouse::Type::MIDDLE_BUTTON_PRESSING:
        {
            const bool holding = start_held_ || end_held_;
            stopHold();
            if (!drag_.dragging && !holding)
            {
                return false;
            }
            drag_.dragging = false;
            press_.reset();
            start_press_.reset();
            end_press_.reset();
            return true;
        }

        default:
            return false;
    }
}

inline void ScrollBarObject::renderChevron(IRenderer* renderer, const BoxF& box, const IRenderer::Color& color,
                                           bool forward) const
{
    const float side = std::min(box.size().x(), box.size().y());
    if (side <= 0.0F)
    {
        return;
    }

    const BoxF inner = insetBox(box, side * 0.3F);
    if (inner.size().x() <= 0.0F || inner.size().y() <= 0.0F)
    {
        return;
    }

    Vec2F first;
    Vec2F middle;
    Vec2F last;
    if (direction_ == IUIFramework::Direction::VERTICAL)
    {
        first  = Vec2F(inner.left(), inner.center().y());
        middle = Vec2F(inner.center().x(), forward ? inner.bottom() : inner.top());
        last   = Vec2F(inner.right(), inner.center().y());
    }
    else
    {
        first  = Vec2F(inner.center().x(), inner.top());
        middle = Vec2F(forward ? inner.right() : inner.left(), inner.center().y());
        last   = Vec2F(inner.center().x(), inner.bottom());
    }

    renderer->renderLine(color, first, middle);
    renderer->renderLine(color, middle, last);
}

inline void ScrollBarObject::render()
{
    IRenderer* renderer = acquireRenderer(context_);
    if (renderer)
    {
        const Palette          palette  = context_.theme->palette(role_);
        const BoxF             bounds   = globalBounds(*this);
        const IRenderer::Color disabled = mix(palette.border, palette.text, 0.35F);
        const IRenderer::Color thumb    = enabled_ ? context_.theme->accent : disabled;

        drawPanel(renderer, palette.surface, palette.border, bounds);

        if (showButtons())
        {
            const BoxF start = startButtonBox();
            const BoxF end   = endButtonBox();
            drawPanel(renderer, start_press_.background(palette.base, palette), palette.border, start);
            drawPanel(renderer, end_press_.background(palette.base, palette), palette.border, end);
            renderChevron(renderer, start, canStepBackward() ? palette.text : disabled, false);
            renderChevron(renderer, end, canStepForward() ? palette.text : disabled, true);
        }

        drawPanel(renderer, thumb, enabled_ ? palette.text : palette.border, thumbBox());
    }

    /* TObject has no update tick, but ApplicationCore renders every frame.
     * Keep the held arrow moving even when the mouse is not generating events. */
    tickHold();
}

class SliderObject final : public IUIFramework::Slider
{
public:
    SliderObject(const RenderContext& context, const BoxF& bounds, float value, IUIFramework::Role role,
                 std::function<void(float)> on_change) :
        context_(context), role_(role), on_change_(std::move(on_change))
    {
        setBox(bounds);
        value_ = std::clamp(value, 0.0F, 1.0F);
        FocusManager::registerWidget(this);
        parent_ = parent();
    }

    ~SliderObject() override
    {
        FocusManager::unregisterWidget(this);
    }

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

    float value() const override
    {
        return value_;
    }

    void setValue(float value) override
    {
        const float clamped = std::clamp(value, 0.0F, 1.0F);
        if (value_ == clamped)
        {
            return;
        }
        value_ = clamped;
        if (on_change_)
        {
            on_change_(value_);
        }
    }

    void setEnabled(bool enabled) override
    {
        if (!enabled && FocusManager::focused() == this)
        {
            FocusManager::clear();
        }
        enabled_ = enabled;
    }

    bool isEnabled() const override
    {
        return enabled_;
    }

private:
    BoxF knobBox() const;
    void setValueFromCursor(const Vec2F& cursor);

    const RenderContext&       context_;
    float                      value_ = 0.0F;
    IUIFramework::Role         role_;
    std::function<void(float)> on_change_;
    PressTracker               press_;
    DragState                  drag_;
    bool                       enabled_ = true;
    TObject*                   parent_  = nullptr;
};

inline BoxF SliderObject::knobBox() const
{
    const BoxF  bounds = globalBounds(*this);
    const float pad    = context_.style->padding;
    const float side   = std::max(1.0F, bounds.size().y() - 2.0F * pad);
    const float travel = std::max(0.0F, bounds.size().x() - 2.0F * pad - side);
    const float cx     = bounds.left() + pad + side / 2.0F + value_ * travel;
    return makeBox(Vec2F(cx - side / 2.0F, bounds.center().y() - side / 2.0F), Vec2F(side, side));
}

inline void SliderObject::setValueFromCursor(const Vec2F& cursor)
{
    const BoxF  bounds = globalBounds(*this);
    const float pad    = context_.style->padding;
    const float side   = std::max(1.0F, bounds.size().y() - 2.0F * pad);
    const float travel = std::max(0.0F, bounds.size().x() - 2.0F * pad - side);
    if (travel <= 0.0F)
    {
        return;
    }
    setValue((cursor.x() - (bounds.left() + pad + side / 2.0F)) / travel);
}

inline bool SliderObject::processEvent(const IInputPump::Event& event)
{
    if (parent() != parent_)
    {
        parent_ = parent();
        press_.reset();
    }
    if (!enabled_)
    {
        return false;
    }

    if (const IInputPump::EventMouse* mouse = asMouse(event))
    {
        const BoxF bounds = globalBounds(*this);
        press_.process(bounds, event);

        switch (mouse->type())
        {
            case IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING:
                if (bounds.contains(mouse->cursorPos()))
                {
                    FocusManager::focus(this);
                    drag_.dragging = true;
                    setValueFromCursor(mouse->cursorPos());
                    return true;
                }
                return false;
            case IInputPump::EventMouse::Type::MOTION:
                if (drag_.dragging && !press_.isActive())
                {
                    drag_.dragging = false;
                }
                if (drag_.dragging)
                {
                    setValueFromCursor(mouse->cursorPos());
                    return true;
                }
                return false;
            case IInputPump::EventMouse::Type::LEFT_BUTTON_RELEASING:
                if (!drag_.dragging)
                {
                    return false;
                }
                drag_.dragging = false;
                return true;
            default:
                return false;
        }
    }

    const IInputPump::EventKeyboard* key = asKeyboard(event);
    if (key == nullptr || key->type() != IInputPump::EventKeyboard::Type::KEY_DOWN)
    {
        return false;
    }
    if (FocusManager::focused() != this)
    {
        return false;
    }

    using Key = IInputPump::EventKeyboard::Key;
    switch (key->key())
    {
        case Key::TAB:
            FocusManager::cycle(hasShift(*key));
            return true;
        case Key::LEFT:
        case Key::DOWN:
            setValue(value_ - 0.1F);
            return true;
        case Key::RIGHT:
        case Key::UP:
            setValue(value_ + 0.1F);
            return true;
        case Key::HOME:
            setValue(0.0F);
            return true;
        case Key::END:
            setValue(1.0F);
            return true;
        case Key::ESC:
            FocusManager::clear();
            return true;
        default:
            return false;
    }
}

inline void SliderObject::render()
{
    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette = context_.theme->palette(role_);
    const BoxF    bounds  = globalBounds(*this);
    const float   track_h = std::max(2.0F, bounds.size().y() * 0.15F);
    const BoxF    track =
        makeBox(Vec2F(bounds.left(), bounds.center().y() - track_h / 2.0F), Vec2F(bounds.size().x(), track_h));
    const IRenderer::Color knob_color = enabled_ ? context_.theme->accent : palette.border;

    drawPanel(renderer, palette.surface, palette.border, track);

    const BoxF knob = knobBox();
    drawPanel(renderer, knob_color, palette.text, knob);

    if (FocusManager::focused() == this)
    {
        renderer->renderRectLines(context_.theme->accent, insetBox(bounds, -context_.style->focus_border_width),
                                  NO_ANGLE);
    }
}

class CheckboxObject final : public IUIFramework::Checkbox
{
public:
    CheckboxObject(const RenderContext& context, const BoxF& bounds, bool checked, std::string label,
                   IUIFramework::Role role, std::function<void(bool)> on_toggle) :
        context_(context), checked_(checked), label_(std::move(label)), role_(role), on_toggle_(std::move(on_toggle))
    {
        setBox(bounds);
        FocusManager::registerWidget(this);
        parent_ = parent();
    }

    ~CheckboxObject() override
    {
        FocusManager::unregisterWidget(this);
    }

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

    bool checked() const override
    {
        return checked_;
    }

    void setChecked(bool checked) override
    {
        checked_ = checked;
    }

    void setEnabled(bool enabled) override
    {
        if (!enabled && FocusManager::focused() == this)
        {
            FocusManager::clear();
        }
        enabled_ = enabled;
    }

    bool isEnabled() const override
    {
        return enabled_;
    }

private:
    void toggle();

    const RenderContext&      context_;
    bool                      checked_ = false;
    std::string               label_;
    IUIFramework::Role        role_;
    std::function<void(bool)> on_toggle_;
    PressTracker              press_;
    bool                      enabled_ = true;
    TObject*                  parent_  = nullptr;
};

inline void CheckboxObject::toggle()
{
    checked_ = !checked_;
    if (on_toggle_)
    {
        on_toggle_(checked_);
    }
}

inline bool CheckboxObject::processEvent(const IInputPump::Event& event)
{
    if (parent() != parent_)
    {
        parent_ = parent();
        press_.reset();
    }
    if (!enabled_)
    {
        return false;
    }

    switch (press_.process(globalBounds(*this), event))
    {
        case PressResult::CLICKED:
            FocusManager::focus(this);
            toggle();
            return true;
        case PressResult::CONSUMED:
            return true;
        default:
            break;
    }

    const IInputPump::EventKeyboard* key = asKeyboard(event);
    if (key == nullptr || key->type() != IInputPump::EventKeyboard::Type::KEY_DOWN)
    {
        return false;
    }
    if (FocusManager::focused() != this)
    {
        return false;
    }

    using Key = IInputPump::EventKeyboard::Key;
    switch (key->key())
    {
        case Key::TAB:
            FocusManager::cycle(hasShift(*key));
            return true;
        case Key::SPACE:
            toggle();
            return true;
        case Key::ESC:
            FocusManager::clear();
            return true;
        default:
            return false;
    }
}

inline void CheckboxObject::render()
{
    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette = context_.theme->palette(role_);
    const BoxF    bounds  = globalBounds(*this);
    const BoxF    box     = leftSquareBox(bounds);

    drawPanel(renderer, enabled_ ? press_.background(palette.surface, palette) : palette.surface, palette.border, box);

    if (checked_)
    {
        const BoxF             inner = insetBox(box, box.size().x() * 0.25F);
        const Vec2F            a(inner.left(), inner.center().y());
        const Vec2F            b(inner.left() + inner.size().x() * 0.35F, inner.bottom());
        const Vec2F            c(inner.right(), inner.top());
        const IRenderer::Color mark = enabled_ ? context_.theme->accent : palette.border;
        renderer->renderLine(mark, a, b);
        renderer->renderLine(mark, b, c);
    }

    if (!label_.empty())
    {
        const BoxF text_box = makeBox(Vec2F(box.right() + context_.style->padding, bounds.top()),
                                      Vec2F(bounds.right() - box.right() - context_.style->padding, bounds.size().y()));
        drawTextAligned(renderer, context_, label_, enabled_ ? palette.text : palette.border, text_box,
                        IRenderer::TextHAlign::LEFT, IRenderer::TextWAlign::CENTER, false);
    }

    if (FocusManager::focused() == this)
    {
        renderer->renderRectLines(context_.theme->accent, insetBox(bounds, -context_.style->focus_border_width),
                                  NO_ANGLE);
    }
}

class ProgressBarObject final : public IUIFramework::ProgressBar
{
public:
    ProgressBarObject(const RenderContext& context, const BoxF& bounds, float value, IUIFramework::Role role) :
        context_(context), role_(role)
    {
        setBox(bounds);
        value_ = std::clamp(value, 0.0F, 1.0F);
    }

    bool processEvent(const IInputPump::Event& event) override
    {
        (void)event;
        return false;
    }

    void render() override
    {
        IRenderer* renderer = acquireRenderer(context_);
        if (!renderer)
        {
            return;
        }

        const Palette palette = context_.theme->palette(role_);
        const BoxF    bounds  = globalBounds(*this);
        drawPanel(renderer, palette.surface, palette.border, bounds);

        const BoxF  fill       = insetBox(bounds, context_.style->padding * 0.5F);
        const float fill_width = fill.size().x() * value_;
        if (fill_width > 0.0F)
        {
            renderer->renderRect(context_.theme->accent, makeBox(fill.topLeft(), Vec2F(fill_width, fill.size().y())),
                                 NO_ANGLE);
        }
    }

    float value() const override
    {
        return value_;
    }

    void setValue(float value) override
    {
        value_ = std::clamp(value, 0.0F, 1.0F);
    }

private:
    const RenderContext& context_;
    float                value_ = 0.0F;
    IUIFramework::Role   role_;
};

class ScrollViewObject final : public IUIFramework::ScrollView
{
public:
    ScrollViewObject(const RenderContext& context, const BoxF& bounds, IUIFramework::Direction direction,
                     IUIFramework::Role role) : context_(context), direction_(direction), role_(role)
    {
        setBox(bounds);
        scrollbar_ = std::make_unique<ScrollBarObject>(context, BoxF(), direction, 0.0F, 1.0F, role, [this](float value)
                                                       { scroll_offset_ = value * maxScrollOffset(); });
        scrollbar_->setParent(this);
        relayout();
    }

    void add(std::unique_ptr<TWidget> child) override
    {
        addChild(std::move(child));
        relayout();
    }

    bool processEvent(const IInputPump::Event& event) override;

    void render() override;

private:
    void  relayout();
    float maxScrollOffset() const;

    const RenderContext&             context_;
    IUIFramework::Direction          direction_;
    IUIFramework::Role               role_;
    float                            scroll_offset_  = 0.0F;
    float                            content_extent_ = 0.0F;
    std::unique_ptr<ScrollBarObject> scrollbar_;
};

inline float ScrollViewObject::maxScrollOffset() const
{
    const bool  vertical  = direction_ == IUIFramework::Direction::VERTICAL;
    const float main_view = vertical ? box().size().y() : box().size().x();
    return std::max(0.0F, content_extent_ - main_view);
}

inline void ScrollViewObject::relayout()
{
    const bool  vertical = direction_ == IUIFramework::Direction::VERTICAL;
    const Vec2F view     = box().size();
    const float gap      = context_.style->pool_gap;
    const float sbw      = context_.style->scrollbar_width;

    const float cross     = vertical ? view.x() - sbw : view.y() - sbw;
    const float main_view = vertical ? view.y() : view.x();

    float       total = 0.0F;
    std::size_t count = 0;
    for (const auto& child : children())
    {
        const Vec2F size = static_cast<const TWidget&>(*child).box().size();
        total += vertical ? size.y() : size.x();
        ++count;
    }
    if (count > 0)
    {
        total += gap * static_cast<float>(count - 1);
    }
    content_extent_ = total;

    scroll_offset_ = std::clamp(scroll_offset_, 0.0F, maxScrollOffset());

    float offset = 0.0F;
    for (auto& child : children())
    {
        TWidget&    widget     = static_cast<TWidget&>(*child);
        const Vec2F size       = widget.box().size();
        const float main       = vertical ? size.y() : size.x();
        const Vec2F pos        = vertical ? Vec2F(0.0F, offset - scroll_offset_) : Vec2F(offset - scroll_offset_, 0.0F);
        const Vec2F child_size = vertical ? Vec2F(cross, main) : Vec2F(main, cross);
        widget.setBox(makeBox(pos, child_size));
        offset += main + gap;
    }

    const BoxF sb_bounds = vertical ? makeBox(Vec2F(view.x() - sbw, 0.0F), Vec2F(sbw, view.y())) :
                                      makeBox(Vec2F(0.0F, view.y() - sbw), Vec2F(view.x(), sbw));
    scrollbar_->setBox(sb_bounds);
    scrollbar_->setVisibleRange(main_view > 0.0F ? std::clamp(main_view / std::max(content_extent_, 1.0F), 0.0F, 1.0F) :
                                                   1.0F);
    const float max_offset = maxScrollOffset();
    scrollbar_->setValue(max_offset > 0.0F ? scroll_offset_ / max_offset : 0.0F);
}

inline bool ScrollViewObject::processEvent(const IInputPump::Event& event)
{
    relayout();

    const BoxF bounds = globalBounds(*this);

    if (const IInputPump::EventMouse* mouse = asMouse(event))
    {
        const bool forward  = mouse->type() == IInputPump::EventMouse::Type::WHEEL_FORWARD;
        const bool backward = mouse->type() == IInputPump::EventMouse::Type::WHEEL_BACKWARD;
        if ((forward || backward) && bounds.contains(mouse->cursorPos()))
        {
            const float max_offset = maxScrollOffset();
            if (max_offset > 0.0F)
            {
                const float step = context_.style->scroll_step;
                scroll_offset_   = std::clamp(scroll_offset_ + (forward ? -step : step), 0.0F, max_offset);
                return true;
            }
        }
    }

    if (scrollbar_->processEvent(event))
    {
        return true;
    }

    if (const IInputPump::EventMouse* mouse = asMouse(event))
    {
        if (bounds.contains(mouse->cursorPos()))
        {
            return processEventChildren(event);
        }
        return false;
    }
    return processEventChildren(event);
}

inline void ScrollViewObject::render()
{
    relayout();

    IRenderer* renderer = acquireRenderer(context_);
    if (!renderer)
    {
        return;
    }

    const Palette palette  = context_.theme->palette(role_);
    const BoxF    bounds   = globalBounds(*this);
    const bool    vertical = direction_ == IUIFramework::Direction::VERTICAL;
    const float   sbw      = context_.style->scrollbar_width;

    drawPanel(renderer, palette.surface, palette.border, bounds);

    const BoxF content = vertical ? makeBox(bounds.topLeft(), Vec2F(bounds.size().x() - sbw, bounds.size().y())) :
                                    makeBox(bounds.topLeft(), Vec2F(bounds.size().x(), bounds.size().y() - sbw));

    Common::IRendererEx1* clip = acquireClip(context_);
    if (clip)
    {
        clip->pushClip(content);
        renderChildren();
        clip->popClip();
    }
    else
    {
        renderChildren();
    }

    scrollbar_->render();
}

bool isFocusableEnabled(const TWidget& widget)
{
    if (const auto* field = dynamic_cast<const TextFieldObject*>(&widget))
    {
        return field->isEnabled();
    }
    if (const auto* area = dynamic_cast<const TextAreaObject*>(&widget))
    {
        return area->isEnabled();
    }
    if (const auto* slider = dynamic_cast<const SliderObject*>(&widget))
    {
        return slider->isEnabled();
    }
    if (const auto* checkbox = dynamic_cast<const CheckboxObject*>(&widget))
    {
        return checkbox->isEnabled();
    }
    return true;
}

TWidget*              FocusManager::focused_ = nullptr;
std::vector<TWidget*> FocusManager::order_;

void FocusManager::focus(TWidget* widget)
{
    focused_ = widget;
}

void FocusManager::clear()
{
    focused_ = nullptr;
}

TWidget* FocusManager::focused()
{
    return focused_;
}

void FocusManager::registerWidget(TWidget* widget)
{
    order_.push_back(widget);
}

void FocusManager::unregisterWidget(TWidget* widget)
{
    if (focused_ == widget)
    {
        focused_ = nullptr;
    }
    order_.erase(std::remove(order_.begin(), order_.end(), widget), order_.end());
}

void FocusManager::cycle(bool backward)
{
    if (order_.empty())
    {
        return;
    }

    auto it = std::find(order_.begin(), order_.end(), focused_);
    if (it == order_.end())
    {
        for (TWidget* widget : order_)
        {
            if (isFocusableEnabled(*widget))
            {
                focus(widget);
                return;
            }
        }
        return;
    }

    const std::size_t size  = order_.size();
    std::size_t       index = static_cast<std::size_t>(it - order_.begin());
    for (std::size_t step = 0; step < size; ++step)
    {
        index = backward ? (index + size - 1) % size : (index + 1) % size;
        if (isFocusableEnabled(*order_[index]))
        {
            focus(order_[index]);
            return;
        }
    }
}

} // namespace

inline UIWi& UIWi::instance()
{
    static UIWi framework;
    return framework;
}

inline UIWi::UIWi()
{
    settings_      = loadSettings(configFilePath());
    context_.style = &settings_.style;

    for (const ThemeDescription& theme : settings_.themes)
    {
        registryTheme(theme.name, theme.primary, theme.secondary, theme.neutral, theme.accent, theme.unical);
    }

    if (!setTheme(settings_.default_theme))
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "UI config: theme '%s' is not registered",
                             settings_.default_theme.c_str());
        if (!settings_.themes.empty())
        {
            setTheme(settings_.themes.front().name);
        }
    }

    loadFonts();
}

inline std::unique_ptr<IUIFramework::Button> UIWi::create(ButtonDescription& description)
{
    return std::make_unique<ButtonObject>(context_, description.box, std::move(description.text),
                                          loadIcon(description.icon), description.role,
                                          std::move(description.on_press));
}

inline std::unique_ptr<IUIFramework::Switcher> UIWi::create(SwitcherDescription& description)
{
    return std::make_unique<SwitcherObject>(context_, description.box, std::move(description.text),
                                            loadIcon(description.icon), description.fill, description.role,
                                            std::move(description.on_active), std::move(description.on_deactive));
}

inline std::unique_ptr<IUIFramework::ContextMenu> UIWi::create(ContextMenuDescription& description)
{
    return std::make_unique<ContextMenuObject>(context_, description.min_point, description.direction, description.role,
                                               std::move(description.on_event));
}

inline std::unique_ptr<IUIFramework::ButtonPool> UIWi::create(ButtonPoolDescription& description)
{
    return std::make_unique<ButtonPoolObject>(context_, description.min_point, description.size, description.direction,
                                              description.role, description.gap, description.fixed);
}

inline std::unique_ptr<IUIFramework::SwitcherPool> UIWi::create(SwitcherPoolDescription& description)
{
    return std::make_unique<SwitcherPoolObject>(context_, description.min_point, description.size,
                                                description.direction, description.role, description.gap,
                                                description.fixed);
}

inline std::unique_ptr<IUIFramework::WindowMenu> UIWi::create(WindowMenuDescription& description)
{
    return std::make_unique<WindowMenuObject>(context_, description.box, std::move(description.label), description.role,
                                              std::move(description.on_event), std::move(description.on_close),
                                              description.fixed);
}

inline std::unique_ptr<IUIFramework::Label> UIWi::create(LabelDescription& description)
{
    return std::make_unique<LabelObject>(context_, description.box, std::move(description.text), description.role,
                                         description.wrap);
}

inline std::unique_ptr<IUIFramework::TextField> UIWi::create(TextFieldDescription& description)
{
    return std::make_unique<TextFieldObject>(context_, description.box, std::move(description.text),
                                             std::move(description.placeholder), description.role,
                                             description.max_length, std::move(description.on_change),
                                             std::move(description.on_submit));
}

inline std::unique_ptr<IUIFramework::TextArea> UIWi::create(TextAreaDescription& description)
{
    return std::make_unique<TextAreaObject>(context_, description.box, std::move(description.text),
                                            std::move(description.placeholder), description.role,
                                            std::move(description.on_change));
}

inline std::unique_ptr<IUIFramework::ScrollView> UIWi::create(ScrollViewDescription& description)
{
    return std::make_unique<ScrollViewObject>(context_, description.box, description.direction, description.role);
}

inline std::unique_ptr<IUIFramework::ScrollBar> UIWi::create(ScrollBarDescription& description)
{
    return std::make_unique<ScrollBarObject>(context_, description.box, description.direction, description.value,
                                             description.visible_range, description.role,
                                             std::move(description.on_change));
}

inline std::unique_ptr<IUIFramework::Slider> UIWi::create(SliderDescription& description)
{
    return std::make_unique<SliderObject>(context_, description.box, description.value, description.role,
                                          std::move(description.on_change));
}

inline std::unique_ptr<IUIFramework::Checkbox> UIWi::create(CheckboxDescription& description)
{
    return std::make_unique<CheckboxObject>(context_, description.box, description.checked,
                                            std::move(description.label), description.role,
                                            std::move(description.on_toggle));
}

inline std::unique_ptr<IUIFramework::ProgressBar> UIWi::create(ProgressBarDescription& description)
{
    return std::make_unique<ProgressBarObject>(context_, description.box, description.value, description.role);
}

inline void UIWi::registryTheme(const std::string& name, const IRenderer::Color& primary,
                                const IRenderer::Color& secondary, const IRenderer::Color& neutral,
                                const IRenderer::Color& accent, const IRenderer::Color& unical)
{
    const ThemeDescription description{name, primary, secondary, neutral, accent, unical};
    themes_.insert_or_assign(name, makeTheme(description, settings_.style.palette));
}

inline bool UIWi::setTheme(const std::string& name)
{
    const auto it = themes_.find(name);
    if (it == themes_.end())
    {
        return false;
    }
    context_.theme = &it->second;
    return true;
}

inline void UIWi::loadFonts()
{
    IRenderer* renderer = queryRenderer();
    if (!renderer)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "UI font is not loaded: IRenderer interface is not registered");
        return;
    }

    for (const std::string& font : settings_.fonts)
    {
        const std::optional<IRenderer::FontID> loaded = renderer->loadFont(font);
        if (loaded)
        {
            context_.font = loaded;
            ApplicationCore::log(ApplicationCore::LogLevel::OK, "UI font: %s", font.c_str());
            return;
        }
    }

    ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "No UI font from the UI config is loaded");
}

inline bool UIWi::setFont(const std::string& path)
{
    IRenderer* renderer = queryRenderer();
    if (!renderer)
    {
        return false;
    }
    context_.font = renderer->loadFont(path);
    return true;
}

} // namespace UI

} // namespace Kabuto

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IRenderer* renderer = nullptr;
    if (ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer)) !=
            ApplicationCore::Error::SUCCESS ||
        renderer == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "UI framework can't find the renderer");
        return false;
    }

    Kabuto::UI::UIWi& framework = Kabuto::UI::UIWi::instance();

    const ApplicationCore::Error error = ApplicationCore::instance().registerInterface(
        Kabuto::IID_IUIFramework, reinterpret_cast<void*>(static_cast<Kabuto::IUIFramework*>(&framework))
    );
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Failed to register IUIFramework: %s",
                             ApplicationCore::strError(error));
        return false;
    }

    return true;
}
