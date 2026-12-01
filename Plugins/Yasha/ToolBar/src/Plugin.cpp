#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/Package.hpp"
#include "ToolBar.hpp"
#include "ToolBarIID.hpp"
#include "Utils/ACommand.hpp"

#include <cmath>
#include <fstream>
#include <json/json.h>
#include <memory>
#include <string>

namespace
{

class ExitCommand final : public ACommand
{
public:
    void execute() const override
    {
        ApplicationCore::instance().stop();
    }
};

ExitCommand& exitCommand()
{
    static ExitCommand command;
    return command;
}

std::unique_ptr<CToolBar>& controller()
{
    static std::unique_ptr<CToolBar> instance;
    return instance;
}

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    auto& core     = ApplicationCore::instance();
    void* existing = nullptr;
    if (core.queryInterface(IID_TOOL_BAR, &existing) == ApplicationCore::Error::SUCCESS)
    {
        return false;
    }
    IDesktop* desktop = nullptr;
    if (core.queryInterface(IID_DESKTOP, reinterpret_cast<void**>(&desktop)) != ApplicationCore::Error::SUCCESS ||
        desktop == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "ToolBar requires Desktop");
        return false;
    }

    constexpr const char* config_path = "ToolBar/config.json";
    std::ifstream         config_file(config_path);
    if (!config_file)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Cannot open %s", config_path);
        return false;
    }
    Json::Value             config;
    Json::CharReaderBuilder reader;
    std::string             errors;
    if (!Json::parseFromStream(reader, config_file, &config, &errors))
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid %s: %s", config_path, errors.c_str());
        return false;
    }
    if (!config.isObject())
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid %s: expected an object", config_path);
        return false;
    }
    const auto& position = config["position"];
    if (!position.isObject() ||
        !position["x"].isNumeric() ||
        !position["y"].isNumeric() ||
        !std::isfinite(position["x"].asFloat()) ||
        !std::isfinite(position["y"].asFloat()))
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Invalid position in %s", config_path);
        return false;
    }

    auto toolbar = std::make_unique<TToolBar>(Vec2F{position["x"].asFloat(), position["y"].asFloat()},
                                              UI::ButtonPoolDirection::VERTICAL);
    toolbar->addButton(std::make_unique<UI::ButtonText>(Vec2F{}, Vec2F{UI::BUTTON_SIZE}, "Exit", exitCommand(), 0,
                                                        IRenderer::Color::DARK_GRAY));
    auto       next_controller = std::make_unique<CToolBar>(*toolbar);
    const auto toolbar_id      = toolbar->id();
    if (desktop->add(std::move(toolbar)) != IDesktop::Error::SUCCESS)
    {
        return false;
    }
    if (core.registerInterface(IID_TOOL_BAR, static_cast<IToolBar*>(next_controller.get())) !=
        ApplicationCore::Error::SUCCESS)
    {
        desktop->remove(toolbar_id);
        return false;
    }

    controller() = std::move(next_controller);
    return true;
}
