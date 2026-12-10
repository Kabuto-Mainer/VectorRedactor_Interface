#include "Common/IPalette.hpp"
#include "Components/AComponent.hpp"
#include "Components/Color.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/Package.hpp"
#include "Interfaces/IToolBar.hpp"
#include "UIFW/UIFW.hpp"
#include "PipetteTool.hpp"
#include <cassert>
#include <variant>

using namespace MartAlx::Tools;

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

    tool_manager->addTool(std::make_unique<Pipette>());

    IToolBar* toolbar = nullptr;
    error             = ApplicationCore::instance().queryInterface(IID_TOOL_BAR, reinterpret_cast<void**>(&toolbar));
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to requesting for ToolBar: %s",
                             ApplicationCore::strError(error));
        return false;
    }

    toolbar->addTool(ID_PIPETTE, MartAlx::UIFW::Icon("./images/pipette.png").texture());

    return true;
}

Pipette::ID Pipette::id() const
{
	return ID_PIPETTE;
}

bool Pipette::processEvent(const IInputPump::Event &event)
{
	if(!std::holds_alternative<IInputPump::EventMouse>(event))
	{
		return false;
	}

	const auto &event_mouse = std::get<IInputPump::EventMouse>(event);

	IDocument *document = nullptr;
	auto error = ApplicationCore::instance().queryInterface(IID_IDOCUMENT, reinterpret_cast<void **>(&document));
	assert(error == ApplicationCore::Error::SUCCESS);

	const auto hitted_shape_id = document->hitTest(event_mouse.cursorPos());
	if(hitted_shape_id.has_value())
	{
		auto *hitted_shape = static_cast<IDocument::TShape *>(ApplicationCore::instance().findObject(*hitted_shape_id));
		assert(hitted_shape);

		Components::Color *color = nullptr;
		auto error = hitted_shape->queryComponent(Components::ID_COLOR, reinterpret_cast<Components::AComponent **>(&color));
		assert(error == IDocument::TShape::Error::SUCCESS);

		Common::IPalette *palette = nullptr;
		auto application_error = ApplicationCore::instance().queryInterface(Common::IID_PALETTE, reinterpret_cast<void **>(&palette));
		assert(application_error == ApplicationCore::Error::SUCCESS);

		palette->setColor(color->color());

		return true;
	}

	return false;
}

void Pipette::enable()
{ }

void Pipette::disable()
{ }

