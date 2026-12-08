#include "AddPolygonTool.hpp"

#include "Common/IPalette.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "ToolsConfigLoader.hpp"
#include "ToolsPlugin.hpp"
#include "export/ICamera.hpp"
#include "export/IDocumentObjects.hpp"
#include "export/IHistory.hpp"

#include <memory>

namespace
{

constexpr const char* TOOL_KEY = "add_polygon";
constexpr const char* ICON_KEY = "polygon";

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IDocument*                document     = Kabuto::Tools::queryInterface<IDocument>(IID_IDOCUMENT);
    IToolManager*             tool_manager = Kabuto::Tools::queryInterface<IToolManager>(IID_TOOL_MANAGER);
    Common::IPalette*         palette      = Kabuto::Tools::queryInterface<Common::IPalette>(Common::IID_PALETTE);
    Kabuto::ICamera*          camera       = Kabuto::Tools::queryInterface<Kabuto::ICamera>(Kabuto::IID_ICAMERA);
    IRenderer*                renderer     = Kabuto::Tools::queryInterface<IRenderer>(IID_RENDERER);
    IToolBar*                 tool_bar     = Kabuto::Tools::queryInterface<IToolBar>(IID_TOOL_BAR);
    Kabuto::IHistory*         history      = Kabuto::Tools::queryInterface<Kabuto::IHistory>(Kabuto::IID_HISTORY);
    Kabuto::IDocumentObjects* objects =
        Kabuto::Tools::queryInterface<Kabuto::IDocumentObjects>(Kabuto::IID_DOCUMENT_OBJECTS);

    if (document == nullptr ||
        tool_manager == nullptr ||
        palette == nullptr ||
        camera == nullptr ||
        renderer == nullptr ||
        tool_bar == nullptr ||
        history == nullptr ||
        objects == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "AddPolygonTool can't find the document, the tool manager, the palette, the camera, "
                             "the renderer, the tool bar, the history or the document objects");
        return false;
    }

    const Kabuto::Tools::ToolsConfig config = Kabuto::Tools::loadToolsConfig();

    auto tool = std::make_unique<Kabuto::Tools::AddPolygonTool>(*document, *history, *palette, *camera, *renderer,
                                                                *objects, config.add_polygon, config.overlay);

    if (!Kabuto::Tools::addTool(*tool_manager, std::move(tool), TOOL_KEY))
    {
        return false;
    }

    Kabuto::Tools::addToolbarIcon(*renderer, *tool_bar, config, TOOL_KEY, ICON_KEY, Kabuto::Tools::AddPolygonTool::ID);
    Kabuto::Tools::activateIfConfigured(*tool_manager, config, TOOL_KEY, Kabuto::Tools::AddPolygonTool::ID);

    return true;
}
