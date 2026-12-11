#include "export/PolygonComponent.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace Kabuto
{

namespace Shapes
{

PolygonComponent::PolygonComponent(std::list<Vec2F> points) : points_(std::move(points))
{
}

const std::list<Vec2F>& PolygonComponent::points() const
{
    return points_;
}

bool PolygonComponent::setPoints(const std::list<Vec2F>& points)
{
    points_ = points;
    ++version_;
    return true;
}

bool PolygonComponent::movePoint(std::size_t logic_idx, const Vec2F& new_pos)
{
    if (logic_idx >= points_.size())
    {
        return false;
    }

    auto point = points_.begin();
    std::advance(point, static_cast<std::ptrdiff_t>(logic_idx));
    *point = new_pos;
    ++version_;
    return true;
}

BoxF PolygonComponent::axesAlignedBoundingBox(const Matrix3F& transform) const
{
    if (points_.empty())
    {
        return BoxF{};
    }

    auto        point = points_.begin();
    const Vec2F first = transform.transformPoint(*point);
    float       min_x = first.x();
    float       max_x = first.x();
    float       min_y = first.y();
    float       max_y = first.y();

    for (++point; point != points_.end(); ++point)
    {
        const Vec2F transformed = transform.transformPoint(*point);
        min_x                   = std::min(min_x, transformed.x());
        max_x                   = std::max(max_x, transformed.x());
        min_y                   = std::min(min_y, transformed.y());
        max_y                   = std::max(max_y, transformed.y());
    }

    return BoxF{min_x, min_y, max_x, max_y};
}

} // namespace Shapes

} // namespace Kabuto
