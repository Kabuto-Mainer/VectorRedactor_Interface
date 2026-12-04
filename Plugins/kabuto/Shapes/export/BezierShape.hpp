#pragma once

#include "Components.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "PointsSupport.hpp"
#include "PolygonComponent.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <istream>
#include <limits>
#include <list>
#include <memory>
#include <ostream>
#include <vector>

namespace Kabuto
{

namespace Shapes
{

struct BezierNode
{
    Vec2F anchor;
    Vec2F handle_in;
    Vec2F handle_out;
}; // struct BezierNode

inline Vec2F evalCubicBezier(const Vec2F& p0, const Vec2F& p1, const Vec2F& p2, const Vec2F& p3, float t)
{
    const float u   = 1.0F - t;
    const float tt  = t * t;
    const float uu  = u * u;
    const float uuu = uu * u;
    const float ttt = tt * t;

    return p0 * uuu + p1 * (3.0F * uu * t) + p2 * (3.0F * u * tt) + p3 * ttt;
}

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

class BezierShape final : public IDocument::TShape, public Document::ColorComponent, public PolygonComponent
{
public:
    static constexpr IDocument::TShape::TypeID BEZIER_SHAPE_ID = 103;

    BezierShape() = default;
    BezierShape(const std::vector<BezierNode>& doc_nodes, bool closed);
    ~BezierShape() override = default;

    static std::unique_ptr<IDocument::TShape> loadFrom(std::istream& stream);
    void                                      saveTo(std::ostream& stream) const;

    const std::vector<BezierNode>& nodes() const;
    bool                           closed() const;

    void setNodes(const std::vector<BezierNode>& local_nodes, bool closed);

    bool                      hitTest(Vec2F const& pos) const override;
    BoxF                      axesAlignedBoundingBox() const override;
    IDocument::TShape::TypeID tid() const override;

    bool processEvent(const IInputPump::Event& event) override;
    void render() override;

    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID coid,
                                            IDocument::AShapeComponent**   component) override;
    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID     coid,
                                            IDocument::AShapeComponent const** component) const override;

private:
    void syncNodesFromPoints() const;

    mutable std::vector<BezierNode> nodes_;
    mutable std::size_t             synced_version_ = 0;
    bool                            closed_         = false;
}; // class BezierShape

/* ====================== Implementation ====================== */

inline BezierShape::BezierShape(const std::vector<BezierNode>& doc_nodes, bool closed)
{
    const NormalizedPoints normalized = normalizeDocPoints(flattenBezierSpline(doc_nodes, closed));

    setPoints(normalized.local);
    setTranslation(normalized.center);
    setScaling(normalized.size);

    const auto to_local = [&normalized](const Vec2F& point)
    {
        return Vec2F{(point.x() - normalized.center.x()) / normalized.size.x(),
                     (point.y() - normalized.center.y()) / normalized.size.y()};
    };

    nodes_.clear();
    nodes_.reserve(doc_nodes.size());
    for (const BezierNode& node : doc_nodes)
    {
        nodes_.push_back(BezierNode{to_local(node.anchor), to_local(node.handle_in), to_local(node.handle_out)});
    }

    closed_         = closed;
    synced_version_ = version();
}

inline const std::vector<BezierNode>& BezierShape::nodes() const
{
    syncNodesFromPoints();
    return nodes_;
}

inline bool BezierShape::closed() const
{
    return closed_;
}

inline void BezierShape::setNodes(const std::vector<BezierNode>& local_nodes, bool closed)
{
    nodes_  = local_nodes;
    closed_ = closed;

    setPoints(flattenBezierSpline(nodes_, closed_));
    synced_version_ = version();
}

inline void BezierShape::syncNodesFromPoints() const
{
    if (synced_version_ == version())
    {
        return;
    }

    nodes_.clear();
    nodes_.reserve(points().size());

    for (const Vec2F& point : points())
    {
        nodes_.push_back(BezierNode{point, point, point});
    }

    synced_version_ = version();
}

inline std::unique_ptr<IDocument::TShape> BezierShape::loadFrom(std::istream& stream)
{
    constexpr std::size_t MAX_NODES = 1'000'000;

    float       scaling_x{};
    float       scaling_y{};
    float       rotation{};
    float       translation_x{};
    float       translation_y{};
    int         red{};
    int         green{};
    int         blue{};
    int         alpha{};
    int         closed{};
    std::size_t node_count{};

    if (!(stream >>
          scaling_x >>
          scaling_y >>
          rotation >>
          translation_x >>
          translation_y >>
          red >>
          green >>
          blue >>
          alpha >>
          closed >>
          node_count))
    {
        return nullptr;
    }

    if (!std::isfinite(scaling_x) ||
        !std::isfinite(scaling_y) ||
        !std::isfinite(rotation) ||
        !std::isfinite(translation_x) ||
        !std::isfinite(translation_y) ||
        (closed != 0 && closed != 1) ||
        node_count > MAX_NODES)
    {
        return nullptr;
    }

    std::vector<BezierNode> nodes;
    nodes.reserve(node_count);

    for (std::size_t i = 0; i < node_count; ++i)
    {
        float anchor_x{};
        float anchor_y{};
        float handle_in_x{};
        float handle_in_y{};
        float handle_out_x{};
        float handle_out_y{};

        if (!(stream >> anchor_x >> anchor_y >> handle_in_x >> handle_in_y >> handle_out_x >> handle_out_y) ||
            !std::isfinite(anchor_x) ||
            !std::isfinite(anchor_y) ||
            !std::isfinite(handle_in_x) ||
            !std::isfinite(handle_in_y) ||
            !std::isfinite(handle_out_x) ||
            !std::isfinite(handle_out_y))
        {
            return nullptr;
        }

        nodes.push_back(BezierNode{
            Vec2F{    anchor_x,     anchor_y},
            Vec2F{ handle_in_x,  handle_in_y},
            Vec2F{handle_out_x, handle_out_y}
        });
    }

    auto shape = std::make_unique<BezierShape>();
    shape->setNodes(nodes, closed != 0);
    shape->setScaling(Vec2F{scaling_x, scaling_y});
    shape->setRotation(rotation);
    shape->setTranslation(Vec2F{translation_x, translation_y});
    shape->setColor(IRenderer::Color{static_cast<uint8_t>(std::clamp(red, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(green, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(blue, 0, 255)),
                                     static_cast<uint8_t>(std::clamp(alpha, 0, 255))});

    return shape;
}

inline void BezierShape::saveTo(std::ostream& stream) const
{
    syncNodesFromPoints();

    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << scaling().x() << ' ' << scaling().y()
           << ' ' << rotation() << ' ' << translation().x() << ' ' << translation().y() << ' '
           << static_cast<unsigned int>(color().r) << ' ' << static_cast<unsigned int>(color().g) << ' '
           << static_cast<unsigned int>(color().b) << ' ' << static_cast<unsigned int>(color().a) << ' '
           << (closed_ ? 1 : 0) << ' ' << nodes_.size();

    for (const BezierNode& node : nodes_)
    {
        stream << ' ' << node.anchor.x() << ' ' << node.anchor.y() << ' ' << node.handle_in.x() << ' '
               << node.handle_in.y() << ' ' << node.handle_out.x() << ' ' << node.handle_out.y();
    }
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
