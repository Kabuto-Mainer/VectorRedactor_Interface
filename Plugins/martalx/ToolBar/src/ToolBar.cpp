#include "ToolBar.hpp"

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
#include "StatusBar/IStatusBar.hpp"
#include "UIFW/UIFW.hpp"

#include <cassert>
#include <format>
#include <memory>

using namespace MartAlx;

/* InitPackage */

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    ApplicationCore::Error error =
        ApplicationCore::instance().registerInterface(IID_TOOL_BAR, reinterpret_cast<void*>(&ToolBar::instance()));
    if (error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "Failed to load ToolBar: %s",
                             ApplicationCore::strError(error));
        return false;
    }

    return true;
}

/* ToolBar */

ToolBar::ToolBar()
{
    IDesktop*              desktop = nullptr;
    ApplicationCore::Error error =
        ApplicationCore::instance().queryInterface(IID_DESKTOP, reinterpret_cast<void**>(&desktop));
    assert(error == ApplicationCore::Error::SUCCESS);

    auto node = std::make_unique<Node>();
    node_id_  = node->id();
    desktop->add(std::move(node));
}

ToolBar& ToolBar::instance()
{
    static ToolBar instance;
    return instance;
}

void ToolBar::addTool(IToolManager::ATool::ID tool_id, IRenderer::TextureID texture_id)
{
    auto* node = static_cast<Node*>(ApplicationCore::instance().findObject(node_id_));
    assert(node);

    node->addToolButton(tool_id, texture_id);
}

void ToolBar::removeTool([[maybe_unused]] IToolManager::ATool::ID tool_id)
{
    ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "FIXME: %s is a stub", __func__);
}

/* ToolBar::Node */

ToolBar::Node::Node() : BlankWindow(BoxF(0, 0, 50, 50), IRenderer::Color::LIGHT_GRAY)
{

    auto switcher = std::make_unique<UIFW::VerticalSwitcher>(BoxF(box().size()));
    switcher_id_  = switcher->id();

    addChild(std::move(switcher));
}

bool ToolBar::Node::processEvent(const IInputPump::Event& event)
{
    return processEventChildren(event);
}

void ToolBar::Node::addToolButton(IToolManager::ATool::ID tool_id, IRenderer::TextureID texture_id)
{
    // ISSUE: tool name
    auto* found = ApplicationCore::instance().findObject(switcher_id_);
    assert(found);

    auto* switcher = static_cast<UIFW::VerticalSwitcher*>(found);

    ID button_id = switcher->addButton(UIFW::Icon(texture_id));

    auto on_switch = [tool_id, button_id](ID switched_button_id) -> void
    {
        if (button_id != switched_button_id)
        {
            return;
        }

        ApplicationCore::log(ApplicationCore::LogLevel::OK, "selected tool with id = %d", tool_id);

        IStatusBar* status_bar = nullptr;
        auto error = ApplicationCore::instance().queryInterface(IID_STATUS_BAR, reinterpret_cast<void**>(&status_bar));
        assert(error == ApplicationCore::Error::SUCCESS);

        status_bar->print(IStatusBar::Status::INFO, std::format("Tool #{}", tool_id));

        IToolManager* tool_manager = nullptr;
        error = ApplicationCore::instance().queryInterface(IID_TOOL_MANAGER, reinterpret_cast<void**>(&tool_manager));
        assert(error == ApplicationCore::Error::SUCCESS);

        tool_manager->setActiveTool(tool_id);
    };
    switcher->connectOnSwitch(on_switch);

    setBox(switcher->box());
}
