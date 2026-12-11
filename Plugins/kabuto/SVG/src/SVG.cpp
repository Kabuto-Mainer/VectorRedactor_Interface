#include "Common/IExport.hpp"
#include "Common/IImport.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/Package.hpp"
#include "export/BezierShape.hpp"
#include "export/EllipseShape.hpp"
#include "export/ImageShape.hpp"
#include "export/LineShape.hpp"
#include "export/PenStrokeShape.hpp"
#include "export/Polygon.hpp"
#include "export/RectangleShape.hpp"
#include "export/SvgShapes.hpp"
#include "export/TextShape.hpp"

#include <functional>
#include <istream>
#include <memory>
#include <optional>
#include <ostream>

namespace
{

constexpr const char* SVG_FORMAT = "svg";

template<typename Shape>
bool registerShape(Common::IExport& exporter, Common::IImport& importer, IDocument::TShape::TypeID type_id,
                   std::optional<std::unique_ptr<IDocument::TShape>> (*loader)(std::istream&))
{
    const bool exporter_registered =
        exporter.add([](IDocument::TShape& shape, std::ostream& stream)
                     { Kabuto::SVG::save(static_cast<const Shape&>(shape), stream); }, type_id, SVG_FORMAT);

    const bool importer_registered = importer.add(loader, type_id, SVG_FORMAT);

    return exporter_registered && importer_registered;
}

} // namespace

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    ApplicationCore& core = ApplicationCore::instance();

    Common::IExport* exporter = nullptr;
    Common::IImport* importer = nullptr;

    const ApplicationCore::Error export_error =
        core.queryInterface(Common::IID_EXPORT, reinterpret_cast<void**>(&exporter));
    const ApplicationCore::Error import_error =
        core.queryInterface(Common::IID_IMPORT, reinterpret_cast<void**>(&importer));

    if (export_error != ApplicationCore::Error::SUCCESS ||
        import_error != ApplicationCore::Error::SUCCESS ||
        exporter == nullptr ||
        importer == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "SVG can't find import/export interfaces: %s",
                             ApplicationCore::strError(export_error != ApplicationCore::Error::SUCCESS ? export_error :
                                                                                                         import_error));
        return false;
    }

    const bool registered =
        registerShape<Kabuto::Shapes::RectangleShape>(*exporter, *importer,
                                                      Kabuto::Shapes::RectangleShape::RECTANGLE_SHAPE_ID,
                                                      &Kabuto::SVG::loadRectangle) &&
        registerShape<Kabuto::Shapes::EllipseShape>(*exporter, *importer,
                                                    Kabuto::Shapes::EllipseShape::ELLIPSE_SHAPE_ID,
                                                    &Kabuto::SVG::loadEllipse) &&
        registerShape<Kabuto::Shapes::PolygonShape>(*exporter, *importer,
                                                    Kabuto::Shapes::PolygonShape::POLYGON_SHAPE_ID,
                                                    &Kabuto::SVG::loadPolygon) &&
        registerShape<Kabuto::Shapes::LineShape>(*exporter, *importer, Kabuto::Shapes::LineShape::LINE_SHAPE_ID,
                                                 &Kabuto::SVG::loadLine) &&
        registerShape<Kabuto::Shapes::BezierShape>(*exporter, *importer, Kabuto::Shapes::BezierShape::BEZIER_SHAPE_ID,
                                                   &Kabuto::SVG::loadBezier) &&
        registerShape<Kabuto::Shapes::PenStrokeShape>(*exporter, *importer,
                                                      Kabuto::Shapes::PenStrokeShape::PEN_STROKE_SHAPE_ID,
                                                      &Kabuto::SVG::loadPenStroke) &&
        registerShape<Kabuto::Shapes::TextShape>(*exporter, *importer, Kabuto::Shapes::TextShape::TEXT_SHAPE_ID,
                                                 &Kabuto::SVG::loadText) &&
        registerShape<Kabuto::Shapes::ImageShape>(*exporter, *importer, Kabuto::Shapes::ImageShape::IMAGE_SHAPE_ID,
                                                  &Kabuto::SVG::loadImage);

    if (!registered)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "SVG failed to register shape serializers");
        return false;
    }

    return true;
}
