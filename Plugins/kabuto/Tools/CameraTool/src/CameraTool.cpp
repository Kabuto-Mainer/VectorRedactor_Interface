#include "CameraTool.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "ToolsConfigLoader.hpp"
#include "ToolsPlugin.hpp"
#include "export/ICamera.hpp"

#include <memory>

namespace
{

constexpr const char* TOOL_KEY = "camera";
constexpr const char* ICON_KEY = "camera";

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IToolManager*    tool_manager = Kabuto::Tools::queryInterface<IToolManager>(IID_TOOL_MANAGER);
    Kabuto::ICamera* camera       = Kabuto::Tools::queryInterface<Kabuto::ICamera>(Kabuto::IID_ICAMERA);
    IRenderer*       renderer     = Kabuto::Tools::queryInterface<IRenderer>(IID_RENDERER);
    IToolBar*        tool_bar     = Kabuto::Tools::queryInterface<IToolBar>(IID_TOOL_BAR);

    if (tool_manager == nullptr || camera == nullptr || renderer == nullptr || tool_bar == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "CameraTool can't find the tool manager, the camera, the renderer or the tool bar");
        return false;
    }

    const Kabuto::Tools::ToolsConfig config = Kabuto::Tools::loadToolsConfig();

    auto tool = std::make_unique<Kabuto::Tools::CameraTool>(*camera, config.camera);

    if (!Kabuto::Tools::addTool(*tool_manager, std::move(tool), TOOL_KEY))
    {
        return false;
    }

    Kabuto::Tools::addToolbarIcon(*renderer, *tool_bar, config, TOOL_KEY, ICON_KEY, Kabuto::Tools::CameraTool::ID);
    Kabuto::Tools::activateIfConfigured(*tool_manager, config, TOOL_KEY, Kabuto::Tools::CameraTool::ID);

    return true;
}
