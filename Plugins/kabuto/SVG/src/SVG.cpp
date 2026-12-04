#include "Common/IExport.hpp"
#include "Common/IImport.hpp"
#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDocument.hpp"
#include "Interfaces/Package.hpp"
#include "Utils/Vec2F.hpp"
#include "export/BezierShape.hpp"
#include "export/EllipseShape.hpp"
#include "export/LineShape.hpp"
#include "export/PenStrokeShape.hpp"
#include "export/Polygon.hpp"
#include "export/RectangleShape.hpp"
#include "export/TextShape.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <list>
#include <memory>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Kabuto
{

namespace SVG
{

namespace
{

constexpr const char* SVG_FORMAT = "svg";

/* ====================== color ====================== */

std::string colorToHex(const IRenderer::Color& color)
{
    char buffer[10];
    std::snprintf(buffer, sizeof(buffer), "#%02X%02X%02X%02X", color.r, color.g, color.b, color.a);
    return buffer;
}

int hexDigit(char symbol)
{
    if (symbol >= '0' && symbol <= '9')
    {
        return symbol - '0';
    }
    if (symbol >= 'a' && symbol <= 'f')
    {
        return symbol - 'a' + 10;
    }
    if (symbol >= 'A' && symbol <= 'F')
    {
        return symbol - 'A' + 10;
    }
    return -1;
}

std::optional<IRenderer::Color> parseColor(std::string_view text)
{
    if (text.size() != 9 || text.front() != '#')
    {
        return std::nullopt;
    }

    uint8_t channels[4] = {};
    for (std::size_t i = 0; i < 4; ++i)
    {
        const int high = hexDigit(text[1 + 2 * i]);
        const int low  = hexDigit(text[2 + 2 * i]);
        if (high < 0 || low < 0)
        {
            return std::nullopt;
        }
        channels[i] = static_cast<uint8_t>(high * 16 + low);
    }

    return IRenderer::Color{channels[0], channels[1], channels[2], channels[3]};
}

/* ====================== transform ====================== */

std::string transformToString(const Vec2F& scaling, float rotation, const Vec2F& translation)
{
    constexpr float RAD_TO_DEG = 180.0F / std::numbers::pi_v<float>;

    std::ostringstream stream;
    stream << std::setprecision(std::numeric_limits<float>::max_digits10) << "translate(" << translation.x() << ' '
           << translation.y() << ") rotate(" << rotation * RAD_TO_DEG << ") scale(" << scaling.x() << ' ' << scaling.y()
           << ')';
    return stream.str();
}

bool parseTransform(std::string_view text, Vec2F& scaling, float& rotation, Vec2F& translation)
{
    constexpr float DEG_TO_RAD = std::numbers::pi_v<float> / 180.0F;

    float tx{};
    float ty{};
    float degrees{};
    float sx{};
    float sy{};

    const int parsed =
        std::sscanf(text.data(), "translate(%f %f) rotate(%f) scale(%f %f)", &tx, &ty, &degrees, &sx, &sy);
    if (parsed != 5)
    {
        return false;
    }

    translation = Vec2F{tx, ty};
    scaling     = Vec2F{sx, sy};
    rotation    = degrees * DEG_TO_RAD;
    return true;
}

/* ====================== points ====================== */

template<typename Container>
void writePoints(std::ostream& stream, const Container& points)
{
    bool first = true;
    for (const Vec2F& point : points)
    {
        if (!first)
        {
            stream << ' ';
        }
        stream << point.x() << ',' << point.y();
        first = false;
    }
}

bool parsePoints(std::string_view text, std::vector<Vec2F>& points)
{
    std::istringstream stream{std::string(text)};

    float x{};
    float y{};
    char  comma = '\0';
    while (stream >> x >> comma >> y)
    {
        points.emplace_back(x, y);
    }

    return !points.empty();
}

/* ====================== xml helpers ====================== */

std::string escapeXml(std::string_view text)
{
    std::string escaped;
    escaped.reserve(text.size());

    for (const char symbol : text)
    {
        switch (symbol)
        {
            case '&':
                escaped += "&amp;";
                break;
            case '<':
                escaped += "&lt;";
                break;
            case '>':
                escaped += "&gt;";
                break;
            default:
                escaped += symbol;
                break;
        }
    }

    return escaped;
}

std::string unescapeXml(std::string_view text)
{
    std::string unescaped;
    unescaped.reserve(text.size());

    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '&')
        {
            if (text.substr(i, 5) == "&amp;")
            {
                unescaped += '&';
                i += 4;
                continue;
            }
            if (text.substr(i, 4) == "&lt;")
            {
                unescaped += '<';
                i += 3;
                continue;
            }
            if (text.substr(i, 4) == "&gt;")
            {
                unescaped += '>';
                i += 3;
                continue;
            }
        }
        unescaped += text[i];
    }

    return unescaped;
}

struct XmlElement
{
    std::string                                  name;
    std::unordered_map<std::string, std::string> attributes;
    std::string                                  text;
}; // struct XmlElement

/**
 * Minimal XML reader sufficient for the SVG this plugin produces. It returns a
 * flat list of elements (the produced SVG is not nested), each with its tag
 * name, attributes and, for text elements, character content.
 */
std::vector<XmlElement> parseSvgElements(std::istream& stream)
{
    const std::string content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());

    std::vector<XmlElement> elements;
    std::size_t             position = 0;
    const std::size_t       size     = content.size();

    while (position < size)
    {
        const std::size_t less_than = content.find('<', position);
        if (less_than == std::string::npos)
        {
            break;
        }
        position = less_than + 1;

        if (position < size && (content[position] == '!' || content[position] == '?' || content[position] == '/'))
        {
            const std::size_t greater_than = content.find('>', position);
            if (greater_than == std::string::npos)
            {
                break;
            }
            position = greater_than + 1;
            continue;
        }

        const std::size_t name_start = position;
        while (position < size &&
               !std::isspace(static_cast<unsigned char>(content[position])) &&
               content[position] != '>' &&
               content[position] != '/')
        {
            ++position;
        }

        XmlElement element;
        element.name = content.substr(name_start, position - name_start);

        bool self_closing = false;
        while (position < size)
        {
            while (position < size && std::isspace(static_cast<unsigned char>(content[position])))
            {
                ++position;
            }

            if (position >= size)
            {
                break;
            }

            if (content[position] == '>')
            {
                ++position;
                break;
            }

            if (content[position] == '/')
            {
                if (position + 1 < size && content[position + 1] == '>')
                {
                    position += 2;
                    self_closing = true;
                }
                break;
            }

            const std::size_t attribute_start = position;
            while (position < size &&
                   content[position] != '=' &&
                   content[position] != '>' &&
                   content[position] != '/' &&
                   !std::isspace(static_cast<unsigned char>(content[position])))
            {
                ++position;
            }
            const std::string attribute_name = content.substr(attribute_start, position - attribute_start);

            while (position < size && std::isspace(static_cast<unsigned char>(content[position])))
            {
                ++position;
            }

            if (position < size && content[position] == '=')
            {
                ++position;
                while (position < size && std::isspace(static_cast<unsigned char>(content[position])))
                {
                    ++position;
                }

                char quote = '\0';
                if (position < size && (content[position] == '"' || content[position] == '\''))
                {
                    quote = content[position];
                    ++position;
                }

                const std::size_t value_start = position;
                if (quote != '\0')
                {
                    while (position < size && content[position] != quote)
                    {
                        ++position;
                    }
                    element.attributes[attribute_name] = content.substr(value_start, position - value_start);
                    if (position < size)
                    {
                        ++position;
                    }
                }
                else
                {
                    while (position < size &&
                           !std::isspace(static_cast<unsigned char>(content[position])) &&
                           content[position] != '>' &&
                           content[position] != '/')
                    {
                        ++position;
                    }
                    element.attributes[attribute_name] = content.substr(value_start, position - value_start);
                }
            }
        }

        if (self_closing)
        {
            elements.push_back(std::move(element));
            continue;
        }

        /* A container element (e.g. <svg>) has no character content of its own;
           skip it so its children are parsed by the following iterations. */
        if (element.name != "text")
        {
            continue;
        }

        const std::string close_tag = "</text>";
        const std::size_t close_pos = content.find(close_tag, position);
        if (close_pos != std::string::npos)
        {
            element.text = content.substr(position, close_pos - position);
            position     = close_pos + close_tag.size();
        }

        elements.push_back(std::move(element));
    }

    return elements;
}

/* ====================== per-shape writers ====================== */

void writeTransformAttribute(std::ostream& stream, const Vec2F& scaling, float rotation, const Vec2F& translation)
{
    stream << " transform=\"" << transformToString(scaling, rotation, translation) << "\"";
}

void writeRect(std::ostream& stream, const Shapes::RectangleShape& shape)
{
    stream << "<rect x=\"-0.5\" y=\"-0.5\" width=\"1\" height=\"1\" fill=\"" << colorToHex(shape.color()) << "\"";
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    stream << "/>\n";
}

void writeEllipse(std::ostream& stream, const Shapes::EllipseShape& shape)
{
    stream << "<ellipse cx=\"0\" cy=\"0\" rx=\"0.5\" ry=\"0.5\" fill=\"" << colorToHex(shape.color()) << "\"";
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    stream << "/>\n";
}

void writePolygon(std::ostream& stream, const Shapes::PolygonShape& shape)
{
    stream << "<polygon points=\"";
    writePoints(stream, shape.points());
    stream << "\" fill=\"" << colorToHex(shape.color()) << "\"";
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    stream << "/>\n";
}

void writePolylineElement(std::ostream& stream, const std::list<Vec2F>& points, const IRenderer::Color& color,
                          const Vec2F& scaling, float rotation, const Vec2F& translation)
{
    stream << "<polyline points=\"";
    writePoints(stream, points);
    stream << "\" fill=\"none\" stroke=\"" << colorToHex(color) << "\"";
    writeTransformAttribute(stream, scaling, rotation, translation);
    stream << "/>\n";
}

void writeLine(std::ostream& stream, const Shapes::LineShape& shape)
{
    const std::list<Vec2F>& points = shape.points();
    if (points.size() != 2)
    {
        writePolylineElement(stream, points, shape.color(), shape.scaling(), shape.rotation(), shape.translation());
        return;
    }

    auto first  = points.begin();
    auto second = std::next(first);

    stream << "<line x1=\"" << first->x() << "\" y1=\"" << first->y() << "\" x2=\"" << second->x() << "\" y2=\""
           << second->y() << "\" stroke=\"" << colorToHex(shape.color()) << "\"";
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    stream << "/>\n";
}

void writeText(std::ostream& stream, const Shapes::TextShape& shape)
{
    stream << "<text font-size=\"" << shape.getFormat().font_size << "\" fill=\"" << colorToHex(shape.color()) << "\"";
    writeTransformAttribute(stream, shape.scaling(), shape.rotation(), shape.translation());
    stream << '>' << escapeXml(shape.text()) << "</text>\n";
}

/* ====================== export visitor ====================== */

class SvgExportVisitor final : public IDocument::Visitor
{
public:
    explicit SvgExportVisitor(std::ostream& stream) : stream_(stream)
    {
    }

    bool visit(IDocument::TShape& shape) override
    {
        return write(shape);
    }

    bool visit(const IDocument::TShape& shape) override
    {
        return write(shape);
    }

private:
    bool write(const IDocument::TShape& shape)
    {
        if (const auto* rect = dynamic_cast<const Shapes::RectangleShape*>(&shape))
        {
            writeRect(stream_, *rect);
        }
        else if (const auto* ellipse = dynamic_cast<const Shapes::EllipseShape*>(&shape))
        {
            writeEllipse(stream_, *ellipse);
        }
        else if (const auto* polygon = dynamic_cast<const Shapes::PolygonShape*>(&shape))
        {
            writePolygon(stream_, *polygon);
        }
        else if (const auto* line = dynamic_cast<const Shapes::LineShape*>(&shape))
        {
            writeLine(stream_, *line);
        }
        else if (const auto* bezier = dynamic_cast<const Shapes::BezierShape*>(&shape))
        {
            writePolylineElement(stream_, bezier->points(), bezier->color(), bezier->scaling(), bezier->rotation(),
                                 bezier->translation());
        }
        else if (const auto* stroke = dynamic_cast<const Shapes::PenStrokeShape*>(&shape))
        {
            writePolylineElement(stream_, stroke->points(), stroke->color(), stroke->scaling(), stroke->rotation(),
                                 stroke->translation());
        }
        else if (const auto* text = dynamic_cast<const Shapes::TextShape*>(&shape))
        {
            writeText(stream_, *text);
        }

        return true;
    }

    std::ostream& stream_;
}; // class SvgExportVisitor

/* ====================== import builders ====================== */

template<typename Shape>
std::unique_ptr<IDocument::TShape> buildPolyline(const XmlElement& element)
{
    std::vector<Vec2F> parsed;
    const auto         found = element.attributes.find("points");
    if (found == element.attributes.end() || !parsePoints(found->second, parsed))
    {
        return nullptr;
    }

    auto shape = std::make_unique<Shape>();
    shape->setPoints(std::list<Vec2F>{parsed.begin(), parsed.end()});
    return shape;
}

float readFloatAttribute(const XmlElement& element, const char* name, float fallback)
{
    const auto found = element.attributes.find(name);
    if (found == element.attributes.end())
    {
        return fallback;
    }

    char*       end   = nullptr;
    const float value = std::strtof(found->second.c_str(), &end);
    return end == found->second.c_str() ? fallback : value;
}

std::unique_ptr<IDocument::TShape> importShape(const XmlElement& element)
{
    auto color = IRenderer::Color{0U, 0U, 0U, 255U};
    auto found = element.attributes.find("fill");
    if (found == element.attributes.end() || found->second == "none")
    {
        found = element.attributes.find("stroke");
    }
    if (found != element.attributes.end())
    {
        if (const auto parsed = parseColor(found->second))
        {
            color = *parsed;
        }
    }

    Vec2F scaling{1.0F, 1.0F};
    Vec2F translation{};
    float rotation = 0.0F;

    found = element.attributes.find("transform");
    if (found != element.attributes.end())
    {
        parseTransform(found->second, scaling, rotation, translation);
    }

    std::unique_ptr<IDocument::TShape> shape;
    if (element.name == "rect")
    {
        shape = std::make_unique<Shapes::RectangleShape>();
    }
    else if (element.name == "ellipse")
    {
        shape = std::make_unique<Shapes::EllipseShape>();
    }
    else if (element.name == "polygon")
    {
        std::vector<Vec2F> points;
        const auto         points_found = element.attributes.find("points");
        if (points_found == element.attributes.end() || !parsePoints(points_found->second, points))
        {
            return nullptr;
        }
        shape = std::make_unique<Shapes::PolygonShape>(std::list<Vec2F>{points.begin(), points.end()});
    }
    else if (element.name == "line")
    {
        auto line = std::make_unique<Shapes::LineShape>();
        line->setPoints(std::list<Vec2F>{
            Vec2F{readFloatAttribute(element, "x1", 0.0F), readFloatAttribute(element, "y1", 0.0F)},
            Vec2F{readFloatAttribute(element, "x2", 0.0F), readFloatAttribute(element, "y2", 0.0F)},
        });
        shape = std::move(line);
    }
    else if (element.name == "polyline")
    {
        shape = buildPolyline<Shapes::PenStrokeShape>(element);
    }
    else if (element.name == "text")
    {
        auto                  text_shape = std::make_unique<Shapes::TextShape>(unescapeXml(element.text));
        IRenderer::TextFormat format     = text_shape->getFormat();
        if (const auto font_size = element.attributes.find("font-size"); font_size != element.attributes.end())
        {
            format.font_size = std::atoi(font_size->second.c_str());
        }
        text_shape->setFormat(format);
        shape = std::move(text_shape);
    }
    else
    {
        return nullptr;
    }

    shape->setScaling(scaling);
    shape->setRotation(rotation);
    shape->setTranslation(translation);

    if (IDocument::AShapeComponent* component = nullptr;
        shape->queryComponent(Document::ColorComponent::COID, &component) == IDocument::TShape::Error::SUCCESS &&
        component != nullptr)
    {
        static_cast<Document::ColorComponent*>(component)->setColor(color);
    }

    return shape;
}

IDocument* queryDocument()
{
    IDocument* document = nullptr;
    if (ApplicationCore::instance().queryInterface(IID_IDOCUMENT, reinterpret_cast<void**>(&document)) !=
        ApplicationCore::Error::SUCCESS)
    {
        return nullptr;
    }
    return document;
}

void exportSvg(std::ostream& stream)
{
    IDocument* document = queryDocument();
    if (document == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "SVG exporter can't find the document");
        return;
    }

    stream << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    stream << "<svg xmlns=\"http://www.w3.org/2000/svg\">\n";

    SvgExportVisitor visitor(stream);
    document->accept(visitor);

    stream << "</svg>\n";
}

bool importSvg(std::istream& stream)
{
    IDocument* document = queryDocument();
    if (document == nullptr)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "SVG importer can't find the document");
        return false;
    }

    for (const XmlElement& element : parseSvgElements(stream))
    {
        if (element.name == "svg")
        {
            continue;
        }

        if (std::unique_ptr<IDocument::TShape> shape = importShape(element))
        {
            document->addShape(std::move(shape));
        }
    }

    return true;
}

} // namespace

/* ====================== exporters / importers ====================== */

class CSVGExporter final : public Common::IExport
{
public:
    bool add(Exporter exporter, const std::string& format) override
    {
        exporters_[format] = std::move(exporter);
        return true;
    }

    void exporter(const std::string& path, const std::string& format) override
    {
        if (format != SVG_FORMAT)
        {
            return;
        }

        std::ofstream file{path};
        if (!file.is_open())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "SVG exporter can't open '%s' for writing",
                                 path.c_str());
            return;
        }

        exportSvg(file);
    }

    void exporter(std::ostream& stream, const std::string& format) override
    {
        if (format == SVG_FORMAT)
        {
            exportSvg(stream);
        }
    }

    static CSVGExporter& instance()
    {
        static CSVGExporter exporter;
        return exporter;
    }

private:
    std::unordered_map<std::string, Exporter> exporters_;
}; // class CSVGExporter

class CSVGImporter final : public Common::IImport
{
public:
    bool add(Importer importer, const std::string& format) override
    {
        importers_[format] = std::move(importer);
        return true;
    }

    void importFrom(const std::string& path) override
    {
        std::ifstream file{path};
        if (!file.is_open())
        {
            ApplicationCore::log(ApplicationCore::LogLevel::ERROR, "SVG importer can't open '%s' for reading",
                                 path.c_str());
            return;
        }

        importSvg(file);
    }

    /* The Common::IImport interface declares this overload with an output
       stream, which is unusable for reading; keep it as a no-op. */
    void import(std::ostream& /*stream*/, const std::string& /*format*/) override
    {
    }

    static CSVGImporter& instance()
    {
        static CSVGImporter importer;
        return importer;
    }

private:
    std::unordered_map<std::string, Importer> importers_;
}; // class CSVGImporter

} // namespace SVG

} // namespace Kabuto

extern "C" bool INIT_PACKAGE_FUNC_NAME()
{
    ApplicationCore& core = ApplicationCore::instance();

    const ApplicationCore::Error export_error = core.registerInterface(
        Common::IID_EXPORT, static_cast<void*>(static_cast<Common::IExport*>(&Kabuto::SVG::CSVGExporter::instance()))
    );

    const ApplicationCore::Error import_error = core.registerInterface(
        Common::IID_IMPORT, static_cast<void*>(static_cast<Common::IImport*>(&Kabuto::SVG::CSVGImporter::instance()))
    );

    if (export_error != ApplicationCore::Error::SUCCESS || import_error != ApplicationCore::Error::SUCCESS)
    {
        ApplicationCore::log(ApplicationCore::LogLevel::CRITICAL, "Failed to register SVG import/export: %s",
                             ApplicationCore::strError(export_error != ApplicationCore::Error::SUCCESS ? export_error :
                                                                                                         import_error));
        return false;
    }

    return true;
}
