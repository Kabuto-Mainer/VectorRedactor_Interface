#include "ImageTool.hpp"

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
#include "export/ITextureInfo.hpp"
#include "kabuto/FileDialog/export/IFileDialog.hpp"

#include <memory>

namespace
{

constexpr const char* TOOL_KEY = "image";
constexpr const char* ICON_KEY = "image";

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IDocument*            document     = Kabuto::Tools::queryInterface<IDocument>(IID_IDOCUMENT);
    IToolManager*         tool_manager = Kabuto::Tools::queryInterface<IToolManager>(IID_TOOL_MANAGER);
    Kabuto::ICamera*      camera       = Kabuto::Tools::queryInterface<Kabuto::ICamera>(Kabuto::IID_ICAMERA);
    IRenderer*            renderer     = Kabuto::Tools::queryInterface<IRenderer>(IID_RENDERER);
    IToolBar*             tool_bar     = Kabuto::Tools::queryInterface<IToolBar>(IID_TOOL_BAR);
    IDesktop*             desktop      = Kabuto::Tools::queryInterface<IDesktop>(IID_DESKTOP);
    Kabuto::IHistory*     history      = Kabuto::Tools::queryInterface<Kabuto::IHistory>(Kabuto::IID_HISTORY);
    Kabuto::IFileDialog*  file_dialog  = Kabuto::Tools::queryInterface<Kabuto::IFileDialog>(Kabuto::IID_FILE_DIALOG);
    Kabuto::ITextureInfo* texture_info = Kabuto::Tools::queryInterface<Kabuto::ITextureInfo>(Kabuto::IID_ITEXTURE_INFO);

    if (document == nullptr ||
        tool_manager == nullptr ||
        camera == nullptr ||
        renderer == nullptr ||
        tool_bar == nullptr ||
        desktop == nullptr ||
        history == nullptr ||
        file_dialog == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "ImageTool can't find the document, the tool manager, the camera, the renderer, "
                             "the tool bar, the desktop, the history or the file dialog");
        return false;
    }

    if (texture_info == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "ImageTool can't find ITextureInfo; images can be stretched freely");
    }

    const Kabuto::Tools::ToolsConfig config = Kabuto::Tools::loadToolsConfig();

    auto  tool = std::make_unique<Kabuto::Tools::ImageTool>(*document, *history, *camera, *renderer, *file_dialog,
                                                            texture_info, config.image);
    auto* raw  = tool.get();

    if (!Kabuto::Tools::addTool(*tool_manager, std::move(tool), TOOL_KEY))
    {
        return false;
    }

    Kabuto::Tools::addToolbarIcon(*renderer, *tool_bar, config, TOOL_KEY, ICON_KEY, Kabuto::Tools::ImageTool::ID);
    Kabuto::Tools::addRenderOverlay(*desktop, *raw, TOOL_KEY);
    Kabuto::Tools::activateIfConfigured(*tool_manager, config, TOOL_KEY, Kabuto::Tools::ImageTool::ID);

    return true;
}
