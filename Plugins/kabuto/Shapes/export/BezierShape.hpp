#pragma once

#include "Components.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "PointsSupport.hpp"
#include "PolygonComponent.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"

#include <cstddef>
#include <istream>
#include <list>
#include <memory>
#include <ostream>
#include <vector>

namespace Kabuto
{

namespace Shapes
{

/** A cubic Bezier anchor with its two tangent handles (absolute positions). */
struct BezierNode
{
    Vec2F anchor;
    Vec2F handle_in;
    Vec2F handle_out;
}; // struct BezierNode

/** Evaluates a cubic Bezier at parameter `t`. */
inline Vec2F evalCubicBezier(const Vec2F& p0, const Vec2F& p1, const Vec2F& p2, const Vec2F& p3, float t)
{
    const float u   = 1.0F - t;
    const float tt  = t * t;
    const float uu  = u * u;
    const float uuu = uu * u;
    const float ttt = tt * t;

    return p0 * uuu + p1 * (3.0F * uu * t) + p2 * (3.0F * u * tt) + p3 * ttt;
}

/** Approximates a spline of cubic Bezier nodes as a dense polyline. */
inline std::list<Vec2F> flattenBezierSpline(const std::vector<BezierNode>& nodes, bool closed,
                                            int steps_per_segment = 24)
{
    std::list<Vec2F> polyline;
    if (nodes.empty())
    {
        return polyline;
    }

    if (nodes.size() == 1)
    {
        polyline.push_back(nodes.front().anchor);
        return polyline;
    }

    const std::size_t segment_count = closed ? nodes.size() : nodes.size() - 1;
    polyline.push_back(nodes.front().anchor);

    for (std::size_t i = 0; i < segment_count; ++i)
    {
        const BezierNode& first  = nodes[i];
        const BezierNode& second = nodes[(i + 1) % nodes.size()];

        for (int step = 1; step <= steps_per_segment; ++step)
        {
            const float t = static_cast<float>(step) / static_cast<float>(steps_per_segment);
            polyline.push_back(evalCubicBezier(first.anchor, first.handle_out, second.handle_in, second.anchor, t));
        }
    }

    return polyline;
}

/**
 * A cubic Bezier curve, flattened into a polyline on construction. It is
 * composed of the base shape and the shared PolygonComponent only; the common
 * point logic lives in PolygonComponent / PointsSupport.
 */
class BezierShape final : public IDocument::TShape, public Document::ColorComponent, public PolygonComponent
{
public:
    static constexpr IDocument::TShape::TypeID BEZIER_SHAPE_ID = 103;

    BezierShape() = default;
    BezierShape(const std::vector<BezierNode>& doc_nodes, bool closed);
    ~BezierShape() override = default;

    static std::unique_ptr<IDocument::TShape> loadFrom(std::istream& stream);
    void                                      saveTo(std::ostream& stream) const;

    bool                      hitTest(Vec2F const& pos) const override;
    BoxF                      axesAlignedBoundingBox() const override;
    IDocument::TShape::TypeID tid() const override;

    bool processEvent(const IInputPump::Event& event) override;
    void render() override;

    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID coid,
                                            IDocument::AShapeComponent**   component) override;
    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID     coid,
                                            IDocument::AShapeComponent const** component) const override;
}; // class BezierShape

/* ====================== Implementation ====================== */

inline BezierShape::BezierShape(const std::vector<BezierNode>& doc_nodes, bool closed)
{
    const NormalizedPoints normalized = normalizeDocPoints(flattenBezierSpline(doc_nodes, closed));
    setPoints(normalized.local);
    setTranslation(normalized.center);
    setScaling(normalized.size);
}

inline std::unique_ptr<IDocument::TShape> BezierShape::loadFrom(std::istream& stream)
{
    return loadPointsShape<BezierShape>(stream);
}

inline void BezierShape::saveTo(std::ostream& stream) const
{
    savePointsShape(stream, *this);
}

inline bool BezierShape::hitTest(Vec2F const& pos) const
{
    return PolygonComponent::hitTest(pos, POINTS_HIT_TOLERANCE,
                                     [this](const Vec2F& point) { return mapLocalToGlobal(point); });
}

inline BoxF BezierShape::axesAlignedBoundingBox() const
{
    return PolygonComponent::axesAlignedBoundingBox(transform());
}

inline IDocument::TShape::TypeID BezierShape::tid() const
{
    return BEZIER_SHAPE_ID;
}

inline bool BezierShape::processEvent(const IInputPump::Event& /*event*/)
{
    ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "BezierShape can't process events\n");
    return false;
}

inline void BezierShape::render()
{
    renderPointsShape(*this);
}

inline IDocument::TShape::Error BezierShape::queryComponent(IDocument::AShapeComponent::ID coid,
                                                            IDocument::AShapeComponent**   component)
{
    if (component == nullptr)
    {
        return IDocument::TShape::Error::INVALID_ARGS;
    }

    switch (coid)
    {
        case PolygonComponent::COID:
        {
            *component = static_cast<PolygonComponent*>(this);
            return IDocument::TShape::Error::SUCCESS;
        }
        case Document::ColorComponent::COID:
        {
            *component = static_cast<Document::ColorComponent*>(this);
            return IDocument::TShape::Error::SUCCESS;
        }
        default:
            break;
    }

    *component = nullptr;
    return IDocument::TShape::Error::COMPONENT_NOT_FOUND;
}

inline IDocument::TShape::Error BezierShape::queryComponent(IDocument::AShapeComponent::ID     coid,
                                                            IDocument::AShapeComponent const** component) const
{
    if (component == nullptr)
    {
        return IDocument::TShape::Error::INVALID_ARGS;
    }

    switch (coid)
    {
        case PolygonComponent::COID:
        {
            *component = static_cast<PolygonComponent const*>(this);
            return IDocument::TShape::Error::SUCCESS;
        }
        case Document::ColorComponent::COID:
        {
            *component = static_cast<Document::ColorComponent const*>(this);
            return IDocument::TShape::Error::SUCCESS;
        }
        default:
            break;
    }

    *component = nullptr;
    return IDocument::TShape::Error::COMPONENT_NOT_FOUND;
}

} // namespace Shapes

} // namespace Kabuto
