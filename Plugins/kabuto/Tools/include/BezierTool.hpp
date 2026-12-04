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
#include "export/BezierShape.hpp"
#include "export/ICamera.hpp"
#include "export/IHistory.hpp"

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
 * Builds a cubic Bezier spline node by node. A drag from a new anchor sets its
 * two symmetric tangent handles, a click on the first anchor closes the curve,
 * and the right mouse button finishes an open curve.
 */
class BezierTool final : public IToolManager::ATool
{
public:
    static constexpr IToolManager::ATool::ID ID = 7;

    BezierTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera, IRenderer& renderer,
               BezierSettings settings = {});
    ~BezierTool() override = default;

    BezierTool(const BezierTool&)            = delete;
    BezierTool(BezierTool&&)                 = delete;
    BezierTool& operator=(const BezierTool&) = delete;
    BezierTool& operator=(BezierTool&&)      = delete;

    IToolManager::ATool::ID id() const override;
    bool                    processEvent(const IInputPump::Event& event) override;
    void                    enable() override;
    void                    disable() override;

    void render();

private:
    bool nearFirstAnchor(const Vec2F& global_pos) const;
    void commitCurve(bool closed);
    bool cancelCurve();

    IDocument&        document_;
    IHistory&         history_;
    Common::IPalette& palette_;
    ICamera&          camera_;
    IRenderer&        renderer_;
    BezierSettings    settings_;

    std::vector<Shapes::BezierNode> nodes_;
    Vec2F                           cursor_local_;
    bool                            has_cursor_  = false;
    bool                            is_dragging_ = false;
}; // class BezierTool

/* ====================== Implementation ====================== */

inline BezierTool::BezierTool(IDocument& document, IHistory& history, Common::IPalette& palette, ICamera& camera,
                              IRenderer& renderer, BezierSettings settings) :
    document_(document), history_(history), palette_(palette), camera_(camera), renderer_(renderer), settings_(settings)
{
}

inline IToolManager::ATool::ID BezierTool::id() const
{
    return ID;
}

inline void BezierTool::enable()
{
}

inline void BezierTool::disable()
{
    cancelCurve();
}

inline bool BezierTool::nearFirstAnchor(const Vec2F& global_pos) const
{
    if (nodes_.size() < 3)
    {
        return false;
    }

    const Vec2F first_global = cameraToGlobal(camera_, nodes_.front().anchor);
    return (first_global - global_pos).len() <= settings_.close_snap_radius;
}

inline void BezierTool::commitCurve(bool closed)
{
    if (nodes_.size() >= 2)
    {
        auto shape = std::make_unique<Shapes::BezierShape>(nodes_, closed);
        applyColor(*shape, palette_.color());
        document_.addShape(std::move(shape));
        history_.commit();
    }

    cancelCurve();
}

inline bool BezierTool::cancelCurve()
{
    if (nodes_.empty() && !is_dragging_)
    {
        return false;
    }

    nodes_.clear();
    is_dragging_ = false;
    has_cursor_  = false;
    return true;
}

inline bool BezierTool::processEvent(const IInputPump::Event& event)
{
    if (const auto* key = std::get_if<IInputPump::EventKeyboard>(&event))
    {
        if (key->type() == IInputPump::EventKeyboard::Type::KEY_DOWN &&
            key->key() == IInputPump::EventKeyboard::Key::ESC &&
            (!nodes_.empty() || is_dragging_))
        {
            cancelCurve();
            return true;
        }

        return false;
    }

    const auto* mouse = std::get_if<IInputPump::EventMouse>(&event);
    if (mouse == nullptr)
    {
        return false;
    }

    const Vec2F global_pos = mouse->cursorPos();
    const Vec2F local_pos  = cameraToLocal(camera_, global_pos);
    cursor_local_          = local_pos;
    has_cursor_            = true;

    using enum IInputPump::EventMouse::Type;

    switch (mouse->type())
    {
        case LEFT_BUTTON_PRESSING:
        {
            if (nearFirstAnchor(global_pos))
            {
                commitCurve(true);
                return true;
            }

            nodes_.push_back(Shapes::BezierNode{.anchor = local_pos, .handle_in = local_pos, .handle_out = local_pos});
            is_dragging_ = true;
            return true;
        }

        case MOTION:
        {
            if (is_dragging_ && !nodes_.empty())
            {
                Shapes::BezierNode& current = nodes_.back();
                const Vec2F         delta   = local_pos - current.anchor;
                current.handle_out          = current.anchor + delta;
                current.handle_in           = current.anchor - delta;
                return true;
            }

            return !nodes_.empty();
        }

        case LEFT_BUTTON_RELEASING:
            if (is_dragging_)
            {
                is_dragging_ = false;
                return true;
            }

            return false;

        case RIGHT_BUTTON_PRESSING:
            if (!nodes_.empty())
            {
                commitCurve(false);
                return true;
            }

            return false;

        default:
            return false;
    }
}

inline void BezierTool::render()
{
    if (nodes_.empty())
    {
        return;
    }

    const IRenderer::Color curve_color  = palette_.color();
    const IRenderer::Color guide_color  = IRenderer::Color::BLUE;
    const IRenderer::Color handle_color = IRenderer::Color::WHITE;

    const std::list<Vec2F> built    = Shapes::flattenBezierSpline(nodes_, false);
    auto                   previous = built.begin();
    if (previous != built.end())
    {
        for (auto current = std::next(previous); current != built.end(); ++current)
        {
            renderer_.renderLine(curve_color, cameraToGlobal(camera_, *previous), cameraToGlobal(camera_, *current));
            previous = current;
        }
    }

    if (!is_dragging_ && has_cursor_)
    {
        const Shapes::BezierNode& last   = nodes_.back();
        Vec2F                     target = cursor_local_;
        Vec2F                     handle = cursor_local_;

        if (nodes_.size() >= 3)
        {
            const Vec2F first_global  = cameraToGlobal(camera_, nodes_.front().anchor);
            const Vec2F cursor_global = cameraToGlobal(camera_, cursor_local_);
            if ((first_global - cursor_global).len() <= settings_.close_snap_radius)
            {
                target = nodes_.front().anchor;
                handle = nodes_.front().handle_in;
            }
        }

        constexpr int PREVIEW_STEPS  = 20;
        Vec2F         previous_point = cameraToGlobal(camera_, last.anchor);

        for (int step = 1; step <= PREVIEW_STEPS; ++step)
        {
            const float t = static_cast<float>(step) / static_cast<float>(PREVIEW_STEPS);
            const Vec2F point =
                cameraToGlobal(camera_, Shapes::evalCubicBezier(last.anchor, last.handle_out, handle, target, t));
            renderer_.renderLine(guide_color, previous_point, point);
            previous_point = point;
        }
    }

    for (const Shapes::BezierNode& node : nodes_)
    {
        const Vec2F anchor     = cameraToGlobal(camera_, node.anchor);
        const Vec2F handle_in  = cameraToGlobal(camera_, node.handle_in);
        const Vec2F handle_out = cameraToGlobal(camera_, node.handle_out);

        if ((handle_in - anchor).len() > 0.5F)
        {
            renderer_.renderLine(guide_color, anchor, handle_in);
            renderer_.renderEllipse(handle_color, BoxF{handle_in.x() - 3.0F, handle_in.y() - 3.0F, handle_in.x() + 3.0F,
                                                       handle_in.y() + 3.0F});
            renderer_.renderEllipseLines(guide_color, BoxF{handle_in.x() - 3.0F, handle_in.y() - 3.0F,
                                                           handle_in.x() + 3.0F, handle_in.y() + 3.0F});
        }

        if ((handle_out - anchor).len() > 0.5F)
        {
            renderer_.renderLine(guide_color, anchor, handle_out);
            renderer_.renderEllipse(handle_color, BoxF{handle_out.x() - 3.0F, handle_out.y() - 3.0F,
                                                       handle_out.x() + 3.0F, handle_out.y() + 3.0F});
            renderer_.renderEllipseLines(guide_color, BoxF{handle_out.x() - 3.0F, handle_out.y() - 3.0F,
                                                           handle_out.x() + 3.0F, handle_out.y() + 3.0F});
        }

        const BoxF node_box{anchor.x() - settings_.node_half_size, anchor.y() - settings_.node_half_size,
                            anchor.x() + settings_.node_half_size, anchor.y() + settings_.node_half_size};
        renderer_.renderRect(handle_color, node_box);
        renderer_.renderRectLines(guide_color, node_box);
    }
}

}; // namespace Tools

}; // namespace Kabuto
