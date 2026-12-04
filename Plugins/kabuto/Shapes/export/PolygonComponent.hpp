#pragma once

#include "Interfaces/IDocument.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Matrix3F.hpp"
#include "Utils/Vec2F.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <list>

namespace Kabuto
{

namespace Shapes
{

/**
 * The shared component for every shape built from a list of points. It stores
 * the points in local coordinates and provides the operations that every
 * point-based shape needs: editing, the open-polyline distance test and the
 * axis-aligned bounding box.
 *
 * Triangulation is intentionally NOT here: only the closed PolygonShape fills
 * its outline, so that caching lives in PolygonShape.
 */
class PolygonComponent : public IDocument::AShapeComponent
{
public:
    constexpr static const IDocument::AShapeComponent::ID COID = 124'235'123;

    explicit PolygonComponent(std::list<Vec2F> points = {});
    ~PolygonComponent() override = default;

    PolygonComponent(const PolygonComponent&)            = delete;
    PolygonComponent(PolygonComponent&&)                 = delete;
    PolygonComponent& operator=(const PolygonComponent&) = delete;
    PolygonComponent& operator=(PolygonComponent&&)      = delete;

    /** USE ONLY LOCAL COORDINATES */

    const std::list<Vec2F>& points() const;

    /** Bumped whenever the points change, so derived caches can invalidate. */
    std::size_t version() const;

    bool setPoints(const std::list<Vec2F>& points);
    bool movePoint(std::size_t logic_idx, const Vec2F& new_pos);

    /**
     * Distance test for the open polyline. `to_global` maps a stored local point
     * into the space in which `pos` and `tolerance` are expressed, so the
     * tolerance keeps its screen-space meaning regardless of scaling/rotation.
     */
    template<typename ToGlobal>
    bool hitTest(const Vec2F& pos, float tolerance, ToGlobal to_global) const;

    /** Axis-aligned box of the points after applying `transform`. */
    BoxF axesAlignedBoundingBox(const Matrix3F& transform) const;

protected:
    std::list<Vec2F> points_;
    std::size_t      version_ = 0;
}; // class PolygonComponent

/* ====================== Implementation ====================== */

inline std::size_t PolygonComponent::version() const
{
    return version_;
}

template<typename ToGlobal>
bool PolygonComponent::hitTest(const Vec2F& pos, float tolerance, ToGlobal to_global) const
{
    if (points_.empty())
    {
        return false;
    }

    if (points_.size() == 1)
    {
        return (to_global(points_.front()) - pos).len() <= tolerance;
    }

    auto previous = points_.begin();
    for (auto current = std::next(previous); current != points_.end(); ++current)
    {
        const Vec2F start   = to_global(*previous);
        const Vec2F end     = to_global(*current);
        const Vec2F segment = end - start;
        const float length2 = segment.len2();

        float t = 0.0F;
        if (length2 > 1e-5F)
        {
            t = std::clamp((pos - start).dot(segment) / length2, 0.0F, 1.0F);
        }

        if ((start + segment * t - pos).len() <= tolerance)
        {
            return true;
        }

        previous = current;
    }

    return false;
}

} // namespace Shapes

} // namespace Kabuto
