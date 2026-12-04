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
#include "export/EllipseShape.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <variant>

namespace Kabuto
{

namespace Tools
{

/**
 * Creates an ellipse by dragging on the canvas. The preview is rendered by the
 * tools overlay, while the final shape is stored in document coordinates.
 */
class EllipseTool final : public IToolManager::ATool
{
public:
    static constexpr IToolManager::ATool::ID ID = 10;

    EllipseTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera, IRenderer& renderer,
                ShapeDragSettings settings = {});
    ~EllipseTool() override = default;

    EllipseTool(const EllipseTool&)            = delete;
    EllipseTool(EllipseTool&&)                 = delete;
    EllipseTool& operator=(const EllipseTool&) = delete;
    EllipseTool& operator=(EllipseTool&&)      = delete;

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
    ShapeDragSettings settings_;

    bool  drawing_ = false;
    Vec2F start_local_;
    Vec2F current_local_;
}; // class EllipseTool

/* ====================== Implementation ====================== */

inline EllipseTool::EllipseTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera,
                                IRenderer& renderer, ShapeDragSettings settings) :
    document_(document), history_(history), palette_(palette), camera_(camera), renderer_(renderer), settings_(settings)
{
}

inline IToolManager::ATool::ID EllipseTool::id() const
{
    return ID;
}

inline void EllipseTool::enable()
{
}

inline void EllipseTool::disable()
{
    cancel();
}

inline bool EllipseTool::cancel()
{
    if (!drawing_)
    {
        return false;
    }

    drawing_ = false;
    return true;
}

inline bool EllipseTool::processEvent(const IInputPump::Event& event)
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

            const Vec2F global_start = cameraToGlobal(camera_, start_local_);
            const Vec2F global_end   = cameraToGlobal(camera_, current_local_);
            const Vec2F screen_size{std::abs(global_end.x() - global_start.x()),
                                    std::abs(global_end.y() - global_start.y())};

            if (screen_size.x() < settings_.min_drag_size || screen_size.y() < settings_.min_drag_size)
            {
                return true;
            }

            const Vec2F min{std::min(start_local_.x(), current_local_.x()),
                            std::min(start_local_.y(), current_local_.y())};
            const Vec2F max{std::max(start_local_.x(), current_local_.x()),
                            std::max(start_local_.y(), current_local_.y())};
            const Vec2F size   = max - min;
            const Vec2F center = (min + max) * 0.5F;

            auto shape = std::make_unique<Shapes::EllipseShape>(size);
            shape->setTranslation(center);
            applyColor(*shape, palette_.color());
            document_.addShape(std::move(shape));

            history_.commit();
            return true;
        }

        default:
            return false;
    }
}

inline void EllipseTool::render()
{
    if (!drawing_)
    {
        return;
    }

    const Vec2F first  = cameraToGlobal(camera_, start_local_);
    const Vec2F second = cameraToGlobal(camera_, current_local_);
    const BoxF  box{std::min(first.x(), second.x()), std::min(first.y(), second.y()), std::max(first.x(), second.x()),
                    std::max(first.y(), second.y())};

    renderer_.renderEllipse(palette_.color(), box);
    renderer_.renderEllipseLines(IRenderer::Color::BLUE, box);
}

}; // namespace Tools

}; // namespace Kabuto
