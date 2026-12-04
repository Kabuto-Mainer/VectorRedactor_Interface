#pragma once

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolBar.hpp"
#include "Interfaces/IToolManager.hpp"
#include "ToolsConfigLoader.hpp"
#include "Utils/TObject.hpp"
#include "Utils/Vec2F.hpp"

#include <algorithm>
#include <memory>

namespace Kabuto
{

namespace Tools
{

template<typename T>
T* queryInterface(const IID& iid)
{
    void* raw = nullptr;
    if (ApplicationCore::instance().queryInterface(iid, &raw) != ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }

    return static_cast<T*>(raw);
}

/**
 * A transparent desktop layer that forwards render() to a single tool.
 *
 * Tools cannot render themselves through IToolManager, so every tool that draws
 * a preview or handles registers its own overlay in its own plugin.
 */
template<typename Tool>
class RenderOverlay final : public TObject
{
public:
    explicit RenderOverlay(Tool& tool) : tool_(tool)
    {
    }

    ~RenderOverlay() override = default;

    RenderOverlay(const RenderOverlay&)            = delete;
    RenderOverlay(RenderOverlay&&)                 = delete;
    RenderOverlay& operator=(const RenderOverlay&) = delete;
    RenderOverlay& operator=(RenderOverlay&&)      = delete;

    bool processEvent(const IInputPump::Event& event) override
    {
        static_cast<void>(event);
        return false;
    }

    void render() override
    {
        tool_.render();
    }

    Vec2F mapLocalToGlobal(const Vec2F& pos) const override
    {
        return parent() != nullptr ? parent()->mapLocalToGlobal(pos) : pos;
    }

    Vec2F mapGlobalToLocal(const Vec2F& pos) const override
    {
        return parent() != nullptr ? parent()->mapGlobalToLocal(pos) : pos;
    }

private:
    Tool& tool_;
}; // class RenderOverlay

inline bool toolbarHas(const ToolsConfig& config, const char* tool_key)
{
    return std::find(config.toolbar.begin(), config.toolbar.end(), tool_key) != config.toolbar.end();
}

inline void addToolbarIcon(IRenderer& renderer, IToolBar& toolbar, const ToolsConfig& config, const char* tool_key,
                           const char* icon_key, IToolManager::ATool::ID tool_id)
{
    if (!toolbarHas(config, tool_key))
    {
        return;
    }

    const auto icon = config.icons.find(icon_key);
    if (icon == config.icons.end())
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "Tool '%s' has no icon '%s' in the config", tool_key,
                             icon_key);
        return;
    }

    const std::optional<IRenderer::TextureID> texture = renderer.loadTexture(icon->second);
    if (!texture)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING, "Tool '%s' can't load the icon '%s'", tool_key,
                             icon->second.c_str());
        return;
    }

    toolbar.addTool(tool_id, *texture);
}

inline void activateIfConfigured(IToolManager& tool_manager, const ToolsConfig& config, const char* tool_key,
                                 IToolManager::ATool::ID tool_id)
{
    if (config.active_tool != tool_key)
    {
        return;
    }

    if (tool_manager.setActiveTool(tool_id) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tool '%s' can't be activated", tool_key);
    }
}

template<typename Tool>
bool addTool(IToolManager& tool_manager, std::unique_ptr<Tool> tool, const char* tool_key)
{
    if (tool_manager.addTool(std::move(tool)) != IToolManager::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Tool '%s' can't be registered", tool_key);
        return false;
    }

    return true;
}

template<typename Tool>
void addRenderOverlay(IDesktop& desktop, Tool& tool, const char* tool_key)
{
    auto overlay = std::make_unique<RenderOverlay<Tool>>(tool);
    if (desktop.add(std::move(overlay)) != IDesktop::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::WARNING,
                             "Tool '%s' can't add its preview overlay to the desktop", tool_key);
    }
}

} // namespace Tools

} // namespace Kabuto
