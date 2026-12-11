#include "UIFW.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Common/IPalette.hpp"
#include "kabuto/JSON/export/IJSON.hpp"
#include "StatusBar/IStatusBar.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/TObject.hpp"
#include "Utils/Vec2F.hpp"

#include <algorithm>
#include <cassert>
#include <memory>
#include <string>
#include <variant>

/* Config */

namespace
{

constexpr auto CONFIG_FILENAME = "./MartAlx::UIFW.json";

const struct Config
{
	IRenderer::FontID font;
	Vec2F close_button_size = { 20.0F, 20.0F };
	float window_title_height = 30.0F;

	Config()
	{
		/* reading params from json */

		std::string font_filename = "/usr/share/fonts/TTF/JetBrainsMonoNerdFont-Medium.ttf";

		Kabuto::IJSON *json = nullptr;
		auto error = ApplicationCore::instance().queryInterface(Kabuto::IID_JSON, reinterpret_cast<void **>(&json));

		if(error == ApplicationCore::Error::SUCCESS)
		{
			auto parsed = json->parse(CONFIG_FILENAME);
			if(parsed.has_value())
			{
				/* font */

				auto parsed_font = parsed->get<Kabuto::IJSON::TypeValue::STRING>("font");
				if(parsed_font.has_value())
				{
					font_filename = parsed_font->getValue();
				}
				else
				{
					ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "font isn't speceified, using default");
				}

				IRenderer *renderer = nullptr;
				error = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void **>(&renderer));
				assert(error == ApplicationCore::Error::SUCCESS);

				auto loaded_font = renderer->loadFont(parsed_font->getValue());
				if(loaded_font.has_value())
				{
					font = *loaded_font;
				}
				else
				{
					ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "font '%s' can't be loaded", parsed_font->getValue().c_str());
				}

				/* close_button_size */

				auto parsed_close_button_size = parsed->get<Kabuto::IJSON::TypeValue::ARRAY>("close_button_size");
				if(parsed_close_button_size.has_value())
				{
					auto array = parsed_close_button_size->getValue();
					if(array.size() == 2)
					{
						auto size_x = array[0]->get<Kabuto::IJSON::TypeValue::FLOAT>();
						auto size_y = array[1]->get<Kabuto::IJSON::TypeValue::FLOAT>();
						if(size_x.has_value() && size_y.has_value())
						{
							close_button_size = Vec2F(size_x->getValue(), size_y->getValue());
						}
						else
						{
							ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "close_button_size: invalid values");
						}
					}
					else
					{
						ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "close_button_size: invalid array size");
					}
				}
				else
				{
					ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "close_button_size isn't speceified, using default");
				}

				/* window_title_height */
				auto parsed_window_title_height = parsed->get<Kabuto::IJSON::TypeValue::FLOAT>("window_title_height");
				if(parsed_window_title_height.has_value())
				{
					window_title_height = parsed_window_title_height->getValue();
				}
				else
				{
					ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "window_title_height isn't speceified, using default");
				}
			}
			else
			{
				ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "There is no `%s` config, using defaults", CONFIG_FILENAME);
			}
		}
		else
		{
			ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "IJSON isn't avaliable, using default params");
		}

		/* configuring */

		IRenderer *renderer = nullptr;
		error = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void **>(&renderer));
		assert(error == ApplicationCore::Error::SUCCESS);

		auto loaded_font = renderer->loadFont(font_filename);
		if(loaded_font.has_value())
		{
			font = *loaded_font;
		}
		else
		{
			ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "no one font is loaded!");
		}
	}
} CONFIG;

};

// ISSUE: renderText returns textureID that can be rendered
// using renderTexture
// So, SDL renders text first to texture.
// We can blend text with other textures,
// we can keep it.

using namespace MartAlx::UIFW;

// ISSUE: mapLocalToGlobal etc move to protected,
// add func below to box class
static BoxF globalBox(const TWidget& object)
{
    return BoxF{object.mapLocalToGlobal(Vec2F{}), object.mapLocalToGlobal(object.box().size())};
}

/* Icon */

Icon::Icon(IRenderer::TextureID texture) : texture_(texture)
{
}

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

/* Text */

Text::Text(const std::string& str /* = "" */, const IRenderer::Color& color /* = IRenderer::Color::BLACK*/)
{
    font_  = CONFIG.font;
    str_   = str;
    color_ = color;
}

Text::Text() : Text("")
{
}

Text Text::empty()
{
    return Text("");
}

void Text::setStr(const std::string& str)
{
    str_ = str;
}

void Text::clear()
{
    str_.clear();
}

void Text::render(const BoxF& box) const
{
    //const auto font_size_pt = static_cast<int>(0.90F * std::min(1.7F * box.size().x() / str_.length(), box.size().y()));

    const auto font_size_pt = static_cast<int>(0.8F*box.size().y());

    IRenderer* renderer = nullptr;
    auto       error    = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
    assert(error == ApplicationCore::Error::SUCCESS);

    renderer->renderText(color_, box, str_, IRenderer::TextFormat{ .font = font_, .font_size = font_size_pt, .h_align=IRenderer::TextHAlign::CENTER, .w_align=IRenderer::TextWAlign::CENTER });
}

/* BlankWindow */

BlankWindow::BlankWindow(const BoxF& box, const IRenderer::Color& background /* = IRenderer::Color::LIGHT_GRAY */) :
    background_(background)
{
    setBox(box);
}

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

/* FramedWindow */

FramedWindow::FramedWindow(const BoxF& box, const IRenderer::Color& background /* = IRenderer::Color::LIGHT_GRAY */) :
    BlankWindow(box, background)
{
}

void FramedWindow::render()
{
    BlankWindow::render();

    IRenderer* renderer = nullptr;
    auto       error    = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
    assert(error == ApplicationCore::Error::SUCCESS);

    renderer->renderRectLines(IRenderer::Color::DARK_GRAY, ::globalBox(*this));
}

/* TextWindow */

TextWindow::TextWindow(const BoxF& box, const IRenderer::Color& color /* = IRenderer::Color::TRANSPARENT) */) :
    BlankWindow(box, color)
{
}

void TextWindow::setText(const Text& text)
{
    text_ = text;
}

void TextWindow::clear()
{
    text_.clear();
}

void TextWindow::render()
{
    BlankWindow::render();
    text_.render(::globalBox(*this));
}

/* DraggableWindow */

DraggableWindow::DraggableWindow(const BoxF& box, const IRenderer::Color& background/* = IRenderer::Color::LIGHT_GRAY */)
	: AButton(box)
{
	auto window = std::make_unique<FramedWindow>(box, background);
	window_id_ = window->id();

	addChild(std::move(window));
}

void DraggableWindow::setBackground(const IRenderer::Color &background) const
{
	auto *found = static_cast<FramedWindow *>(ApplicationCore::instance().findObject(window_id_));
	assert(found);

	found->setBackground(background);
}

void DraggableWindow::render()
{
	renderChildren();
}

/* StandardWindow */

void StandardWindow::close() const
{
    at_closing_();
    ApplicationCore::instance().removeObject(this->id());
}

StandardWindow::StandardWindow(const BoxF& box, const std::string& caption /* = "" */, const IRenderer::Color& background /* = IRenderer::Color::LIGHT_GRAY */) :
    FramedWindow(box, background)
{
    /* window title */
	// TODO: json color
    auto header = std::make_unique<DraggableWindow>(BoxF(0.0F, 0.0F, box.size().x(), CONFIG.window_title_height), IRenderer::Color::GRAY);

    auto title = std::make_unique<TextWindow>(BoxF(0.0F, 0.0F, box.size().x() - CONFIG.close_button_size.x(), 0.5F*CONFIG.window_title_height));
    title->setText(Text(caption));
    header->addChild(std::move(title));

    auto close_button = std::make_unique<StandardButton>(BoxF(box.size().x() - CONFIG.close_button_size.x(), 0.0F, box.size().x(), CONFIG.close_button_size.y()), Icon("./images/close.png"));
    close_button->connectOnPress([this]() { close(); });
    header->addChild(std::move(close_button));

    const auto on_drag = [this](const Vec2F &dpos) -> void
    {
	    ApplicationCore::log(ApplicationCore::LogLevel::OK, "dpos = {%g, %g}", dpos.x(), dpos.y());
	    auto new_box = this->box();
	    new_box.setCenter(new_box.center() + dpos);
	    this->setBox(new_box);
    };
    header->connectOnDrag(on_drag);

    addChild(std::move(header));
}

bool StandardWindow::processEvent(const IInputPump::Event& event)
{
    if (processEventChildren(event))
    {
        return true;
    }

    if (!std::holds_alternative<IInputPump::EventKeyboard>(event))
    {
        return false;
    }

    const auto& event_keyboard = std::get<IInputPump::EventKeyboard>(event);

    if (event_keyboard.type() == IInputPump::EventKeyboard::Type::KEY_DOWN &&
        event_keyboard.key() == IInputPump::EventKeyboard::Key::ESC)
    {
        close();
        return true;
    }

    return false;
}

void StandardWindow::connectAtClosing(std::function<void()> callback)
{
    at_closing_.subscribe(callback);
}

/* ColorPreviewWindow */

ColorPreviewWindow::ColorPreviewWindow(const BoxF& box) : FramedWindow(box)
{
}

void ColorPreviewWindow::render()
{
    // ISSUE: non constant render
    Common::IPalette* palette = nullptr;
    auto      error   = ApplicationCore::instance().queryInterface(Common::IID_PALETTE, reinterpret_cast<void**>(&palette));
    assert(error == ApplicationCore::Error::SUCCESS);

    setBackground(palette->color());
    FramedWindow::render();
}

/* StatusBar */

StatusBar::StatusBar() : FramedWindow(BoxF(0.0F, 1030.0F, 1920.0F, 1080.0F))
{
}

void StatusBar::print(IStatusBar::Status status, const Text& caption)
{
    status_  = status;
    caption_ = caption;
}

void StatusBar::clear()
{
    caption_ = Text::empty();
}

void StatusBar::render()
{
    const auto theme_info    = IRenderer::Color{.r = 0, .g = 255, .b = 0, .a = 50};
    const auto theme_warning = IRenderer::Color{.r = 255, .g = 255, .b = 0, .a = 50};
    const auto theme_error   = IRenderer::Color{.r = 255, .g = 0, .b = 0, .a = 50};

    IStatusBar* status_bar = nullptr;
    auto error = ApplicationCore::instance().queryInterface(IID_STATUS_BAR, reinterpret_cast<void**>(&status_bar));
    assert(error == ApplicationCore::Error::SUCCESS);

    switch (status_)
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

    FramedWindow::render();
    caption_.render(::globalBox(*this));
}

/* AButton */

AButton::AButton(const BoxF& box)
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

    const auto& event_mouse = std::get<IInputPump::EventMouse>(event);

    /* NOTE: Cursor hitting is not important in DRAGGING */
    if(state_ == State::DRAGGING)
    {
	    ApplicationCore::log(ApplicationCore::LogLevel::OK, "DRAGGING");
	    switch(event_mouse.type())
	    {
		    case IInputPump::EventMouse::Type::LEFT_BUTTON_RELEASING:
			    break;

		    case IInputPump::EventMouse::Type::MOTION:
			    on_drag_(event_mouse.cursorPos() - old_cursor_pos_);
			    old_cursor_pos_ = event_mouse.cursorPos();
			    [[fallthrough]];
		    default:
			    return true;
	    }
    }

    if (BoxF(Vec2F(0, 0), box().size()).contains(mapGlobalToLocal(event_mouse.cursorPos())))
    {
	ApplicationCore::log(ApplicationCore::LogLevel::OK, "button processEvent: contains");
        switch (event_mouse.type())
        {
            case IInputPump::EventMouse::Type::LEFT_BUTTON_PRESSING:
                switch (state_)
                {
                    case State::NORMAL:
                    case State::HOVERED:
                        state_ = State::PRESSED;
			old_cursor_pos_ = event_mouse.cursorPos();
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
		    case State::DRAGGING:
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
			ApplicationCore::log(ApplicationCore::LogLevel::OK, "PRESSED->DRAGGING");
			state_ = State::DRAGGING;
			break;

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

void AButton::connectOnHover(std::function<void()> callback)
{
    on_hover_.subscribe(callback);
}

void AButton::connectOnDrag(std::function<void (const Vec2F &)> callback)
{
	on_drag_.subscribe(callback);
}

/* TexturedButton */

TexturedButton::TexturedButton(const BoxF& box, const Icons& icons) : icons_(icons)
{
    setBox(box);
}

TexturedButton::TexturedButton(const Icons& icons) : TexturedButton(BoxF{}, icons)
{
}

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

/* StandardButton */

StandardButton::StandardButton(const BoxF& box, const Icon& icon) : AButton(box), icon_(icon)
{ }

StandardButton::StandardButton(const Icon& icon) : StandardButton(BoxF{}, icon)
{
}

void StandardButton::render()
{
    static constexpr auto NORMAL_TONE  = IRenderer::Color::TRANSPARENT;
    static constexpr auto HOVERED_TONE = IRenderer::Color{.r = 255, .g = 255, .b = 0, .a = 100};
    static constexpr auto PRESSED_TONE = IRenderer::Color{.r = 255, .g = 0, .b = 0, .a = 100};

    IRenderer::Color tone;
    switch (state())
    {
        case State::NORMAL:
            tone = NORMAL_TONE;
            break;
	case State::DRAGGING:
        case State::HOVERED:
            tone = HOVERED_TONE;
            break;
        case State::PRESSED:
            tone = PRESSED_TONE;
            break;

        default:
            assert(0 && "Unreachable");
    }

    icon_.render(::globalBox(*this));

    IRenderer*             renderer = nullptr;
    ApplicationCore::Error error =
        ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
    assert(error == ApplicationCore::Error::SUCCESS);

    renderer->renderRect(tone, ::globalBox(*this));
    renderer->renderRectLines(IRenderer::Color::DARK_GRAY, ::globalBox(*this));

    renderChildren();
}

/* ToggleButton */

ToggleButton::ToggleButton(const BoxF& box, const Icon& icon) :
    StandardButton(icon), is_toggled_([]() { return false; })
{
    setBox(box);
}

ToggleButton::ToggleButton(const Icon& icon) : ToggleButton(BoxF{}, icon)
{
}

void ToggleButton::connectIsToggled(std::function<bool()> callback)
{
    is_toggled_ = callback;
}

void ToggleButton::render()
{
    static constexpr auto TOGGLED_TONE = IRenderer::Color{.r = 0, .g = 0, .b = 255, .a = 50};

    if (is_toggled_())
    {
        IRenderer*             renderer = nullptr;
        ApplicationCore::Error error =
            ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
        assert(error == ApplicationCore::Error::SUCCESS);

        renderer->renderRect(TOGGLED_TONE, ::globalBox(*this));
    }

    StandardButton::render();
}

/* MoveableButton */

MoveableButton::MoveableButton(const BoxF& box, const Icon& icon) : StandardButton(box, icon)
{
}

void MoveableButton::move(const Vec2F& center)
{
    // ISSUE: non constant BoxF
    auto new_box = box();
    new_box.setCenter(center);
    setBox(new_box);
}

/* ASwitcher */

AButton::ID ASwitcher::addToggleButton(const BoxF& box, const Icon& icon)
{
    auto       button    = std::make_unique<ToggleButton>(box, icon);
    const auto button_id = button->id();

    const auto on_press = [this, button_id]() -> void
    {
        toggled_button_ = button_id;
        on_switch_(button_id);
    };
    button->connectOnPress(on_press);

    const auto on_hover = [this, button_id]() -> void { on_hover_(button_id); };
    button->connectOnHover(on_hover);

    auto is_toggled = [this, button_id]() -> bool { return button_id == toggled_button_; };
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

void ASwitcher::connectOnSwitch(std::function<void(ID)> callback)
{
    on_switch_.subscribe(callback);
}

void ASwitcher::connectOnHover(std::function<void(ID)> callback)
{
    on_hover_.subscribe(callback);
}

void ASwitcher::render()
{
    renderChildren();
}

bool ASwitcher::processEvent(const IInputPump::Event& event)
{
    return processEventChildren(event);
}

/* HorizontalSwitcher */

HorizontalSwitcher::HorizontalSwitcher(const BoxF& top_left_button_box) : button_size_(top_left_button_box.size())
{
    setBox(BoxF{top_left_button_box.topLeft(), top_left_button_box.bottomLeft()});
}

AButton::ID HorizontalSwitcher::addButton(const Icon& icon)
{
    const auto button_box = BoxF(box().size().x(), 0, box().size().x() + button_size_.x(), box().size().y());

    auto new_box = box();
    new_box.setRight(box().right() + button_size_.x());
    setBox(std::move(new_box));

    return addToggleButton(button_box, icon);
}

/* VerticalSwitcher */

VerticalSwitcher::VerticalSwitcher(const BoxF& top_left_button_box) : button_size_(top_left_button_box.size())
{
    setBox(BoxF{top_left_button_box.topLeft(), top_left_button_box.topRight()});
}

AButton::ID VerticalSwitcher::addButton(const Icon& icon)
{
    const auto button_box = BoxF(0, box().size().y(), box().size().x(), box().size().y() + button_size_.y());

    auto new_box = box();
    new_box.setBottom(box().bottom() + button_size_.y());
    setBox(std::move(new_box));

    return addToggleButton(button_box, icon);
}

/* Slider */

Slider::Slider(const Vec2F& left_top, float value /* = 0.0F */) :
    FramedWindow(BoxF(left_top, left_top + WIDGET_SIZE)), value_(value)
{
    const auto button_pos_x     = WIDGET_SIZE.x() / 2;
    const auto min_button_pos_y = SLIDER_BUTTON_SIZE.y() / 2;
    const auto max_button_pos_y = WIDGET_SIZE.y() - min_button_pos_y;

    auto slider_button = std::make_unique<MoveableButton>(BoxF(Vec2F(50.0F, 10.0F)), Icon("./images/blue.png"));
    slider_button_id_  = slider_button->id();
    slider_button->move(Vec2F(button_pos_x, min_button_pos_y + (1.0F - value) * (max_button_pos_y - min_button_pos_y)));

    const auto on_drag = [this, button_pos_x, min_button_pos_y, max_button_pos_y](const Vec2F& dpos) -> void
    {
        //const auto cursor_local_y = mapGlobalToLocal(cursor).y();

        auto* slider_button = static_cast<MoveableButton*>(ApplicationCore::instance().findObject(slider_button_id_));
        assert(slider_button);

	auto new_button_pos_y = slider_button->box().center().y() + dpos.y();

        if (new_button_pos_y < min_button_pos_y)
        {
	    new_button_pos_y = min_button_pos_y;
            value_ = 1.0F;
        }
        else if (new_button_pos_y > max_button_pos_y)
        {
	    new_button_pos_y = max_button_pos_y;
            value_ = 0.0F;
        }
        else
        {
            value_ = (max_button_pos_y - new_button_pos_y) / (max_button_pos_y - min_button_pos_y);
        }

        slider_button->move(Vec2F(button_pos_x, new_button_pos_y));

        on_tuning_(value_);
    };
    slider_button->connectOnDrag(on_drag);

    addChild(std::move(slider_button));
}

void Slider::connectOnTuning(std::function<void(float)> callback)
{
    on_tuning_.subscribe(callback);
}

void Slider::setValue(float value)
{
    if (!(0.0F <= value && value <= 1.0F))
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "Attempt to setValue(wrong_value), wrong_value = %g",
                             value);
        return;
    }

    value_ = value;

    const auto button_pos_x     = WIDGET_SIZE.x() / 2;
    const auto min_button_pos_y = SLIDER_BUTTON_SIZE.y() / 2;
    const auto max_button_pos_y = WIDGET_SIZE.y() - min_button_pos_y;

    const auto new_button_pos_y = min_button_pos_y + (1 - value) * (max_button_pos_y - min_button_pos_y);

    auto* slider_button = static_cast<MoveableButton*>(ApplicationCore::instance().findObject(slider_button_id_));
    assert(slider_button);
    slider_button->move(Vec2F(button_pos_x, new_button_pos_y));
}

float Slider::value() const
{
    return value_;
}

/* CaptionedSlider */

CaptionedSlider::CaptionedSlider(std::function<CaptionCallback> get_caption, const Vec2F& left_top,
                                 float value /* = 0.0F */) : Slider(left_top, value), get_caption_(get_caption)
{
    auto text_window = std::make_unique<TextWindow>(BoxF(Vec2F(0, WIDGET_SIZE.y()),
                                                         Vec2F(CAPTION_SIZE.x(), WIDGET_SIZE.y() + CAPTION_SIZE.y())));
    text_window_id_  = text_window->id();

    addChild(std::move(text_window));
}

void CaptionedSlider::render()
{
    auto* text_window = static_cast<TextWindow*>(ApplicationCore::instance().findObject(text_window_id_));
    assert(text_window);

    text_window->setText(get_caption_());
    Slider::render();
}
