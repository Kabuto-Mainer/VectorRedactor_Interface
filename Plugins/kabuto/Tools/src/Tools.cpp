#include "AddPolygonTool.hpp"
#include "AddShapeTool.hpp"
#include "BezierTool.hpp"
#include "CameraTool.hpp"
#include "Common/IPalette.hpp"
#include "Core/ApplicationCore.hpp"
#include "DeleteShapeTool.hpp"
#include "EditPolygonTool.hpp"
#include "EllipseTool.hpp"
#include "EraserTool.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "LineTool.hpp"
#include "PenTool.hpp"
#include "RectTool.hpp"
#include "SelectTool.hpp"
#include "SetColorTool.hpp"
#include "TextTool.hpp"
#include "ToolIds.hpp"
#include "ToolsConfig.hpp"
#include "ToolsOverlay.hpp"
#include "Utils/Vec2F.hpp"
#include "export/EllipseShape.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"
#include "export/RectangleShape.hpp"
#include "kabuto/JSON/export/IJSON.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{

using Kabuto::Tools::ShapeOptionConfig;
using Kabuto::Tools::ToolsConfig;

constexpr const char* TOOLS_CONFIG_FILENAME = "Tools.json";

constexpr uint8_t OPAQUE_ALPHA = 255;

constexpr std::size_t COLOR_CHANNEL_COUNT = 3;
constexpr std::size_t HEX_COLOR_LENGTH    = 1 + 2 * COLOR_CHANNEL_COUNT;

struct ToolDescriptor
{
    const char*             key;
    IToolManager::ATool::ID id;
    const char*             icon_key;
}; // struct ToolDescriptor

constexpr ToolDescriptor TOOL_DESCRIPTORS[] = {
    {   "add_shape",    Kabuto::Tools::ADD_SHAPE_TOOL_ID,    "rectangle"},
    { "add_polygon",  Kabuto::Tools::ADD_POLYGON_TOOL_ID,      "polygon"},
    {"edit_polygon", Kabuto::Tools::EDIT_POLYGON_TOOL_ID, "edit_polygon"},
    {"delete_shape", Kabuto::Tools::DELETE_SHAPE_TOOL_ID,       "delete"},
    {   "set_color",    Kabuto::Tools::SET_COLOR_TOOL_ID,        "color"},
    {      "camera",       Kabuto::Tools::CAMERA_TOOL_ID,       "camera"},
    {      "select",       Kabuto::Tools::SELECT_TOOL_ID,       "select"},
    {         "pen",          Kabuto::Tools::PEN_TOOL_ID,          "pen"},
    {      "bezier",       Kabuto::Tools::BEZIER_TOOL_ID,       "bezier"},
    {      "eraser",       Kabuto::Tools::ERASER_TOOL_ID,       "eraser"},
    {   "rect_tool",         Kabuto::Tools::RECT_TOOL_ID,         "rect"},
    {"ellipse_tool",      Kabuto::Tools::ELLIPSE_TOOL_ID,      "ellipse"},
    {        "line",         Kabuto::Tools::LINE_TOOL_ID,         "line"},
    {        "text",         Kabuto::Tools::TEXT_TOOL_ID,         "text"},
};

ToolsConfig defaultToolsConfig()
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
    };
    config.toolbar = {
        "select", "add_shape",    "add_polygon", "line",         "bezier",    "pen",
        "text",   "edit_polygon", "eraser",      "delete_shape", "set_color", "camera",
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

const ToolDescriptor* findTool(const std::string& key)
{
    for (const ToolDescriptor& descriptor : TOOL_DESCRIPTORS)
    {
        if (key == descriptor.key)
        {
            return &descriptor;
        }
    }

    return nullptr;
}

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
    return executableDirectory() / "config" / TOOLS_CONFIG_FILENAME;
}

float readFloat(const Kabuto::IJSON::Value& object, const char* field, float fallback, bool positive_only)
{
    const auto value = object.get<Kabuto::IJSON::TypeValue::FLOAT>(field);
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

int readInt(const Kabuto::IJSON::Value& object, const char* field, int fallback, bool positive_only)
{
    const auto value = object.get<Kabuto::IJSON::TypeValue::INT>(field);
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

std::vector<std::string> readStringArray(const Kabuto::IJSON::Value& root, const char* field,
                                         const std::vector<std::string>& fallback)
{
    const auto value = root.get<Kabuto::IJSON::TypeValue::ARRAY>(field);
    if (!value)
    {
        return fallback;
    }

    const Kabuto::IJSON::Value array = value->getValue();

    std::vector<std::string> parsed;
    parsed.reserve(array.size());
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

    return parsed.empty() ? fallback : parsed;
}

std::optional<IRenderer::FontID> loadTextFont(IRenderer& renderer, const ToolsConfig& config)
{
    for (const std::string& path : config.text.fonts)
    {
        if (const std::optional<IRenderer::FontID> font = renderer.loadFont(path); font.has_value())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::OK, "Tools loaded text font '%s'", path.c_str());
            return font;
        }
    }

    ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                         "Tools can't load a text font, the text tool will use the default font id");
    return std::nullopt;
}

int hexDigit(char symbol)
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

std::optional<IRenderer::Color> parseColor(std::string_view text)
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

IRenderer::Color readColor(const Kabuto::IJSON::Value& object, const char* field, const IRenderer::Color& fallback)
{
    const auto value = object.get<Kabuto::IJSON::TypeValue::STRING>(field);
    if (!value)
    {
        return fallback;
    }

    const std::optional<IRenderer::Color> color = parseColor(value->getValue());
    return color ? *color : fallback;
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

void readIcons(const Kabuto::IJSON::Value& root, ToolsConfig& config)
{
    const auto icons = root.get<Kabuto::IJSON::TypeValue::OBJECT>("icons");
    if (!icons)
    {
        return;
    }

    const Kabuto::IJSON::Value object = icons->getValue();

    for (const std::string& key : object.memberNames())
    {
        const auto value = object.get<Kabuto::IJSON::TypeValue::STRING>(key);
        if (value && !value->getValue().empty())
        {
            config.icons[key] = value->getValue();
        }
    }
}

void readToolbar(const Kabuto::IJSON::Value& root, ToolsConfig& config)
{
    const auto toolbar = root.get<Kabuto::IJSON::TypeValue::ARRAY>("toolbar");
    if (!toolbar)
    {
        return;
    }

    const Kabuto::IJSON::Value array = toolbar->getValue();

    std::vector<std::string> parsed;
    for (std::size_t index = 0; index < array.size(); ++index)
    {
        const auto item = array[index];
        if (!item)
        {
            continue;
        }

        const auto text = item->get<Kabuto::IJSON::TypeValue::STRING>();
        if (!text || findTool(text->getValue()) == nullptr)
        {
            continue;
        }

        parsed.push_back(text->getValue());
    }

    if (!parsed.empty())
    {
        config.toolbar = std::move(parsed);
    }
}

std::string defaultShapeLabel(const std::string& type)
{
    return type == "rectangle" ? "Rectangle" : "Ellipse";
}

void readShapes(const Kabuto::IJSON::Value& add_shape, ToolsConfig& config)
{
    const auto shapes = add_shape.get<Kabuto::IJSON::TypeValue::ARRAY>("shapes");
    if (!shapes)
    {
        return;
    }

    const Kabuto::IJSON::Value array = shapes->getValue();

    std::vector<ShapeOptionConfig> parsed;
    for (std::size_t index = 0; index < array.size(); ++index)
    {
        const auto item = array[index];
        if (!item)
        {
            continue;
        }

        const auto type = item->get<Kabuto::IJSON::TypeValue::STRING>("type");
        if (!type || (type->getValue() != "rectangle" && type->getValue() != "ellipse"))
        {
            continue;
        }

        ShapeOptionConfig shape;
        shape.type  = type->getValue();
        shape.label = defaultShapeLabel(shape.type);
        shape.icon  = shape.type;

        if (const auto label = item->get<Kabuto::IJSON::TypeValue::STRING>("label"))
        {
            if (!label->getValue().empty())
            {
                shape.label = label->getValue();
            }
        }

        if (const auto icon = item->get<Kabuto::IJSON::TypeValue::STRING>("icon"))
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

ToolsConfig loadToolsConfig(const std::filesystem::path& path)
{
    ToolsConfig config = defaultToolsConfig();

    Kabuto::IJSON* json = queryJSON();
    if (json == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Tools config '%s': IJSON is not available, using defaults", path.string().c_str());
        return config;
    }

    const std::optional<Kabuto::IJSON::Value> root = json->parse(path.string());
    if (!root)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Tools config '%s' not found or invalid, using defaults", path.string().c_str());
        return config;
    }

    if (const auto active_tool = root->get<Kabuto::IJSON::TypeValue::STRING>("active_tool"))
    {
        if (findTool(active_tool->getValue()) != nullptr)
        {
            config.active_tool = active_tool->getValue();
        }
    }

    readIcons(*root, config);
    readToolbar(*root, config);

    if (const auto add_shape = objectField(*root, "add_shape"))
    {
        config.add_shape.min_drag_size = readFloat(*add_shape, "min_drag_size", config.add_shape.min_drag_size, false);
        config.add_shape.menu_item_width =
            readFloat(*add_shape, "menu_item_width", config.add_shape.menu_item_width, true);
        config.add_shape.menu_item_height =
            readFloat(*add_shape, "menu_item_height", config.add_shape.menu_item_height, true);
        readShapes(*add_shape, config);
    }

    if (const auto add_polygon = objectField(*root, "add_polygon"))
    {
        config.add_polygon.close_distance =
            readFloat(*add_polygon, "close_distance", config.add_polygon.close_distance, false);
        config.add_polygon.duplicate_distance =
            readFloat(*add_polygon, "duplicate_distance", config.add_polygon.duplicate_distance, false);
        config.add_polygon.double_click_distance =
            readFloat(*add_polygon, "double_click_distance", config.add_polygon.double_click_distance, false);
        config.add_polygon.double_click_seconds =
            readFloat(*add_polygon, "double_click_seconds", config.add_polygon.double_click_seconds, false);
    }

    if (const auto edit_polygon = objectField(*root, "edit_polygon"))
    {
        config.edit_polygon.vertex_pick_radius =
            readFloat(*edit_polygon, "vertex_pick_radius", config.edit_polygon.vertex_pick_radius, false);
        config.edit_polygon.edge_pick_radius =
            readFloat(*edit_polygon, "edge_pick_radius", config.edit_polygon.edge_pick_radius, false);
        config.edit_polygon.double_click_distance =
            readFloat(*edit_polygon, "double_click_distance", config.edit_polygon.double_click_distance, false);
        config.edit_polygon.double_click_seconds =
            readFloat(*edit_polygon, "double_click_seconds", config.edit_polygon.double_click_seconds, false);
    }

    if (const auto camera = objectField(*root, "camera"))
    {
        config.camera.zoom_step       = readFloat(*camera, "zoom_step", config.camera.zoom_step, true);
        config.camera.pan_step        = readFloat(*camera, "pan_step", config.camera.pan_step, true);
        config.camera.fast_pan_factor = readFloat(*camera, "fast_pan_factor", config.camera.fast_pan_factor, true);
    }

    if (const auto shape_drag = objectField(*root, "shape_drag"))
    {
        config.shape_drag.min_drag_size =
            readFloat(*shape_drag, "min_drag_size", config.shape_drag.min_drag_size, false);
    }

    if (const auto line = objectField(*root, "line"))
    {
        config.line.min_length = readFloat(*line, "min_length", config.line.min_length, false);
    }

    if (const auto bezier = objectField(*root, "bezier"))
    {
        config.bezier.close_snap_radius =
            readFloat(*bezier, "close_snap_radius", config.bezier.close_snap_radius, false);
        config.bezier.node_half_size = readFloat(*bezier, "node_half_size", config.bezier.node_half_size, true);
    }

    if (const auto pen = objectField(*root, "pen"))
    {
        config.pen.min_point_distance = readFloat(*pen, "min_point_distance", config.pen.min_point_distance, false);
    }

    if (const auto text = objectField(*root, "text"))
    {
        config.text.fonts             = readStringArray(*text, "fonts", config.text.fonts);
        config.text.font_size         = readInt(*text, "font_size", config.text.font_size, true);
        config.text.padding           = readFloat(*text, "padding", config.text.padding, false);
        config.text.line_spacing      = readFloat(*text, "line_spacing", config.text.line_spacing, true);
        config.text.char_width_factor = readFloat(*text, "char_width_factor", config.text.char_width_factor, true);
        config.text.min_width         = readFloat(*text, "min_width", config.text.min_width, true);
        config.text.min_height        = readFloat(*text, "min_height", config.text.min_height, true);
    }

    if (const auto eraser = objectField(*root, "eraser"))
    {
        config.eraser.default_radius = readFloat(*eraser, "default_radius", config.eraser.default_radius, true);
        config.eraser.min_radius     = readFloat(*eraser, "min_radius", config.eraser.min_radius, true);
        config.eraser.max_radius     = readFloat(*eraser, "max_radius", config.eraser.max_radius, true);
        config.eraser.radius_step    = readFloat(*eraser, "radius_step", config.eraser.radius_step, true);
    }

    if (const auto select = objectField(*root, "select"))
    {
        config.select.handle_half_size = readFloat(*select, "handle_half_size", config.select.handle_half_size, true);
        config.select.rotate_handle_dist =
            readFloat(*select, "rotate_handle_dist", config.select.rotate_handle_dist, true);
        config.select.min_shape_size   = readFloat(*select, "min_shape_size", config.select.min_shape_size, true);
        config.select.min_marquee_size = readFloat(*select, "min_marquee_size", config.select.min_marquee_size, false);
    }

    if (const auto overlay = objectField(*root, "overlay"))
    {
        config.overlay.handle_radius  = readFloat(*overlay, "handle_radius", config.overlay.handle_radius, true);
        config.overlay.handle_color   = readColor(*overlay, "handle_color", config.overlay.handle_color);
        config.overlay.selected_color = readColor(*overlay, "selected_color", config.overlay.selected_color);
    }

    return config;
}

template<typename T>
T* queryInterface(const IID& iid)
{
    void* raw = nullptr;
    if (ApplicationCore::instance().queryInterface(iid, &raw) != ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }

    return static_cast<T*>(raw);
}

/**
 * Removes every tool registered by this plugin on unload, so no dangling tool
 * remains in the tool manager after the plugin is gone.
 */
class ToolRegistrationGuard final
{
public:
    ~ToolRegistrationGuard()
    {
        IToolManager* manager = queryInterface<IToolManager>(IID_TOOL_MANAGER);
        if (manager == nullptr)
        {
            return;
        }

        for (const IToolManager::ATool::ID tool_id : ids_)
        {
            manager->removeTool(tool_id);
        }
    }

    void remember(IToolManager::ATool::ID tool_id)
    {
        ids_.push_back(tool_id);
    }

private:
    std::vector<IToolManager::ATool::ID> ids_;
}; // class ToolRegistrationGuard

ToolRegistrationGuard& registrationGuard()
{
    static ToolRegistrationGuard guard;
    return guard;
}

std::optional<IRenderer::TextureID> loadIcon(IRenderer& renderer, const char* path)
{
    std::optional<IRenderer::TextureID> texture = renderer.loadTexture(path);
    if (!texture)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "Tools can't load the icon '%s'", path);
    }

    return texture;
}

Kabuto::Tools::AddShapeTool::Factory rectangleFactory()
{
    return [](const Vec2F& size) -> std::unique_ptr<IDocument::TShape>
    { return std::make_unique<Kabuto::Shapes::RectangleShape>(size); };
}

Kabuto::Tools::AddShapeTool::Factory ellipseFactory()
{
    return [](const Vec2F& size) -> std::unique_ptr<IDocument::TShape>
    { return std::make_unique<Kabuto::Shapes::EllipseShape>(size); };
}

std::unique_ptr<Kabuto::Tools::AddShapeTool> makeAddShapeTool(IDocument& document, Kabuto::IHistory& history,
                                                              Common::IPalette& palette, Kabuto::ICamera& camera,
                                                              IRenderer& renderer, const ToolsConfig& config)
{
    std::vector<Kabuto::Tools::AddShapeTool::ShapeOption> options;
    options.reserve(config.shapes.size());

    for (const Kabuto::Tools::ShapeOptionConfig& shape : config.shapes)
    {
        Kabuto::Tools::AddShapeTool::Factory factory;

        if (shape.type == "rectangle")
        {
            factory = rectangleFactory();
        }
        else if (shape.type == "ellipse")
        {
            factory = ellipseFactory();
        }
        else
        {
            ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "Tools config: unknown shape type '%s', skipped",
                                 shape.type.c_str());
            continue;
        }

        std::optional<IRenderer::TextureID> icon;
        const std::string                   icon_key = shape.icon.empty() ? shape.type : shape.icon;
        const auto                          found    = config.icons.find(icon_key);
        if (found != config.icons.end())
        {
            icon = loadIcon(renderer, found->second.c_str());
        }

        options.push_back(Kabuto::Tools::AddShapeTool::ShapeOption{shape.label, icon, factory});
    }

    return std::make_unique<Kabuto::Tools::AddShapeTool>(document, history, palette, camera, std::move(options),
                                                         config.add_shape);
}

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IDocument*        document     = queryInterface<IDocument>(IID_IDOCUMENT);
    IToolManager*     tool_manager = queryInterface<IToolManager>(IID_TOOL_MANAGER);
    Common::IPalette* palette      = queryInterface<Common::IPalette>(Common::IID_PALETTE);
    Kabuto::ICamera*  camera       = queryInterface<Kabuto::ICamera>(Kabuto::IID_ICAMERA);
    IToolBar*         tool_bar     = queryInterface<IToolBar>(IID_TOOL_BAR);
    IRenderer*        renderer     = queryInterface<IRenderer>(IID_RENDERER);
    Kabuto::IHistory* history      = queryInterface<Kabuto::IHistory>(Kabuto::IID_HISTORY);
    IDesktop*         desktop      = queryInterface<IDesktop>(IID_DESKTOP);

    if (document == nullptr ||
        tool_manager == nullptr ||
        palette == nullptr ||
        camera == nullptr ||
        tool_bar == nullptr ||
        renderer == nullptr ||
        history == nullptr ||
        desktop == nullptr)
    {
        ApplicationCore::log(
            ApplicationCore::LogLevel::CRITICAL,
            "Tools can't find the document, the tool manager, the palette, the camera, the tool bar, the renderer, "
            "the history or the desktop"
        );
        return false;
    }

    /* Seed the history with the initial (empty) document state, so the first
       user action can be undone back to a clean document. */
    history->commit();

    const ToolsConfig config = loadToolsConfig(configFilePath());

    std::unique_ptr<Kabuto::Tools::AddShapeTool> add_shape =
        makeAddShapeTool(*document, *history, *palette, *camera, *renderer, config);

    if (tool_manager->addTool(std::move(add_shape)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the add shape tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::ADD_SHAPE_TOOL_ID);

    auto add_polygon =
        std::make_unique<Kabuto::Tools::AddPolygonTool>(*document, *history, *palette, *camera, config.add_polygon);
    if (tool_manager->addTool(std::move(add_polygon)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the add polygon tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::ADD_POLYGON_TOOL_ID);

    auto edit_polygon =
        std::make_unique<Kabuto::Tools::EditPolygonTool>(*document, *history, config.edit_polygon, config.overlay);
    if (tool_manager->addTool(std::move(edit_polygon)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the edit polygon tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::EDIT_POLYGON_TOOL_ID);

    auto delete_shape = std::make_unique<Kabuto::Tools::DeleteShapeTool>(*document, *history);
    if (tool_manager->addTool(std::move(delete_shape)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the delete shape tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::DELETE_SHAPE_TOOL_ID);

    auto set_color = std::make_unique<Kabuto::Tools::SetColorTool>(*document, *history, *palette);
    if (tool_manager->addTool(std::move(set_color)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the set color tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::SET_COLOR_TOOL_ID);

    auto camera_tool = std::make_unique<Kabuto::Tools::CameraTool>(*camera, config.camera);
    if (tool_manager->addTool(std::move(camera_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the camera tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::CAMERA_TOOL_ID);

    auto select_tool =
        std::make_unique<Kabuto::Tools::SelectTool>(*document, *history, *camera, *renderer, config.select);
    auto select_raw = select_tool.get();
    if (tool_manager->addTool(std::move(select_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the select tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::SELECT_TOOL_ID);

    auto rect_tool =
        std::make_unique<Kabuto::Tools::RectTool>(*document, *history, *palette, *camera, *renderer, config.shape_drag);
    auto rect_raw = rect_tool.get();
    if (tool_manager->addTool(std::move(rect_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the rectangle tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::RECT_TOOL_ID);

    auto ellipse_tool = std::make_unique<Kabuto::Tools::EllipseTool>(*document, *history, *palette, *camera, *renderer,
                                                                     config.shape_drag);
    auto ellipse_raw  = ellipse_tool.get();
    if (tool_manager->addTool(std::move(ellipse_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the ellipse tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::ELLIPSE_TOOL_ID);

    auto line_tool =
        std::make_unique<Kabuto::Tools::LineTool>(*document, *history, *palette, *camera, *renderer, config.line);
    auto line_raw = line_tool.get();
    if (tool_manager->addTool(std::move(line_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the line tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::LINE_TOOL_ID);

    auto bezier_tool =
        std::make_unique<Kabuto::Tools::BezierTool>(*document, *history, *palette, *camera, *renderer, config.bezier);
    auto bezier_raw = bezier_tool.get();
    if (tool_manager->addTool(std::move(bezier_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the bezier tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::BEZIER_TOOL_ID);

    auto pen_tool =
        std::make_unique<Kabuto::Tools::PenTool>(*document, *history, *palette, *camera, *renderer, config.pen);
    auto pen_raw = pen_tool.get();
    if (tool_manager->addTool(std::move(pen_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the pen tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::PEN_TOOL_ID);

    const std::optional<IRenderer::FontID> text_font = loadTextFont(*renderer, config);
    auto text_tool = std::make_unique<Kabuto::Tools::TextTool>(*document, *history, *palette, *camera, *renderer,
                                                               text_font.value_or(0), config.text);
    auto text_raw  = text_tool.get();
    if (tool_manager->addTool(std::move(text_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the text tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::TEXT_TOOL_ID);

    auto eraser_tool = std::make_unique<Kabuto::Tools::EraserTool>(*document, *history, *renderer, config.eraser);
    auto eraser_raw  = eraser_tool.get();
    if (tool_manager->addTool(std::move(eraser_tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't register the eraser tool");
        return false;
    }
    registrationGuard().remember(Kabuto::Tools::ERASER_TOOL_ID);

    Kabuto::Tools::ToolsOverlay::Tools overlay_tools;
    overlay_tools.select  = select_raw;
    overlay_tools.eraser  = eraser_raw;
    overlay_tools.rect    = rect_raw;
    overlay_tools.ellipse = ellipse_raw;
    overlay_tools.line    = line_raw;
    overlay_tools.bezier  = bezier_raw;
    overlay_tools.pen     = pen_raw;
    overlay_tools.text    = text_raw;

    auto overlay = std::make_unique<Kabuto::Tools::ToolsOverlay>(overlay_tools);
    if (desktop->add(std::move(overlay)) != IDesktop::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "Tools can't add the preview overlay to the desktop");
    }

    for (const std::string& key : config.toolbar)
    {
        const ToolDescriptor* descriptor = findTool(key);
        if (descriptor == nullptr)
        {
            continue;
        }

        const auto icon_path = config.icons.find(descriptor->icon_key);
        if (icon_path == config.icons.end())
        {
            continue;
        }

        const std::optional<IRenderer::TextureID> icon = loadIcon(*renderer, icon_path->second.c_str());
        if (!icon)
        {
            continue;
        }

        tool_bar->addTool(descriptor->id, *icon);
    }

    const ToolDescriptor*         active    = findTool(config.active_tool);
    const IToolManager::ATool::ID active_id = active != nullptr ? active->id : Kabuto::Tools::ADD_SHAPE_TOOL_ID;
    if (tool_manager->setActiveTool(active_id) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tools can't activate the tool '%s'",
                             config.active_tool.c_str());
        return false;
    }

    return true;
}
