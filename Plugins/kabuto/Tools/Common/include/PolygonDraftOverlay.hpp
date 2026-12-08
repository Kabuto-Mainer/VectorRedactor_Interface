#pragma once

#include "Interfaces/IRenderer.hpp"
#include "ToolsConfig.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/TObject.hpp"
#include "Utils/Vec2F.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace Kabuto
{

namespace Tools
{

/**
 * Draws the vertices and the rubber band of a polygon being created.
 *
 * The layer is a plain TObject added to the document node, so it is rendered
 * together with the shapes but is not visited by the document hit-test or by
 * the shape factory serialization. Points are stored in document coordinates,
 * the cursor is a global (screen) position. Every handle has a constant screen
 * size and the first vertex is highlighted as the point that closes the
 * polygon.
 */
class PolygonDraftOverlay final : public TObject
{
public:
    static constexpr std::size_t MIN_CLOSING_POINTS = 3;

    PolygonDraftOverlay(IRenderer& renderer, OverlaySettings settings = {}, float close_distance = 12.0F);
    ~PolygonDraftOverlay() override = default;

    PolygonDraftOverlay(const PolygonDraftOverlay&)            = delete;
    PolygonDraftOverlay(PolygonDraftOverlay&&)                 = delete;
    PolygonDraftOverlay& operator=(const PolygonDraftOverlay&) = delete;
    PolygonDraftOverlay& operator=(PolygonDraftOverlay&&)      = delete;

    bool  processEvent(const IInputPump::Event& event) override;
    void  render() override;
    Vec2F mapLocalToGlobal(const Vec2F& pos) const override;
    Vec2F mapGlobalToLocal(const Vec2F& pos) const override;

    void setPoints(const std::vector<Vec2F>& points);
    void setCursor(std::optional<Vec2F> global_pos);

private:
    Vec2F toGlobal(const Vec2F& local) const;
    bool  isClosing(const Vec2F& first_global) const;

    IRenderer&           renderer_;
    OverlaySettings      settings_;
    float                close_distance_;
    std::vector<Vec2F>   points_;
    std::optional<Vec2F> cursor_;
}; // class PolygonDraftOverlay

/* ====================== Implementation ====================== */

inline PolygonDraftOverlay::PolygonDraftOverlay(IRenderer& renderer, OverlaySettings settings, float close_distance) :
    renderer_(renderer), settings_(settings), close_distance_(close_distance)
{
}

inline bool PolygonDraftOverlay::processEvent(const IInputPump::Event& /*event*/)
{
    return false;
}

inline void PolygonDraftOverlay::render()
{
    if (parent() == nullptr || points_.empty())
    {
        return;
    }

    Vec2F previous = toGlobal(points_.front());

    for (std::size_t index = 1; index < points_.size(); ++index)
    {
        const Vec2F current = toGlobal(points_[index]);
        renderer_.renderLine(settings_.handle_color, previous, current);
        previous = current;
    }

    const Vec2F first_global = toGlobal(points_.front());
    const bool  closing      = isClosing(first_global);

    if (cursor_.has_value())
    {
        renderer_.renderLine(settings_.handle_color, previous, *cursor_);

        if (closing)
        {
            renderer_.renderLine(settings_.selected_color, *cursor_, first_global);
        }
    }

    std::size_t index = 0;
    for (const Vec2F& point : points_)
    {
        const Vec2F global = toGlobal(point);
        const bool  first  = index == 0;
        const float radius = first && closing ? settings_.handle_radius * 1.6F : settings_.handle_radius;

        const BoxF box{global.x() - radius, global.y() - radius, global.x() + radius, global.y() + radius};
        renderer_.renderEllipse(first ? settings_.selected_color : settings_.handle_color, box);
        renderer_.renderEllipseLines(IRenderer::Color::WHITE, box);

        ++index;
    }
}

inline Vec2F PolygonDraftOverlay::mapLocalToGlobal(const Vec2F& pos) const
{
    return parent() != nullptr ? parent()->mapLocalToGlobal(pos) : pos;
}

inline Vec2F PolygonDraftOverlay::mapGlobalToLocal(const Vec2F& pos) const
{
    return parent() != nullptr ? parent()->mapGlobalToLocal(pos) : pos;
}

inline void PolygonDraftOverlay::setPoints(const std::vector<Vec2F>& points)
{
    points_ = points;
}

inline void PolygonDraftOverlay::setCursor(std::optional<Vec2F> global_pos)
{
    cursor_ = global_pos;
}

inline Vec2F PolygonDraftOverlay::toGlobal(const Vec2F& local) const
{
    return parent() != nullptr ? parent()->mapLocalToGlobal(local) : local;
}

inline bool PolygonDraftOverlay::isClosing(const Vec2F& first_global) const
{
    if (!cursor_.has_value() || points_.size() < MIN_CLOSING_POINTS)
    {
        return false;
    }

    const Vec2F delta = first_global - *cursor_;
    return delta.len2() <= close_distance_ * close_distance_;
}

}; // namespace Tools

}; // namespace Kabuto
