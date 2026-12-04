#include "StatusBar.hpp"

#include "Core/ApplicationCore.hpp"
#include "IStatusBar.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/Package.hpp"
#include "UIFW/UIFW.hpp"

#include <cassert>
#include <string>

using namespace MartAlx;

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    auto error =
        ApplicationCore::instance().registerInterface(IID_STATUS_BAR, reinterpret_cast<void*>(&StatusBar::instance()));
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Filed to register StatusBar: %s",
                             ApplicationCore::strError(error));
        return false;
    }

    return true;
}

StatusBar::StatusBar()
{
    IRenderer* renderer = nullptr;
    auto       error    = ApplicationCore::instance().queryInterface(IID_RENDERER, reinterpret_cast<void**>(&renderer));
    assert(error == ApplicationCore::Error::SUCCESS);

    auto status_bar = std::make_unique<UIFW::StatusBar>();
    status_bar_id_  = status_bar->id();

    IDesktop* desktop = nullptr;
    error             = ApplicationCore::instance().queryInterface(IID_DESKTOP, reinterpret_cast<void**>(&desktop));
    assert(error == ApplicationCore::Error::SUCCESS);

    desktop->add(std::move(status_bar));
}

StatusBar& StatusBar::instance()
{
    static StatusBar instance;
    return instance;
}

void StatusBar::print(Status status, const std::string& str)
{
    auto* status_bar = static_cast<UIFW::StatusBar*>(ApplicationCore::instance().findObject(status_bar_id_));
    assert(status_bar);

    status_bar->print(status, UIFW::Text(str));
}

void StatusBar::clear()
{
    auto* status_bar = static_cast<UIFW::StatusBar*>(ApplicationCore::instance().findObject(status_bar_id_));
    assert(status_bar);

    status_bar->clear();
}
