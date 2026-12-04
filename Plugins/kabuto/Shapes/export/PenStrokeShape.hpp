#pragma once

#include "Components.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "PointsSupport.hpp"
#include "PolygonComponent.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"

#include <istream>
#include <list>
#include <memory>
#include <ostream>

namespace Kabuto
{

namespace Shapes
{

/**
 * A freehand stroke: an open polyline with an arbitrary number of points. It is
 * composed of the base shape and the shared PolygonComponent only; the common
 * point logic lives in PolygonComponent / PointsSupport.
 */
class PenStrokeShape final : public IDocument::TShape, public Document::ColorComponent, public PolygonComponent
{
public:
    static constexpr IDocument::TShape::TypeID PEN_STROKE_SHAPE_ID = 102;

    PenStrokeShape() = default;
    explicit PenStrokeShape(std::list<Vec2F> doc_points);
    ~PenStrokeShape() override = default;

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
}; // class PenStrokeShape

/* ====================== Implementation ====================== */

inline PenStrokeShape::PenStrokeShape(std::list<Vec2F> doc_points)
{
    const NormalizedPoints normalized = normalizeDocPoints(doc_points);
    setPoints(normalized.local);
    setTranslation(normalized.center);
    setScaling(normalized.size);
}

inline std::unique_ptr<IDocument::TShape> PenStrokeShape::loadFrom(std::istream& stream)
{
    return loadPointsShape<PenStrokeShape>(stream);
}

inline void PenStrokeShape::saveTo(std::ostream& stream) const
{
    savePointsShape(stream, *this);
}

inline bool PenStrokeShape::hitTest(Vec2F const& pos) const
{
    return PolygonComponent::hitTest(pos, POINTS_HIT_TOLERANCE,
                                     [this](const Vec2F& point) { return mapLocalToGlobal(point); });
}

inline BoxF PenStrokeShape::axesAlignedBoundingBox() const
{
    return PolygonComponent::axesAlignedBoundingBox(transform());
}

inline IDocument::TShape::TypeID PenStrokeShape::tid() const
{
    return PEN_STROKE_SHAPE_ID;
}

inline bool PenStrokeShape::processEvent(const IInputPump::Event& /*event*/)
{
    ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "PenStrokeShape can't process events\n");
    return false;
}

inline void PenStrokeShape::render()
{
    renderPointsShape(*this);
}

inline IDocument::TShape::Error PenStrokeShape::queryComponent(IDocument::AShapeComponent::ID coid,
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

inline IDocument::TShape::Error PenStrokeShape::queryComponent(IDocument::AShapeComponent::ID     coid,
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
