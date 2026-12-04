#include "EllipseTool.hpp"

#include "Components/AComponent.hpp"
#include "Components/Color.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "Common/IPalette.hpp"
#include "Shapes/EllipseShape.hpp"
#include "UIFW/UIFW.hpp"

#include <memory>
#include <utility>

using namespace MartAlx::Tools;

/* InitPackage */

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    IToolManager*          tool_manager = nullptr;
    ApplicationCore::Error error =
        ApplicationCore::instance().queryInterface(IID_TOOL_MANAGER, reinterpret_cast<void**>(&tool_manager));
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to requesting for ToolManager: %s",
                             ApplicationCore::strError(error));
        return false;
    }

    tool_manager->addTool(std::make_unique<Ellipse>());

    IToolBar* toolbar = nullptr;
    error             = ApplicationCore::instance().queryInterface(IID_TOOL_BAR, reinterpret_cast<void**>(&toolbar));
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to requesting for ToolBar: %s",
                             ApplicationCore::strError(error));
        return false;
    }

    toolbar->addTool(ID_ELLIPSE, MartAlx::UIFW::Icon("./images/ellipse.png").texture());

    return true;
}

/* Ellipse */

Ellipse::ID Ellipse::id() const
{
    return ID_ELLIPSE;
}

bool Ellipse::processEvent(const IInputPump::Event& event)
{
    if (!std::holds_alternative<IInputPump::EventMouse>(event))
    {
        return false;
    }

    const auto& event_mouse = std::get<IInputPump::EventMouse>(event);

    if (event_mouse.type() == IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING)
    {
        auto ellipse = std::make_unique<Shapes::Ellipse>();
        ellipse->setScaling(INITIAL_SIZE);
        ellipse->setTranslation(event_mouse.cursorPos());

        Components::AComponent* color = nullptr;
        ellipse->queryComponent(Components::ID_COLOR, &color);

        Common::IPalette* palette = nullptr;
        auto      error   = ApplicationCore::instance().queryInterface(Common::IID_PALETTE, reinterpret_cast<void**>(&palette));
        assert(error == ApplicationCore::Error::SUCCESS);

        static_cast<Components::Color*>(color)->setColor(palette->color());

        IDocument* document = nullptr;
        error = ApplicationCore::instance().queryInterface(IID_IDOCUMENT, reinterpret_cast<void**>(&document));
        assert(error == ApplicationCore::Error::SUCCESS);

        document->addShape(std::move(ellipse));
        ApplicationCore::log(ApplicationCore::LogLevel::OK, "Ellipse: added rectangle");
        return true;
    }

    return false;
}

void Ellipse::enable()
{ }

void Ellipse::disable()
{ }

