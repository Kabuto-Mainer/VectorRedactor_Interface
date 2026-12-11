#pragma once

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IRenderer.hpp"
#include "ToolsConfig.hpp"
#include "kabuto/JSON/export/IJSON.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Kabuto
{

namespace Tools
{

inline constexpr const char* TOOLS_CONFIG_FILENAME = "Tools.json";

inline constexpr uint8_t OPAQUE_ALPHA = 255;

inline constexpr std::size_t COLOR_CHANNEL_COUNT = 3;
inline constexpr std::size_t HEX_COLOR_LENGTH    = 1 + 2 * COLOR_CHANNEL_COUNT;

inline constexpr const char* TOOL_KEYS[] = {
    "add_shape", "add_polygon", "edit_polygon", "delete_shape", "set_color", "camera", "select", "pen",
    "bezier",    "eraser",      "rect_tool",    "ellipse_tool", "line",      "text",   "image",
};

inline bool isKnownTool(const std::string& key)
{
    for (const char* known : TOOL_KEYS)
    {
        if (key == known)
        {
            return true;
        }
    }

    return false;
}

inline ToolsConfig defaultToolsConfig()
{
    ToolsConfig config;

    config.active_tool = "add_shape";
    config.icons       = {
        {   "rectangle",    "assets/rectangle.png"},
        {     "ellipse",      "assets/ellipse.png"},
        {     "polygon",      "assets/polygon.png"},
        {"edit_polygon", "assets/edit_polygon.png"},
        {      "delete",        "assets/clean.png"},
        {       "color",         "assets/fill.png"},
        {      "camera",       "assets/camera.png"},
        {      "select",       "assets/select.png"},
        {         "pen",          "assets/pen.png"},
        {      "bezier",       "assets/bezier.png"},
        {      "eraser",       "assets/eraser.png"},
        {        "rect",         "assets/rect.png"},
        {        "line",         "assets/line.png"},
        {        "text",         "assets/text.png"},
        {       "image",        "assets/image.png"},
    };
    config.toolbar = {
        "select", "add_shape",    "add_polygon", "line",         "bezier",    "pen",    "text",
        "image",  "edit_polygon", "eraser",      "delete_shape", "set_color", "camera",
    };
    config.shapes = {
        {"rectangle", "Rectangle", "rectangle"},
        {  "ellipse",   "Ellipse",   "ellipse"},
    };
    config.text.fonts = {
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    };

    return config;
}

inline std::filesystem::path executableDirectory()
{
    std::error_code             error;
    const std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error && !self.empty())
    {
        return self.parent_path();
    }

    return std::filesystem::current_path(error);
}

inline std::filesystem::path configFilePath()
{
    return executableDirectory() / "config" / TOOLS_CONFIG_FILENAME;
}

namespace ConfigDetail
{

inline float readFloat(const IJSON::Value& object, const char* field, float fallback, bool positive_only)
{
    const auto value = object.get<IJSON::TypeValue::FLOAT>(field);
    if (!value)
    {
        return fallback;
    }

    const float number = value->getValue();
    if (!std::isfinite(number) || (positive_only && number <= 0.0F))
    {
        return fallback;
    }

    return number;
}

inline int readInt(const IJSON::Value& object, const char* field, int fallback, bool positive_only)
{
    const auto value = object.get<IJSON::TypeValue::INT>(field);
    if (!value)
    {
        return fallback;
    }

    const int number = value->getValue();
    if (positive_only && number <= 0)
    {
        return fallback;
    }

    return number;
}

inline std::vector<std::string> readStringArray(const IJSON::Value& root, const char* field,
                                                const std::vector<std::string>& fallback)
{
    const auto value = root.get<IJSON::TypeValue::ARRAY>(field);
    if (!value)
    {
        return fallback;
    }

    const IJSON::Value array = value->getValue();

    std::vector<std::string> parsed;
    parsed.reserve(array.size());
    for (std::size_t index = 0; index < array.size(); ++index)
    {
        const auto item = array[index];
        if (!item)
        {
            continue;
        }

        const auto text = item->get<IJSON::TypeValue::STRING>();
        if (text && !text->getValue().empty())
        {
            parsed.push_back(text->getValue());
        }
    }

    return parsed.empty() ? fallback : parsed;
}

inline int hexDigit(char symbol)
{
    if (symbol >= '0' && symbol <= '9')
    {
        return symbol - '0';
    }
    if (symbol >= 'a' && symbol <= 'f')
    {
        return symbol - 'a' + 10;
    }
    if (symbol >= 'A' && symbol <= 'F')
    {
        return symbol - 'A' + 10;
    }

    return -1;
}

inline std::optional<IRenderer::Color> parseColor(std::string_view text)
{
    if ((text.size() != HEX_COLOR_LENGTH && text.size() != HEX_COLOR_LENGTH + 2) || text.front() != '#')
    {
        return std::nullopt;
    }

    uint8_t channels[COLOR_CHANNEL_COUNT] = {};
    for (std::size_t i = 0; i < COLOR_CHANNEL_COUNT; ++i)
    {
        const int high = hexDigit(text[1 + 2 * i]);
        const int low  = hexDigit(text[2 + 2 * i]);
        if (high < 0 || low < 0)
        {
            return std::nullopt;
        }

        channels[i] = static_cast<uint8_t>(high * 16 + low);
    }

    uint8_t alpha = OPAQUE_ALPHA;
    if (text.size() == HEX_COLOR_LENGTH + 2)
    {
        const int high = hexDigit(text[7]);
        const int low  = hexDigit(text[8]);
        if (high < 0 || low < 0)
        {
            return std::nullopt;
        }
        alpha = static_cast<uint8_t>(high * 16 + low);
    }

    return IRenderer::Color{channels[0], channels[1], channels[2], alpha};
}

inline IRenderer::Color readColor(const IJSON::Value& object, const char* field, const IRenderer::Color& fallback)
{
    const auto value = object.get<IJSON::TypeValue::STRING>(field);
    if (!value)
    {
        return fallback;
    }

    const std::optional<IRenderer::Color> color = parseColor(value->getValue());
    return color ? *color : fallback;
}

inline std::optional<IJSON::Value> objectField(const IJSON::Value& root, const char* field)
{
    const auto value = root.get<IJSON::TypeValue::OBJECT>(field);
    if (!value)
    {
        return std::nullopt;
    }

    return value->getValue();
}

inline void readIcons(const IJSON::Value& root, ToolsConfig& config)
{
    const auto icons = root.get<IJSON::TypeValue::OBJECT>("icons");
    if (!icons)
    {
        return;
    }

    const IJSON::Value object = icons->getValue();

    for (const std::string& key : object.memberNames())
    {
        const auto value = object.get<IJSON::TypeValue::STRING>(key);
        if (value && !value->getValue().empty())
        {
            config.icons[key] = value->getValue();
        }
    }
}

inline void readToolbar(const IJSON::Value& root, ToolsConfig& config)
{
    const auto toolbar = root.get<IJSON::TypeValue::ARRAY>("toolbar");
    if (!toolbar)
    {
        return;
    }

    const IJSON::Value array = toolbar->getValue();

    std::vector<std::string> parsed;
    for (std::size_t index = 0; index < array.size(); ++index)
    {
        const auto item = array[index];
        if (!item)
        {
            continue;
        }

        const auto text = item->get<IJSON::TypeValue::STRING>();
        if (text && isKnownTool(text->getValue()))
        {
            parsed.push_back(text->getValue());
        }
    }

    if (!parsed.empty())
    {
        config.toolbar = std::move(parsed);
    }
}

inline std::string defaultShapeLabel(const std::string& type)
{
    return type == "rectangle" ? "Rectangle" : "Ellipse";
}

inline void readShapes(const IJSON::Value& add_shape, ToolsConfig& config)
{
    const auto shapes = add_shape.get<IJSON::TypeValue::ARRAY>("shapes");
    if (!shapes)
    {
        return;
    }

    const IJSON::Value array = shapes->getValue();

    std::vector<ShapeOptionConfig> parsed;
    for (std::size_t index = 0; index < array.size(); ++index)
    {
        const auto item = array[index];
        if (!item)
        {
            continue;
        }

        const auto type = item->get<IJSON::TypeValue::STRING>("type");
        if (!type || (type->getValue() != "rectangle" && type->getValue() != "ellipse"))
        {
            continue;
        }

        ShapeOptionConfig shape;
        shape.type  = type->getValue();
        shape.label = defaultShapeLabel(shape.type);
        shape.icon  = shape.type;

        if (const auto label = item->get<IJSON::TypeValue::STRING>("label"))
        {
            if (!label->getValue().empty())
            {
                shape.label = label->getValue();
            }
        }

        if (const auto icon = item->get<IJSON::TypeValue::STRING>("icon"))
        {
            if (!icon->getValue().empty())
            {
                shape.icon = icon->getValue();
            }
        }

        parsed.push_back(std::move(shape));
    }

    if (!parsed.empty())
    {
        config.shapes = std::move(parsed);
    }
}

inline IJSON* queryJSON()
{
    IJSON* json = nullptr;
    if (ApplicationCore::instance().queryInterface(Kabuto::IID_JSON, reinterpret_cast<void**>(&json)) !=
        ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }
    return json;
}

} // namespace ConfigDetail

inline ToolsConfig loadToolsConfig(const std::filesystem::path& path)
{
    ToolsConfig config = defaultToolsConfig();

    IJSON* json = ConfigDetail::queryJSON();
    if (json == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Tools config '%s': IJSON is not available, using defaults", path.string().c_str());
        return config;
    }

    const std::optional<IJSON::Value> root = json->parse(path.string());
    if (!root)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Tools config '%s' not found or invalid, using defaults", path.string().c_str());
        return config;
    }

    if (const auto active_tool = root->get<IJSON::TypeValue::STRING>("active_tool"))
    {
        if (isKnownTool(active_tool->getValue()))
        {
            config.active_tool = active_tool->getValue();
        }
    }

    ConfigDetail::readIcons(*root, config);
    ConfigDetail::readToolbar(*root, config);

    if (const auto add_shape = ConfigDetail::objectField(*root, "add_shape"))
    {
        config.add_shape.min_drag_size =
            ConfigDetail::readFloat(*add_shape, "min_drag_size", config.add_shape.min_drag_size, false);
        config.add_shape.menu_item_width =
            ConfigDetail::readFloat(*add_shape, "menu_item_width", config.add_shape.menu_item_width, true);
        config.add_shape.menu_item_height =
            ConfigDetail::readFloat(*add_shape, "menu_item_height", config.add_shape.menu_item_height, true);
        ConfigDetail::readShapes(*add_shape, config);
    }

    if (const auto add_polygon = ConfigDetail::objectField(*root, "add_polygon"))
    {
        config.add_polygon.close_distance =
            ConfigDetail::readFloat(*add_polygon, "close_distance", config.add_polygon.close_distance, false);
        config.add_polygon.duplicate_distance =
            ConfigDetail::readFloat(*add_polygon, "duplicate_distance", config.add_polygon.duplicate_distance, false);
        config.add_polygon.double_click_distance =
            ConfigDetail::readFloat(*add_polygon, "double_click_distance", config.add_polygon.double_click_distance,
                                    false);
        config.add_polygon.double_click_seconds =
            ConfigDetail::readFloat(*add_polygon, "double_click_seconds", config.add_polygon.double_click_seconds,
                                    false);
    }

    if (const auto edit_polygon = ConfigDetail::objectField(*root, "edit_polygon"))
    {
        config.edit_polygon.vertex_pick_radius =
            ConfigDetail::readFloat(*edit_polygon, "vertex_pick_radius", config.edit_polygon.vertex_pick_radius, false);
        config.edit_polygon.edge_pick_radius =
            ConfigDetail::readFloat(*edit_polygon, "edge_pick_radius", config.edit_polygon.edge_pick_radius, false);
        config.edit_polygon.double_click_distance =
            ConfigDetail::readFloat(*edit_polygon, "double_click_distance", config.edit_polygon.double_click_distance,
                                    false);
        config.edit_polygon.double_click_seconds =
            ConfigDetail::readFloat(*edit_polygon, "double_click_seconds", config.edit_polygon.double_click_seconds,
                                    false);
    }

    if (const auto camera = ConfigDetail::objectField(*root, "camera"))
    {
        config.camera.zoom_step = ConfigDetail::readFloat(*camera, "zoom_step", config.camera.zoom_step, true);
        config.camera.pan_step  = ConfigDetail::readFloat(*camera, "pan_step", config.camera.pan_step, true);
        config.camera.fast_pan_factor =
            ConfigDetail::readFloat(*camera, "fast_pan_factor", config.camera.fast_pan_factor, true);
    }

    if (const auto shape_drag = ConfigDetail::objectField(*root, "shape_drag"))
    {
        config.shape_drag.min_drag_size =
            ConfigDetail::readFloat(*shape_drag, "min_drag_size", config.shape_drag.min_drag_size, false);
    }

    if (const auto line = ConfigDetail::objectField(*root, "line"))
    {
        config.line.min_length = ConfigDetail::readFloat(*line, "min_length", config.line.min_length, false);
    }

    if (const auto bezier = ConfigDetail::objectField(*root, "bezier"))
    {
        config.bezier.close_snap_radius =
            ConfigDetail::readFloat(*bezier, "close_snap_radius", config.bezier.close_snap_radius, false);
        config.bezier.node_half_size =
            ConfigDetail::readFloat(*bezier, "node_half_size", config.bezier.node_half_size, true);
    }

    if (const auto pen = ConfigDetail::objectField(*root, "pen"))
    {
        config.pen.min_point_distance =
            ConfigDetail::readFloat(*pen, "min_point_distance", config.pen.min_point_distance, false);
    }

    if (const auto text = ConfigDetail::objectField(*root, "text"))
    {
        config.text.fonts        = ConfigDetail::readStringArray(*text, "fonts", config.text.fonts);
        config.text.font_size    = ConfigDetail::readInt(*text, "font_size", config.text.font_size, true);
        config.text.padding      = ConfigDetail::readFloat(*text, "padding", config.text.padding, false);
        config.text.line_spacing = ConfigDetail::readFloat(*text, "line_spacing", config.text.line_spacing, true);
        config.text.char_width_factor =
            ConfigDetail::readFloat(*text, "char_width_factor", config.text.char_width_factor, true);
        config.text.min_width  = ConfigDetail::readFloat(*text, "min_width", config.text.min_width, true);
        config.text.min_height = ConfigDetail::readFloat(*text, "min_height", config.text.min_height, true);
    }

    if (const auto image = ConfigDetail::objectField(*root, "image"))
    {
        config.image.min_drag_size =
            ConfigDetail::readFloat(*image, "min_drag_size", config.image.min_drag_size, false);
    }

    if (const auto eraser = ConfigDetail::objectField(*root, "eraser"))
    {
        config.eraser.default_radius =
            ConfigDetail::readFloat(*eraser, "default_radius", config.eraser.default_radius, true);
        config.eraser.min_radius  = ConfigDetail::readFloat(*eraser, "min_radius", config.eraser.min_radius, true);
        config.eraser.max_radius  = ConfigDetail::readFloat(*eraser, "max_radius", config.eraser.max_radius, true);
        config.eraser.radius_step = ConfigDetail::readFloat(*eraser, "radius_step", config.eraser.radius_step, true);
    }

    if (const auto select = ConfigDetail::objectField(*root, "select"))
    {
        config.select.handle_half_size =
            ConfigDetail::readFloat(*select, "handle_half_size", config.select.handle_half_size, true);
        config.select.rotate_handle_dist =
            ConfigDetail::readFloat(*select, "rotate_handle_dist", config.select.rotate_handle_dist, true);
        config.select.min_shape_size =
            ConfigDetail::readFloat(*select, "min_shape_size", config.select.min_shape_size, true);
        config.select.min_marquee_size =
            ConfigDetail::readFloat(*select, "min_marquee_size", config.select.min_marquee_size, false);
    }

    if (const auto overlay = ConfigDetail::objectField(*root, "overlay"))
    {
        config.overlay.handle_radius =
            ConfigDetail::readFloat(*overlay, "handle_radius", config.overlay.handle_radius, true);
        config.overlay.handle_color = ConfigDetail::readColor(*overlay, "handle_color", config.overlay.handle_color);
        config.overlay.selected_color =
            ConfigDetail::readColor(*overlay, "selected_color", config.overlay.selected_color);
    }

    return config;
}

inline ToolsConfig loadToolsConfig()
{
    return loadToolsConfig(configFilePath());
}

inline std::optional<IRenderer::FontID> loadTextFont(IRenderer& renderer, const TextSettings& settings)
{
    for (const std::string& path : settings.fonts)
    {
        if (const std::optional<IRenderer::FontID> font = renderer.loadFont(path); font.has_value())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::OK, "TextTool loaded text font '%s'", path.c_str());
            return font;
        }
    }

    ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                         "TextTool can't load a text font, the text tool will use the default font id");
    return std::nullopt;
}

} // namespace Tools

} // namespace Kabuto
