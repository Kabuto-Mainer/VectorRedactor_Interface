#pragma once

#include "BezierTool.hpp"
#include "EllipseTool.hpp"
#include "EraserTool.hpp"
#include "Interfaces/IInputPump.hpp"
#include "LineTool.hpp"
#include "PenTool.hpp"
#include "RectTool.hpp"
#include "SelectTool.hpp"
#include "TextTool.hpp"
#include "Utils/TObject.hpp"
#include "Utils/Vec2F.hpp"

namespace Kabuto
{

namespace Tools
{

/**
 * A transparent desktop layer that renders the previews and edit handles of
 * the tools. Tools cannot render themselves through IToolManager, so this
 * object is added to the desktop once and forwards render() to every tool.
 */
class ToolsOverlay final : public TObject
{
public:
    struct Tools
    {
        SelectTool*  select  = nullptr;
        EraserTool*  eraser  = nullptr;
        RectTool*    rect    = nullptr;
        EllipseTool* ellipse = nullptr;
        LineTool*    line    = nullptr;
        BezierTool*  bezier  = nullptr;
        PenTool*     pen     = nullptr;
        TextTool*    text    = nullptr;
    }; // struct Tools

    explicit ToolsOverlay(Tools tools) : tools_(tools)
    {
    }

    ~ToolsOverlay() override = default;

    ToolsOverlay(const ToolsOverlay&)            = delete;
    ToolsOverlay(ToolsOverlay&&)                 = delete;
    ToolsOverlay& operator=(const ToolsOverlay&) = delete;
    ToolsOverlay& operator=(ToolsOverlay&&)      = delete;

    bool processEvent(const IInputPump::Event& event) override
    {
        static_cast<void>(event);
        return false;
    }

    void render() override
    {
        if (tools_.select != nullptr)
        {
            tools_.select->render();
        }
        if (tools_.eraser != nullptr)
        {
            tools_.eraser->render();
        }
        if (tools_.rect != nullptr)
        {
            tools_.rect->render();
        }
        if (tools_.ellipse != nullptr)
        {
            tools_.ellipse->render();
        }
        if (tools_.line != nullptr)
        {
            tools_.line->render();
        }
        if (tools_.bezier != nullptr)
        {
            tools_.bezier->render();
        }
        if (tools_.pen != nullptr)
        {
            tools_.pen->render();
        }
        if (tools_.text != nullptr)
        {
            tools_.text->render();
        }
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
    Tools tools_;
}; // class ToolsOverlay

}; // namespace Tools

}; // namespace Kabuto
