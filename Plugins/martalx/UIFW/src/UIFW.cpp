#include "UIFW.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/TObject.hpp"
#include "Utils/Vec2F.hpp"
#include "StatusBar/IStatusBar.hpp"

#include <algorithm>
#include <cassert>
#include <memory>
#include <string>
#include <variant>

using namespace MartAlx::UIFW;

// ISSUE: mapLocalToGlobal etc move to protected,
// add func below to box class
static BoxF globalBox(const TWidget &object)
{
	return BoxF { object.mapLocalToGlobal(Vec2F {}), object.mapLocalToGlobal(object.box().size()) };
}

/* Icon */

Icon::Icon(IRenderer::TextureID texture)
	: texture_(texture)
{ }

Icon::Icon(const std::string& filename)
{
	IRenderer*             renderer = nullptr;
	ApplicationCore::Error error =
		ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
	assert(error == ApplicationCore::Error::SUCCESS);

	auto texture = renderer->loadTexture(filename);
	if (!texture.has_value())
	{
		ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to load texture");
		return;
	}

	texture_ = *texture;
}

IRenderer::TextureID Icon::texture() const
{
	return texture_;
}

void Icon::render(const BoxF& box) const
{
	IRenderer*             renderer = nullptr;
	ApplicationCore::Error error =
		ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
	assert(error == ApplicationCore::Error::SUCCESS);

	renderer->renderTexture(texture_, box);
}

/* Caption */

Caption::Caption(const std::string &str/* = "" */, const IRenderer::Color &color/* = IRenderer::Color::BLACK*/)
{
	IRenderer *renderer = nullptr;
	auto error = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void **>(&renderer));
	assert(error == ApplicationCore::Error::SUCCESS);

	auto font = renderer->loadFont(FONT_FILENAME);
	if(!font.has_value())
	{
		ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to load font '%s'", FONT_FILENAME);
		return;
	}

	font_ = *font;
	str_ = str;
	color_ = color;
}

Caption Caption::empty()
{
	return Caption("");
}

void Caption::render(const BoxF &box) const
{
	const auto font_size_pt = static_cast<int>(0.5F * std::min(box.size().x()/str_.length(), box.size().y()));

	IRenderer *renderer = nullptr;
	auto error = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void **>(&renderer));
	assert(error == ApplicationCore::Error::SUCCESS);

	renderer->renderText(color_, box, str_, IRenderer::TextFormat { .font = font_, .font_size = font_size_pt });
}

/* BlankWindow */

BlankWindow::BlankWindow(const BoxF &box, const IRenderer::Color &background)
	: background_(background)
{
	setBox(box);
}

BlankWindow::BlankWindow(const BoxF &box)
	: BlankWindow(box, IRenderer::Color::TRANSPARENT)
{ }

BlankWindow::BlankWindow(const IRenderer::Color &background)
	: BlankWindow(BoxF {}, background)
{ }

void BlankWindow::setBackground(const IRenderer::Color& background)
{
	background_ = background;
}

bool BlankWindow::processEvent(const IInputPump::Event& event)
{
	return processEventChildren(event);
}

void BlankWindow::render()
{
	IRenderer*             renderer = nullptr;
	ApplicationCore::Error error =
		ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
	assert(error == ApplicationCore::Error::SUCCESS);

	BoxF global_box = ::globalBox(*this);
	renderer->renderRect(background_, global_box);
	renderChildren();
}

/* AButton */

AButton::AButton(const BoxF &box)
{
	setBox(box);
}

AButton::State AButton::state() const
{
	return state_;
}

bool AButton::processEvent(const IInputPump::Event& event)
{
	if (processEventChildren(event))
	{
		return true;
	}

	if (!std::holds_alternative<IInputPump::EventMouse>(event))
	{
		return false;
	}

	const auto &event_mouse = std::get<IInputPump::EventMouse>(event);

	// ISSUE: sync prototypes of map*
	if (box().contains(box().topLeft() + mapGlobalToLocal(event_mouse.cursorPos())))
	{
		switch (event_mouse.type())
		{
			case IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING:
				switch (state_)
				{
					case State::NORMAL:
					case State::HOVERED:
						state_ = State::PRESSED;
						break;

					case State::PRESSED:
					default:
						assert(0 && "Unreachable");
				}
				break;

			case IInputPump::EventMouse::Type::LEFT_BUTTON_RELEASING:
				switch (state_)
				{
					case State::PRESSED:
						on_press_();
						[[fallthrough]];
					case State::NORMAL:
						state_ = State::HOVERED;
						break;

					case State::HOVERED:
						break;

					default:
						assert(0 && "Unreachable");
				}
				break;

			case IInputPump::EventMouse::Type::MOTION:
				switch (state_)
				{
					case State::NORMAL:
						state_ = State::HOVERED;
						on_hover_();
						/* NOTE:
						 * If the button has just been hovered,
						 * the previously hovered button should
						 * go back to State::NORMAL, so it's
						 * necessary to return false in this case
						 */
						return false;

					case State::PRESSED:
					case State::HOVERED:
						break;

					default:
						assert(0 && "Unreachable");
				}
				break;

			default:
				break;
		}

		return true;
	}

	state_ = State::NORMAL;
	return false;
}

void AButton::connectOnPress(std::function<void()> callback)
{
	on_press_.subscribe(callback);
}

void AButton::connectOnHover(std::function<void ()> callback)
{
	on_hover_.subscribe(callback);
}

/* StandardButton */

StandardButton::StandardButton(const BoxF &box, const Icon &icon)
	: icon_(icon)
{
	setBox(box);
}

StandardButton::StandardButton(const Icon &icon)
	: StandardButton(BoxF {}, icon)
{ }

void StandardButton::render()
{
	static constexpr auto NORMAL_TONE  = IRenderer::Color::TRANSPARENT;
	static constexpr auto HOVERED_TONE = IRenderer::Color { .r = 255, .g = 255, .b = 0,   .a = 50  };
	static constexpr auto PRESSED_TONE = IRenderer::Color { .r = 255, .g = 0,   .b = 0,   .a = 50  };

	IRenderer::Color tone;
	switch(state())
	{
		case State::NORMAL:  tone = NORMAL_TONE;  break;
		case State::HOVERED: tone = HOVERED_TONE; break;
		case State::PRESSED: tone = PRESSED_TONE; break;

		default:
				     assert(0 && "Unreachable");
	}

	icon_.render(::globalBox(*this));

	IRenderer *renderer = nullptr;
	ApplicationCore::Error error = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void **>(&renderer));
	assert(error == ApplicationCore::Error::SUCCESS);

	renderer->renderRect(tone, ::globalBox(*this));
}

/* ToggleButton */

ToggleButton::ToggleButton(const BoxF &box, const Icon &icon)
	: StandardButton(icon), is_toggled_([](){ return false; })
{
	setBox(box);
}

ToggleButton::ToggleButton(const Icon &icon)
	: ToggleButton(BoxF {}, icon)
{ }

void ToggleButton::connectIsToggled(std::function<bool ()> callback)
{
	is_toggled_ = callback;
}

void ToggleButton::render()
{
	static constexpr auto TOGGLED_TONE = IRenderer::Color { .r = 0, .g = 0, .b = 255, .a = 50 };

	if(is_toggled_())
	{
		IRenderer *renderer = nullptr;
		ApplicationCore::Error error = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void **>(&renderer));
		assert(error == ApplicationCore::Error::SUCCESS);

		renderer->renderRect(TOGGLED_TONE, ::globalBox(*this));
	}

	StandardButton::render();
}

/* ASwitcher */

AButton::ID ASwitcher::addToggleButton(const BoxF &box, const Icon &icon)
{
	auto button = std::make_unique<ToggleButton>(box, icon);
	const auto button_id = button->id();

	auto on_press = [this, button_id]() -> void
	{
		toggled_button_ = button_id;
		on_switch_(button_id);
	};
	button->connectOnPress(on_press);

	auto is_toggled = [this, button_id]() -> bool
	{
		return button_id == toggled_button_;
	};
	button->connectIsToggled(is_toggled);

	addChild(std::move(button));
	return button_id;
}

std::optional<AButton::ID> ASwitcher::toggledButton() const
{
	return toggled_button_;
}

void ASwitcher::setToggledButton(std::optional<ID> button)
{
	assert(!button.has_value() || findChild(*button) != nullptr);

	toggled_button_ = button;
}

void ASwitcher::connectOnSwitch(std::function<void (ID)> callback)
{
	on_switch_.subscribe(callback);
}

void ASwitcher::render()
{
	renderChildren();
}

bool ASwitcher::processEvent(const IInputPump::Event &event)
{
	return processEventChildren(event);
}

/* HorizontalSwitcher */

HorizontalSwitcher::HorizontalSwitcher(const BoxF &top_left_button_box)
	: button_size_(top_left_button_box.size())
{
	setBox(BoxF { top_left_button_box.topLeft(), top_left_button_box.bottomLeft() });
}

AButton::ID HorizontalSwitcher::addButton(const Icon &icon)
{
	const auto button_box = BoxF(box().size().x(), 0, box().size().x() + button_size_.x(), box().size().y());

	auto new_box = box();
	new_box.setRight(box().right() + button_size_.x());
	setBox(std::move(new_box));

	return addToggleButton(button_box, icon);
}

/* VerticalSwitcher */

VerticalSwitcher::VerticalSwitcher(const BoxF &top_left_button_box)
	: button_size_(top_left_button_box.size())
{
	setBox(BoxF { top_left_button_box.topLeft(), top_left_button_box.topRight() });
}

AButton::ID VerticalSwitcher::addButton(const Icon &icon)
{
	const auto button_box = BoxF(0, box().size().y(), box().size().x(), box().size().y() + button_size_.y());

	auto new_box = box();
	new_box.setBottom(box().bottom() + button_size_.y());
	setBox(std::move(new_box));

	return addToggleButton(button_box, icon);
}

/* TexturedButton */

TexturedButton::TexturedButton(const BoxF &box, const Icons &icons)
	: icons_(icons)
{
	setBox(box);
}

TexturedButton::TexturedButton(const Icons& icons)
	: TexturedButton(BoxF {}, icons)
{ }

void TexturedButton::render()
{
	IRenderer*             renderer = nullptr;
	ApplicationCore::Error error =
		ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
	assert(error == ApplicationCore::Error::SUCCESS);

	switch (state())
	{
		case State::NORMAL:
			icons_.normal.render(::globalBox(*this));
			break;
		case State::HOVERED:
			icons_.hovered.render(::globalBox(*this));
			break;
		case State::PRESSED:
			icons_.pressed.render(::globalBox(*this));
			break;

		default:
			assert(0 && "Unreachable");
	}

	renderChildren();
}

/* StatusBar */

StatusBar::StatusBar()
	: BlankWindow(BoxF(0.0F, 1030.0F, 1920.0F, 1080.0F))
{ }

void StatusBar::print(IStatusBar::Status status, const Caption &caption)
{
	status_ = status;
	caption_ = caption;
}

void StatusBar::clear()
{
	caption_ = Caption::empty();
}

void StatusBar::render()
{
	const auto theme_info = IRenderer::Color { .r = 0, .g = 255, .b = 0, .a = 50 };
	const auto theme_warning = IRenderer::Color { .r = 255, .g = 255, .b = 0, .a = 50 };
	const auto theme_error = IRenderer::Color { .r = 255, .g = 0, .b = 0, .a = 50 };

	IStatusBar *status_bar = nullptr;
	auto error = ApplicationCore::instance().queryInterface(IID_STATUS_BAR, reinterpret_cast<void **>(&status_bar));
	assert(error == ApplicationCore::Error::SUCCESS);

	switch(status_)
	{
		case IStatusBar::Status::INFO:
			setBackground(theme_info);
			break;
		case IStatusBar::Status::WARNING:
			setBackground(theme_warning);
			break;
		case IStatusBar::Status::ERROR:
			setBackground(theme_error);
			break;

		default:
			assert(0 && "Unreachable");
	}

	BlankWindow::render();
	caption_.render(::globalBox(*this));
}

