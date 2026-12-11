#include "EraserTool.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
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

constexpr const char* TOOL_KEY = "eraser";
constexpr const char* ICON_KEY = "eraser";

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IDocument*        document     = Kabuto::Tools::queryInterface<IDocument>(IID_IDOCUMENT);
    IToolManager*     tool_manager = Kabuto::Tools::queryInterface<IToolManager>(IID_TOOL_MANAGER);
    IRenderer*        renderer     = Kabuto::Tools::queryInterface<IRenderer>(IID_RENDERER);
    IToolBar*         tool_bar     = Kabuto::Tools::queryInterface<IToolBar>(IID_TOOL_BAR);
    IDesktop*         desktop      = Kabuto::Tools::queryInterface<IDesktop>(IID_DESKTOP);
    Kabuto::IHistory* history      = Kabuto::Tools::queryInterface<Kabuto::IHistory>(Kabuto::IID_HISTORY);

    if (document == nullptr ||
        tool_manager == nullptr ||
        renderer == nullptr ||
        tool_bar == nullptr ||
        desktop == nullptr ||
        history == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "EraserTool can't find the document, the tool manager, the renderer, the tool bar, "
                             "the desktop or the history");
        return false;
    }

    const Kabuto::Tools::ToolsConfig config = Kabuto::Tools::loadToolsConfig();

    auto  tool = std::make_unique<Kabuto::Tools::EraserTool>(*document, *history, *renderer, config.eraser);
    auto* raw  = tool.get();

    if (!Kabuto::Tools::addTool(*tool_manager, std::move(tool), TOOL_KEY))
    {
        return false;
    }

    Kabuto::Tools::addToolbarIcon(*renderer, *tool_bar, config, TOOL_KEY, ICON_KEY, Kabuto::Tools::EraserTool::ID);
    Kabuto::Tools::addRenderOverlay(*desktop, *raw, TOOL_KEY);
    Kabuto::Tools::activateIfConfigured(*tool_manager, config, TOOL_KEY, Kabuto::Tools::EraserTool::ID);

    return true;
}
