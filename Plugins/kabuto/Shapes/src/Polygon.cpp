#include "export/Polygon.hpp"

#include "Common/IShapeFactory.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/Package.hpp"
#include "export/BezierShape.hpp"
#include "export/EllipseShape.hpp"
#include "export/ImageShape.hpp"
#include "export/LineShape.hpp"
#include "export/PenStrokeShape.hpp"
#include "export/RectangleShape.hpp"
#include "export/TextShape.hpp"

#include <memory>
#include <ostream>

namespace
{

template<typename T>
T* queryInterface(IID iid)
{
    void* raw = nullptr;
    if (ApplicationCore::instance().queryInterface(iid, &raw) != ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }

    return static_cast<T*>(raw);
}

template<typename Shape>
void registerShape(Common::IShapeFactory& factory, IDocument::TShape::TypeID type_id)
{
    factory.add(type_id, &Shape::loadFrom,
                [](IDocument::TShape& shape, std::ostream& stream) { static_cast<Shape&>(shape).saveTo(stream); });
}

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    Common::IShapeFactory* factory = queryInterface<Common::IShapeFactory>(Common::IID_SHAPE_FACTORY);
    if (factory == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Shapes can't find the shape factory");
        return false;
    }

    registerShape<Kabuto::Shapes::RectangleShape>(*factory, Kabuto::Shapes::RectangleShape::RECTANGLE_SHAPE_ID);
    registerShape<Kabuto::Shapes::EllipseShape>(*factory, Kabuto::Shapes::EllipseShape::ELLIPSE_SHAPE_ID);
    registerShape<Kabuto::Shapes::PolygonShape>(*factory, Kabuto::Shapes::PolygonShape::POLYGON_SHAPE_ID);
    registerShape<Kabuto::Shapes::LineShape>(*factory, Kabuto::Shapes::LineShape::LINE_SHAPE_ID);
    registerShape<Kabuto::Shapes::BezierShape>(*factory, Kabuto::Shapes::BezierShape::BEZIER_SHAPE_ID);
    registerShape<Kabuto::Shapes::PenStrokeShape>(*factory, Kabuto::Shapes::PenStrokeShape::PEN_STROKE_SHAPE_ID);
    registerShape<Kabuto::Shapes::TextShape>(*factory, Kabuto::Shapes::TextShape::TEXT_SHAPE_ID);
    registerShape<Kabuto::Shapes::ImageShape>(*factory, Kabuto::Shapes::ImageShape::IMAGE_SHAPE_ID);

    return true;
}
