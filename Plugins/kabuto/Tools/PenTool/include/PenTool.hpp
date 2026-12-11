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
#include "export/PenStrokeShape.hpp"

#include <algorithm>
#include <cmath>
#include <list>
#include <memory>
#include <variant>
#include <vector>

namespace Kabuto
{

namespace Tools
{

/**
 * Draws a freehand stroke with the left mouse button. The collected document
 * points are handed to Shapes::PenStrokeShape on release.
 */
class PenTool final : public IToolManager::ATool
{
public:
    static constexpr IToolManager::ATool::ID ID = 6;

    PenTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera, IRenderer& renderer,
            PenSettings settings = {});
    ~PenTool() override = default;

    PenTool(const PenTool&)            = delete;
    PenTool(PenTool&&)                 = delete;
    PenTool& operator=(const PenTool&) = delete;
    PenTool& operator=(PenTool&&)      = delete;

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
    PenSettings       settings_;

    bool               drawing_ = false;
    std::vector<Vec2F> points_;
}; // class PenTool

/* ====================== Implementation ====================== */

inline PenTool::PenTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera,
                        IRenderer& renderer, PenSettings settings) :
    document_(document), history_(history), palette_(palette), camera_(camera), renderer_(renderer), settings_(settings)
{
}

inline IToolManager::ATool::ID PenTool::id() const
{
    return ID;
}

inline void PenTool::enable()
{
}

inline void PenTool::disable()
{
    cancel();
}

inline bool PenTool::cancel()
{
    if (!drawing_ && points_.empty())
    {
        return false;
    }

    drawing_ = false;
    points_.clear();
    return true;
}

inline bool PenTool::processEvent(const IInputPump::Event& event)
{
    if (const auto* key = std::get_if<IInputPump::EventKeyboard>(&event))
    {
        if (key->type() == IInputPump::EventKeyboard::Type::KEY_DOWN &&
            key->key() == IInputPump::EventKeyboard::Key::ESC &&
            (!points_.empty() || drawing_))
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
            drawing_ = true;
            points_.clear();
            points_.push_back(cameraToLocal(camera_, mouse->cursorPos()));
            return true;

        case MOTION:
        {
            if (!drawing_)
            {
                return false;
            }

            const Vec2F point = cameraToLocal(camera_, mouse->cursorPos());
            if (points_.empty() || (point - points_.back()).len() >= settings_.min_point_distance)
            {
                points_.push_back(point);
            }

            return true;
        }

        case LEFT_BUTTON_RELEASING:
        {
            if (!drawing_)
            {
                return false;
            }

            drawing_ = false;
            if (points_.empty())
            {
                return true;
            }

            std::list<Vec2F> doc_points(points_.begin(), points_.end());
            auto             shape = std::make_unique<Shapes::PenStrokeShape>(std::move(doc_points));
            applyColor(*shape, palette_.color());
            document_.addShape(std::move(shape));

            points_.clear();
            history_.commit();
            return true;
        }

        default:
            return false;
    }
}

inline void PenTool::render()
{
    if (!drawing_ || points_.empty())
    {
        return;
    }

    if (points_.size() == 1)
    {
        const Vec2F point = cameraToGlobal(camera_, points_.front());
        renderer_.renderEllipse(palette_.color(),
                                BoxF{point.x() - 2.0F, point.y() - 2.0F, point.x() + 2.0F, point.y() + 2.0F});
        return;
    }

    for (std::size_t index = 1; index < points_.size(); ++index)
    {
        renderer_.renderLine(palette_.color(), cameraToGlobal(camera_, points_[index - 1]),
                             cameraToGlobal(camera_, points_[index]));
    }
}

}; // namespace Tools

}; // namespace Kabuto
