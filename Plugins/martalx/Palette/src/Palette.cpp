#include "Palette.hpp"

#include "Core/ApplicationCore.hpp"
#include "Common/IPalette.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/Package.hpp"
#include "UIFW/UIFW.hpp"
#include "Utils/BoxF.hpp"
#include "kabuto/JSON/export/IJSON.hpp"

#include <cassert>
#include <cstdint>
#include <memory>

using namespace MartAlx;

/* initPackage */

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    auto error =
        ApplicationCore::instance().registerInterface(Common::IID_PALETTE, reinterpret_cast<void*>(&Palette::instance()));
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to register Palette: %s",
                             ApplicationCore::strError(error));
        return false;
    }

    return true;
}

namespace
{

constexpr auto CONFIG_FILENAME = "./MartAlx::Palette.json";

// FIXME: remove copypaste, refactor magic numbers

static const struct Config
{
	public:
		const Vec2F custom_color_popup_size = Vec2F(350.0F, 500.0F);
		Vec2F color_selection_button_size = Vec2F(50.0F, 50.0F);
		Vec2F palette_placement = Vec2F(1870.0F, 0.0F);
		Vec2F custom_color_popup_placement = Vec2F(700.0F, 300.0F);

	public:
		Config()
		{
			/* reading params from json */

			Kabuto::IJSON *json = nullptr;
			auto error = ApplicationCore::instance().queryInterface(Kabuto::IID_JSON, reinterpret_cast<void **>(&json));

			if(error == ApplicationCore::Error::SUCCESS)
			{
				auto parsed = json->parse(CONFIG_FILENAME);
				if(parsed.has_value())
				{
					/* color_selection_button_size */

					auto parsed_color_selection_button_size =
						parsed->get<Kabuto::IJSON::TypeValue::ARRAY>("color_selection_button_size");
					if(parsed_color_selection_button_size.has_value())
					{
						auto array = parsed_color_selection_button_size->getValue();
						if(array.size() == 2)
						{
							auto lt_x = array[0]->get<Kabuto::IJSON::TypeValue::FLOAT>();
							auto lt_y = array[1]->get<Kabuto::IJSON::TypeValue::FLOAT>();
							if(lt_x && lt_y)
							{
								color_selection_button_size = Vec2F(lt_x->getValue(), lt_y->getValue());
							}
							else
							{
								ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "color_selection_button_size: invalid values");
							}
						}
						else
						{
							ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "color_selection_button_size: invalid array size");
						}
					}

					/* palette_placement */

					auto parsed_palette_placement = parsed->get<Kabuto::IJSON::TypeValue::ARRAY>("palette_placement");
					if(parsed_palette_placement.has_value())
					{
						auto array = parsed_palette_placement->getValue();
						if(array.size() == 2)
						{
							auto lt_x = array[0]->get<Kabuto::IJSON::TypeValue::FLOAT>();
							auto lt_y = array[1]->get<Kabuto::IJSON::TypeValue::FLOAT>();
							if(lt_x && lt_y)
							{
								palette_placement = Vec2F(lt_x->getValue(), lt_y->getValue());
							}
							else
							{
								ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "palette_placement: invalid values");
							}
						}
						else
						{
							ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "palette_placement: invalid array size");
						}
					}
					else
					{
						ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "palette_placement isn't speceified, using default");
					}

					/* custom_color_popup_placement */

					auto parsed_custom_color_popup_placement = parsed->get<Kabuto::IJSON::TypeValue::ARRAY>("custom_color_popup_placement");
					if(parsed_custom_color_popup_placement.has_value())
					{
						auto array = parsed_custom_color_popup_placement->getValue();
						if(array.size() == 2)
						{
							auto lt_x = array[0]->get<Kabuto::IJSON::TypeValue::FLOAT>();
							auto lt_y = array[1]->get<Kabuto::IJSON::TypeValue::FLOAT>();
							if(lt_x && lt_y)
							{
								custom_color_popup_placement = Vec2F(lt_x->getValue(), lt_y->getValue());
							}
							else
							{
								ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "custom_color_popup_placement: invalid values");
							}
						}
						else
						{
							ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "custom_color_popup_placement: invalid array size");
						}
					}
					else
					{
						ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "custom_color_popup_placement isn't speceified, using default");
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
		}
} CONFIG;

};

/* Palette */

Palette::Palette()
{
    IDesktop* desktop = nullptr;
    auto      error   = ApplicationCore::instance().queryInterface(IID_DESKTOP, reinterpret_cast<void**>(&desktop));
    assert(error == ApplicationCore::Error::SUCCESS);

    desktop->add(std::make_unique<Node>());
}

Palette& Palette::instance()
{
    static Palette instance;
    return instance;
}

IRenderer::Color Palette::color() const
{
    return color_;
}

void Palette::setColor(const IRenderer::Color& color)
{
    color_ = color;
}

/* Palette::Node */

void Palette::Node::presetColorButtonAction(const IRenderer::Color& preset_color)
{
    IPalette* palette = nullptr;
    auto      error   = ApplicationCore::instance().queryInterface(Common::IID_PALETTE, reinterpret_cast<void**>(&palette));
    assert(error == ApplicationCore::Error::SUCCESS);

    palette->setColor(preset_color);
    ApplicationCore::log(ApplicationCore::LogLevel::OK, "Choosed color={.r=%d, .g=%d, .b=%d, .a=%d}", preset_color.r,
                         preset_color.g, preset_color.b, preset_color.a);
}

void Palette::Node::customColorButtonAction()
{
    const auto set_color = [](const IRenderer::Color& new_color) -> void
    {
        IPalette* palette = nullptr;
        auto      error   = ApplicationCore::instance().queryInterface(Common::IID_PALETTE, reinterpret_cast<void**>(&palette));
        assert(error == ApplicationCore::Error::SUCCESS);

        palette->setColor(new_color);
    };

    const auto get_color = []() -> IRenderer::Color
    {
        IPalette* palette = nullptr;
        auto      error   = ApplicationCore::instance().queryInterface(Common::IID_PALETTE, reinterpret_cast<void**>(&palette));
        assert(error == ApplicationCore::Error::SUCCESS);

        return palette->color();
    };

    const auto get_color_caption = [](const std::string& name, float color_value) -> UIFW::Text
    { return UIFW::Text(std::format("{} : {}", name, static_cast<uint8_t>(color_value))); };

    auto window        = std::make_unique<UIFW::StandardWindow>(BoxF(CONFIG.custom_color_popup_placement, CONFIG.custom_color_popup_placement + CONFIG.custom_color_popup_size), "Select color");
    auto color_preview = std::make_unique<UIFW::ColorPreviewWindow>(BoxF(75.0F, 300.0F, 275.0F, 400.0F));
    auto color_preview_caption = std::make_unique<UIFW::TextWindow>(BoxF(85.0F, 400.0F, 275.0F, 420.0F));
    color_preview_caption->setText(UIFW::Text("Color preview"));

    const auto current_color = get_color();

    auto red_slider   = std::make_unique<UIFW::CaptionedSlider>([get_color, get_color_caption]()
                                                                { return get_color_caption("r", get_color().r); },
                                                                Vec2F(50.0F, 50.0F), current_color.r / 255.0F);
    auto green_slider = std::make_unique<UIFW::CaptionedSlider>([get_color, get_color_caption]()
                                                                { return get_color_caption("g", get_color().g); },
                                                                Vec2F(110.0F, 50.0F), current_color.g / 255.0F);
    auto blue_slider  = std::make_unique<UIFW::CaptionedSlider>([get_color, get_color_caption]()
                                                                { return get_color_caption("b", get_color().b); },
                                                                Vec2F(170.0F, 50.0F), current_color.b / 255.0F);
    auto alpha_slider = std::make_unique<UIFW::CaptionedSlider>([get_color, get_color_caption]()
                                                                { return get_color_caption("a", get_color().a); },
                                                                Vec2F(230.0F, 50.0F), current_color.a / 255.0F);

    red_slider->connectOnTuning(
        [set_color, get_color](float value)
        {
            auto color = get_color();
            color.r    = 255 * value;
            set_color(color);
        }
    );

    green_slider->connectOnTuning(
        [set_color, get_color](float value)
        {
            auto color = get_color();
            color.g    = 255 * value;
            set_color(color);
        }
    );

    blue_slider->connectOnTuning(
        [set_color, get_color](float value)
        {
            auto color = get_color();
            color.b    = 255 * value;
            set_color(color);
        }
    );

    alpha_slider->connectOnTuning(
        [set_color, get_color](float value)
        {
            auto color = get_color();
            color.a    = 255 * value;
            set_color(color);
        }
    );

    const auto caption_size = Vec2F(red_slider->box().size().x(), 5.0F);

    window->addChild(std::move(color_preview));
    window->addChild(std::move(color_preview_caption));
    window->addChild(std::move(red_slider));
    window->addChild(std::move(green_slider));
    window->addChild(std::move(blue_slider));
    window->addChild(std::move(alpha_slider));
    ApplicationCore::instance().pushModal(std::move(window));
}

Palette::Node::Node() :
    UIFW::FramedWindow(BoxF(CONFIG.palette_placement, CONFIG.palette_placement + CONFIG.color_selection_button_size))
{
    auto switcher = std::make_unique<UIFW::VerticalSwitcher>(BoxF(box().size()));

    /* Standard colors pool */

    const auto on_preset_color = [](ID switched_id, ID button_id, const IRenderer::Color& preset_color) -> void
    {
        if (switched_id != button_id)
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

    button_id                  = switcher->addButton(UIFW::Icon("./images/palette.png"));
    const auto on_custom_color = [button_id](ID switched_id) -> void
    {
        if (switched_id != button_id)
        {
            return;
        }

        customColorButtonAction();
    };
    switcher->connectOnSwitch(on_custom_color);

    auto new_box = box();
    new_box.setBottom(box().top() + switcher->box().bottom());
    setBox(std::move(new_box));

    addChild(std::move(switcher));
}
