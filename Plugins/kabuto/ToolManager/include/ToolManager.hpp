#pragma once

#include "Interfaces/IToolManager.hpp"
#include "Interfaces/Package.hpp"
<<<<<<< HEAD
=======
#include "Utils/Signal.hpp"
#include "export/IToolManagerPro.hpp"
>>>>>>> origin/Release

#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>

extern "C" InitPackageFunc INIT_PACKAGE_FUNC_NAME;

namespace Kabuto
{

class ToolManager final : public IToolManager
{
public:
    ToolManager(const ToolManager&)            = delete;
    ToolManager(ToolManager&&)                 = delete;
    ToolManager& operator=(const ToolManager&) = delete;
    ToolManager& operator=(ToolManager&&)      = delete;

    static ToolManager& instance();

    Error addTool(std::unique_ptr<ATool> tool) override;
    Error removeTool(ATool::ID tool_id) override;
    Error setActiveTool(ATool::ID tool_id) override;

    bool processEvent(const IInputPump::Event& event) override;

    std::optional<ATool::ID> activeToolId() const;

private:
    ToolManager()  = default;
    ~ToolManager() = default;

    std::unordered_map<ATool::ID, std::unique_ptr<ATool>> tools_;
    std::optional<ATool::ID>                              active_tool_id_;
}; // class ToolManager

}; // namespace Kabuto
