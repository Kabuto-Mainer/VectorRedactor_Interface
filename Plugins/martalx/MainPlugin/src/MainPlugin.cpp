#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/Package.hpp"
#include "StatusBar/IStatusBar.hpp"
#include "UIFW/UIFW.hpp"

#include <cassert>
#include <format>
#include <memory>

using namespace MartAlx;

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    // auto slider = std::make_unique<UIFW::Slider>(Vec2F(500.0F, 500.0F));

    // const auto on_tuning = [](float value) -> void
    //{
    //	IStatusBar *status_bar = nullptr;
    //	auto error = ApplicationCore::instance().queryInterface(IID_STATUS_BAR, reinterpret_cast<void **>(&status_bar));
    //	assert(error == ApplicationCore::Error::SUCCESS);

    //	status_bar->print(IStatusBar::Status::INFO, std::format("value = {:.2f}", value));
    //};
    // slider->connectOnTuning(on_tuning);

    // IDesktop *desktop = nullptr;
    // auto error = ApplicationCore::instance().queryInterface(IID_DESKTOP, reinterpret_cast<void **>(&desktop));
    // if(error != ApplicationCore::Error::SUCCESS)
    //{
    //	ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to request for Desktop");
    //	return false;
    // }

    // desktop->add(std::move(slider));
    // desktop->add(std::make_unique<UIFW::CloseableWindow>(BoxF(100.0F, 100.0F, 500.0F, 500.0F)));

    return true;
}
