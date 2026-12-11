#include "EditPolygonTool.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "ToolsConfigLoader.hpp"
#include "ToolsPlugin.hpp"
#include "export/IHistory.hpp"

#include <memory>

namespace
{

constexpr const char* TOOL_KEY = "edit_polygon";
constexpr const char* ICON_KEY = "edit_polygon";

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IDocument*        document     = Kabuto::Tools::queryInterface<IDocument>(IID_IDOCUMENT);
    IToolManager*     tool_manager = Kabuto::Tools::queryInterface<IToolManager>(IID_TOOL_MANAGER);
    IRenderer*        renderer     = Kabuto::Tools::queryInterface<IRenderer>(IID_RENDERER);
    IToolBar*         tool_bar     = Kabuto::Tools::queryInterface<IToolBar>(IID_TOOL_BAR);
    Kabuto::IHistory* history      = Kabuto::Tools::queryInterface<Kabuto::IHistory>(Kabuto::IID_HISTORY);

    if (document == nullptr ||
        tool_manager == nullptr ||
        renderer == nullptr ||
        tool_bar == nullptr ||
        history == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "EditPolygonTool can't find the document, the tool manager, the renderer, "
                             "the tool bar or the history");
        return false;
    }

    const Kabuto::Tools::ToolsConfig config = Kabuto::Tools::loadToolsConfig();

    auto tool =
        std::make_unique<Kabuto::Tools::EditPolygonTool>(*document, *history, config.edit_polygon, config.overlay);

    if (!Kabuto::Tools::addTool(*tool_manager, std::move(tool), TOOL_KEY))
    {
        return false;
    }

    Kabuto::Tools::addToolbarIcon(*renderer, *tool_bar, config, TOOL_KEY, ICON_KEY, Kabuto::Tools::EditPolygonTool::ID);
    Kabuto::Tools::activateIfConfigured(*tool_manager, config, TOOL_KEY, Kabuto::Tools::EditPolygonTool::ID);

    return true;
}
