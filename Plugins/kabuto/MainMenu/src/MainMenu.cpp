#include "Common/IExport.hpp"
#include "Common/IImport.hpp"
#include "Common/IShapeFactory.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/Package.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"
#include "kabuto/Document/export/ICamera.hpp"
#include "kabuto/Document/export/IHistory.hpp"
#include "kabuto/FileDialog/export/IFileDialog.hpp"
#include "kabuto/JSON/export/IJSON.hpp"
#include "kabuto/UIFW/export/IUIFramework.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>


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
    float       left             = 16.0F;
    float       top              = 16.0F;
    float       width            = 1'888.0F;
    float       height           = 64.0F;
    float       button_width     = 112.0F;
    float       button_height    = 28.0F;
    float       padding          = 4.0F;
    float       file_label_width = 420.0F;
    std::string label            = "Главное меню";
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

std::string readString(const Kabuto::IJSON::Value& root, const char* field, const std::string& fallback)
{
    const auto value = root.get<Kabuto::IJSON::TypeValue::STRING>(field);
    if (!value || value->getValue().empty())
    {
        return fallback;
    }

    return value->getValue();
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

    config.left             = readFloat(*root, "left", config.left, false);
    config.top              = readFloat(*root, "top", config.top, false);
    config.width            = readFloat(*root, "width", config.width, true);
    config.height           = readFloat(*root, "height", config.height, true);
    config.button_width     = readFloat(*root, "button_width", config.button_width, true);
    config.button_height    = readFloat(*root, "button_height", config.button_height, true);
    config.padding          = readFloat(*root, "padding", config.padding, false);
    config.file_label_width = readFloat(*root, "file_label_width", config.file_label_width, true);
    config.label            = readString(*root, "label", config.label);

    return config;
}

std::string& lastDirectory()
{
    static std::string directory;
    return directory;
}

void rememberDirectory(const std::string& path)
{
    const std::filesystem::path parent = std::filesystem::path(path).parent_path();
    if (!parent.empty())
    {
        lastDirectory() = parent.string();
    }
}

std::optional<std::string> openFile(IFileDialog& dialog, const std::string& title, IFileDialog::Filter filter)
{
    IFileDialog::Request request;
    request.title        = title;
    request.filters      = {std::move(filter)};
    request.default_path = lastDirectory();

    std::optional<std::string> path = dialog.open(request);
    if (path)
    {
        rememberDirectory(*path);
    }

    return path;
}

std::optional<std::string> saveFile(IFileDialog& dialog, const std::string& title, IFileDialog::Filter filter,
                                    const std::string& default_name)
{
    IFileDialog::Request request;
    request.title        = title;
    request.filters      = {std::move(filter)};
    request.default_path = lastDirectory();
    request.default_name = default_name;

    std::optional<std::string> path = dialog.save(request);
    if (path)
    {
        rememberDirectory(*path);
    }

    return path;
}

struct MainMenuState
{
    std::string          current_file = "Без имени";
    IUIFramework::Label* file_label   = nullptr;
};

class CollectShapeIdsVisitor final : public IDocument::Visitor
{
public:
    bool visit(IDocument::TShape& shape) override
    {
        ids_.push_back(shape.id());
        return true;
    }

    bool visit(const IDocument::TShape& shape) override
    {
        ids_.push_back(shape.id());
        return true;
    }

    std::vector<TObject::ID> ids_;
}; // class CollectShapeIdsVisitor

std::string fileName(const std::string& path)
{
    const std::filesystem::path file = std::filesystem::path(path).filename();
    return file.empty() ? "Без имени" : file.string();
}

std::string fileLabelText(const MainMenuState& state)
{
    return "Файл: " + (state.current_file.empty() ? std::string("Без имени") : state.current_file);
}

void updateFileLabel(MainMenuState& state)
{
    if (state.file_label != nullptr)
    {
        state.file_label->setText(fileLabelText(state));
    }
}

void clearDocument(IDocument& document)
{
    CollectShapeIdsVisitor visitor;
    document.accept(visitor);

    for (const TObject::ID id : visitor.ids_)
    {
        document.removeShape(id);
    }
}

std::unique_ptr<IUIFramework::WindowMenu> createMainMenuWindow(IUIFramework& framework, const MainMenuConfig& config)
{
    IUIFramework::WindowMenuDescription description;
    description.box   = BoxF(config.left, config.top, config.left + config.width, config.top + config.height);
    description.label = config.label;
    description.role  = IUIFramework::Role::DEFAULT;
    description.fixed = true;
    description.on_close.emplace();
    description.on_close->callbacks.emplace_back([] { ApplicationCore::instance().stop(); });

    std::unique_ptr<IUIFramework::WindowMenu> window = framework.create(description);
    if (!window)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "MainMenu can't create its window");
        return nullptr;
    }

    return window;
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

void add(IUIFramework& framework, IUIFramework::WindowMenu& window, Common::IShapeFactory& shape_factory,
         Common::IExport* exporter, Common::IImport* importer, IFileDialog* file_dialog, IDocument* document,
         ICamera* camera, IHistory* history, const MainMenuConfig& config, const std::shared_ptr<MainMenuState>& state)
{
    Common::IShapeFactory* factory = &shape_factory;
    const BoxF             content = window.contentBox();

    IUIFramework::ButtonPoolDescription button_pool;
    button_pool.min_point = Vec2F(config.padding, content.top() + config.padding);
    button_pool.size =
        Vec2F(content.size().x() - config.file_label_width - 3.0F * config.padding, config.button_height);
    button_pool.direction = IUIFramework::Direction::HORIZONTAL;
    button_pool.role      = IUIFramework::Role::DEFAULT;
    button_pool.fixed     = true;
    button_pool.fixed     = true;

    std::unique_ptr<IUIFramework::ButtonPool> pool = framework.create(button_pool);
    if (!pool)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "MainMenu can't create a button pool");
        return;
    }

    addButton(
        framework, *pool, "Новый",
        [document, camera, history, state]
        {
            if (document != nullptr)
            {
                clearDocument(*document);
            }
            if (camera != nullptr)
            {
                camera->reset();
            }
            if (history != nullptr)
            {
                history->commit();
            }
            state->current_file = "Без имени";
            updateFileLabel(*state);
        },
        config
    );

    if (file_dialog != nullptr)
    {
        addButton(
            framework, *pool, "Загрузить",
            [factory, file_dialog, state]
            {
                const std::optional<std::string> path =
                    openFile(*file_dialog, "Load shapes", IFileDialog::Filter{"Shapes", "shapes"});
                if (path && factory->load(*path))
                {
                    state->current_file = fileName(*path);
                    updateFileLabel(*state);
                }
            },
            config
        );

        addButton(
            framework, *pool, "Сохранить",
            [factory, file_dialog, state]
            {
                const std::optional<std::string> path =
                    saveFile(*file_dialog, "Save shapes", IFileDialog::Filter{"Shapes", "shapes"}, "example.shapes");
                if (path && factory->save(*path))
                {
                    state->current_file = fileName(*path);
                    updateFileLabel(*state);
                }
            },
            config
        );
    }
    else
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "MainMenu can't find the file dialog; file buttons are disabled");
    }

    if (importer != nullptr && file_dialog != nullptr)
    {
        addButton(
            framework, *pool, "Импорт",
            [importer, file_dialog]
            {
                const std::optional<std::string> path =
                    openFile(*file_dialog, "Import SVG", IFileDialog::Filter{"SVG", "svg"});
                if (path)
                {
                    importer->importFrom(*path);
                }
            },
            config
        );
    }

    if (exporter != nullptr && file_dialog != nullptr)
    {
        addButton(
            framework, *pool, "Экспорт",
            [exporter, file_dialog]
            {
                const std::optional<std::string> path =
                    saveFile(*file_dialog, "Export SVG", IFileDialog::Filter{"SVG", "svg"}, "example.svg");
                if (path)
                {
                    exporter->exporter(*path, "svg");
                }
            },
            config
        );
    }

    addButton(
        framework, *pool, "Отменить",
        [history]
        {
            if (history != nullptr)
            {
                history->undo();
            }
        },
        config
    );

    addButton(
        framework, *pool, "Повторить",
        [history]
        {
            if (history != nullptr)
            {
                history->redo();
            }
        },
        config
    );

    window.add(std::move(pool));

    const float label_left = content.right() - config.file_label_width - config.padding;
    const float label_top  = content.top() + config.padding;

    IUIFramework::LabelDescription label_description;
    label_description.box =
        BoxF(label_left, label_top, content.right() - config.padding, label_top + config.button_height);
    label_description.text = fileLabelText(*state);
    label_description.role = IUIFramework::Role::DEFAULT;

    std::unique_ptr<IUIFramework::Label> label = framework.create(label_description);
    if (label)
    {
        state->file_label = label.get();
        window.add(std::move(label));
    }
    else
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "MainMenu can't create the current file label");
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
    Kabuto::IFileDialog*   file_dialog   = queryInterface<Kabuto::IFileDialog>(Kabuto::IID_FILE_DIALOG);
    IDocument*             document      = queryInterface<IDocument>(IID_IDOCUMENT);
    Kabuto::ICamera*       camera        = queryInterface<Kabuto::ICamera>(Kabuto::IID_ICAMERA);
    Kabuto::IHistory*      history       = queryInterface<Kabuto::IHistory>(Kabuto::IID_HISTORY);

    if (framework == nullptr || renderer == nullptr || desktop == nullptr || shape_factory == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL,
                             "MainMenu can't find the framework, the desktop, the renderer or the shape factory");
        return false;
    }

    const Kabuto::MainMenu::MainMenuConfig config =
        Kabuto::MainMenu::loadMainMenuConfig(Kabuto::MainMenu::configFilePath());

    std::unique_ptr<Kabuto::IUIFramework::WindowMenu> window =
        Kabuto::MainMenu::createMainMenuWindow(*framework, config);
    if (window == nullptr)
    {
        return false;
    }

    const std::shared_ptr<Kabuto::MainMenu::MainMenuState> state = std::make_shared<Kabuto::MainMenu::MainMenuState>();

    Kabuto::MainMenu::add(*framework, *window, *shape_factory, exporter, importer, file_dialog, document, camera,
                          history, config, state);

    if (desktop->add(std::move(window)) != IDesktop::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "MainMenu can't be added to the desktop");
        return false;
    }

    return true;
}
