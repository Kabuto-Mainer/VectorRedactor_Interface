#include "AddPolygonTool.hpp"
#include "AddShapeTool.hpp"
#include "CameraTool.hpp"
#include "Common/IPalette.hpp"
#include "Core/ApplicationCore.hpp"
#include "DeleteShapeTool.hpp"
#include "EditPolygonTool.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "SetColorTool.hpp"
#include "ToolIds.hpp"
#include "ToolsConfig.hpp"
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
    };
    config.toolbar = {"add_shape", "add_polygon", "edit_polygon", "delete_shape", "set_color", "camera"};
    config.shapes  = {
        {"rectangle", "Rectangle", "rectangle"},
        {  "ellipse",   "Ellipse",   "ellipse"},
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

    if (document == nullptr ||
        tool_manager == nullptr ||
        palette == nullptr ||
        camera == nullptr ||
        tool_bar == nullptr ||
        renderer == nullptr ||
        history == nullptr)
    {
        ApplicationCore::log(
            ApplicationCore::LogLevel::CRITICAL,
            "Tools can't find the document, the tool manager, the palette, the camera, the tool bar, the renderer or "
            "the history"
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
