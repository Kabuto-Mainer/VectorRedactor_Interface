#include "Common/IExport.hpp"
#include "Common/IImport.hpp"
#include "Common/IShapeFactory.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/Package.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"
#include "kabuto/JSON/export/IJSON.hpp"
#include "kabuto/UIFW/export/IUIFramework.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <utility>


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

namespace Kabuto
{

namespace MainMenu
{

namespace
{

constexpr const char* MAIN_MENU_CONFIG_FILENAME = "MainMenu.json";

struct MainMenuConfig
{
    float left          = 500.0F;
    float top           = 0.0F;
    float width         = 400.0F;
    float height        = 90.0F;
    float button_width  = 80.0F;
    float button_height = 30.0F;
};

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
    return executableDirectory() / "config" / MAIN_MENU_CONFIG_FILENAME;
}

float readFloat(const Kabuto::IJSON::Value& root, const char* field, float fallback, bool positive_only)
{
    const auto value = root.get<Kabuto::IJSON::TypeValue::FLOAT>(field);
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

MainMenuConfig loadMainMenuConfig(const std::filesystem::path& path)
{
    MainMenuConfig config;

    Kabuto::IJSON* json = queryJSON();
    if (json == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "MainMenu config '%s': IJSON is not available, using defaults", path.string().c_str());
        return config;
    }

    const std::optional<Kabuto::IJSON::Value> root = json->parse(path.string());
    if (!root)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "MainMenu config '%s' not found or invalid, using defaults", path.string().c_str());
        return config;
    }

    config.left          = readFloat(*root, "left", config.left, false);
    config.top           = readFloat(*root, "top", config.top, false);
    config.width         = readFloat(*root, "width", config.width, true);
    config.height        = readFloat(*root, "height", config.height, true);
    config.button_width  = readFloat(*root, "button_width", config.button_width, true);
    config.button_height = readFloat(*root, "button_height", config.button_height, true);

    return config;
}

std::unique_ptr<IUIFramework::ButtonPool> createMainMenu(IUIFramework& framework, const MainMenuConfig& config)
{
    IUIFramework::ButtonPoolDescription button_pool;
    button_pool.min_point = Vec2F(config.left, config.top);
    button_pool.size      = Vec2F(config.width, config.height);
    button_pool.direction = IUIFramework::Direction::HORIZONTAL;
    button_pool.role      = IUIFramework::Role::DEFAULT;

    std::unique_ptr<IUIFramework::ButtonPool> pool = framework.create(button_pool);
    if (!pool)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "MainMenu can't create a button pool");
        return nullptr;
    }

    return pool;
}

void addButton(IUIFramework& framework, IUIFramework::ButtonPool& pool, const std::string& text,
               std::function<void()> on_press, const MainMenuConfig& config)
{
    IUIFramework::ButtonDescription description;
    description.text = text;
    description.on_press.callbacks.emplace_back(std::move(on_press));
    description.box = BoxF(0, 0, config.button_width, config.button_height);

    std::unique_ptr<IUIFramework::Button> button = framework.create(description);
    if (!button)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "MainMenu can't create a button %s", text.c_str());
        return;
    }
    pool.add(std::move(button));
}

void add(IUIFramework& framework, IUIFramework::ButtonPool& pool, Common::IShapeFactory& shape_factory,
         Common::IExport* exporter, Common::IImport* importer, const MainMenuConfig& config)
{
    if (importer != nullptr)
    {
        addButton(framework, pool, "IMPORT", [importer] { importer->importFrom("example.svg"); }, config);
    }

    addButton(framework, pool, "LOAD", [&shape_factory] { shape_factory.load("example.shapes"); }, config);

    addButton(framework, pool, "SAVE", [&shape_factory] { shape_factory.save("example.shapes"); }, config);

    if (exporter != nullptr)
    {
        addButton(framework, pool, "EXPORT", [exporter] { exporter->exporter("example.svg", "svg"); }, config);
    }
}

} // namespace

} // namespace MainMenu

} // namespace Kabuto



extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    Kabuto::IUIFramework* framework = queryInterface<Kabuto::IUIFramework>(Kabuto::IID_IUIFramework);
    IRenderer*            renderer  = queryInterface<IRenderer>(IID_RENDERER);
    IDesktop*             desktop   = queryInterface<IDesktop>(IID_DESKTOP);

    Common::IShapeFactory* shape_factory = queryInterface<Common::IShapeFactory>(Common::IID_SHAPE_FACTORY);
    Common::IExport*       exporter      = queryInterface<Common::IExport>(Common::IID_EXPORT);
    Common::IImport*       importer      = queryInterface<Common::IImport>(Common::IID_IMPORT);

    if (framework == nullptr || renderer == nullptr || desktop == nullptr || shape_factory == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "MainMenu can't find the framework, the desktop, the renderer or the shape factory");
        return false;
    }

    const Kabuto::MainMenu::MainMenuConfig config =
        Kabuto::MainMenu::loadMainMenuConfig(Kabuto::MainMenu::configFilePath());

    auto pool = Kabuto::MainMenu::createMainMenu(*framework, config);
    if (pool == nullptr)
    {
        return false;
    }

    Kabuto::MainMenu::add(*framework, *pool.get(), *shape_factory, exporter, importer, config);

    if (desktop->add(std::move(pool)) != IDesktop::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "MainMenu can't be added to the desktop");
        return false;
    }

    return true;
}
