#pragma once

#include "Interfaces/IID.hpp"
#include "Interfaces/IInputPump.hpp"

#include <cstdint>
#include <memory>

constexpr static const IID IID_TOOL_MANAGER = 3;

class IToolManager
{
public:
    class ATool;

    IToolManager()          = default;
    virtual ~IToolManager() = default;

    IToolManager(const IToolManager&)            = delete;
    IToolManager(IToolManager&&)                 = delete;
    IToolManager& operator=(const IToolManager&) = delete;
    IToolManager& operator=(IToolManager&&)      = delete;

    enum class Error;

    // ISSUE: getActiveTool
    virtual Error addTool(std::unique_ptr<ATool> tool) = 0;
    virtual Error removeTool(uint64_t tool_id)         = 0;
    virtual Error setActiveTool(uint64_t tool_id)      = 0;

    virtual bool processEvent(const IInputPump::Event& event) = 0;
};

class IToolManager::ATool
{
public:
    using ID         = uint64_t;
    ATool()          = default;
    virtual ~ATool() = default;

    ATool(const ATool&)            = delete;
    ATool(ATool&&)                 = delete;
    ATool& operator=(const ATool&) = delete;
    ATool& operator=(ATool&&)      = delete;

    virtual ID   id() const                                   = 0;
    virtual bool processEvent(const IInputPump::Event& event) = 0;
    virtual void enable()                                       = 0;
    virtual void disable()                                   = 0;
    /**
     * Если инструменту понадобится отрисовыватся - он
     * должен будет добавляться в дерево
     */
};

enum class IToolManager::Error
{
    SUCCESS,
    INVALID_ARGS,

    TOOL_NOT_FOUND,
};
