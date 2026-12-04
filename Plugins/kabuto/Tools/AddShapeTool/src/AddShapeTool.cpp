#include "AddShapeTool.hpp"

#include "Common/IPalette.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "ToolsConfigLoader.hpp"
#include "ToolsPlugin.hpp"
#include "export/EllipseShape.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"
#include "export/RectangleShape.hpp"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr const char* TOOL_KEY = "add_shape";
constexpr const char* ICON_KEY = "rectangle";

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

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IDocument*        document     = Kabuto::Tools::queryInterface<IDocument>(IID_IDOCUMENT);
    IToolManager*     tool_manager = Kabuto::Tools::queryInterface<IToolManager>(IID_TOOL_MANAGER);
    Common::IPalette* palette      = Kabuto::Tools::queryInterface<Common::IPalette>(Common::IID_PALETTE);
    Kabuto::ICamera*  camera       = Kabuto::Tools::queryInterface<Kabuto::ICamera>(Kabuto::IID_ICAMERA);
    IRenderer*        renderer     = Kabuto::Tools::queryInterface<IRenderer>(IID_RENDERER);
    IToolBar*         tool_bar     = Kabuto::Tools::queryInterface<IToolBar>(IID_TOOL_BAR);
    Kabuto::IHistory* history      = Kabuto::Tools::queryInterface<Kabuto::IHistory>(Kabuto::IID_HISTORY);

    if (document == nullptr ||
        tool_manager == nullptr ||
        palette == nullptr ||
        camera == nullptr ||
        renderer == nullptr ||
        tool_bar == nullptr ||
        history == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "AddShapeTool can't find the document, the tool manager, the palette, the camera, "
                             "the renderer, the tool bar or the history");
        return false;
    }

    const Kabuto::Tools::ToolsConfig config = Kabuto::Tools::loadToolsConfig();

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
            ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                                 "AddShapeTool config: unknown shape type '%s', skipped", shape.type.c_str());
            continue;
        }

        std::optional<IRenderer::TextureID> icon;
        const std::string                   icon_key = shape.icon.empty() ? shape.type : shape.icon;
        const auto                          found    = config.icons.find(icon_key);
        if (found != config.icons.end())
        {
            icon = renderer->loadTexture(found->second);
        }

        options.push_back(Kabuto::Tools::AddShapeTool::ShapeOption{shape.label, icon, factory});
    }

    auto tool = std::make_unique<Kabuto::Tools::AddShapeTool>(*document, *history, *palette, *camera,
                                                              std::move(options), config.add_shape);

    if (!Kabuto::Tools::addTool(*tool_manager, std::move(tool), TOOL_KEY))
    {
        return false;
    }

    Kabuto::Tools::addToolbarIcon(*renderer, *tool_bar, config, TOOL_KEY, ICON_KEY, Kabuto::Tools::AddShapeTool::ID);
    Kabuto::Tools::activateIfConfigured(*tool_manager, config, TOOL_KEY, Kabuto::Tools::AddShapeTool::ID);

    return true;
}
