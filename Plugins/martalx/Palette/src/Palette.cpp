#include "Palette.hpp"
#include "Core/ApplicationCore.hpp"
#include "IPalette.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "UIFW/UIFW.hpp"
#include "Interfaces/Package.hpp"
#include <cassert>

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

Palette::Node::Node()
	: UIFW::BlankWindow(BoxF(Vec2F(1870, 0), Vec2F(1920, 50)), IRenderer::Color::GRAY) // 50x50
{
	auto switcher = std::make_unique<UIFW::VerticalSwitcher>(BoxF(box().size()));
	const auto red_button = switcher->addButton(UIFW::Icon("./images/red.png"));
	const auto green_button = switcher->addButton(UIFW::Icon("./images/green.png"));
	const auto blue_button = switcher->addButton(UIFW::Icon("./images/blue.png"));
	const auto yellow_button = switcher->addButton(UIFW::Icon("./images/yellow.png"));
	const auto black_button = switcher->addButton(UIFW::Icon("./images/black.png"));

	switcher->setToggledButton(red_button);

	const auto on_switch = [=](ID switched_button) -> void
	{
		IRenderer::Color color;

		if(switched_button == red_button)
		{
			color = IRenderer::Color::RED;
		}
		else if(switched_button == green_button)
		{
			color = IRenderer::Color::GREEN;
		}
		else if(switched_button == blue_button)
		{
			color = IRenderer::Color::BLUE;
		}
		else if(switched_button == yellow_button)
		{
			color = IRenderer::Color::YELLOW;
		}
		else if(switched_button == black_button)
		{
			color = IRenderer::Color::BLACK;
		}
		else
		{
			assert(0 && "Unreachable");
		}

		IPalette *palette = nullptr;
		auto error = ApplicationCore::instance().queryInterface(IID_PALETTE, reinterpret_cast<void **>(&palette));
		assert(error == ApplicationCore::Error::SUCCESS);

		palette->setColor(color);
		ApplicationCore::log(ApplicationCore::LogLevel::OK, "Choosed color={.r=%d, .g=%d, .b=%d, .a=%d}", color.r, color.g, color.b, color.a);
	};
	switcher->connectOnSwitch(on_switch);

	auto new_box = box();
	new_box.setBottom(box().top() + switcher->box().bottom() + 10.0F);
	setBox(std::move(new_box));

	addChild(std::move(switcher));
}

