#include "SelectTool.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "ToolsConfigLoader.hpp"
#include "ToolsPlugin.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"

#include <memory>

namespace
{

constexpr const char* TOOL_KEY = "select";
constexpr const char* ICON_KEY = "select";

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IDocument*        document     = Kabuto::Tools::queryInterface<IDocument>(IID_IDOCUMENT);
    IToolManager*     tool_manager = Kabuto::Tools::queryInterface<IToolManager>(IID_TOOL_MANAGER);
    Kabuto::ICamera*  camera       = Kabuto::Tools::queryInterface<Kabuto::ICamera>(Kabuto::IID_ICAMERA);
    IRenderer*        renderer     = Kabuto::Tools::queryInterface<IRenderer>(IID_RENDERER);
    IToolBar*         tool_bar     = Kabuto::Tools::queryInterface<IToolBar>(IID_TOOL_BAR);
    IDesktop*         desktop      = Kabuto::Tools::queryInterface<IDesktop>(IID_DESKTOP);
    Kabuto::IHistory* history      = Kabuto::Tools::queryInterface<Kabuto::IHistory>(Kabuto::IID_HISTORY);

    if (document == nullptr ||
        tool_manager == nullptr ||
        camera == nullptr ||
        renderer == nullptr ||
        tool_bar == nullptr ||
        desktop == nullptr ||
        history == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "SelectTool can't find the document, the tool manager, the camera, the renderer, "
                             "the tool bar, the desktop or the history");
        return false;
    }

    /* Seed the history with the initial (empty) document state, so the first
       user action can be undone back to a clean document. SelectTool is the
       first tool plugin in the list, therefore this happens exactly once. */
    history->commit();

    const Kabuto::Tools::ToolsConfig config = Kabuto::Tools::loadToolsConfig();

    auto  tool = std::make_unique<Kabuto::Tools::SelectTool>(*document, *history, *camera, *renderer, config.select);
    auto* raw  = tool.get();

    if (!Kabuto::Tools::addTool(*tool_manager, std::move(tool), TOOL_KEY))
    {
        return false;
    }

    Kabuto::Tools::addToolbarIcon(*renderer, *tool_bar, config, TOOL_KEY, ICON_KEY, Kabuto::Tools::SelectTool::ID);
    Kabuto::Tools::addRenderOverlay(*desktop, *raw, TOOL_KEY);
    Kabuto::Tools::activateIfConfigured(*tool_manager, config, TOOL_KEY, Kabuto::Tools::SelectTool::ID);

    return true;
}
