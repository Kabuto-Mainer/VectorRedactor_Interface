#include "Palette.hpp"
#include "Core/ApplicationCore.hpp"
#include "IPalette.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "UIFW/UIFW.hpp"
#include "Interfaces/Package.hpp"
#include <cassert>
#include <memory>

using namespace MartAlx;

/* initPackage */

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
	auto error = ApplicationCore::instance().registerInterface(IID_PALETTE, reinterpret_cast<void *>(&Palette::instance()));
	if(error != ApplicationCore::Error::SUCCESS)
	{
		ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to register Palette: %s", ApplicationCore::strError(error));
		return false;
	}

	return true;
}

/* Palette */

Palette::Palette()
{
	IDesktop *desktop = nullptr;
	auto error = ApplicationCore::instance().queryInterface(IID_DESKTOP, reinterpret_cast<void **>(&desktop));
	assert(error == ApplicationCore::Error::SUCCESS);

	desktop->add(std::make_unique<Node>());
}

Palette &Palette::instance()
{
	static Palette instance;
	return instance;
}

IRenderer::Color Palette::color() const
{
	return color_;
}

void Palette::setColor(const IRenderer::Color &color)
{
	color_ = color;
}

/* Palette::Node */

void Palette::Node::presetColorButtonAction(const IRenderer::Color &preset_color)
{
	IPalette *palette = nullptr;
	auto error = ApplicationCore::instance().queryInterface(IID_PALETTE, reinterpret_cast<void **>(&palette));
	assert(error == ApplicationCore::Error::SUCCESS);

	palette->setColor(preset_color);
	ApplicationCore::log(ApplicationCore::LogLevel::OK, "Choosed color={.r=%d, .g=%d, .b=%d, .a=%d}", preset_color.r, preset_color.g, preset_color.b, preset_color.a);
}

void Palette::Node::customColorButtonAction()
{
	const auto set_color = [](const IRenderer::Color &new_color) -> void
	{
		IPalette *palette = nullptr;
		auto error = ApplicationCore::instance().queryInterface(IID_PALETTE, reinterpret_cast<void **>(&palette));
		assert(error == ApplicationCore::Error::SUCCESS);

		palette->setColor(new_color);
	};
	const auto get_color = []() -> IRenderer::Color
	{
		IPalette *palette = nullptr;
		auto error = ApplicationCore::instance().queryInterface(IID_PALETTE, reinterpret_cast<void **>(&palette));
		assert(error == ApplicationCore::Error::SUCCESS);

		return palette->color();
	};

	auto window = std::make_unique<UIFW::CloseableWindow>(BoxF(300.0F, 300.0F, 700.0F, 700.0F));

	const auto current_color = get_color();

	auto red_slider = std::make_unique<UIFW::Slider>(Vec2F(0.0F, 0.0F), current_color.r / 255.0F);
	auto green_slider = std::make_unique<UIFW::Slider>(Vec2F(50.0F, 0.0F), current_color.g / 255.0F);
	auto blue_slider = std::make_unique<UIFW::Slider>(Vec2F(100.0F, 0.0F), current_color.b / 255.0F);
	auto alpha_slider = std::make_unique<UIFW::Slider>(Vec2F(150.0F, 0.0F), current_color.a / 255.0F);

	red_slider->connectOnTuning([set_color, get_color](float value)
			{ auto color = get_color(); color.r = 255*value; set_color(color); });

	green_slider->connectOnTuning([set_color, get_color](float value)
			{ auto color = get_color(); color.g = 255*value; set_color(color); });

	blue_slider->connectOnTuning([set_color, get_color](float value)
			{ auto color = get_color(); color.b = 255*value; set_color(color); });

	alpha_slider->connectOnTuning([set_color, get_color](float value)
			{ auto color = get_color(); color.a = 255*value; set_color(color); });

	const auto caption_size = Vec2F(red_slider->box().size().x(), 5.0F);

	auto red_caption = std::make_unique<UIFW::TextWindow>(BoxF(red_slider->box().bottomLeft(), red_slider->box().bottomLeft() + caption_size));
	auto green_caption = std::make_unique<UIFW::TextWindow>(BoxF(green_slider->box().bottomLeft(), green_slider->box().bottomLeft() + caption_size));
	auto blue_caption = std::make_unique<UIFW::TextWindow>(BoxF(blue_slider->box().bottomLeft(), blue_slider->box().bottomLeft() + caption_size));
	auto alpha_caption = std::make_unique<UIFW::TextWindow>(BoxF(alpha_slider->box().bottomLeft(), alpha_slider->box().bottomLeft() + caption_size));

	window->addChild(std::move(red_slider));
	window->addChild(std::move(green_slider));
	window->addChild(std::move(blue_slider));
	window->addChild(std::move(alpha_slider));
	ApplicationCore::instance().pushModal(std::move(window));
}

Palette::Node::Node()
	: UIFW::FramedWindow(BoxF(Vec2F(1870, 0), Vec2F(1920, 50)), IRenderer::Color::LIGHT_GRAY) // 50x50
{
	auto switcher = std::make_unique<UIFW::VerticalSwitcher>(BoxF(box().size()));

	/* Standard colors pool */

	const auto on_preset_color = [](ID switched_id, ID button_id, const IRenderer::Color &preset_color) -> void
	{
		if(switched_id != button_id)
		{
			return;
		}

		presetColorButtonAction(preset_color);
	};

	auto button_id = switcher->addButton(UIFW::Icon("./images/red.png"));
	switcher->connectOnSwitch([on_preset_color, button_id](ID switched_id)
			{ on_preset_color(switched_id, button_id, IRenderer::Color::RED); });

	button_id = switcher->addButton(UIFW::Icon("./images/green.png"));
	switcher->connectOnSwitch([on_preset_color, button_id](ID switched_id)
			{ on_preset_color(switched_id, button_id, IRenderer::Color::GREEN); });

	button_id = switcher->addButton(UIFW::Icon("./images/blue.png"));
	switcher->connectOnSwitch([on_preset_color, button_id](ID switched_id)
			{ on_preset_color(switched_id, button_id, IRenderer::Color::BLUE); });

	button_id = switcher->addButton(UIFW::Icon("./images/yellow.png"));
	switcher->connectOnSwitch([on_preset_color, button_id](ID switched_id)
			{ on_preset_color(switched_id, button_id, IRenderer::Color::YELLOW); });

	button_id = switcher->addButton(UIFW::Icon("./images/black.png"));
	switcher->connectOnSwitch([on_preset_color, button_id](ID switched_id)
			{ on_preset_color(switched_id, button_id, IRenderer::Color::BLACK); });

	/* Custom color choosing */

	button_id = switcher->addButton(UIFW::Icon("./images/palette.png"));
	const auto on_custom_color = [button_id](ID switched_id) -> void
	{
		if(switched_id != button_id)
		{
			return;
		}

		customColorButtonAction();
	};
	switcher->connectOnSwitch(on_custom_color);

	auto new_box = box();
	new_box.setBottom(box().top() + switcher->box().bottom() + 10.0F);
	setBox(std::move(new_box));

	addChild(std::move(switcher));
}

