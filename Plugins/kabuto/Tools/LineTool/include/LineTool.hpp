#pragma once

#include "Common/IPalette.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "Interfaces/IRenderer.hpp"
#include "Interfaces/IToolManager.hpp"
#include "ToolGeometry.hpp"
#include "ToolsConfig.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"
#include "export/LineShape.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <variant>

namespace Kabuto
{

namespace Tools
{

/**
 * Creates a straight line segment by dragging. The final shape is a
 * Shapes::LineShape, so it supports the same transform and editing behavior as
 * the other point-based shapes.
 */
class LineTool final : public IToolManager::ATool
{
public:
    static constexpr IToolManager::ATool::ID ID = 11;

    LineTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera, IRenderer& renderer,
             LineSettings settings = {});
    ~LineTool() override = default;

    LineTool(const LineTool&)            = delete;
    LineTool(LineTool&&)                 = delete;
    LineTool& operator=(const LineTool&) = delete;
    LineTool& operator=(LineTool&&)      = delete;

    IToolManager::ATool::ID id() const override;
    bool                    processEvent(const IInputPump::Event& event) override;
    void                    enable() override;
    void                    disable() override;

    void render();

private:
    bool cancel();

    IDocument&        document_;
    IHistory&         history_;
    Common::IPalette& palette_;
    ICamera&          camera_;
    IRenderer&        renderer_;
    LineSettings      settings_;

    bool  drawing_ = false;
    Vec2F start_local_;
    Vec2F current_local_;
}; // class LineTool

/* ====================== Implementation ====================== */

inline LineTool::LineTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera,
                          IRenderer& renderer, LineSettings settings) :
    document_(document), history_(history), palette_(palette), camera_(camera), renderer_(renderer), settings_(settings)
{
}

inline IToolManager::ATool::ID LineTool::id() const
{
    return ID;
}

inline void LineTool::enable()
{
}

inline void LineTool::disable()
{
    cancel();
}

inline bool LineTool::cancel()
{
    if (!drawing_)
    {
        return false;
    }

    drawing_ = false;
    return true;
}

inline bool LineTool::processEvent(const IInputPump::Event& event)
{
    if (const auto* key = std::get_if<IInputPump::EventKeyboard>(&event))
    {
        if (key->type() == IInputPump::EventKeyboard::Type::KEY_DOWN &&
            key->key() == IInputPump::EventKeyboard::Key::ESC &&
            drawing_)
        {
            cancel();
            return true;
        }

        return false;
    }

    const auto* mouse = std::get_if<IInputPump::EventMouse>(&event);
    if (mouse == nullptr)
    {
        return false;
    }

    using enum IInputPump::EventMouse::Type;

    switch (mouse->type())
    {
        case LEFT_BUTTON_PRESSING:
            drawing_       = true;
            start_local_   = cameraToLocal(camera_, mouse->cursorPos());
            current_local_ = start_local_;
            return true;

        case MOTION:
            if (!drawing_)
            {
                return false;
            }

            current_local_ = cameraToLocal(camera_, mouse->cursorPos());
            return true;

        case LEFT_BUTTON_RELEASING:
        {
            if (!drawing_)
            {
                return false;
            }

            current_local_ = cameraToLocal(camera_, mouse->cursorPos());
            drawing_       = false;

            if ((current_local_ - start_local_).len() < settings_.min_length)
            {
                return true;
            }

            auto shape = std::make_unique<Shapes::LineShape>(start_local_, current_local_);
            applyColor(*shape, palette_.color());
            document_.addShape(std::move(shape));

            history_.commit();
            return true;
        }

        default:
            return false;
    }
}

inline void LineTool::render()
{
    if (!drawing_)
    {
        return;
    }

    const Vec2F first  = cameraToGlobal(camera_, start_local_);
    const Vec2F second = cameraToGlobal(camera_, current_local_);

    renderer_.renderLine(IRenderer::Color::BLUE, first, second);

    constexpr float HALF_SIZE = 3.0F;
    renderer_.renderRect(palette_.color(), BoxF{first.x() - HALF_SIZE, first.y() - HALF_SIZE, first.x() + HALF_SIZE,
                                                first.y() + HALF_SIZE});
    renderer_.renderRect(palette_.color(), BoxF{second.x() - HALF_SIZE, second.y() - HALF_SIZE, second.x() + HALF_SIZE,
                                                second.y() + HALF_SIZE});
}

}; // namespace Tools

}; // namespace Kabuto
