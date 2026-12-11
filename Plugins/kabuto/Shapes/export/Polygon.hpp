#pragma once

#include "Common/IRendererEx1.hpp"
#include "Components.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/IInputPump.hpp"
#include "PointsSupport.hpp"
#include "PolygonComponent.hpp"
#include "Utils/BoxF.hpp"
#include "Utils/Vec2F.hpp"
#include "libs/libtess2/Include/tesselator.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <list>
#include <memory>
#include <ostream>
#include <utility>
#include <vector>

namespace Kabuto
{

namespace Shapes
{

class PolygonShape final : public IDocument::TShape, public Document::ColorComponent, public PolygonComponent
{
public:
    static constexpr IDocument::TShape::TypeID POLYGON_SHAPE_ID = 1'764;

    struct Vertex
    {
        Vec2F x0;
        Vec2F x1;
        Vec2F x2;

        bool hitTest(const Vec2F& point) const;
    }; // struct Vertex

    explicit PolygonShape(std::list<Vec2F> points = {});
    ~PolygonShape() override;

    /** Replaces the polygon with points given in document coordinates. */
    void setDocumentPoints(const std::list<Vec2F>& points);

    static std::unique_ptr<IDocument::TShape> loadFrom(std::istream& stream);
    void                                      saveTo(std::ostream& stream) const;

    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID     coid,
                                            IDocument::AShapeComponent const** component) const override;
    IDocument::TShape::Error queryComponent(IDocument::AShapeComponent::ID coid,
                                            IDocument::AShapeComponent**   component) override;

    bool                      hitTest(Vec2F const& pos) const override;
    BoxF                      axesAlignedBoundingBox() const override;
    IDocument::TShape::TypeID tid() const override;

    bool processEvent(const IInputPump::Event& event) override;
    void render() override;

    const std::vector<Vertex>& vertex() const;
    bool                       contains(const Vec2F& local_point) const;

private:
    void update() const;

    mutable std::vector<Vertex> vertex_;
    mutable std::vector<float>  coords_;
    mutable TESStesselator*     tesselator_          = nullptr;
    mutable std::size_t         tessellated_version_ = static_cast<std::size_t>(-1);
}; // class PolygonShape

/* ====================== Implementation ====================== */

inline PolygonShape::PolygonShape(std::list<Vec2F> points)
{
    setDocumentPoints(points);
}

inline void PolygonShape::setDocumentPoints(const std::list<Vec2F>& points)
{
    const NormalizedPoints normalized = normalizeDocPoints(points);

    setPoints(normalized.local);
    setTranslation(normalized.center);
    setScaling(normalized.size);
}

inline std::unique_ptr<IDocument::TShape> PolygonShape::loadFrom(std::istream& stream)
{
    return loadPointsShape<PolygonShape>(stream, 3);
}

inline void PolygonShape::saveTo(std::ostream& stream) const
{
    savePointsShape(stream, *this);
}

inline bool PolygonShape::hitTest(Vec2F const& pos) const
{
    return contains(mapGlobalToLocal(pos));
}

inline BoxF PolygonShape::axesAlignedBoundingBox() const
{
    return PolygonComponent::axesAlignedBoundingBox(transform());
}

inline IDocument::TShape::TypeID PolygonShape::tid() const
{
    return POLYGON_SHAPE_ID;
}

inline bool PolygonShape::processEvent(IInputPump::Event const& /*event*/)
{
    ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "PolygonShape can't process events\n");
    return false;
}

inline void PolygonShape::render()
{
    Common::IRendererEx1*        renderer{};
    const ApplicationCore::Error error =
        ApplicationCore::instance().queryInterface(Common::IID_RENDERER_EX1, reinterpret_cast<void**>(&renderer));

    if (error != ApplicationCore::Error::SUCCESS || renderer == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "PolygonShape can't find the vertex renderer\n");
        return;
    }

    for (auto const& triangle : vertex())
    {
        renderer->renderVertex(color(), Common::IRendererEx1::Vertex{mapLocalToGlobal(triangle.x0),
                                                                     mapLocalToGlobal(triangle.x1),
                                                                     mapLocalToGlobal(triangle.x2)});
    }

    assert(children().empty());
}

inline IDocument::TShape::Error PolygonShape::queryComponent(IDocument::AShapeComponent::ID     coid,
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

inline IDocument::TShape::Error PolygonShape::queryComponent(IDocument::AShapeComponent::ID coid,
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

} // namespace Shapes

} // namespace Kabuto
